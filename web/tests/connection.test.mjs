import { expect, test } from "bun:test";
import { createConnection, parseOrigin } from "../connection.mjs";

const SESSION = "ses_build";
const NEW = "ses_created";
const DIR = "/work with spaces";
const EMPTY = { data: [] };
const PNG = Uint8Array.of(0x89, 80, 78, 71, 13, 10, 26, 10);

function deferred() {
    let resolve;
    const promise = new Promise(done => { resolve = done; });
    return { promise, resolve };
}

function mailbox() {
    const packets = [];
    let signal = deferred();
    const receive = createConnection((message, transfer) => {
        expect(message.type).toBe("packet");
        expect(transfer).toEqual(message.packet.type === "asset" ? [message.packet.data.buffer] : []);
        packets.push(structuredClone(message, { transfer }).packet);
        const previous = signal;
        signal = deferred();
        previous.resolve();
    });
    return {
        packets,
        start: (origin, password) => receive({ type: "start", origin, password }),
        stop: () => receive({ type: "stop" }),
        command(epoch, serial, type, fields = {}) {
            receive({ type: "command", packet: { epoch, serial, type, id: SESSION, ...fields } });
        },
        async wait(match, offset = 0) {
            for (;;) {
                const found = packets.slice(offset).find(match);
                if (found) return found;
                await signal.promise;
            }
        },
        result(serial, epoch, offset = 0) {
            return this.wait(value => value.type === "result" && value.serial === serial && value.epoch === epoch, offset);
        },
    };
}

function fixture({ activeOwner = "ses_active", respond } = {}) {
    const encoder = new TextEncoder();
    const streams = [];
    const requests = [];
    const started = deferred();
    const pending = deferred();
    const prompt = [];
    const unknown = [];
    let followed = 0;
    let host;
    host = Bun.serve({
        hostname: "127.0.0.1", port: 0,
        async fetch(req) {
            const url = new URL(req.url);
            const path = url.pathname;
            requests.push({ path, query: url.search, method: req.method, auth: req.headers.get("authorization") });
            const response = await respond?.(path, url.searchParams);
            if (response) return response;
            switch (path) {
                case "/api/event": {
                    expect(url.searchParams.getAll("types")).toContain("form.created");
                    expect(url.searchParams.getAll("types")).toContain("permission.asked");
                    expect(url.searchParams.getAll("types")).toContain("session.execution.interrupted");
                    const body = new ReadableStream({
                        start(controller) {
                            streams.push(controller);
                            const connect = '\uFEFFdata: {"type":"server.connected","id":"evt_stream","data":{"stream":"fixture"}}\r\n\r\n';
                            const observation = 'data: {"type":"session.execution.started",\rdata: "id":"evt_started",'
                                + '"data":{"sessionID":"ses_build"}}\r\r';
                            const permission = 'data: {"type":"permission.asked","id":"evt_permission","data":'
                                + '{"id":"per_request","sessionID":"ses_build","action":"read","resources":["file"]}}\n\n';
                            for (const piece of [connect.slice(0, -1), connect.slice(-1), ": heartbeat\n\n",
                                observation, observation, permission]) {
                                controller.enqueue(encoder.encode(piece));
                            }
                        },
                    });
                    return new Response(body, { headers: { "Content-Type": "text/event-stream; charset=utf-8" } });
                }
                case "/api/project": return Response.json([]);
                case "/api/debug/location": return Response.json([{ directory: DIR }, { directory: "/archive" }]);
                case "/api/session": {
                    if (req.method === "POST") {
                        expect(await req.json()).toEqual({ location: { directory: DIR }, title: "Office", agent: "build" });
                        return Response.json({ data: { id: NEW } }, { status: 201 });
                    }
                    if (streams.length > 1) return Response.json({ data: [], cursor: { next: null } });
                    if (!url.searchParams.has("cursor")) {
                        expect(url.search).toBe("?limit=256&order=asc");
                        return Response.json({ data: [{ id: SESSION, location: { directory: DIR } }], cursor: { next: "a +/" } });
                    }
                    if (url.search === "?limit=256&cursor=end") {
                        return Response.json({ data: [], cursor: { previous: null, next: null } });
                    }
                    expect(url.search).toBe("?limit=256&cursor=a%20%2B%2F");
                    return Response.json({
                        data: [{ id: "ses_archived", location: { directory: "/archive" }, time: { archived: 42 } }],
                        cursor: { next: "end" },
                    });
                }
                case "/api/session/active": return Response.json({ data: { ses_active: { type: "running" } } });
                case "/api/rpc/superadmin/rooms": {
                    expect(await req.json()).toEqual({ input: {} });
                    return url.search ? new Response("", { status: 404 }) : Response.json({ output: { rooms: [] } });
                }
                case "/api/permission/request":
                    return Response.json(url.search ? EMPTY : { data: [{ id: "per_request", sessionID: "ses_request" }] });
                case "/api/form":
                    return Response.json(url.search ? EMPTY : { data: [{ id: "frm_request", sessionID: "ses_gone" }] });
                case "/api/session/ses_active": return Response.json({ data: { id: activeOwner } });
                case "/api/session/ses_request": return Response.json({ data: { id: "ses_request" } });
                case "/api/session/ses_build":
                    expect(req.method).toBe("PATCH");
                    expect(await req.json()).toEqual({ title: "Next task" });
                    return new Response(null, { status: 204 });
                case "/api/session/ses_gone": return new Response("gone", { status: 404 });
                case "/api/agent": case "/api/model":
                case "/api/session/ses_build/message": case "/api/session/ses_build/permission":
                case "/api/session/ses_build/form": case "/api/session/ses_build/inbox":
                case "/api/session/ses_build/diff":
                    return Response.json(EMPTY);
                case "/api/experimental/session/ses_build/asset":
                    return Response.json({ data: [
                        { sessionID: "ses_other", blobID: "blob_wrong", mime: "image/png" },
                        { sessionID: SESSION, blobID: "blob_image", mime: "image/png", bytes: PNG.length },
                    ] });
                case "/api/experimental/blob/blob_image/content":
                    return new Response(PNG, { headers: { "Content-Type": "image/png" } });
                case "/api/experimental/session/ses_build/context/usage":
                    expect(url.search).toBe("?topItems=1&includeText=false");
                    return Response.json({ data: { sessionID: SESSION, window: { limit: 32, measured: 8 } } });
                case "/api/session/ses_build/prompt": case "/api/session/ses_created/prompt": {
                    const value = await req.json();
                    prompt.push({ path, ...value });
                    if (value.text === "redirect") return Response.redirect(host.url + "relay", 307);
                    if (value.text === "uncertain") {
                        started.resolve();
                        await pending.promise;
                    }
                    return Response.json({ data: { id: value.id } }, { status: 202 });
                }
                case "/api/session/ses_build/interrupt":
                    expect(url.search).toBe("?resume=false");
                    expect(req.method).toBe("POST");
                    return Response.json({ interrupted: true });
                case "/api/session/ses_build/inbox/msg_pending":
                    expect(req.method).toBe("DELETE");
                    return new Response(null, { status: 204 });
                case "/api/session/ses_build/permission/per_request/reply":
                    expect(await req.json()).toEqual({ decision: "once" });
                    return new Response(null, { status: 204 });
                case "/api/session/ses_build/form/frm_request/reply":
                    expect(await req.json()).toEqual({ answer: { answer: ["yes"] } });
                    return new Response(null, { status: 204 });
                case "/relay": followed++; return new Response("redirect was followed");
                default:
                    unknown.push(path);
                    return new Response("rejected", { status: 404 });
            }
        },
    });
    return {
        origin: host.url.origin, streams, requests, prompt, unknown, started, pending,
        followed: () => followed,
        close() { pending.resolve(); host.stop(true); },
    };
}

test("HTTP accepts Tailscale names and rejects paths, credentials and URL escapes", () => {
    expect(parseOrigin("HTTPS://EXAMPLE.COM:443/")).toBe("https://example.com");
    expect(parseOrigin("https://example.com:8443")).toBe("https://example.com:8443");
    expect(parseOrigin("http://[::1]:4096/")).toBe("http://[::1]:4096");
    expect(parseOrigin("http://localhost:80")).toBe("http://localhost");
    expect(parseOrigin("http://workhorse:4096")).toBe("http://workhorse:4096");
    expect(parseOrigin("HTTP://WORKHORSE:4096/")).toBe("http://workhorse:4096");
    expect(parseOrigin("http://100.90.80.70:4096")).toBe("http://100.90.80.70:4096");
    for (const value of [
        "", "https://example.com/.", "https://example.com:0", "https://example.com:65536",
        "https://example.com:", "https://example.com?", "https://example.com#", "https://example.com//",
        "https://example.com\n", "https://example.com/%2f", "https://user:pass@example.com",
        "https://example.com\\@evil.example", "https://[::1%25lo]", "http://%31%32%37.0.0.1",
        "file://example.com", "http://localhost@evil.example", {},
    ]) {
        expect(() => parseOrigin(value)).toThrow();
    }
});

test("V2 inventory, commands, binary assets and reconnect all use the current observation", async () => {
    const service = fixture();
    const box = mailbox();
    try {
        box.start(service.origin, "test-password");
        const ready = await box.wait(value => value.type === "ready");
        const { epoch } = ready;
        expect(box.packets[0]).toMatchObject({ type: "begin", id: service.origin, epoch });
        const pages = box.packets.filter(value => value.type === "sessions").map(value => JSON.parse(value.data));
        expect(pages.map(page => page.data.map(session => session.id))).toEqual([[SESSION], ["ses_archived"], []]);
        expect(JSON.parse(box.packets.find(value => value.type === "active").data)).toEqual({
            data: { ses_active: { type: "running" } },
        });
        const events = box.packets.filter(value => value.type === "event");
        expect(events).toHaveLength(2);
        expect(JSON.parse(events[0].data)).toEqual({
            type: "session.execution.started", id: "evt_started", data: { sessionID: SESSION },
        });
        expect(JSON.parse(events[1].data)).toMatchObject({
            type: "permission.asked", data: { id: "per_request", sessionID: SESSION },
        });
        expect(box.packets.filter(value => value.type === "person").map(value => value.id)).toEqual(["ses_active", "ses_request"]);
        for (const path of ["/api/permission/request", "/api/form"]) {
            const queries = service.requests.filter(value => value.path === path).map(value => value.query);
            expect(queries.sort()).toEqual(["", "?location%5Bdirectory%5D=%2Farchive", "?location%5Bdirectory%5D=%2Fwork%20with%20spaces"]);
        }
        expect(service.requests.every(value => value.auth === "Basic " + btoa("opencode:test-password"))).toBe(true);
        expect(JSON.stringify(box.packets)).not.toContain("test-password");

        box.command(epoch, 1, "queue", { data: "  exact text \n" });
        box.command(epoch, 1, "queue", { data: "wrong duplicate" });
        expect(await box.result(1, epoch)).toMatchObject({ id: SESSION, arg: "queue", code: 202 });
        const duplicate = box.packets.length;
        box.command(epoch, 1, "queue", { data: "old duplicate" });
        expect((await box.result(1, epoch, duplicate)).code).toBe(409);
        box.command(epoch, 2, "steer", { data: "next" });
        expect((await box.result(2, epoch)).code).toBe(202);
        expect(service.prompt.map(({ text, delivery }) => [text, delivery])).toEqual([["  exact text \n", "queue"], ["next", "steer"]]);
        expect(new Set(service.prompt.map(value => value.id)).size).toBe(2);
        expect(service.prompt[0].id).toMatch(/^msg_[a-f0-9]{32}$/);

        box.command(epoch, 3, "permission", { arg: "per_request", data: "always" });
        expect((await box.result(3, epoch)).code).toBe(400);
        box.command(epoch, 4, "permission", { arg: "per_request", data: "once" });
        expect((await box.result(4, epoch)).code).toBe(204);
        box.command(epoch, 5, "answer", { arg: "frm_request", data: '{"answer":null}' });
        expect((await box.result(5, epoch)).code).toBe(400);
        box.command(epoch, 6, "answer", { arg: "frm_request", data: '{"answer":["yes"]}' });
        expect((await box.result(6, epoch)).code).toBe(204);
        box.command(epoch, 7, "interrupt");
        expect((await box.result(7, epoch)).code).toBe(200);
        box.command(epoch, 8, "cancel", { arg: "msg_pending" });
        expect((await box.result(8, epoch)).code).toBe(204);

        box.command(epoch, 9, "create", { id: "", data: DIR, arg: "Office", option: "build", extra: "first" });
        expect(JSON.parse((await box.result(9, epoch)).data)).toEqual({ data: { id: NEW } });
        expect(service.prompt.at(-1)).toMatchObject({ path: `/api/session/${NEW}/prompt`, text: "first", delivery: "queue" });
        box.command(epoch, 10, "usage");
        expect((await box.result(10, epoch)).code).toBe(204);
        expect(box.packets.find(value => value.type === "usage").id).toBe(SESSION);
        box.command(epoch, 11, "inspect");
        expect((await box.result(11, epoch)).code).toBe(204);
        expect(box.packets.find(value => value.type === "asset")).toMatchObject({ id: SESSION, arg: "image/png", data: PNG });

        box.command(epoch, 12, "queue", { data: "redirect" });
        expect(JSON.parse((await box.result(12, epoch)).data).message).toContain("outcome is unknown");
        expect(service.followed()).toBe(0);
        box.command(epoch, 13, "steer", { data: "uncertain" });
        await service.started.promise;
        box.command(epoch, 14, "queue", { data: "discard on disconnect" });
        service.streams[0].close();
        await box.wait(value => value.type === "offline" && value.epoch === epoch);
        expect((await box.result(13, epoch)).code).toBe(0);
        service.pending.resolve();

        const later = await box.wait(value => value.type === "ready" && value.epoch > epoch);
        expect(box.packets.some(value => value.type === "permissions" && value.epoch === later.epoch)).toBe(true);
        expect(box.packets.some(value => value.type === "forms" && value.epoch === later.epoch)).toBe(true);
        box.command(epoch, 15, "queue", { data: "stale" });
        expect((await box.result(15, epoch)).code).toBe(409);
        box.command(later.epoch, 1, "catalog", { id: "", data: DIR });
        expect((await box.result(1, later.epoch)).code).toBe(204);
        expect(box.packets.some(value => value.type === "agents" && value.epoch === later.epoch && value.arg === DIR)).toBe(true);
        expect(service.prompt.map(value => value.text)).toEqual(["  exact text \n", "next", "first", "redirect", "uncertain"]);
        expect(service.unknown).toEqual([]);
    } finally {
        box.stop();
        service.close();
    }
});

test("only loaded locations and the default are scanned before ready", async () => {
    const loaded = Array.from({ length: 65 }, (_, i) => ({ directory: `/live/${i}` }));
    const history = Array.from({ length: 184 }, (_, i) => ({
        id: `ses_old_${i}`, location: { directory: `/old/${i}` }, time: { archived: 42 },
    }));
    const release = deferred();
    const lastStarted = deferred();
    const held = deferred();
    let running = 0;
    let peak = 0;
    const service = fixture({ async respond(path, params) {
        if (path === "/api/session") return Response.json({ data: history, cursor: { next: null } });
        if (path === "/api/debug/location") return Response.json([...loaded, loaded[0]]);
        if (path === "/api/session/ses_live") return Response.json({ data: { id: "ses_live" } });
        if (path !== "/api/permission/request" && path !== "/api/form") return;
        peak = Math.max(peak, ++running);
        if (running === 5) release.resolve();
        await release.promise;
        const last = params.get("location[directory]") === "/live/64" && path === "/api/form";
        if (last) {
            lastStarted.resolve();
            await held.promise;
        }
        running--;
        if (last) return Response.json({ data: [{ id: "frm_live", sessionID: "ses_live" }] });
    } });
    const box = mailbox();
    try {
        box.start(service.origin);
        const { epoch } = await box.wait(value => value.type === "begin");
        await lastStarted.promise;
        expect(service.requests[0].path).toBe("/api/event");
        expect(peak).toBe(5);
        box.command(epoch, 1, "queue", { data: "too early" });
        expect((await box.result(1, epoch)).code).toBe(409);
        expect(box.packets.some(value => value.type === "ready")).toBe(false);
        held.resolve();
        await box.wait(value => value.type === "ready");
        expect(service.prompt).toEqual([]);
        expect(box.packets.some(value => value.type === "forms" && value.data.includes("frm_live"))).toBe(true);
        expect(box.packets.some(value => value.type === "person" && value.id === "ses_live")).toBe(true);
        for (const path of ["/api/permission/request", "/api/form"]) {
            const directories = service.requests.filter(value => value.path === path)
                .map(value => new URLSearchParams(value.query).get("location[directory]") ?? "");
            expect(directories.sort()).toEqual(["", ...loaded.map(value => value.directory)].sort());
        }
        const progress = box.packets.filter(value => value.type === "progress");
        expect(progress.length).toBeLessThanOrEqual(10);
        expect(progress.at(-1)).toMatchObject({ epoch, data: "Checking requests: 66 of 66" });
    } finally {
        release.resolve();
        held.resolve();
        box.stop();
        service.close();
    }
});

for (const status of [403, 404, 405]) {
    test(`a ${status} on loaded locations includes archived folders in the scan`, async () => {
        const service = fixture({ respond(path, params) {
            if (path === "/api/debug/location") return new Response(null, { status });
            if (path === "/api/form" && params.get("location[directory]") === "/archive") {
                return Response.json({ data: [{ id: "frm_old", sessionID: "ses_archived" }] });
            }
        } });
        const box = mailbox();
        try {
            box.start(service.origin);
            await box.wait(value => value.type === "ready");
            expect(box.packets.some(value => value.type === "forms" && value.data.includes("frm_old"))).toBe(true);
            for (const path of ["/api/permission/request", "/api/form"]) {
                const directories = service.requests.filter(value => value.path === path)
                    .map(value => new URLSearchParams(value.query).get("location[directory]") ?? "");
                expect(directories.sort()).toEqual(["", "/archive", DIR]);
            }
        } finally {
            box.stop();
            service.close();
        }
    });
}

test("a failed scan aborts its peers and late responses cannot enter the next epoch", async () => {
    const original = globalThis.fetch;
    const service = fixture();
    const box = mailbox();
    const held = deferred();
    const started = deferred();
    try {
        globalThis.fetch = async (url, options) => {
            if (url === service.origin + "/api/form") {
                started.resolve(options.signal);
                await held.promise;
                return Response.json({ data: [{ id: "frm_stale", sessionID: SESSION }] });
            }
            if (url.startsWith(service.origin + "/api/form?")) {
                await started.promise;
                return new Response(null, { status: 503 });
            }
            return original(url, options);
        };
        box.start(service.origin);
        const end = await box.wait(value => ["offline", "ready"].includes(value.type));
        expect(end).toMatchObject({ type: "offline", code: 502 });
        expect((await started.promise).aborted).toBe(true);
        const offset = box.packets.length;
        globalThis.fetch = original;
        box.stop();
        box.start(service.origin);
        await box.wait(value => value.type === "begin", offset);
        held.resolve();
        await box.wait(value => value.type === "ready", offset);
        expect(box.packets.slice(offset).every(value => value.epoch > end.epoch)).toBe(true);
        expect(box.packets.some(value => value.data.includes("frm_stale"))).toBe(false);
    } finally {
        held.resolve();
        globalThis.fetch = original;
        box.stop();
        service.close();
    }
});

test("only the successful inventory identifies a server after retrying at another address", async () => {
    const denied = fixture({ respond(path) {
        if (path === "/api/project") return new Response(null, { status: 401 });
    } });
    const accepted = fixture();
    const box = mailbox();
    try {
        box.start(denied.origin, "rejected");
        const failure = await box.wait(value => ["offline", "ready"].includes(value.type));
        expect(failure).toMatchObject({ type: "offline", code: 401 });
        box.start(accepted.origin + "/", "replacement");
        const ready = await box.wait(value => value.type === "ready");
        expect(ready.id).toBe(accepted.origin);
        expect(ready.epoch).toBeGreaterThan(failure.epoch);
    } finally {
        box.stop();
        denied.close();
        accepted.close();
    }
});

test("a secure page attempts HTTP and suggests HTTPS if Fetch fails", async () => {
    const original = globalThis.fetch;
    const location = Object.getOwnPropertyDescriptor(globalThis, "location");
    const box = mailbox();
    const origin = "http://office.tailnet.ts.net:4096";
    let attempted;
    try {
        Object.defineProperty(globalThis, "location", { configurable: true, value: { protocol: "https:" } });
        globalThis.fetch = async url => {
            attempted = new URL(url).origin;
            throw new TypeError("fetch failed");
        };
        box.start(origin);
        const offline = await box.wait(value => value.type === "offline");
        expect(attempted).toBe(origin);
        expect(offline.data).toContain("HTTPS");
    } finally {
        box.stop();
        globalThis.fetch = original;
        if (location) Object.defineProperty(globalThis, "location", location);
        else delete globalThis.location;
    }
});

for (const path of ["/api/event", "/api/project", "/api/permission/request", "/api/model"]) {
    for (const status of [401, 403]) {
        test(`a ${status} on ${path} stops sign-in until the player replaces the password`, async () => {
            let refused = true;
            const service = fixture({
                respond(request) {
                    if (refused && request === path) return new Response(null, { status });
                },
            });
            const box = mailbox();
            const fetch = globalThis.fetch;
            const sent = [];
            try {
                // In-flight requests can reach the server after cancellation. Check each dispatch here.
                globalThis.fetch = (url, options) => {
                    sent.push(options.headers.Authorization);
                    return fetch(url, options);
                };
                box.start(service.origin, "rejected");
                const failure = await box.wait(value => ["offline", "ready"].includes(value.type));
                expect(failure).toMatchObject({ type: "offline", code: status });
                expect(failure.data).toContain(status === 401 ? "password" : "denied");
                expect(failure.data).not.toContain("rejected");
                const previous = sent.length;
                refused = false;
                box.start(service.origin, "new value");
                const ready = await box.wait(value => value.type === "ready");
                expect(ready.epoch).toBeGreaterThan(failure.epoch);
                expect(box.packets.filter(value => value.type === "offline")).toHaveLength(1);
                expect(service.requests.filter(request => request.path === "/api/event")).toHaveLength(2);
                const auth = "Basic " + btoa("opencode:new value");
                expect(sent.slice(previous).every(value => value === auth)).toBe(true);
            } finally {
                globalThis.fetch = fetch;
                box.stop();
                service.close();
            }
        });
    }
}

test("CORS rejection is explained and stop suppresses the old generation", async () => {
    const fetch = globalThis.fetch;
    const blocked = deferred();
    const sent = deferred();
    const box = mailbox();
    const service = fixture();
    try {
        globalThis.fetch = (url, options) => {
            if (url.startsWith(service.origin)) return fetch(url, options);
            expect(new URL(url)).toMatchObject({ origin: "https://example.test", pathname: "/api/event" });
            expect(options).toMatchObject({
                mode: "cors", credentials: "omit", cache: "no-store", redirect: "error", referrerPolicy: "no-referrer",
            });
            sent.resolve(options.signal);
            return blocked.promise.then(() => { throw new TypeError("fetch failed"); });
        };
        box.start("https://example.test");
        const signal = await sent.promise;
        blocked.resolve();
        const offline = await box.wait(value => value.type === "offline");
        expect(offline.data).toContain("CORS");
        expect(offline.data).not.toContain("fetch failed");
        box.stop();
        expect(signal.aborted).toBe(true);
        const offset = box.packets.length;
        box.start(service.origin);
        const first = await box.wait(value => value.type === "ready", offset);
        box.stop();
        box.start(service.origin);
        const second = await box.wait(value => value.type === "ready" && value.epoch > first.epoch);
        expect(box.packets.slice(offset).filter(value => value.type === "offline")).toEqual([]);
        box.command(second.epoch, 1, "tower");
        expect((await box.result(1, second.epoch)).code).toBe(400);
    } finally {
        box.stop();
        service.close();
        globalThis.fetch = fetch;
    }
});

test("the queue refuses overflow and stop abandons its pending commands", async () => {
    const service = fixture();
    const box = mailbox();
    try {
        box.start(service.origin);
        const { epoch } = await box.wait(value => value.type === "ready");
        box.command(epoch, 1, "steer", { data: "uncertain" });
        await service.started.promise;
        for (let serial = 2; serial <= 65; serial++) box.command(epoch, serial, "queue", { data: "discard" });
        expect((await box.result(65, epoch)).code).toBe(429);
        const offset = box.packets.length;
        box.stop();
        service.pending.resolve();
        box.start(service.origin);
        const later = await box.wait(value => value.type === "ready" && value.epoch > epoch);
        box.command(later.epoch, 1, "queue", { data: "new epoch" });
        expect((await box.result(1, later.epoch)).code).toBe(202);
        expect(box.packets.slice(offset).every(value => value.epoch > epoch)).toBe(true);
        expect(service.prompt.map(value => value.text)).toEqual(["uncertain", "new epoch"]);
    } finally {
        box.stop();
        service.close();
    }
});

test("an active session lookup cannot substitute another session before ready", async () => {
    const service = fixture({ activeOwner: SESSION });
    const box = mailbox();
    try {
        box.start(service.origin);
        const end = await box.wait(value => ["offline", "ready"].includes(value.type));
        expect(end).toMatchObject({ type: "offline", code: 502 });
        expect(box.packets.some(value => value.type === "person")).toBe(false);
    } finally {
        box.stop();
        service.close();
    }
});

test("rename and V2 events preserve the session, request and inbox identities", async () => {
    const service = fixture();
    const box = mailbox();
    try {
        box.start(service.origin);
        const { epoch } = await box.wait(value => value.type === "ready");
        box.command(epoch, 1, "rename", { data: "  " });
        expect((await box.result(1, epoch)).code).toBe(400);
        box.command(epoch, 2, "rename", { data: "Next task" });
        expect(await box.result(2, epoch)).toMatchObject({ id: SESSION, arg: "rename", code: 204 });
        const offset = box.packets.length;
        const sessionID = SESSION;
        const inboxID = "msg_pending";
        const item = { type: "user", delivery: "queue", payload: { text: "Next" } };
        const form = { id: "frm_color", sessionID, title: "Color", fields: [{ key: "color", type: "string" }] };
        const events = [
            ["session.renamed", { sessionID, title: "Next task" }],
            ["permission.replied", { sessionID, requestID: "per_request", reply: "reject" }],
            ["form.created", { form }],
            ["form.replied", { sessionID, id: form.id, answer: { color: "blue" } }],
            ["session.inbox.enqueued", { sessionID, inboxID, item }],
            ["session.inbox.cancelled", { sessionID, inboxID }],
        ].map(([type, data], index) => ({ id: "evt_change_" + index, created: 100 + index, type, data }));
        events[0].durable = { aggregateID: SESSION, seq: 1, version: 1 };
        events[2].location = { directory: DIR };
        const types = new URLSearchParams(service.requests[0].query).getAll("types");
        for (const event of events) expect(types).toContain(event.type);
        const frames = events.map(event => "data: " + JSON.stringify(event) + "\n\n");
        service.streams[0].enqueue(new TextEncoder().encode(frames.join("")));
        await box.wait(value => value.id === events.at(-1).id, offset);
        expect(box.packets.slice(offset)).toEqual(events.map(event => ({
            type: "event", id: event.id, data: JSON.stringify(event), epoch, serial: 0, code: 200,
            arg: "", extra: "", option: "",
        })));
    } finally {
        box.stop();
        service.close();
    }
});

test("an oversized event invalidates the observation without publishing it", async () => {
    const service = fixture();
    const box = mailbox();
    try {
        box.start(service.origin);
        const { epoch } = await box.wait(value => value.type === "ready");
        const offset = box.packets.length;
        const oversized = "data: " + "x".repeat(1024 * 1024) + "\n\n";
        service.streams[0].enqueue(new TextEncoder().encode(oversized));
        await box.wait(value => value.type === "offline" && value.epoch === epoch, offset);
        expect(box.packets.slice(offset).map(value => value.type)).toEqual(["offline"]);
    } finally {
        box.stop();
        service.close();
    }
});
