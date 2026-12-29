import {expect, test} from "bun:test";
import {gamepadReader, lobbyGamepad, padActivity, padCount, padUsed} from "../gamepad.mjs";

function controller(index = 0, patch = {}) {
    return {
        index, id: "Standard pad", connected: true, mapping: "standard",
        axes: [0, 0, 0, 0],
        buttons: Array.from({length: 17}, () => ({pressed: false, value: 0})),
        ...patch,
    };
}

function press(pad, ...positions) {
    for (const index of positions) pad.buttons[index] = {pressed: true, value: 1};
    return pad;
}

function source() {
    const events = new EventTarget();
    const browser = {list: [], getGamepads() { return this.list; }};
    const read = gamepadReader(browser, events);
    return {read, browser, reconnect(pad) {
        for (const type of ["gamepaddisconnected", "gamepadconnected"]) {
            events.dispatchEvent(Object.assign(new Event(type), {gamepad: pad}));
        }
    }};
}

test("reads standard positions, preserves Y down and copies one snapshot", () => {
    const {read, browser} = source();
    const pad = press(controller(0, {axes: [-2, .4, .5, 2]}), 0, 6, 12, 15, 16);
    pad.buttons[6].value = .7;
    pad.buttons[7].value = 1.5;
    browser.list = [pad];
    const expected = {id: 0, axes: [-1, .4, .5, 1], buttons: 0x9041, lt: .7, rt: 1};
    expect(read()).toEqual([expected, null, null, null]);
    const snapshot = read();
    pad.axes[1] = -.7;
    pad.buttons[6].value = -1;
    expect(snapshot[0]).toEqual(expected);
    expect(read()[0]).toEqual({...expected, axes: [-1, -.7, .5, 1], lt: 0});
});

test("skips missing, unmapped, disconnected and incomplete readings", () => {
    const {read, browser} = source();
    browser.list = [
        null, controller(1, {mapping: ""}), controller(2, {connected: false}),
        controller(3, {axes: [NaN, 0, 0, 0]}), controller(4, {axes: [0, 0, 0]}),
        controller(5, {buttons: [{pressed: false, value: 0}]}),
        controller(6, {index: 0}), controller(7),
    ];
    expect(read().filter(Boolean).map(pad => pad.id)).toEqual([0]);
    browser.list[7].buttons[7].value = Infinity;
    expect(read()).toEqual(Array(padCount).fill(null));
    browser.list[7].buttons[7].value = 0;
    expect(read()[0].id).toBe(1);
});

test("bounds samples and keeps slots stable until replacement", () => {
    const {read, browser, reconnect} = source();
    browser.list = [null, ...Array.from({length: 5}, (_, i) => controller(i + 1))];
    expect(read().map(pad => pad.id)).toEqual([0, 1, 2, 3]);
    browser.list[0] = controller();
    expect(read().map(pad => pad.id)).toEqual([0, 1, 2, 3]);
    // The browser can return fresh objects or reconnect an identical model at the same index.
    browser.list[2] = controller(2);
    expect(read()[1].id).toBe(1);
    reconnect(browser.list[2]);
    // A waiting device takes the first free slot in browser index order.
    expect(read().map(pad => pad.id)).toEqual([0, 4, 2, 3]);
    browser.list[0] = null;
    expect(read().map(pad => pad.id)).toEqual([0, 5, 2, 3]);
    const second = read()[1].id;
    reconnect(browser.list[2]);
    expect(read()[1].id).not.toBe(second);
});

test("has no samples when Gamepad API access is disabled or absent", () => {
    const {read, browser} = source();
    browser.list = [controller()];
    expect(read()[0].id).toBe(0);
    browser.getGamepads = () => { throw new DOMException("Denied", "SecurityError"); };
    expect(read()).toEqual(Array(padCount).fill(null));
    delete browser.getGamepads;
    expect(read()).toEqual(Array(padCount).fill(null));
});

test("requires neutral after connection and handoff before allowing deliberate input", () => {
    const {read, browser, reconnect} = source();
    const activity = padActivity();
    browser.list = [press(controller(), 7)];
    expect(activity.update(read())[0]).toBeNull();
    browser.list = [controller(0, {axes: [.1, .1, 0, 0]})];
    expect(padUsed(activity.update(read())[0])).toBe(false);
    browser.list[0].axes = [.22, .22, 0, 0];
    expect(padUsed(activity.update(read())[0])).toBe(true);
    activity.reset();
    expect(activity.update(read())[0]).toBeNull();
    browser.list = [controller()];
    expect(activity.update(read())[0]).not.toBeNull();
    reconnect(browser.list[0]);
    browser.list[0].buttons[7].value = .8;
    expect(activity.update(read())[0]).toBeNull();
});

test("lobby accepts D-pad or stick, keeps ownership, and never repeats select", () => {
    const {read, browser} = source();
    const navigation = lobbyGamepad();
    const update = () => navigation.update(read(), "choices");
    browser.list = [controller(), controller(1)];
    expect(update()).toBeUndefined();
    browser.list[1].axes[1] = .8;
    expect(update()).toBe("next");
    expect(update()).toBeUndefined();
    press(browser.list[0], 0);
    expect(update()).toBeUndefined();
    browser.list[1].axes[1] = 0;
    expect(update()).toBeUndefined();
    press(browser.list[1], 0);
    expect(update()).toBe("select");
    expect(update()).toBeUndefined();
    browser.list[1] = press(controller(1), 12, 0);
    expect(update()).toBe("previous");
    expect(update()).toBeUndefined();
    browser.list[1] = null;
    expect(update()).toBeUndefined();
    browser.list[0] = controller();
    expect(update()).toBeUndefined();
    press(browser.list[0], 1);
    expect(update()).toBe("back");
});

test("lobby requires a fresh press after entering or leaving sign-in", () => {
    const {read, browser} = source();
    const navigation = lobbyGamepad();
    const update = scope => navigation.update(read(), scope);
    browser.list = [controller()];
    expect(update("choices")).toBeUndefined();
    press(browser.list[0], 0);
    expect(update("choices")).toBe("select");
    expect(update("sign-in")).toBeUndefined();
    expect(update("sign-in")).toBeUndefined();
    browser.list[0] = controller();
    expect(update("sign-in")).toBeUndefined();
    press(browser.list[0], 1, 0);
    expect(update("sign-in")).toBe("back");
    expect(update("choices")).toBeUndefined();
});

test("controller play does not enable an unlocked mouse or replay input across a modal", async () => {
    class Target {
        listeners = new Map();
        addEventListener(name, callback) { this.listeners.set(name, callback); }
        emit(name, event = {}) { this.listeners.get(name)?.(event); }
        focus() {}
    }

    const saved = [globalThis.document, globalThis.window, globalThis.matchMedia];
    const nodes = new Map();
    const element = id => {
        if (!nodes.has(id)) nodes.set(id, new Target());
        return nodes.get(id);
    };
    const document = Object.assign(new Target(), {getElementById: element, hasFocus: () => true});
    globalThis.document = document;
    globalThis.window = new Target();
    globalThis.matchMedia = () => new Target();
    try {
        const {controls, Screen} = await import("../input.mjs");
        const {read, browser} = source();
        const canvas = element("canvas");
        const mouse = [], cancels = [];
        canvas.requestPointerLock = () => {
            document.pointerLockElement = canvas;
            document.emit("pointerlockchange");
        };
        const input = controls({
            canvas, _malloc: () => 4,
            _sa_web_mouse: (...sample) => mouse.push(sample),
            _sa_web_cancel: back => cancels.push(back),
        }, () => {}, () => {}, read);
        input.show(Screen.desktop);
        browser.list = [controller()];
        expect(input.beginFrame()).toBe(false);
        expect(input.beginFrame()).toBe(false);
        press(browser.list[0], 0);
        expect(input.beginFrame()).toBe(true);
        expect(element("unlock").hidden).toBe(true);
        expect(input.gamepads()[0].buttons).toBe(1);
        canvas.emit("mousedown", {button: 0, buttons: 1});
        expect(mouse).toEqual([]);

        input.show(Screen.menu);
        expect(input.beginFrame()).toBe(false);
        input.show(Screen.desktop);
        expect(input.beginFrame()).toBe(true);
        expect(input.gamepads()).toEqual([]);
        expect(element("unlock").hidden).toBe(true);
        browser.list[0] = controller();
        input.beginFrame();
        press(browser.list[0], 7);
        input.beginFrame();
        expect(input.gamepads()[0].rt).toBe(1);
        element("editor").open = true;
        expect(input.beginFrame()).toBe(false);
        expect(input.gamepads()).toEqual([]);
        element("editor").open = false;
        expect(input.beginFrame()).toBe(true);
        expect(input.gamepads()[0]).toBeNull();

        canvas.emit("dblclick", {isTrusted: true, button: 0});
        canvas.emit("mousedown", {button: 0, buttons: 1});
        expect(mouse).toEqual([[1, 1, 0, 0, 0]]);
        document.pointerLockElement = null;
        document.emit("pointerlockchange");
        expect(cancels).toEqual([0, 1]);
        expect(element("unlock").hidden).toBe(false);

        input.show(Screen.ended);
        input.show(Screen.loading, read()[0].id);
        input.show(Screen.desktop);
        expect(element("unlock").hidden).toBe(true);
        expect(input.beginFrame()).toBe(true);
        expect(input.gamepads()).toEqual([]);
        expect(input.beginFrame()).toBe(true);
        expect(input.gamepads()[0]).toBeNull();
        browser.list[0] = controller();
        input.beginFrame();
        expect(input.gamepads()[0].buttons).toBe(0);
        browser.list = [];
        expect(input.beginFrame()).toBe(false);
        expect(element("unlock").hidden).toBe(false);
    } finally {
        [globalThis.document, globalThis.window, globalThis.matchMedia] = saved;
    }
});
