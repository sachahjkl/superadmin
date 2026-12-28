class Speaker extends AudioWorkletProcessor {
    constructor({ processorOptions }) {
        super();
        this.queue = processorOptions;
        // Discard any frames left by a previous game in this module.
        const { head, tail } = this.queue;
        Atomics.store(tail, 0, Atomics.load(head, 0));
        this.port.postMessage("ready");
    }

    process(_, outputs) {
        const { head, tail, samples } = this.queue;
        const left = outputs[0][0];
        const right = outputs[0][1];
        const start = Atomics.load(tail, 0);
        const available = (Atomics.load(head, 0) - start) >>> 0;
        const count = Math.min(left.length, available);
        // Web Audio initializes the rest of each channel to silence.
        for (let i = 0; i < count; ++i) {
            const offset = (2 * (start + i)) % samples.length;
            left[i] = samples[offset];
            right[i] = samples[offset + 1];
        }
        Atomics.store(tail, 0, start + count);
        return true;
    }
}

registerProcessor("office", Speaker);
