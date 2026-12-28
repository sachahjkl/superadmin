const MIB = 1024 * 1024;
const MAX_COMMANDS = 64;
const MAX_SCAN_READS = 5;
const IMAGE_LIMIT = 4 * MIB;
const CHANGE = "The connection changed. Select the session again.";
const UNKNOWN = "The command's outcome is unknown. Check the session before trying again. Verify the connection and CORS settings if the error persists.";
const UNREACHABLE = "Could not reach OpenCode. Check the address, TLS, and whether the service allows this game's origin through CORS.";
const CHARSET = new TextDecoder("utf-8", { fatal: true });
const ENCODER = new TextEncoder();
const EVENT_TYPES = new Set([
    "project.updated", "session.created", "session.forked", "session.deleted",
    "session.renamed", "session.archived", "session.unarchived", "session.moved",
    "session.metadata.updated", "session.agent.selected", "session.model.selected",
    "session.usage.updated", "session.permissions", "session.viewed",
    "session.execution.started", "session.execution.succeeded", "session.execution.failed",
    "session.execution.interrupted", "session.retry.scheduled", "session.idle", "session.status",
    "session.step.started", "session.step.ended", "session.tool.input.started", "session.tool.called",
    "session.tool.success", "session.text.started", "session.text.ended", "session.tool.failed",
    "session.shell.started", "session.shell.ended", "session.inbox.delivered", "session.inbox.enqueued",
    "session.inbox.cancelled", "session.inbox.delivery.changed", "session.asset.added",
    "session.asset.updated", "session.asset.removed", "permission.asked", "permission.replied",
    "form.created", "form.replied", "form.cancelled",
]);
const EVENT_PATH = "/api/event?types=" + [...EVENT_TYPES].join("&types=");
const SESSION_READS = [
    ["messages", "/message?limit=32&order=desc"], ["requests", "/permission"],
    ["questions", "/form"], ["inbox", "/inbox"], ["diff", "/diff"],
];

export function parseOrigin(value) {
    // Check the spelling before URL can remove controls or paths.
    const match = typeof value === "string" && value.length <= 2048 && !/\s/.test(value)
        && /^(https?):\/\/(\[[a-f0-9:.]+\]|[a-z0-9.-]+)(?::([0-9]+))?\/?$/i.exec(value);
    if (!match || Number(match[3]) === 0) throw new TypeError("Enter an HTTP or HTTPS server address.");
    return new URL(value).origin;
}

function authorization(password) {
    if (password === undefined || password === "") return "";
    if (typeof password !== "string" || password.length > 4096) throw new TypeError("Invalid password.");
    return "Basic " + btoa(String.fromCharCode(...ENCODER.encode("opencode:" + password)));
}

function packet(type, epoch, { id = "", data = "", arg = "", extra = "", option = "", serial = 0, code = 200 } = {}) {
    return { type, id, data, arg, extra, option, epoch, serial, code };
}

function isObject(value) {
    return value !== null && typeof value === "object" && !Array.isArray(value);
}

function validID(value, prefix) {
    return typeof value === "string" && value.length > prefix.length && value.length <= 256
        && value.startsWith(prefix) && !/[^a-z0-9_-]/i.test(value);
}

function absoluteDirectory(value) {
    return typeof value === "string" && !value.includes("\0") && /^(?:\/|\\\\|[a-z]:[\\/])/i.test(value);
}

function escape(value) {
    return encodeURIComponent(value).replace(/[!'()*]/g, ch => "%" + ch.charCodeAt(0).toString(16).toUpperCase());
}

function locationQuery(directory) {
    return directory ? "?location%5Bdirectory%5D=" + escape(directory) : "";
}

class Refusal extends Error {
    constructor(code, message) {
        super(message);
        this.code = code;
    }
}

function deadline(parent, duration) {
    const controller = new AbortController();
    const abort = () => controller.abort();
    let timer;
    function renew() {
        clearTimeout(timer);
        timer = setTimeout(abort, duration);
    }
    if (parent.aborted) abort();
    else {
        parent.addEventListener("abort", abort, { once: true });
        renew();
    }
    return {
        signal: controller.signal,
        abort,
        renew,
        close() {
            clearTimeout(timer);
            parent.removeEventListener("abort", abort);
        },
    };
}

function reconnect(signal) {
    if (signal.aborted) return Promise.resolve();
    return new Promise(resolve => {
        const finish = () => {
            clearTimeout(timer);
            signal.removeEventListener("abort", finish);
            resolve();
        };
        const timer = setTimeout(finish, 1000);
        signal.addEventListener("abort", finish, { once: true });
    });
}

function fetchAPI(connection, path, signal, method = "GET", accept = "application/json", body) {
    const headers = { Accept: accept };
    if (connection.auth) headers.Authorization = connection.auth;
    if (body !== undefined) headers["Content-Type"] = "application/json";
    return fetch(connection.origin + path, {
        method, headers, body, signal, mode: "cors", credentials: "omit", cache: "no-store",
        redirect: "error", referrerPolicy: "no-referrer",
    });
}

async function collect(body, limit) {
    if (!body) return new Uint8Array();
    const reader = body.getReader();
    let bytes = new Uint8Array();
    let total = 0;
    try {
        for (;;) {
            const { value, done } = await reader.read();
            if (done) break;
            const size = total + value.byteLength;
            if (size > limit) throw new Error("Response exceeds its size limit.");
            if (size > bytes.length) {
                const next = new Uint8Array(Math.min(limit, Math.max(8192, bytes.length * 2, size)));
                next.set(bytes);
                bytes = next;
            }
            bytes.set(value, total);
            total = size;
        }
    } finally {
        void reader.cancel().catch(() => {});
        reader.releaseLock();
    }
    return bytes.length === total ? bytes : bytes.slice(0, total);
}

async function exchange(connection, attempt, path, {
    method = "GET", body, accept, limit = 8 * MIB, binary = false, missing = false,
} = {}) {
    const timer = deadline(attempt.abort.signal, 4000);
    try {
        const response = await fetchAPI(connection, path, timer.signal, method, accept, body);
        if (response.status === 204 || (!response.ok && !(missing && response.status === 404))) {
            if (response.body) void response.body.cancel().catch(() => {});
            return { code: response.status, ok: response.ok, data: "" };
        }
        const bytes = await collect(response.body, limit);
        return { code: response.status, ok: response.ok, data: binary ? bytes : CHARSET.decode(bytes) };
    } finally {
        timer.close();
    }
}

async function* eventFrames(reader, keepAlive) {
    const line = new Uint8Array(MIB);
    let length = 0;
    let size = 0;
    let data = [];
    let skipLF = false;
    // Decode the BOM only at the start of the stream, not at the start of each field.
    const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
    let first = true;
    for (;;) {
        const { value, done } = await reader.read();
        if (done) return;
        keepAlive();
        for (const byte of value) {
            if (skipLF) {
                skipLF = false;
                if (byte === 10) continue;
            }
            if (byte !== 10 && byte !== 13) {
                if (length === line.length) throw new Error("Event line exceeds its size limit.");
                line[length++] = byte;
                continue;
            }
            skipLF = byte === 13;
            let field = decoder.decode(line.subarray(0, length));
            if (first) field = field.replace(/^\uFEFF/, "");
            first = false;
            if (!field) {
                const frame = data.length ? data.join("\n") : null;
                data = [];
                size = 0;
                if (frame !== null) yield frame;
            } else if (!field.startsWith(":")) {
                size += length + 1;
                if (size > MIB) throw new Error("Event exceeds its size limit.");
                if (field === "data") data.push("");
                else if (field.startsWith("data:")) data.push(field.slice(5).replace(/^ /, ""));
            }
            length = 0;
        }
    }
}

function readData(response, check, bare = false) {
    if (!response.ok) throw new Refusal(response.code);
    const value = JSON.parse(response.data);
    const data = bare ? value : value?.data;
    if (!check(data)) throw new Error("Unexpected OpenCode response.");
    return data;
}

function sessionPath(id) {
    return "/api/session/" + id;
}

function prompt(id, text, delivery) {
    const bytes = crypto.getRandomValues(new Uint8Array(16));
    const message = "msg_" + Array.from(bytes, byte => byte.toString(16).padStart(2, "0")).join("");
    return write("POST", sessionPath(id) + "/prompt", { id: message, text, delivery });
}

function write(method, path, value) {
    return { path, options: { method, body: value === undefined ? undefined : JSON.stringify(value), limit: 2 * MIB } };
}

function action({ type, id, data, arg, option }) {
    if (type === "create" || type === "child") {
        const root = type === "create";
        if (root ? (id || !absoluteDirectory(data)) : !validID(id, "ses")) return;
        const body = root ? { location: { directory: data } } : { parentID: id };
        if (arg) body.title = arg;
        if (option) body.agent = option;
        return write("POST", "/api/session", body);
    }
    if (!validID(id, "ses")) return;
    const path = sessionPath(id);
    switch (type) {
        case "steer": case "queue":
            if (data) return prompt(id, data, type);
            return;
        case "interrupt": return write("POST", path + "/interrupt?resume=false");
        case "fork": return write("POST", path + "/fork", {});
        case "rename":
            if (data.trim()) return write("PATCH", path, { title: data });
            return;
        case "archive": case "restore":
            return write("PATCH", path, { archived: type === "archive" });
        case "agent":
            if (data) return write("POST", path + "/agent", { agent: data });
            return;
        case "model": {
            const slash = data.indexOf("/");
            if (slash > 0 && slash < data.length - 1) {
                return write("POST", path + "/model", { model: { providerID: data.slice(0, slash), id: data.slice(slash + 1) } });
            }
            return;
        }
        case "cancel":
            if (validID(arg, "msg_")) return write("DELETE", path + "/inbox/" + arg);
            return;
        case "permission":
            if (validID(arg, "per") && (data === "once" || data === "reject")) {
                return write("POST", path + "/permission/" + arg + "/reply", { decision: data });
            }
            return;
        case "answer": {
            if (!validID(arg, "frm_")) return;
            let answer;
            try {
                answer = JSON.parse(data);
            } catch {
                return;
            }
            if (isObject(answer) && Object.values(answer).every(value =>
                typeof value === "string" || typeof value === "boolean" || Number.isFinite(value)
                || (Array.isArray(value) && value.every(item => typeof item === "string")))) {
                return write("POST", path + "/form/" + arg + "/reply", { answer });
            }
            return;
        }
    }
}

function refusal(code, type) {
    switch (code) {
        case 400: case 422: return "OpenCode rejected the input. Review the values and the selected target.";
        case 401: return "OpenCode refused the credentials. Check the password for the selected server.";
        case 403: return "This action is not allowed. Check your access on the selected server.";
        case 404:
            return type === "rooms" ? "Shared addresses are unavailable. Check that the Superadmin plugin is enabled."
                : "OpenCode could not find the target. Refresh the session and review it again.";
        case 409: return "The command conflicts with the server state. Refresh the session before trying again.";
        case 429: return "The server is limiting requests. Wait before sending another command.";
        default: return "OpenCode could not complete the command. Check the service and refresh the session.";
    }
}

function imageSignature(value, mime) {
    const matches = (offset, ...bytes) => bytes.every((byte, index) => byte === value[offset + index]);
    if (mime === "image/png") return matches(0, 0x89, 80, 78, 71, 13, 10, 26, 10);
    if (mime === "image/jpeg") return matches(0, 0xff, 0xd8, 0xff);
    return mime === "image/webp" && matches(0, 82, 73, 70, 70) && matches(8, 87, 69, 66, 80);
}

function localAssetPath(directory, file) {
    const unix = directory.startsWith("/");
    const root = (unix ? directory : directory.replaceAll("\\", "/")).replace(/\/+$/, "") + "/";
    const path = unix ? file : file.replaceAll("\\", "/");
    if (!path.startsWith(root)) return "";
    const parts = path.slice(root.length).split("/");
    if (parts.some(part => !part || part === "." || part === ".." || part.includes("\\"))) return "";
    return "/api/fs/read/" + parts.map(escape).join("/") + locationQuery(directory);
}

// The callback has the same arguments as DedicatedWorkerGlobalScope.postMessage.
export function createConnection(post) {
    let epoch = 0;
    let connection = null;

    function send(value) {
        post({ type: "packet", packet: value }, value.data instanceof Uint8Array ? [value.data.buffer] : []);
    }

    function live(owner, attempt) {
        return connection === owner && owner.attempt === attempt && !attempt.abort.signal.aborted;
    }

    function publish(owner, attempt, type, fields) {
        if (!live(owner, attempt)) throw new Refusal(409, CHANGE);
        send(packet(type, attempt.epoch, fields));
    }

    function invalidate(owner, attempt, message, code = 0) {
        if (!live(owner, attempt)) return;
        if (code === 401 || code === 403) {
            connection = null;
            owner.auth = "";
            owner.stop.abort();
            message = code === 401 ? "OpenCode refused the password. Check the server address and password."
                : "OpenCode denied access. Check the server permissions and allowed browser origins.";
        }
        attempt.ready = false;
        attempt.queue.length = 0;
        attempt.abort.abort();
        send(packet("offline", epoch, { data: message, code }));
    }

    async function stream(owner, attempt) {
        const watchdog = deadline(attempt.abort.signal, 35_000);
        let response;
        let reader;
        try {
            response = await fetchAPI(owner, EVENT_PATH, watchdog.signal, "GET", "text/event-stream");
            const mime = response.headers.get("content-type")?.split(";", 1)[0].trim().toLowerCase();
            if (!response.ok || mime !== "text/event-stream" || !response.body) {
                invalidate(owner, attempt, "The server refused the V2 event stream.", response.status);
                return;
            }
            reader = response.body.getReader();
            const seen = new Set();
            for await (const data of eventFrames(reader, () => { if (attempt.epoch) watchdog.renew(); })) {
                if (!live(owner, attempt)) return;
                const event = JSON.parse(data);
                const type = event?.type;
                if (type !== "server.connected" && !EVENT_TYPES.has(type)) continue;
                if (!validID(event.id, "evt_") || !isObject(event.data)) break;
                if (type === "server.connected") {
                    if (attempt.epoch) break;
                    attempt.epoch = ++epoch;
                    watchdog.renew();
                    publish(owner, attempt, "begin", { id: owner.origin, data: owner.origin });
                    void inventory(owner, attempt).catch(error => {
                        const code = error instanceof Refusal && (error.code === 401 || error.code === 403) ? error.code : 502;
                        invalidate(owner, attempt, "Could not read the OpenCode inventory. Check the service and its CORS settings.", code);
                    });
                } else if (attempt.epoch && !seen.has(event.id)) {
                    seen.add(event.id);
                    if (seen.size > 4096) seen.delete(seen.values().next().value);
                    publish(owner, attempt, "event", { id: event.id, data });
                }
            }
        } catch {
            // Fetch hides the difference between CORS, network, TLS and redirect errors.
        } finally {
            const message = owner.origin.startsWith("http://") && globalThis.location?.protocol === "https:"
                ? "The browser cannot reach this HTTP server. Try the server’s HTTPS address or use the native app."
                : UNREACHABLE;
            invalidate(owner, attempt, attempt.epoch ? "The event stream ended. Reconnecting." : message);
            watchdog.abort();
            watchdog.close();
            if (reader) {
                void reader.cancel().catch(() => {});
                reader.releaseLock();
            }
        }
    }

    async function run(owner) {
        while (connection === owner) {
            const attempt = {
                epoch: 0, abort: new AbortController(), ready: false, lastSerial: 0, busy: false,
                queue: [], pending: new Set(), bytes: 0,
            };
            owner.attempt = attempt;
            await stream(owner, attempt);
            if (connection === owner) await reconnect(owner.stop.signal);
        }
    }

    async function snapshot(owner, attempt, type, path, check, { bare = false, arg = "" } = {}) {
        const response = await exchange(owner, attempt, path);
        const data = readData(response, check, bare);
        publish(owner, attempt, type, { arg, data: response.data, code: response.code });
        return data;
    }

    async function catalog(owner, attempt, directory) {
        const query = locationQuery(directory);
        for (const [type, path] of [["agents", "/api/agent"], ["models", "/api/model"]]) {
            await snapshot(owner, attempt, type, path + query, Array.isArray, { arg: directory });
        }
    }

    async function rooms(owner, attempt) {
        const response = await exchange(owner, attempt, "/api/rpc/superadmin/rooms", {
            method: "POST", body: '{"input":{}}',
        });
        if (!response.ok) throw new Refusal(response.code, refusal(response.code, "rooms"));
        if (!Object.hasOwn(JSON.parse(response.data)?.output ?? {}, "rooms")) throw new Error("Invalid room data.");
        publish(owner, attempt, "rooms", { data: response.data, code: response.code });
        return response;
    }

    async function scanRequests(owner, attempt, locations, owners) {
        const response = await exchange(owner, attempt, "/api/debug/location");
        // Only scan historical directories when a proxy hides the loaded locations.
        if (![403, 404, 405].includes(response.code)) {
            locations = new Set([""]);
            for (const location of readData(response, Array.isArray, true)) {
                if (!absoluteDirectory(location?.directory)) throw new Error("Invalid loaded location.");
                locations.add(location.directory);
            }
        }

        const remaining = locations.values();
        const interval = Math.ceil(locations.size / 8);
        let completed = 0;
        function progress() {
            publish(owner, attempt, "progress", { data: `Checking requests   ${completed} / ${locations.size}` });
        }
        async function scan() {
            for (const directory of remaining) {
                const query = locationQuery(directory);
                for (const [type, path] of [["permissions", "/api/permission/request"], ["forms", "/api/form"]]) {
                    if (!live(owner, attempt)) return;
                    const response = await exchange(owner, attempt, path + query);
                    if (response.code === 404) continue;
                    const requests = readData(response, Array.isArray);
                    for (const value of requests) owners.add(value?.sessionID);
                    if (requests.length) publish(owner, attempt, type, { data: response.data, code: response.code });
                }
                completed++;
                if (completed % interval === 0 || completed === locations.size) progress();
            }
        }
        progress();
        await Promise.all(Array.from({ length: Math.min(MAX_SCAN_READS, locations.size) }, scan));
    }

    async function inventory(owner, attempt) {
        publish(owner, attempt, "progress", { data: "Reading sessions" });
        await snapshot(owner, attempt, "projects", "/api/project", Array.isArray, { bare: true });
        const locations = new Set([""]);
        const known = new Set();
        const cursors = new Set();
        let path = "/api/session?limit=256&order=asc";
        for (;;) {
            const response = await exchange(owner, attempt, path);
            const page = readData(response, value => Array.isArray(value?.data), true);
            const sessions = page.data;
            const cursor = page.cursor?.next;
            for (const session of sessions) {
                if (validID(session?.id, "ses")) known.add(session.id);
                if (absoluteDirectory(session?.location?.directory)) locations.add(session.location.directory);
            }
            publish(owner, attempt, "sessions", { data: response.data, code: response.code });
            if (cursor === null) break;
            if (typeof cursor !== "string" || !cursor || ENCODER.encode(cursor).length > 8192
                || !sessions.length || cursors.has(cursor) || cursors.size >= 4096) throw new Error("Invalid session cursor.");
            cursors.add(cursor);
            path = "/api/session?limit=256&cursor=" + escape(cursor);
        }
        const active = await snapshot(owner, attempt, "active", "/api/session/active", isObject);
        const owners = new Set(Object.keys(active));
        try {
            await rooms(owner, attempt);
        } catch {
            // The server plugin is optional.
            if (!live(owner, attempt)) return;
        }
        await scanRequests(owner, attempt, locations, owners);
        if (!live(owner, attempt)) return;
        for (const id of owners) {
            if (!validID(id, "ses") || known.has(id)) continue;
            const response = await exchange(owner, attempt, sessionPath(id));
            if (response.code === 404) continue;
            readData(response, value => isObject(value) && value.id === id);
            publish(owner, attempt, "person", { id, data: response.data, code: response.code });
        }
        await catalog(owner, attempt, "");
        if (!live(owner, attempt)) return;
        attempt.ready = true;
        publish(owner, attempt, "ready", { id: owner.origin });
    }

    async function asset(owner, attempt, id) {
        const path = "/api/experimental/session/" + id + "/asset?type=image&order=desc&limit=6";
        const assets = readData(await exchange(owner, attempt, path), Array.isArray);
        for (const item of assets.slice(0, 6)) {
            const mime = item?.mime;
            if (item?.sessionID !== id || item.bytes > IMAGE_LIMIT || !["image/png", "image/jpeg", "image/webp"].includes(mime)) continue;
            try {
                let path;
                if (validID(item.blobID, "blob_")) path = "/api/experimental/blob/" + item.blobID + "/content";
                else if (item.environmentID === "local" && absoluteDirectory(item.path)) {
                    const session = readData(await exchange(owner, attempt, sessionPath(id)),
                        value => isObject(value) && value.id === id);
                    const directory = session.location?.directory;
                    if (absoluteDirectory(directory)) path = localAssetPath(directory, item.path);
                }
                if (!path) continue;
                const response = await exchange(owner, attempt, path, { limit: IMAGE_LIMIT, binary: true, accept: mime });
                if (response.ok && imageSignature(response.data, mime)) {
                    publish(owner, attempt, "asset", { id, data: response.data, arg: mime, code: response.code });
                    return;
                }
            } catch {
                if (!live(owner, attempt)) return;
            }
        }
    }

    async function readCommand(owner, attempt, command) {
        const { type, id, data } = command;
        if (type === "rooms") return rooms(owner, attempt);
        if (type === "catalog") {
            if (data && !absoluteDirectory(data)) throw new Refusal(400, "The directory must be absolute.");
            await catalog(owner, attempt, data);
            return;
        }
        if (!validID(id, "ses")) throw new Refusal(400, "The session ID is invalid.");
        if (type === "tower") throw new Refusal(400, "Tower is not available in the browser.");
        if (type === "usage") {
            const path = "/api/experimental/session/" + id + "/context/usage?topItems=1&includeText=false";
            const response = await exchange(owner, attempt, path, { limit: MIB, missing: true });
            if ([404, 405, 501].includes(response.code)) {
                let tag;
                try { tag = JSON.parse(response.data)?._tag; } catch { /* Older services can return plain text. */ }
                throw new Refusal(response.code, tag === "SessionNotFoundError"
                    ? "OpenCode could not find this session. Refresh the session list."
                    : "This server does not expose context usage.");
            }
            readData(response, value => value?.sessionID === id && Number.isSafeInteger(value.window?.measured)
                && value.window.measured >= 0 && Number.isSafeInteger(value.window?.limit) && value.window.limit > 0);
            publish(owner, attempt, "usage", { id, data: response.data, code: response.code });
            return;
        }
        const reads = type === "refresh" ? [["person", ""]] : type === "messages" ? SESSION_READS.slice(0, 1) : SESSION_READS;
        let failure;
        for (const [kind, suffix] of reads) {
            try {
                const response = await exchange(owner, attempt, sessionPath(id) + suffix);
                readData(response, kind === "person" ? value => isObject(value) && value.id === id : Array.isArray);
                publish(owner, attempt, kind, { id, data: response.data, code: response.code });
            } catch (error) {
                if (!live(owner, attempt)) throw error;
                failure ??= error;
            }
        }
        if (type === "inspect") {
            try { await asset(owner, attempt, id); } catch { /* Assets are optional. */ }
        }
        if (failure) throw failure;
    }

    async function mutate(owner, attempt, command, request) {
        let response;
        try {
            response = await exchange(owner, attempt, request.path, request.options);
        } catch {
            throw new Refusal(0, UNKNOWN);
        }
        if (!response.ok) throw new Refusal(response.code, refusal(response.code, command.type));
        if (!["create", "child", "fork"].includes(command.type)) return response;
        let id;
        try {
            id = readData(response, isObject).id;
        } catch {
            // A successful HTTP status does not establish a new session's identity.
        }
        if (!validID(id, "ses") || id === command.id) {
            throw new Refusal(502, "The service did not return a new session. Check the session list before trying again.");
        }
        if (command.type !== "fork" && command.extra) {
            try {
                const first = prompt(id, command.extra, "queue");
                const task = await exchange(owner, attempt, first.path, first.options);
                if (!task.ok) throw new Refusal(task.code, refusal(task.code, "queue"));
            } catch (error) {
                if (live(owner, attempt)) publish(owner, attempt, "person", { id, data: response.data, code: response.code });
                const reason = error instanceof Refusal ? error.message : "The first task was not confirmed. Check its inbox before trying again.";
                throw new Refusal(error instanceof Refusal ? error.code : 502, "The session was created. " + reason);
            }
        }
        return response;
    }

    function result(command, code, data = "") {
        send(packet("result", command.epoch, { id: command.id, arg: command.type, serial: command.serial, code, data }));
    }

    function fail(command, code, message) {
        result(command, code, JSON.stringify({ message }));
    }

    async function drain(owner, attempt) {
        if (attempt.busy) return;
        attempt.busy = true;
        try {
            while (live(owner, attempt) && attempt.ready && attempt.queue.length) {
                const { command, bytes } = attempt.queue.shift();
                try {
                    const read = ["rooms", "catalog", "inspect", "refresh", "messages", "usage", "tower"].includes(command.type);
                    const request = read ? null : action(command);
                    if (!read && !request) throw new Refusal(400, "The command or its input is invalid.");
                    const response = read ? await readCommand(owner, attempt, command) : await mutate(owner, attempt, command, request);
                    if (connection === owner) {
                        if (read && !live(owner, attempt)) fail(command, 409, CHANGE);
                        else result(command, response?.code ?? 204, response?.data ?? "");
                    }
                } catch (error) {
                    if (connection === owner) {
                        if (error instanceof Refusal && error.message) fail(command, error.code, error.message);
                        else if (!live(owner, attempt)) fail(command, 409, CHANGE);
                        else fail(command, error instanceof Refusal ? error.code : 502,
                            error instanceof Refusal ? refusal(error.code, command.type)
                                : "Could not read OpenCode. Check the service and whether it allows this game's origin through CORS.");
                    }
                } finally {
                    attempt.pending.delete(command.serial);
                    attempt.bytes -= bytes;
                }
            }
        } finally {
            attempt.busy = false;
        }
    }

    function admit(value) {
        const owner = connection;
        if (!owner || !isObject(value) || typeof value.type !== "string" || value.type.length > 32
            || !Number.isSafeInteger(value.epoch) || !Number.isSafeInteger(value.serial)) return;
        const attempt = owner.attempt;
        const { type, epoch, serial } = value;
        const command = { type, epoch, serial, id: typeof value.id === "string" && value.id.length <= 256 ? value.id : "" };
        if (!live(owner, attempt) || !attempt.ready || epoch !== attempt.epoch) {
            fail(command, 409, CHANGE);
            return;
        }
        if (attempt.pending.has(serial)) return;
        if (serial <= attempt.lastSerial) {
            fail(command, 409, "This command was already handled.");
            return;
        }
        attempt.lastSerial = serial;
        let bytes = 0;
        for (const field of ["id", "data", "arg", "extra", "option"]) {
            const text = value[field] ?? "";
            const limit = field === "id" ? 256 : MIB;
            const size = typeof text === "string" && text.length <= limit ? ENCODER.encode(text).length : Infinity;
            if (size > limit) {
                fail(command, 400, "The command or its input is invalid.");
                return;
            }
            command[field] = text;
            bytes += size;
        }
        if (attempt.pending.size >= MAX_COMMANDS || attempt.bytes + bytes > 8 * MIB) {
            fail(command, 429, "The command queue is full. Wait for the pending actions to finish.");
            return;
        }
        attempt.pending.add(serial);
        attempt.bytes += bytes;
        attempt.queue.push({ command, bytes });
        void drain(owner, attempt);
    }

    return message => {
        switch (message?.type) {
            case "start": {
                if (connection) return;
                let origin;
                let auth;
                try {
                    origin = parseOrigin(message.origin);
                    auth = authorization(message.password);
                } catch {
                    send(packet("offline", epoch, { code: 400, data: "Check the OpenCode server address and password." }));
                    return;
                }
                connection = { origin, auth, stop: new AbortController(), attempt: null };
                void run(connection);
                return;
            }
            case "stop": {
                const owner = connection;
                connection = null;
                if (!owner) return;
                owner.auth = "";
                owner.attempt.queue.length = 0;
                owner.attempt.abort.abort();
                owner.stop.abort();
                return;
            }
            case "command":
                admit(message.packet);
        }
    };
}
