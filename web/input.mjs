import {dictation} from "./dictation.mjs";
import {padActivity, padUsed} from "./gamepad.mjs";

export const Screen = Object.freeze({ ended: 0, loading: 1, menu: 2, desktop: 3, touch: 4, saving: 5 });

const coarse = matchMedia("(pointer: coarse)");
const byId = id => document.getElementById(id);
const encoder = new TextEncoder();

export function viewport() {
    // Limit the backing buffer on high-density phones. The 3D scale is independent.
    const ratio = Math.min(devicePixelRatio, coarse.matches ? 2 : 3, 3840 / innerWidth, 2160 / innerHeight);
    return [Math.max(1, Math.round(innerWidth * ratio)), Math.max(1, Math.round(innerHeight * ratio)), +coarse.matches];
}

export function controls(module, resume, notice, readPads) {
    const {canvas} = module;
    const overlay = byId("unlock");
    const editor = byId("editor");
    const server = byId("server");
    const points = new Map();
    const keys = new Set();
    const activity = padActivity();
    let screen = Screen.ended;
    let pads = [], preferredPad, menuGesture = false;
    let dropPads = false;
    let touchBuffer, field, token, limit;
    let stopSpeech;
    let locked = false;
    const captured = () => document.pointerLockElement === canvas;
    const focused = () => !document.hidden && document.hasFocus() && !editor.open && !server.open;
    const mousePlaying = () => focused() && (screen === Screen.touch || (screen === Screen.desktop && captured()));
    const playing = () => mousePlaying() || (focused() && screen === Screen.desktop && preferredPad !== undefined);

    function updateOverlay() {
        overlay.hidden = screen !== Screen.desktop || captured() || preferredPad !== undefined;
    }

    function beginFrame() {
        pads = [];
        const cancelled = dropPads;
        dropPads = false;
        if (focused() && (screen === Screen.menu || screen === Screen.desktop || screen === Screen.touch)) {
            const samples = readPads();
            if (preferredPad !== undefined && !samples.some(pad => pad?.id === preferredPad))
                preferredPad = undefined;
            const armed = activity.update(samples);
            if (!cancelled) pads = armed;
            const active = pads.find(pad => pad && padUsed(pad));
            if (active) {
                preferredPad ??= active.id;
                menuGesture = false;
            }
        } else activity.reset();
        updateOverlay();
        return playing();
    }

    function cancel(back = false) {
        points.clear();
        activity.reset();
        dropPads = true;
        menuGesture = false;
        if (screen) module._sa_web_cancel(+back);
    }

    function resize() {
        if (!screen || editor.open) return;
        cancel();
        module._sa_web_resize(...viewport());
    }
    window.addEventListener("resize", resize);
    coarse.addEventListener("change", resize);
    window.addEventListener("blur", () => {
        keys.clear();
        cancel();
    });

    function capture() {
        if (screen !== Screen.desktop || !focused() || captured()) return;
        canvas.focus({preventScroll: true});
        resume();
        const failed = () => {
            if (screen === Screen.desktop && !captured())
                notice("The browser denied mouse capture. Try again or select Touch in Settings.");
        };
        try {
            canvas.requestPointerLock()?.catch(failed);
        } catch {
            failed();
        }
    }

    function lockChanged() {
        const previous = locked;
        locked = captured();
        if (locked && screen !== Screen.desktop && screen !== Screen.loading) {
            document.exitPointerLock();
            return;
        }
        if (previous !== locked) {
            if (locked) preferredPad = undefined;
            cancel(previous && screen === Screen.desktop);
        }
        updateOverlay();
    }
    document.addEventListener("pointerlockchange", lockChanged);
    document.addEventListener("pointerlockerror", () => {
        updateOverlay();
    });
    byId("play").onclick = event => { if (event.isTrusted) capture(); };
    byId("settings").onclick = () => cancel(true);
    canvas.addEventListener("dblclick", event => {
        if (event.isTrusted && event.button === 0) capture();
    });

    function show(next, launchPad) {
        if (next === screen) return;
        const before = screen;
        if (before === Screen.ended) preferredPad = launchPad;
        const resumeMouse = menuGesture && before === Screen.menu && next === Screen.desktop;
        menuGesture = false;
        screen = next;
        activity.reset();
        dropPads = true;
        if (next !== Screen.menu && stopSpeech) cancelEdit();
        points.clear();
        if (screen && !touchBuffer) {
            touchBuffer = module._malloc(16 * 3 * 4);
            if (!touchBuffer) throw new Error("Cannot allocate the touch controls.");
        }
        if (captured() && next !== Screen.desktop && next !== Screen.loading) document.exitPointerLock();
        updateOverlay();
        if (screen && !editor.open && !server.open) canvas.focus({preventScroll: true});
        if (resumeMouse && navigator.userActivation?.isActive) capture();
    }

    // Install these handlers before GLFW attaches its window listeners.
    function keyboard(event) {
        if (event.type === "keyup" && keys.delete(event.code)) return;
        if (!screen) return;
        if (!focused() || event.target !== canvas || !overlay.hidden) {
            if (focused() && !overlay.hidden && event.type === "keydown" && event.key === "Escape") cancel(true);
            event.stopImmediatePropagation();
            return;
        }
        if (event.type === "keydown") {
            keys.add(event.code);
            if (screen === Screen.menu && event.isTrusted && !event.repeat) menuGesture = true;
            if (event.key === "F1" || event.key === "F5" || event.key === " " ||
                event.key === "Tab" || event.key === "Backspace" ||
                (event.altKey && /^Digit[1-9]$/.test(event.code))) event.preventDefault();
        }
    }
    for (const type of ["keydown", "keypress", "keyup"]) window.addEventListener(type, keyboard, true);

    function sample(move) {
        const memory = module.HEAPF32;
        let offset = touchBuffer >>> 2;
        for (const [id, point] of points) {
            memory[offset++] = id;
            memory[offset++] = point.x;
            memory[offset++] = point.y;
        }
        module._sa_web_touch(points.size, +move, touchBuffer);
    }

    function updatePointer(event) {
        const {pointerId: id} = event;
        const rect = canvas.getBoundingClientRect();
        points.set(id, {
            x: (event.clientX - rect.left) * canvas.width / rect.width,
            y: (event.clientY - rect.top) * canvas.height / rect.height,
        });
        sample(event.type !== "pointerdown");
    }

    canvas.addEventListener("pointerdown", event => {
        if (!screen || !focused() || screen === Screen.desktop || screen === Screen.saving) return;
        if (event.pointerType === "mouse" && event.button !== 0) return;
        if (screen === Screen.menu && event.isTrusted && event.pointerType === "mouse") menuGesture = true;
        event.preventDefault();
        resume();
        canvas.focus({preventScroll: true});
        if (points.size === 16) return cancel();
        canvas.setPointerCapture(event.pointerId);
        updatePointer(event);
    });
    canvas.addEventListener("pointermove", event => {
        if (points.has(event.pointerId)) updatePointer(event);
    });
    canvas.addEventListener("pointerup", event => {
        if (!points.has(event.pointerId)) return;
        updatePointer(event);
        points.delete(event.pointerId);
        sample(false);
    });
    for (const type of ["pointercancel", "lostpointercapture"]) {
        canvas.addEventListener(type, event => {
            if (points.has(event.pointerId)) cancel();
        });
    }
    canvas.addEventListener("contextmenu", event => event.preventDefault());
    for (const type of ["mousedown", "mouseup", "mousemove", "wheel"]) {
        canvas.addEventListener(type, event => {
            if (!screen || !focused()) return;
            if (event.button > 0 || type === "wheel") event.preventDefault();
            if (!mousePlaying()) {
                if (type === "mousedown" && event.button === 3 && screen === Screen.menu) cancel(true);
                return;
            }
            if (type === "mousemove" && !captured()) return;
            const relative = type === "mousemove" && captured();
            const buttons = event.buttons & (captured() ? 15 : 14);
            const wheel = type === "wheel" ? -Math.sign(event.deltaY) : 0;
            module._sa_web_mouse(buttons, +(type === "mousedown"),
                relative ? event.movementX : 0, relative ? event.movementY : 0, wheel);
        }, {passive: false});
    }

    function closeEdit() {
        if (!field) return;
        stopSpeech?.();
        stopSpeech = undefined;
        field.readOnly = false;
        field.value = "";
        field = undefined;
        byId("limit").textContent = "";
        editor.close();
        canvas.focus({preventScroll: true});
        resize();
    }

    function cancelEdit(reason) {
        if (!field) return;
        if (field.readOnly) {
            if (reason) byId("limit").textContent = reason;
            return;
        }
        if (!stopSpeech || !field.value) return closeEdit();
        stopSpeech();
        stopSpeech = undefined;
        field.readOnly = true;
        byId("speech").hidden = byId("discard").hidden = byId("done").hidden = true;
        byId("close-recovery").hidden = false;
        byId("limit").textContent = reason || "The target changed. Copy your draft before closing.";
        field.focus();
    }

    function edit(number, text, hint, multiline, maxBytes, message) {
        if (field) return;
        cancel();
        token = number;
        limit = maxBytes;
        byId("line").hidden = multiline;
        byId("message").hidden = !multiline;
        byId("field-title").textContent = hint || "Edit draft";
        field = byId(multiline ? "message" : "line");
        field.value = text;
        byId("discard").hidden = byId("done").hidden = false;
        byId("close-recovery").hidden = true;
        byId("speech").hidden = !message;
        if (message) {
            const current = () => editor.open && token === number && field && !field.readOnly &&
                screen === Screen.menu && module._sa_web_draft_current(number);
            stopSpeech = dictation(byId("dictate"), byId("speech-status"), field, limit, current);
        }
        editor.showModal();
        field.focus({preventScroll: true});
        field.setSelectionRange(text.length, text.length);
    }

    function discard() {
        if (!field || field.readOnly) return;
        module._sa_web_edit(token, 0, 0);
        closeEdit();
    }
    byId("close-recovery").onclick = () => { if (field?.readOnly) closeEdit(); };
    byId("discard").onclick = discard;
    editor.oncancel = event => {
        event.preventDefault();
        discard();
    };
    byId("draft").onsubmit = event => {
        event.preventDefault();
        if (!field || field.readOnly) return;
        if (stopSpeech && !module._sa_web_draft_current(token)) return cancelEdit();
        const bytes = encoder.encode(field.value);
        if (bytes.length > limit) {
            byId("limit").textContent = `This draft uses ${bytes.length} bytes. The limit is ${limit}.`;
            field.focus();
            return;
        }
        const data = module._malloc(Math.max(1, bytes.length));
        if (!data) {
            byId("limit").textContent = "Cannot keep this draft. Copy it before closing the editor.";
            return;
        }
        try {
            module.HEAPU8.set(bytes, data);
            module._sa_web_edit(token, data, bytes.length);
        } finally {
            module._free(data);
        }
        closeEdit();
    };

    return {show, playing, beginFrame, gamepads: () => pads, edit, cancelEdit, closeEdit, cancel};
}
