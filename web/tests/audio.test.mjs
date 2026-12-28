import { expect, test } from "bun:test";
import { openAudio } from "../audio.mjs";

let Speaker;
globalThis.AudioWorkletProcessor = class {
    port = { postMessage() {} };
};
globalThis.registerProcessor = (name, processor) => {
    expect(name).toBe("office");
    Speaker = processor;
};
try {
    await import("../speaker.mjs");
} finally {
    delete globalThis.registerProcessor;
    delete globalThis.AudioWorkletProcessor;
}

test("the speaker skips old frames, wraps both counters and leaves underruns silent", () => {
    const buffer = new SharedArrayBuffer(40);
    const head = new Uint32Array(buffer, 0, 1);
    const tail = new Uint32Array(buffer, 4, 1);
    const samples = new Float32Array(buffer, 8);
    head[0] = 0xffffffff;
    const speaker = new Speaker({ processorOptions: { head, tail, samples } });
    expect(tail[0]).toBe(head[0]);

    function render(size) {
        const channels = [new Float32Array(size), new Float32Array(size)];
        expect(speaker.process([], [channels])).toBe(true);
        return channels.map(channel => [...channel]);
    }
    expect(render(1)).toEqual([[0], [0]]);
    samples.set([2, -2, 3, -3, 4, -4, 1, -1]);
    Atomics.store(head, 0, 2);
    expect(render(2)).toEqual([[1, 2], [-1, -2]]);
    expect(tail[0]).toBe(1);
    expect(render(3)).toEqual([[3, 0, 0], [-3, 0, 0]]);
    expect(tail[0]).toBe(2);
});

test("audio stays disabled without shared memory", async () => {
    expect(await openAudio({ HEAPU8: new Uint8Array(8) })).toBeNull();
});

test("a failed worklet download closes the context", async () => {
    let closed = false;
    const previous = globalThis.AudioContext;
    globalThis.AudioContext = class {
        sampleRate = 48000;
        audioWorklet = { async addModule() { throw new Error("offline"); } };
        async resume() {}
        async close() { closed = true; }
    };
    try {
        const audio = await openAudio({
            HEAPU8: new Uint8Array(new SharedArrayBuffer(40)),
            _sa_web_samples: () => 8,
            _sa_web_capacity: () => 4,
            _sa_web_head: () => 0,
            _sa_web_tail: () => 4,
        });
        expect(audio).toBeNull();
        expect(closed).toBe(true);
    } finally {
        if (previous) globalThis.AudioContext = previous;
        else delete globalThis.AudioContext;
    }
});
