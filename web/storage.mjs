import { parseOrigin } from "./connection.mjs";

const name = "superadmin";
const keys = ["office.sqlite", "furnishings.sqlite"];
const unavailable = "Browser storage is unavailable. Changes will last only in this tab.";
const busy = "Another tab is saving this office. Changes will last only in this tab.";

function connect() {
    return new Promise((resolve, reject) => {
        const request = indexedDB.open(name, 1);
        let blocked = false;
        request.onblocked = () => {
            blocked = true;
            reject();
        };
        request.onupgradeneeded = () => request.result.createObjectStore("images");
        request.onerror = () => reject();
        request.onsuccess = () => blocked ? request.result.close() : resolve(request.result);
    });
}

function transaction(db, mode, action) {
    return new Promise((resolve, reject) => {
        const tx = db.transaction("images", mode);
        tx.onabort = () => reject();
        tx.oncomplete = () => resolve();
        try {
            action(tx.objectStore("images"));
        } catch {
            tx.abort();
        }
    });
}

// Keep the read and update in one transaction so tabs cannot overwrite each other's changes.
async function serverList(db, target = "", keep = false) {
    let result;
    await transaction(db, target ? "readwrite" : "readonly", store => {
        const read = store.get("recentServers");
        read.onsuccess = () => {
            const origins = new Set(keep ? [target] : []);
            if (Array.isArray(read.result)) {
                for (const value of read.result) {
                    try {
                        const origin = parseOrigin(value);
                        if (origin !== target) origins.add(origin);
                    } catch {
                        // One invalid address must not hide the rest of the list.
                    }
                }
            }
            result = [...origins];
            if (target) store.put(result, "recentServers");
        };
    });
    return result;
}

async function launcherList(target) {
    const db = await connect();
    try {
        return await serverList(db, target);
    } finally {
        db.close();
    }
}

export const recentServers = () => launcherList();
export function forgetServer(address) {
    const target = parseOrigin(address);
    return navigator.locks.request(name, { ifAvailable: true }, token => {
        if (!token) throw new Error(busy);
        return launcherList(target);
    });
}

export async function openStorage(module, onError) {
    let db;
    let unlock;
    let lock;
    let closing;
    let writing;
    const pending = new Map();
    let history;
    const storage = {
        persistent: false, reason: "", flush, close,
        rememberServer: address => updateServers(address, true),
        forgetServer: address => updateServers(address, false),
    };

    async function updateServers(address, keep) {
        if (!storage.persistent || closing) throw new Error(storage.reason || unavailable);
        history = serverList(db, parseOrigin(address), keep);
        return history;
    }

    function release() {
        module._sa_web_storage(0);
        pending.clear();
        db?.close();
        db = undefined;
        unlock?.();
    }

    function fail() {
        if (!storage.persistent) return;
        storage.persistent = false;
        storage.reason = unavailable;
        release();
        onError(unavailable);
    }

    async function write() {
        try {
            while (pending.size) {
                const batch = new Map(pending);
                pending.clear();
                await transaction(db, "readwrite", store => {
                    for (const [key, bytes] of batch) store.put(bytes, key);
                });
            }
        } catch {
            fail();
        } finally {
            writing = undefined;
        }
    }

    function drain() {
        module._sa_web_drain();
        if (pending.size && !writing) writing = write();
    }

    async function flush() {
        if (storage.persistent) drain();
        await Promise.allSettled([writing, history]);
    }

    function close() {
        return closing ??= flush().then(async () => {
            storage.persistent = false;
            release();
            module._sa_web_drain();
            delete module.storageReady;
            delete module.storageSave;
            delete module.storageError;
            await lock;
        });
    }

    try {
        const acquired = await new Promise((resolve, reject) => {
            lock = navigator.locks.request(name, { ifAvailable: true }, token => {
                resolve(Boolean(token));
                if (token) return new Promise(done => { unlock = done; });
            }).catch(reject);
        });
        if (!acquired) {
            storage.reason = busy;
            return storage;
        }
        db = await connect();
        let reads;
        await transaction(db, "readonly", store => {
            reads = keys.map(key => store.get(key));
        });
        for (const [index, { result }] of reads.entries()) {
            if (result === undefined) continue;
            if (!(result instanceof Uint8Array) || result.length < 100 || result.length > 0x7fffffff) {
                throw new Error("Invalid database image");
            }
            const pointer = module._sa_web_seed(index, result.length);
            if (!pointer) throw new Error("Cannot allocate database image");
            module.HEAPU8.set(result, pointer);
        }
        db.onversionchange = db.onclose = fail;
        module.storageError = fail;
        module.storageSave = (index, bytes) => pending.set(keys[index], bytes);
        module.storageReady = drain;
        module._sa_web_storage(1);
        storage.persistent = true;
    } catch {
        release();
        await lock;
        storage.reason = unavailable;
    }
    return storage;
}
