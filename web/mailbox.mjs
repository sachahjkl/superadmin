const names = ["type", "id", "data", "arg", "extra", "option"];
const encoder = new TextEncoder();

// Run only on the network worker. The consumer copies a packet before it releases the slot.
export function mailbox(memory, address) {
    const state = new Int32Array(memory, address, 1);
    const lengths = new Uint32Array(memory, address + 4, names.length);
    const numbers = new BigInt64Array(memory, address + 32, 3);
    const body = new Uint8Array(memory, address + 56, 16 * 1024 * 1024);
    return ({packet}) => {
        while (Atomics.load(state, 0) === 1) {
            if (Atomics.wait(state, 0, 1, 15000) === "timed-out")
                throw new Error("The office stopped reading service events.");
        }
        if (Atomics.load(state, 0) === -1) return;
        let offset = 0;
        for (const [index, name] of names.entries()) {
            const field = packet[name];
            // Chromium requires a private buffer for TextEncoder output.
            const bytes = field instanceof Uint8Array ? field : encoder.encode(field);
            if (bytes.length > body.length - offset) throw new RangeError("An OpenCode packet exceeded the office limit.");
            body.set(bytes, offset);
            lengths[index] = bytes.length;
            offset += bytes.length;
        }
        numbers[0] = BigInt(packet.epoch);
        numbers[1] = BigInt(packet.serial);
        numbers[2] = BigInt(packet.code);
        if (Atomics.compareExchange(state, 0, 0, 1) === 0) Atomics.notify(state, 0);
    };
}
