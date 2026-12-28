export async function openAudio(module) {
    let context, speaker, timeout;
    async function close() {
        speaker?.disconnect();
        speaker?.port.close();
        if (context && context.state !== "closed") await context.close();
    }

    try {
        const buffer = module.HEAPU8.buffer;
        if (!(buffer instanceof SharedArrayBuffer)) return null;
        const samples = new Float32Array(buffer, module._sa_web_samples(), 2 * module._sa_web_capacity());
        const head = new Uint32Array(buffer, module._sa_web_head(), 1);
        const tail = new Uint32Array(buffer, module._sa_web_tail(), 1);
        context = new AudioContext({ sampleRate: 48000 });
        if (context.sampleRate !== 48000) throw new Error("Unsupported sample rate");

        // A blocked resume can stay pending until another gesture.
        const deadline = new Promise((_, reject) => {
            timeout = setTimeout(() => reject(new Error("Audio startup timed out")), 3000);
        });
        await Promise.race([deadline, Promise.all([
            context.resume(),
            context.audioWorklet.addModule(new URL("./speaker.mjs", import.meta.url)),
        ])]);
        speaker = new AudioWorkletNode(context, "office", {
            numberOfInputs: 0,
            outputChannelCount: [2],
            processorOptions: { samples, head, tail },
        });
        const ready = new Promise((resolve, reject) => {
            speaker.port.onmessage = resolve;
            speaker.onprocessorerror = reject;
        });
        speaker.connect(context.destination);
        await Promise.race([deadline, ready]);
        speaker.port.onmessage = null;
        speaker.onprocessorerror = close;
        return {
            close,
            resume() {
                if (context.state !== "running" && context.state !== "closed")
                    return context.resume().catch(() => {});
            },
        };
    } catch {
        await close();
        return null;
    } finally {
        clearTimeout(timeout);
    }
}
