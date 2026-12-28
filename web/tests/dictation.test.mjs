import { expect, test } from "bun:test";
import { dictation } from "../dictation.mjs";

function editor(options = {}) {
    const calls = [];
    class FakeSpeech {
        start() { calls.push(this); }
        abort() { this.aborted = true; this.onend(); }
        say(transcript, isFinal = true) {
            this.onresult({ results: [{ isFinal, 0: { transcript } }] });
        }
    }
    const host = Object.assign(new EventTarget(), {
        navigator: { language: "fr" }, isSecureContext: true, webkitSpeechRecognition: FakeSpeech,
        document: Object.assign(new EventTarget(), { hasFocus: () => true }),
    }, options);
    const field = Object.assign(new EventTarget(), {
        value: "Hello", focus() {},
        setRangeText(text, start, end) {
            this.value = this.value.slice(0, start) + text + this.value.slice(end);
        },
    });
    const button = {}, status = {};
    let current = true;
    const close = dictation(button, status, field, 10, () => current, host);
    return { calls, button, status, field, host, close, invalidate() { current = false; } };
}

test("only a click starts one request, and only a clean end appends final speech", () => {
    const { button, calls, field, status } = editor();
    expect(status.textContent).toContain("provider");
    expect(calls).toHaveLength(0);
    button.onclick();
    expect(calls[0].continuous).toBe(false);
    calls[0].say(" 🌍 ");
    expect(field.value).toBe("Hello");
    calls[0].onend();
    calls[0].onend();
    expect(field.value).toBe("Hello 🌍");
    expect(calls).toHaveLength(1);
});

for (const action of ["cancel", "blur", "pagehide", "visibilitychange", "close", "error", "edit",
    "changed target", "interim", "over limit", "empty"]) {
    test("ignore speech after " + action, () => {
        const { button, calls, field, host, close, invalidate } = editor();
        button.onclick();
        const speech = calls[0];
        speech.say(action === "over limit" ? "🌍!" : action === "empty" ? " " : "yes", action !== "interim");
        switch (action) {
            case "cancel": button.onclick(); break;
            case "close": close(); break;
            case "blur": case "pagehide": host.dispatchEvent(new Event(action)); break;
            case "visibilitychange": host.document.dispatchEvent(new Event(action)); break;
            case "changed target": invalidate(); break;
            case "error": speech.onerror({ error: "not-allowed" }); break;
            case "edit":
                field.value = "Typed";
                field.dispatchEvent(new Event("input"));
                break;
        }
        speech.onend();
        speech.say("late");
        speech.onend();
        expect(field.value).toBe(action === "edit" ? "Typed" : "Hello");
        expect(calls).toHaveLength(1);
    });
}

test("unsupported, insecure and policy-blocked browsers keep typing available", () => {
    for (const options of [{ webkitSpeechRecognition: null }, { isSecureContext: false },
        { document: Object.assign(new EventTarget(), { featurePolicy: { allowsFeature: () => false } }) }]) {
        const { button, calls, field, status } = editor(options);
        expect(button.disabled).toBe(true);
        expect(status.textContent.length).toBeGreaterThan(0);
        button.onclick();
        expect(calls).toHaveLength(0);
        expect(field.value).toBe("Hello");
    }
});

test("refusal cancels speech and protects the draft from queued clicks and late results", async () => {
    const elements = new Map();
    function element(id) {
        if (!elements.has(id)) elements.set(id, Object.assign(new EventTarget(), {
            focus() {}, setSelectionRange() {},
            showModal() { this.open = true; }, close() { this.open = false; },
        }));
        return elements.get(id);
    }
    const host = Object.assign(new EventTarget(), {
        isSecureContext: true, navigator: { language: "en" },
        document: Object.assign(new EventTarget(), { getElementById: element, hasFocus: () => true }),
    });
    let provider;
    host.SpeechRecognition = class {
        start() { provider = this; }
        abort() { this.aborted = true; }
    };
    const globals = {
        window: host, document: host.document, matchMedia: () => new EventTarget(),
        innerWidth: 800, innerHeight: 600, devicePixelRatio: 1,
    };
    const previous = Object.getOwnPropertyDescriptors(globalThis);
    try {
        Object.assign(globalThis, globals);
        const { controls, Screen } = await import("../input.mjs");
        let edits = 0;
        const input = controls({
            canvas: element("canvas"), _malloc: () => 1,
            _sa_web_cancel() {}, _sa_web_resize() {}, _sa_web_draft_current: () => true,
            _sa_web_edit() { ++edits; },
        });
        input.show(Screen.menu);
        input.edit(4, "draft", "Message", true, 100, true);
        element("dictate").onclick();
        input.cancelEdit("Sign-in failed.");
        expect(provider.aborted).toBe(true);
        expect(element("message").readOnly).toBe(true);
        expect(element("speech").hidden).toBe(true);
        element("draft").onsubmit({ preventDefault() {} });
        element("discard").onclick();
        expect(element("editor").open).toBe(true);
        expect(element("message").value).toBe("draft");
        element("close-recovery").onclick();
        input.edit(5, "question", "Answer", true, 100, false);
        expect(element("speech").hidden).toBe(true);
        expect(element("dictate").onclick).toBeNull();
        provider.onresult({ results: [{ isFinal: true, 0: { transcript: "late" } }] });
        provider.onend();
        expect(element("message").value).toBe("question");
        expect(edits).toBe(0);
    } finally {
        for (const key of Object.keys(globals)) {
            if (previous[key]) Object.defineProperty(globalThis, key, previous[key]);
            else delete globalThis[key];
        }
    }
});
