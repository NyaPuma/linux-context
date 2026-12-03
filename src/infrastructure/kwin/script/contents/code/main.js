// org.linuxcontext.kwin.v3 — user-level KWin 6 script.
// Only documented KWin scripting API is used; no external commands are executed.
const PROTOCOL = "org.linuxcontext.kwin.v3";
const VERSION = 3;
const SERVICE = "org.linuxcontext.Agent";
const OBJECT_PATH = "/linuxcontext";
const INTERFACE = "org.linuxcontext.Agent1";
const POLL_MS = 250;
const MAX_TARGETS = 256;
const MAX_STRING = 256;
const MAX_TITLE = 512;
const MAX_COORDINATE = 100000;

function bounded(value, max) {
    return String(value === undefined || value === null ? "" : value).substring(0, max);
}

function finiteNumber(value) {
    return typeof value === "number" && isFinite(value);
}

function sendResult(id, status, message, extra) {
    const result = {
        protocol: PROTOCOL,
        version: VERSION,
        id: String(id),
        status: status,
        message: String(message || "").substring(0, 1024),
        windows: [],
        displays: [],
        missingWindows: [],
        immutableWindows: [],
        unavailableMonitors: []
    };
    if (extra) {
        if (extra.windows) result.windows = extra.windows;
        if (extra.displays) result.displays = extra.displays;
        if (extra.missingWindows) result.missingWindows = extra.missingWindows;
        if (extra.immutableWindows) result.immutableWindows = extra.immutableWindows;
        if (extra.unavailableMonitors) result.unavailableMonitors = extra.unavailableMonitors;
    }
    callDBus(SERVICE, OBJECT_PATH, INTERFACE, "PushResult", String(id), JSON.stringify(result),
             function () {});
}

function screenIndex(output) {
    const screens = workspace.screens;
    for (let i = 0; i < screens.length; ++i) {
        if (screens[i] === output) return i;
    }
    return -1;
}

function desktopIndex(window) {
    if (!window.desktops || window.desktops.length === 0) return -1;
    const desktops = workspace.desktops;
    for (let i = 0; i < desktops.length; ++i) {
        if (desktops[i] === window.desktops[0]) return i;
    }
    return -1;
}

function findWindow(id) {
    for (const window of workspace.stackingOrder) {
        if (!window.deleted && String(window.internalId) === String(id)) return window;
    }
    return null;
}

function describeWindow(window) {
    const geometry = window.frameGeometry || {};
    const output = window.output;
    const coordinate = function (value) {
        return finiteNumber(value) ? Math.round(value) : 0;
    };
    return {
        id: bounded(window.internalId, MAX_STRING),
        appId: bounded(window.desktopFileName || window.resourceClass || "", MAX_STRING),
        title: bounded(window.caption, MAX_TITLE),
        desktopFileName: bounded(window.desktopFileName, MAX_STRING),
        resourceClass: bounded(window.resourceClass, MAX_STRING),
        resourceName: bounded(window.resourceName, MAX_STRING),
        windowRole: bounded(window.windowRole, MAX_STRING),
        x: coordinate(geometry.x),
        y: coordinate(geometry.y),
        width: coordinate(geometry.width),
        height: coordinate(geometry.height),
        desktop: desktopIndex(window),
        screen: screenIndex(output),
        normalWindow: window.normalWindow !== false,
        transient: !!window.transient,
        pid: finiteNumber(window.pid) ? window.pid : -1,
        outputName: bounded(output && output.name, MAX_STRING),
        outputSerial: bounded(output && output.serialNumber, MAX_STRING),
        moveable: !!window.moveable,
        resizeable: !!window.resizeable
    };
}

function snapshot() {
    const windows = [];
    for (const window of workspace.stackingOrder) {
        if (window.deleted || window.outline || window.desktopWindow || window.dock) continue;
        windows.push(describeWindow(window));
    }
    return windows;
}

function describeDisplays() {
    const screens = workspace.screens;
    const desktopCount = workspace.desktops.length;
    const displays = [];
    for (const output of screens) {
        const geometry = output.geometry || {};
        const ratio = output.devicePixelRatio;
        if (!finiteNumber(geometry.width) || geometry.width <= 0 ||
            !finiteNumber(geometry.height) || geometry.height <= 0 ||
            !finiteNumber(ratio) || ratio <= 0 ||
            !finiteNumber(geometry.x) || Math.abs(geometry.x) > MAX_COORDINATE ||
            !finiteNumber(geometry.y) || Math.abs(geometry.y) > MAX_COORDINATE) {
            return null;
        }
        const name = bounded(output.name, MAX_STRING);
        const serialNumber = bounded(output.serialNumber, MAX_STRING);
        if (!name && !serialNumber) return null;
        displays.push({
            name: name,
            serialNumber: serialNumber,
            width: Math.round(geometry.width),
            height: Math.round(geometry.height),
            scale: ratio,
            desktopCount: desktopCount,
            x: Math.round(geometry.x),
            y: Math.round(geometry.y),
            hasLogicalOrigin: true
        });
    }
    return displays;
}

var eventSerial = 0;

function publishState(kind, window) {
    eventSerial += 1;
    const id = "state-" + new Date().getTime() + "-" + eventSerial;
    const event = {
        protocol: PROTOCOL,
        version: VERSION,
        id: id,
        kind: kind,
        window: describeWindow(window)
    };
    callDBus(SERVICE, OBJECT_PATH, INTERFACE, "PushState", id, JSON.stringify(event),
             function () {});
}

function targetIndex(target, key) {
    return target[key] === undefined || target[key] === null ? -1 : target[key];
}

function validTarget(target) {
    const within = function (value) {
        return finiteNumber(value) && Math.abs(value) <= MAX_COORDINATE;
    };
    return !!target && typeof target === "object" &&
        typeof target.windowId === "string" && target.windowId.length > 0 &&
        target.windowId.length <= MAX_STRING &&
        within(target.x) && within(target.y) && within(target.width) && within(target.height) &&
        target.width > 0 && target.height > 0 &&
        finiteNumber(targetIndex(target, "desktop")) && finiteNumber(targetIndex(target, "screen")) &&
        targetIndex(target, "desktop") >= -1 && targetIndex(target, "screen") >= -1;
}

function validPlacement(target) {
    const desktop = targetIndex(target, "desktop");
    if (Math.floor(desktop) !== desktop || desktop < -1 || desktop >= workspace.desktops.length) {
        return false;
    }
    // A stable output identity replaces the numeric screen index; an unknown index is tolerated
    // only when serial/name can resolve the monitor.
    if (bounded(target.outputSerial, MAX_STRING) || bounded(target.outputName, MAX_STRING)) {
        return true;
    }
    const screen = targetIndex(target, "screen");
    return Math.floor(screen) === screen && screen >= -1 && screen < workspace.screens.length;
}

function resolveScreen(target, payload) {
    const screens = workspace.screens;
    const serial = bounded(target.outputSerial, MAX_STRING);
    const name = bounded(target.outputName, MAX_STRING);
    const field = serial ? "serialNumber" : name ? "name" : null;
    const value = serial || name;
    if (field) {
        for (let i = 0; i < screens.length; ++i) {
            if (screens[i] && bounded(screens[i][field], MAX_STRING) === value) return i;
        }
        return -1;
    }
    const index = payload.screen >= 0 ? payload.screen : targetIndex(target, "screen");
    return index >= 0 && index < screens.length ? index : -1;
}

function applyTargets(targets, payload) {
    // Resolve everything first: a failed target must not leave earlier windows moved.
    const screens = [];
    const windows = [];
    const unavailableMonitors = [];
    const missingWindows = [];
    const immutableWindows = [];
    for (const target of targets) {
        const screen = resolveScreen(target, payload);
        screens.push(screen);
        if (screen < 0) {
            unavailableMonitors.push(bounded(target.outputSerial || target.outputName ||
                                                     targetIndex(target, "screen"), MAX_STRING));
        }
        const window = findWindow(target.windowId);
        windows.push(window);
        if (!window) {
            missingWindows.push(String(target.windowId));
        } else if (!window.moveable || !window.resizeable) {
            immutableWindows.push(String(target.windowId));
        }
    }
    if (unavailableMonitors.length > 0 || missingWindows.length > 0 ||
        immutableWindows.length > 0) {
        return {
            unavailableMonitors: unavailableMonitors,
            missingWindows: missingWindows,
            immutableWindows: immutableWindows
        };
    }

    for (let i = 0; i < targets.length; ++i) {
        const target = targets[i];
        const window = windows[i];
        window.frameGeometry = {
            x: target.x,
            y: target.y,
            width: target.width,
            height: target.height
        };
        const desktop = payload.desktop >= 0 ? payload.desktop : targetIndex(target, "desktop");
        if (desktop >= 0 && desktop < workspace.desktops.length) {
            window.desktops = [workspace.desktops[desktop]];
        }
        const screen = screens[i];
        if (screen >= 0 && screen < workspace.screens.length &&
            window.output !== workspace.screens[screen]) {
            workspace.sendClientToScreen(window, workspace.screens[screen]);
        }
    }
    return {missingWindows: missingWindows, immutableWindows: immutableWindows};
}

function handle(command) {
    if (command.protocol !== PROTOCOL || command.version !== VERSION) {
        sendResult(command.id, "unsupported", "unsupported protocol version");
        return;
    }
    const payload = command.payload || {};
    const kind = command.command;
    if (kind === "list" || kind === "capture") {
        sendResult(command.id, "ok", "", {windows: snapshot()});
        return;
    }
    if (kind === "listDisplays") {
        const displays = describeDisplays();
        if (!displays) {
            sendResult(command.id, "failed", "invalid display inventory");
            return;
        }
        sendResult(command.id, "ok", "", {displays: displays});
        return;
    }
    if (kind === "restore" || kind === "move") {
        const targets = payload.targets;
        if (!Array.isArray(targets) || targets.length > MAX_TARGETS ||
            (kind === "move" && targets.length !== 1) ||
            !targets.every(validTarget) || !targets.every(validPlacement)) {
            sendResult(command.id, "failed", "invalid targets");
            return;
        }
        const applied = applyTargets(targets, payload);
        if (applied.unavailableMonitors && applied.unavailableMonitors.length > 0) {
            sendResult(command.id, "unavailable", "",
                       {unavailableMonitors: applied.unavailableMonitors,
                        missingWindows: applied.missingWindows,
                        immutableWindows: applied.immutableWindows});
            return;
        }
        const partial = applied.missingWindows.length > 0 || applied.immutableWindows.length > 0;
        sendResult(command.id, partial ? "failed" : "ok",
                   partial ? "some windows were not applied" : "", applied);
        return;
    }
    if (kind === "switchDesktop") {
        const desktop = payload.desktop;
        if (!(desktop >= 0 && desktop < workspace.desktops.length)) {
            sendResult(command.id, "unsupported", "desktop index out of range");
            return;
        }
        const screen = payload.screen;
        if (screen >= 0 && screen < workspace.screens.length) {
            workspace.setCurrentDesktopForScreen(workspace.desktops[desktop], workspace.screens[screen]);
        } else {
            workspace.currentDesktop = workspace.desktops[desktop];
        }
        sendResult(command.id, "ok", "");
        return;
    }
    sendResult(command.id, "unsupported", "unknown command");
}

var timer = null;
var busy = false;
var pollStarted = 0;

function poll() {
    if (busy && new Date().getTime() - pollStarted > 2000) {
        busy = false;
    }
    if (busy) return;
    busy = true;
    pollStarted = new Date().getTime();
    callDBus(SERVICE, OBJECT_PATH, INTERFACE, "NextCommand", function (reply) {
        busy = false;
        let command = null;
        try {
            command = JSON.parse(String(reply));
        } catch (error) {
            command = null;
        }
        if (command && command.id) {
            try {
                handle(command);
            } catch (error) {
                sendResult(command.id, "failed", String(error));
            }
        }
    });
}

try {
    workspace.windowAdded.connect(function (window) { publishState("windowAdded", window); });
    workspace.windowRemoved.connect(function (window) { publishState("windowRemoved", window); });
} catch (error) {
    print("linux-context: eventos de ciclo de vida indisponíveis: " + error);
}

try {
    timer = new QTimer();
    timer.interval = POLL_MS;
    timer.timeout.connect(poll);
    timer.start();
} catch (error) {
    print("linux-context: QTimer indisponível, sem polling: " + error);
}
