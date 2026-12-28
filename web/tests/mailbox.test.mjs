import {expect, test} from "bun:test";
import {mailbox} from "../mailbox.mjs";

test("the mailbox preserves UTF-8 bytes, image bytes, epoch and serial", () => {
    const buffer = new SharedArrayBuffer(16 * 1024 * 1024 + 128);
    const send = mailbox(buffer, 64);
    const state = new Int32Array(buffer, 64, 1);
    const names = new Uint32Array(buffer, 68, 6);
    const sequence = new BigInt64Array(buffer, 96, 3);
    const body = new Uint8Array(buffer, 120);
    const packet = {type: "asset", id: "ses_1", data: Uint8Array.of(0, 255, 0, 34),
        arg: "élève", extra: "", option: "🪪", epoch: 123, serial: 2**40, code: -1};
    send({packet});
    expect(Atomics.load(state, 0)).toEqual(1);
    expect([...names]).toEqual([5, 5, 4, 7, 0, 4]);
    expect([...sequence]).toEqual([123n, 2n**40n, -1n]);
    expect([...body.slice(10,14)]).toEqual([...packet.data]);
    expect(new TextDecoder().decode(body.slice(14,25))).toBe("élève🪪");
    Atomics.store(state, 0, -1);
    send({packet: {...packet, epoch: 124}});
    expect(sequence[0]).toBe(123n);
});

test("an oversized packet stays unpublished and leaves the slot available", () => {
    const limit = 16 * 1024 * 1024;
    const memory = new SharedArrayBuffer(limit + 56);
    const send = mailbox(memory, 0);
    const state = new Int32Array(memory, 0, 1);
    const packet = {type: "event", id: "", arg: "", extra: "", option: "", epoch: 5, serial: 0, code: 200};
    expect(() => send({packet: {...packet, data: new Uint8Array(limit)}})).toThrow(RangeError);
    expect(Atomics.load(state, 0)).toEqual(0);
    send({packet: {...packet, data: "Reçu"}});
    expect(Atomics.load(state, 0)).toEqual(1);
    expect(new Uint32Array(memory, 4, 6)[2]).toBe(5);
});
