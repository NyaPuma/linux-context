// org.linuxcontext.kwin.v1 — user-level KWin 6 script.
// Only documented KWin scripting API is used; no external commands are executed.
const PROTOCOL = "org.linuxcontext.kwin.v1";
const VERSION = 1;
const SERVICE = "org.linuxcontext.Agent";
const OBJECT_PATH = "/linuxcontext";
const INTERFACE = "org.linuxcontext.Agent1";
const POLL_MS = 250;
const MAX_TARGETS = 256;

function sendResult(id, status, message, extra) {
    const result = {
        protocol: PROTOCOL,
        version: VERSION,
        id: String(id),
        status: status,
        message: String(message || "").substring(0, 1024),
        windows: [],
        missingWindows: [],
        immutableWindows: []
    };
    if (extra) {
        if (extra.windows) result.windows = extra.windows;
        if (extra.missingWindows) result.missingWindows = extra.missingWindows;
        if (extra.immutableWindows) result.immutableWindows = extra.immutableWindows;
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

function snapshot() {
    const windows = [];
    for (const window of workspace.stackingOrder) {
        if (window.deleted || window.outline || window.desktopWindow || window.dock) continue;
        const geometry = window.frameGeometry;
        windows.push({
            id: String(window.internalId),
            appId: String(window.desktopFileName || window.resourceClass || ""),
            title: String(window.caption || "").substring(0, 512),
            x: Math.round(geometry.x),
            y: Math.round(geometry.y),
            width: Math.round(geometry.width),
            height: Math.round(geometry.height),
            desktop: desktopIndex(window),
            screen: screenIndex(window.output),
            moveable: !!window.moveable,
            resizeable: !!window.resizeable
        });
    }
    return windows;
}

function finiteNumber(value) {
    return typeof value === "number" && isFinite(value);
}

function targetIndex(target, key) {
    return target[key] === undefined ? -1 : target[key];
}

function validTarget(target) {
    return !!target && typeof target === "object" &&
        typeof target.windowId === "string" && target.windowId.length > 0 &&
        target.windowId.length <= 256 &&
        finiteNumber(target.x) && finiteNumber(target.y) &&
        finiteNumber(target.width) && finiteNumber(target.height) &&
        target.width > 0 && target.height > 0 &&
        finiteNumber(targetIndex(target, "desktop")) && finiteNumber(targetIndex(target, "screen")) &&
        targetIndex(target, "desktop") >= -1 && targetIndex(target, "screen") >= -1;
}

function validPlacement(target) {
    const desktop = targetIndex(target, "desktop");
    const screen = targetIndex(target, "screen");
    if (Math.floor(desktop) !== desktop || Math.floor(screen) !== screen) return false;
    return desktop < workspace.desktops.length && screen < workspace.screens.length;
}

function applyTargets(targets, payload) {
    const missingWindows = [];
    const immutableWindows = [];
    for (const target of targets) {
        const window = findWindow(target.windowId);
        if (!window) {
            missingWindows.push(String(target.windowId));
            continue;
        }
        if (!window.moveable || !window.resizeable) {
            immutableWindows.push(String(target.windowId));
            continue;
        }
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
        const screen = payload.screen >= 0 ? payload.screen : targetIndex(target, "screen");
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
    if (kind === "restore" || kind === "move") {
        const targets = payload.targets;
        if (!Array.isArray(targets) || targets.length > MAX_TARGETS ||
            (kind === "move" && targets.length !== 1) ||
            !targets.every(validTarget) || !targets.every(validPlacement)) {
            sendResult(command.id, "failed", "invalid targets");
            return;
        }
        const applied = applyTargets(targets, payload);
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
    timer = new QTimer();
    timer.interval = POLL_MS;
    timer.timeout.connect(poll);
    timer.start();
} catch (error) {
    print("linux-context: QTimer indisponível, sem polling: " + error);
}
