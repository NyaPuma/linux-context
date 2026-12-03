// Harness Node para o script KWin: no-new-KWin, workspace/callDBus simulados.
// Não é um alvo CTest (dev/release mantêm 14/14). Executar:
//   node tests/js/kwin-restore-atomicity.cjs
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const scriptPath = path.resolve(__dirname, "../../src/infrastructure/kwin/script/contents/code/main.js");
const source = fs.readFileSync(scriptPath, "utf8");

function makeWindow(id, output) {
    return {
        internalId: id,
        deleted: false,
        caption: "Janela " + id,
        frameGeometry: {x: 0, y: 0, width: 100, height: 100},
        desktops: [],
        output: output || null,
        normalWindow: true,
        transient: null,
        moveable: true,
        resizeable: true,
        screenMoves: 0
    };
}

function makeContext(windows, screens) {
    const results = [];
    const workspace = {
        screens: screens,
        desktops: [{id: "desktop-0"}, {id: "desktop-1"}],
        stackingOrder: windows,
        sendClientToScreen(window, output) {
            window.output = output;
            window.screenMoves += 1;
        },
        windowAdded: {connect() {}},
        windowRemoved: {connect() {}}
    };
    const sandbox = {
        workspace,
        callDBus(service, objectPath, iface, method, id, payload) {
            if (method === "PushResult") {
                results.push(JSON.parse(payload));
            }
        },
        QTimer: class {
            constructor() {
                this.interval = 0;
                this.timeout = {connect() {}};
            }
            start() {}
        },
        print() {}
    };
    vm.createContext(sandbox);
    vm.runInContext(source, sandbox, {filename: scriptPath});
    return {sandbox, workspace, results};
}

function target(windowId, x, extra = {}) {
    return {
        windowId,
        x,
        y: 20,
        width: 800,
        height: 600,
        desktop: -1,
        screen: 0,
        outputName: extra.outputName || "",
        outputSerial: extra.outputSerial || ""
    };
}

function restore(targets) {
    return {
        protocol: "org.linuxcontext.kwin.v3",
        version: 3,
        id: "req-atomic",
        command: "restore",
        payload: {targets, desktop: -1, screen: -1}
    };
}

function run(context, targets) {
    context.sandbox.handle(restore(targets));
    assert.equal(context.results.length, 1, "uma resposta por comando");
    return context.results.pop();
}

const screens = [{name: "eDP-1", serialNumber: "serial-1"}];

// 1. Janela ausente: nada é movido e o resultado não é sucesso.
{
    const first = makeWindow("w-1", screens[0]);
    const context = makeContext([first], screens);
    const result = run(context, [target("w-1", 111), target("w-gone", 222)]);
    assert.equal(result.status, "failed");
    assert.deepEqual(result.missingWindows, ["w-gone"]);
    assert.equal(first.frameGeometry.x, 0, "janela presente não pode ser movida");
    assert.equal(first.screenMoves, 0);
}

// 2. Janela imutável: nada é movido e o resultado não é sucesso.
{
    const first = makeWindow("w-1", screens[0]);
    const second = makeWindow("w-2", screens[0]);
    second.moveable = false;
    const context = makeContext([first, second], screens);
    const result = run(context, [target("w-1", 111), target("w-2", 222)]);
    assert.equal(result.status, "failed");
    assert.deepEqual(result.immutableWindows, ["w-2"]);
    assert.equal(first.frameGeometry.x, 0, "janela movível não pode ser movida");
    assert.equal(second.frameGeometry.x, 0);
}

// 3. Monitor ausente: nada é movido, incluindo janelas com ecrã válido.
{
    const first = makeWindow("w-1", screens[0]);
    const second = makeWindow("w-2", screens[0]);
    const context = makeContext([first, second], screens);
    const result = run(context, [target("w-1", 111),
                                 target("w-2", 222, {outputSerial: "serial-inexistente"})]);
    assert.equal(result.status, "unavailable");
    assert.deepEqual(result.unavailableMonitors, ["serial-inexistente"]);
    assert.equal(first.frameGeometry.x, 0);
    assert.equal(second.frameGeometry.x, 0);
}

// 4. Caso normal: todas as janelas são movidas e o resultado é sucesso.
{
    const first = makeWindow("w-1", screens[0]);
    const second = makeWindow("w-2", screens[0]);
    const context = makeContext([first, second], screens);
    const result = run(context, [target("w-1", 111), target("w-2", 222)]);
    assert.equal(result.status, "ok");
    assert.equal(first.frameGeometry.x, 111);
    assert.equal(second.frameGeometry.x, 222);
}

// 5. Tentativa seguinte (retry do C++): a janela tardia aparece e nada ficou movido antes.
{
    const first = makeWindow("w-1", screens[0]);
    const context = makeContext([first], screens);
    const failed = run(context, [target("w-1", 111), target("w-late", 222)]);
    assert.equal(failed.status, "failed");
    assert.equal(first.frameGeometry.x, 0);
    context.workspace.stackingOrder.push(makeWindow("w-late", screens[0]));
    const ok = run(context, [target("w-1", 111), target("w-late", 222)]);
    assert.equal(ok.status, "ok");
    assert.equal(first.frameGeometry.x, 111);
    assert.equal(context.workspace.stackingOrder[1].frameGeometry.x, 222);
}

console.log("kwin restore atomicity: 5/5 cenários PASS (main.js: " + scriptPath + ")");
