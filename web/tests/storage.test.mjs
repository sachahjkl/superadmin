import { afterEach, expect, test } from "bun:test";
import { forgetServer, openStorage, recentServers } from "../storage.mjs";

const original = Object.getOwnPropertyDescriptors(globalThis);
afterEach(() => {
    for (const key of ["navigator", "indexedDB"]) {
        if (original[key]) Object.defineProperty(globalThis, key, original[key]);
        else delete globalThis[key];
    }
});

const image = value => new Uint8Array(512).fill(value);

function browser(autoCommit = false) {
    const saved = new Map();
    const writes = [];
    let locked = false;
    const locks = {
        async request(name, options, use) {
            expect(options.ifAvailable).toBe(true);
            if (locked) return use(null);
            locked = true;
            try { return await use({ name }); }
            finally { locked = false; }
        }
    };
    const db = {
        close() {},
        transaction(name, mode) {
            const changes = new Map();
            const reads = new Map();
            const tx = {
                objectStore: () => ({
                    get(key) {
                        const request = {};
                        reads.set(key, request);
                        return request;
                    },
                    put: (bytes, key) => changes.set(key, bytes)
                }),
                finish() {
                    for (const [key, request] of reads) {
                        request.result = saved.get(key);
                        request.onsuccess?.();
                    }
                    for (const [key, bytes] of changes) saved.set(key, bytes);
                    tx.oncomplete();
                }
            };
            if (mode === "readonly" || autoCommit) queueMicrotask(tx.finish);
            else writes.push(tx);
            return tx;
        }
    };
    const indexedDB = {
        open() {
            const request = { result: db };
            queueMicrotask(() => request.onsuccess());
            return request;
        }
    };
    Object.defineProperty(globalThis, "navigator", { configurable: true, value: { locks } });
    Object.defineProperty(globalThis, "indexedDB", { configurable: true, value: indexedDB });
    return { saved, writes, indexedDB };
}

function game() {
    const slots = new Map();
    return {
        HEAPU8: new Uint8Array(2048),
        _sa_web_seed: index => 1 + index * 512,
        _sa_web_storage(active) { this.active = active; },
        _sa_web_drain() {
            if (this.active) for (const [index, bytes] of slots) this.storageSave(index, bytes);
            slots.clear();
        },
        publish(index, value, notify = true) {
            slots.set(index, image(value));
            if (notify) this.storageReady?.();
        }
    };
}

test("recent servers contain only distinct normalized origins in successful login order", async () => {
    const { saved } = browser(true);
    const first = "https://one.test";
    const second = "http://two.test:4096";
    const invalid = ["https://user:password@one.test", "file:///tmp", first + "/path", second + "?password", null];
    saved.set("recentServers", [second, ...invalid, "HTTPS://ONE.TEST:443/", first]);
    expect(await recentServers()).toEqual([second, first]);
    const storage = await openStorage(game());
    for (const value of invalid) await expect(storage.rememberServer(value)).rejects.toThrow();
    await storage.rememberServer("HTTPS://ONE.TEST:443/");
    expect(saved.get("recentServers")).toEqual([first, second]);
    await storage.forgetServer(second);
    await storage.close();
    expect(await recentServers()).toEqual([first]);
    expect(await forgetServer(first + "/")).toEqual([]);
    expect(await recentServers()).toEqual([]);
});

test("exit holds the lock for history and temporary tabs cannot change the list", async () => {
    const { writes, saved } = browser();
    const address = "https://one.test";
    const storage = await openStorage(game());
    const recording = storage.rememberServer(address);
    const closing = storage.close();
    const other = await openStorage(game());
    expect(other.persistent).toBe(false);
    await expect(other.rememberServer(address)).rejects.toThrow();
    await expect(other.forgetServer(address)).rejects.toThrow();
    await expect(forgetServer(address)).rejects.toThrow("Another tab");
    expect(writes).toHaveLength(1);
    writes.shift().finish();
    await Promise.all([recording, closing, other.close()]);
    expect(saved.get("recentServers")).toEqual([address]);
    await expect(storage.rememberServer(address)).rejects.toThrow();
});

test("restore both databases before launch and exclude a second tab until exit commits", async () => {
    const { saved, writes } = browser();
    saved.set("office.sqlite", image(1));
    saved.set("furnishings.sqlite", image(2));
    const module = game();
    const storage = await openStorage(module);
    expect(storage.persistent).toBe(true);
    expect(module.HEAPU8.slice(1, 513)).toEqual(image(1));
    expect(module.HEAPU8.slice(513, 1025)).toEqual(image(2));
    module.publish(0, 3, false);
    const closing = storage.close();
    const other = await openStorage(game());
    expect(other.persistent).toBe(false);
    expect(other.reason).toContain("Another tab");
    await other.close();
    writes.shift().finish();
    await closing;
    const next = game();
    const reopened = await openStorage(next);
    expect(next.HEAPU8[1]).toBe(3);
    await reopened.close();
});

test("serialize writes and retain the latest pending image of each database", async () => {
    const { saved, writes } = browser();
    const module = game();
    const storage = await openStorage(module);
    module.publish(1, 1);
    module.publish(1, 2);
    module.publish(0, 3);
    module.publish(1, 4);
    expect(writes).toHaveLength(1);
    const flushed = storage.flush();
    writes.shift().finish();
    await Promise.resolve();
    expect(writes).toHaveLength(1);
    writes.shift().finish();
    await flushed;
    expect(saved.get("office.sqlite")).toEqual(image(3));
    expect(saved.get("furnishings.sqlite")).toEqual(image(4));
    await storage.close();
});

test("denied storage and invalid images release the writer lock", async () => {
    const { saved, indexedDB } = browser();
    const open = indexedDB.open;
    indexedDB.open = () => { throw new Error("Denied"); };
    const denied = await openStorage(game());
    expect(denied.persistent).toBe(false);
    expect(denied.reason).toContain("unavailable");
    indexedDB.open = open;
    saved.set("office.sqlite", "invalid");
    expect((await openStorage(game())).persistent).toBe(false);
    saved.clear();
    const recovered = await openStorage(game());
    expect(recovered.persistent).toBe(true);
    await recovered.close();
});

test("abort stops further writes and reports the failure once", async () => {
    const { writes, saved } = browser();
    const errors = [];
    const module = game();
    const storage = await openStorage(module, message => errors.push(message));
    module.publish(1, 5);
    module.publish(1, 6);
    writes.shift().onabort();
    await storage.flush();
    module.publish(0, 7);
    module.storageError();
    await expect(storage.rememberServer("https://one.test")).rejects.toThrow();
    expect(storage.persistent).toBe(false);
    expect(errors).toEqual([storage.reason]);
    expect(writes).toHaveLength(0);
    expect(saved.size).toBe(0);
    await storage.close();
});
