export const padCount = 4;
const axisCount = 4;
const buttonCount = 16;
const south = 1 << 0;
const east = 1 << 1;
const up = 1 << 12;
const down = 1 << 13;
const left = 1 << 14;
const right = 1 << 15;
// Match the native activity thresholds so the first deliberate input also unlocks play.
const triggerButtons = (1 << 6) | (1 << 7);
function sticksUsed([lx, ly, rx, ry]) {
    return Math.hypot(lx, ly) > .17 || Math.hypot(rx, ry) > .15;
}

function normalize(pad, index) {
    if (!pad || pad.index !== index || pad.connected !== true || pad.mapping !== "standard" ||
        typeof pad.id !== "string" || pad.axes?.length < axisCount || pad.buttons?.length < buttonCount) return null;
    const axes = [];
    for (let i = 0; i < axisCount; ++i) {
        const axis = pad.axes?.[i];
        if (!Number.isFinite(axis)) return null;
        axes.push(Math.max(-1, Math.min(1, axis)));
    }
    let buttons = 0;
    for (let i = 0; i < buttonCount; ++i) {
        const button = pad.buttons?.[i];
        if (typeof button?.pressed !== "boolean" || !Number.isFinite(button.value)) return null;
        if (button.pressed) buttons |= 1 << i;
    }
    const trigger = index => Math.max(0, Math.min(1, pad.buttons[index].value));
    return {axes, lt: trigger(6), rt: trigger(7), buttons};
}

export function gamepadReader(browser, events) {
    const slots = Array(padCount).fill(null);
    let nextId = 0;

    function replace({gamepad}) {
        const slot = slots.findIndex(entry => entry?.index === gamepad?.index);
        if (slot !== -1) slots[slot] = null;
    }
    events.addEventListener("gamepadconnected", replace);
    events.addEventListener("gamepaddisconnected", replace);

    return function read() {
        let list;
        try {
            list = browser.getGamepads?.();
        } catch {
            // Gamepad access can be disabled by the embedding document.
        }
        const samples = Array(padCount).fill(null);
        for (const [slot, entry] of slots.entries()) {
            if (!entry) continue;
            const pad = list?.[entry.index];
            const sample = pad?.id === entry.name ? normalize(pad, entry.index) : null;
            if (sample) samples[slot] = {...sample, id: entry.id};
            else slots[slot] = null;
        }
        for (let index = 0; index < list?.length; ++index) {
            const slot = slots.indexOf(null);
            if (slot === -1) break;
            if (slots.some(entry => entry?.index === index)) continue;
            const pad = list[index];
            const sample = normalize(pad, index);
            if (!sample) continue;
            const id = nextId++;
            slots[slot] = {index, name: pad.id, id};
            samples[slot] = {...sample, id};
        }
        return samples;
    };
}

export function padActivity() {
    const ready = new Set();

    return {
        reset() { ready.clear(); },
        update(samples) {
            for (const id of ready) {
                if (!samples.some(pad => pad?.id === id)) ready.delete(id);
            }
            return samples.map(pad => {
                if (!pad || ready.has(pad.id)) return pad;
                if (sticksUsed(pad.axes) || (pad.buttons & ~triggerButtons) ||
                    pad.lt > .15 || pad.rt > .15) return null;
                ready.add(pad.id);
                return pad;
            });
        },
    };
}

export function padUsed(pad) {
    return sticksUsed(pad.axes) || (pad.buttons & ~triggerButtons) !== 0 ||
        pad.lt >= .55 || pad.rt >= .55;
}

function direction(pad) {
    if (pad.buttons & (up | left)) return -1;
    if (pad.buttons & (down | right)) return 1;
    const [x, y] = pad.axes;
    const axis = Math.abs(y) >= Math.abs(x) ? y : x;
    return Math.abs(axis) >= .55 ? Math.sign(axis) : 0;
}

export function lobbyGamepad() {
    const activity = padActivity();
    let scope, owner, buttons = 0, move = 0;

    function reset() {
        activity.reset();
        owner = undefined;
        buttons = move = 0;
    }

    return {
        reset,
        get owner() { return owner; },
        update(samples, next) {
            if (next !== scope) {
                scope = next;
                reset();
            }
            if (!scope) return;
            if (owner !== undefined && !samples.some(pad => pad?.id === owner)) reset();
            const pads = activity.update(samples);
            const pad = owner === undefined
                ? pads.find(pad => pad && (direction(pad) || (pad.buttons & (south | east))))
                : pads.find(pad => pad?.id === owner);
            if (!pad) return;
            owner = pad.id;
            const pressed = pad.buttons & ~buttons;
            buttons = pad.buttons;
            const before = move;
            move = direction(pad);
            if (pressed & east) return "back";
            if (move && move !== before) return move < 0 ? "previous" : "next";
            if (pressed & south) return "select";
        },
    };
}
