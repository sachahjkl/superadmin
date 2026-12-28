const host = globalThis.macHost;

// connection.mjs constructs its codecs during module initialization.
globalThis.TextEncoder = class {
    encode(text) {
        const bytes = host.encode(text);
        if (!bytes) throw new TypeError("Invalid text.");
        return bytes;
    }
};
globalThis.TextDecoder = class {
    constructor(_, { ignoreBOM = false } = {}) {
        this.ignoreBOM = ignoreBOM;
    }
    decode(bytes) {
        const text = host.decode(bytes);
        if (typeof text !== "string") throw new TypeError("Invalid UTF-8.");
        return this.ignoreBOM ? text : text.replace(/^\uFEFF/, "");
    }
};
globalThis.URL = class {
    constructor(value) {
        this.origin = host.origin(value);
        if (!this.origin) throw new TypeError("Invalid server address.");
    }
};
globalThis.btoa = text => host.base64(text);
globalThis.crypto = {
    getRandomValues(bytes) {
        if (!host.random(bytes)) throw new Error("Cannot generate a message ID.");
        return bytes;
    },
};
globalThis.AbortController = class {
    constructor() {
        this.listeners = new Set();
        this.signal = {
            aborted: false,
            addEventListener: (_, listener) => this.listeners.add(listener),
            removeEventListener: (_, listener) => this.listeners.delete(listener),
        };
    }
    abort() {
        if (this.signal.aborted) return;
        this.signal.aborted = true;
        for (const listener of this.listeners) listener();
        this.listeners.clear();
    }
};

const timers = new Map();
let next = 0;
globalThis.setTimeout = (callback, delay) => {
    timers.set(++next, { callback, due: host.now() + delay });
    return next;
};
globalThis.clearTimeout = id => timers.delete(id);
globalThis.macTick = () => {
    const now = host.now();
    for (const [id, timer] of timers) {
        if (timer.due <= now) {
            timers.delete(id);
            timer.callback();
        }
    }
};

const requests = new Map();
globalThis.macReceive = (id, kind, value, mime) => requests.get(id)?.(kind, value, mime);
globalThis.fetch = (url, { method, headers, body, signal }) => new Promise((resolve, reject) => {
    const id = ++next;
    const chunks = [];
    let pending;
    let ended = false;
    let failure;
    function finish(error) {
        requests.delete(id);
        signal.removeEventListener("abort", abort);
        ended = true;
        failure = error;
        if (error) {
            chunks.length = 0;
            reject(error);
            pending?.reject(error);
        } else {
            pending?.resolve({ done: true });
        }
        pending = undefined;
    }
    function abort() {
        if (!ended) {
            host.cancel(id);
            finish(new Error("Request cancelled."));
        }
    }
    const reader = {
        async read() {
            if (failure) throw failure;
            if (chunks.length) return chunks.shift();
            if (ended) return { done: true };
            return new Promise((resolve, reject) => { pending = { resolve, reject }; });
        },
        async cancel() { abort(); },
        releaseLock() {},
    };
    if (signal.aborted) return reject(new Error("Request cancelled."));
    signal.addEventListener("abort", abort);
    requests.set(id, (kind, value, mime) => {
        if (kind === "headers") {
            resolve({
                status: value, ok: value >= 200 && value < 300,
                headers: { get: () => mime },
                body: { getReader: () => reader, cancel: reader.cancel },
            });
        } else if (kind === "data") {
            const chunk = { done: false, value };
            if (pending) {
                pending.resolve(chunk);
                pending = undefined;
            } else chunks.push(chunk);
        } else {
            finish(kind === "end" ? undefined : new Error("Request failed."));
        }
    });
    if (!host.request(id, url, method, headers, body ?? null)) finish(new Error("Invalid request."));
});

// Delay module evaluation until the JavaScriptCore globals exist.
const { createConnection } = require("../web/connection.mjs");
globalThis.macDispatch = createConnection(({ packet }) => host.post(packet));
