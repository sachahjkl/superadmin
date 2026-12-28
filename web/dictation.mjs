const encoder = new TextEncoder();
const disclosure = "Your speech provider can process audio. Do not speak secrets.";

export function dictation(button, status, field, limit, current, host = window) {
    const policy = host.document.permissionsPolicy ?? host.document.featurePolicy;
    const Recognition = [host.SpeechRecognition, host.webkitSpeechRecognition]
        .find(candidate => typeof candidate === "function");
    const unavailable = !host.isSecureContext ? "Dictation needs a secure connection." :
        !Recognition ? "This browser has no speech recognition." :
        policy?.allowsFeature?.("microphone") === false ? "This site blocks microphone access." : "";
    let active;
    let closed = false;
    const available = () => !closed && !host.document.hidden && host.document.hasFocus() && current();

    function finish(message, abort = true) {
        const session = active;
        if (!session) return;
        active = undefined;
        clearTimeout(session.timer);
        button.textContent = "Dictate";
        status.textContent = message ? message + " " + disclosure : disclosure;
        if (abort) {
            try { session.speech.abort(); } catch { /* The provider already stopped. */ }
        }
    }

    function start() {
        if (active) return finish("Cancelled.");
        if (unavailable || !available()) return;
        try {
            const speech = new Recognition();
            const session = active = {speech, original: field.value};
            speech.continuous = false;
            speech.interimResults = false;
            speech.maxAlternatives = 1;
            speech.lang = host.navigator.language;
            speech.onresult = event => {
                if (active !== session) return;
                const result = event.results?.[0];
                if (result?.isFinal && typeof result[0]?.transcript === "string")
                    session.text = result[0].transcript.trim();
            };
            speech.onerror = event => {
                if (active !== session) return;
                const message = {
                    "not-allowed": "Microphone access denied.",
                    "service-not-allowed": "Speech service blocked.",
                    "audio-capture": "Microphone unavailable.",
                    "no-speech": "No speech detected.",
                    "network": "Speech service unreachable.",
                }[event.error];
                finish(message || "Dictation failed.");
            };
            speech.onnomatch = () => {
                if (active === session) finish("No speech recognized.");
            };
            speech.onend = () => {
                if (active !== session) return;
                const {original, text} = session;
                if (!available() || field.value !== original) return finish("Draft changed.", false);
                if (!text || text.includes("\0")) return finish("No speech recognized.", false);
                const suffix = (/\S$/u.test(original) ? " " : "") + text;
                if (encoder.encode(original + suffix).length > limit)
                    return finish("Dictation exceeds the draft limit.", false);
                finish("", false);
                field.setRangeText(suffix, original.length, original.length, "end");
                field.focus();
            };
            button.textContent = "Cancel dictation";
            status.textContent = "Listening…";
            session.timer = setTimeout(() => {
                if (active === session) finish("Dictation timed out.");
            }, 45000);
            speech.start();
        } catch {
            if (active) finish("Cannot start dictation.");
            else status.textContent = "Dictation unavailable. " + disclosure;
        }
    }

    button.disabled = Boolean(unavailable);
    status.textContent = unavailable || disclosure;
    button.onclick = start;
    const cancel = () => finish("Cancelled.");
    field.addEventListener("input", cancel);
    host.addEventListener("blur", cancel);
    host.addEventListener("pagehide", cancel);
    host.document.addEventListener("visibilitychange", cancel);
    return () => {
        closed = true;
        cancel();
        button.onclick = null;
        field.removeEventListener("input", cancel);
        host.removeEventListener("blur", cancel);
        host.removeEventListener("pagehide", cancel);
        host.document.removeEventListener("visibilitychange", cancel);
    };
}
