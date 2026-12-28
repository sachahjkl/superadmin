import { expect, test } from "bun:test";
import { runInNewContext } from "node:vm";

const bundle = await Bun.build({
    entrypoints: [import.meta.dir + "/../worker.mjs"], format: "iife", target: "browser",
});
if (!bundle.success) throw new AggregateError(bundle.logs);
const script = await bundle.outputs[0].text();
const encoder = new TextEncoder();
const decoder = new TextDecoder("utf-8", { fatal: true, ignoreBOM: true });
const address = "https://office.test";

function worker() {
    const requests = [], packets = [], cancelled = [];
    let now = 0;
    const context = {
        macHost: {
            origin: value => new URL(value).origin,
            now: () => now,
            encode: text => encoder.encode(text),
            decode(bytes) {
                try { return decoder.decode(bytes); } catch { return null; }
            },
            random: bytes => !!bytes.fill(7),
            base64: btoa,
            post: packet => packets.push(packet),
            request: (id, url, method, headers, body) => requests.push({ id, url, method, headers, body }),
            cancel: id => cancelled.push(id),
        },
    };
    runInNewContext(script, context);
    const send = context.macReceive;
    const dispatch = context.macDispatch;
    function tick(ms) {
        now += ms;
        context.macTick();
    }
    function start() {
        dispatch({ type: "start", origin: address, password: "créme" });
        return requests.at(-1).id;
    }
    function stream(id) {
        send(id, "headers", 200, "text/event-stream; charset=utf-8");
        const event = encoder.encode('data: {"type":"server.connected","id":"evt_a","data":{"title":"é"}}\r\n\r\n');
        const split = event.indexOf(0xc3) + 1;
        send(id, "data", event.slice(0, split));
        send(id, "data", event.slice(split));
    }
    function reply(id, status, body) {
        send(id, "headers", status, "application/json");
        if (body) send(id, "data", body instanceof Uint8Array ? body : encoder.encode(JSON.stringify(body)));
        send(id, "end");
    }
    return { start, stream, send, dispatch, requests, packets, cancelled, tick, reply };
}

async function until(condition) {
    for (let i = 0; i < 500; i++) {
        if (condition()) return;
        await Promise.resolve();
    }
    throw new Error("Missing worker response.");
}

test("stream before inventory, per-read errors, binary assets and stale commands", async () => {
    const w = worker();
    w.stream(w.start());
    expect(w.requests[0].headers.Authorization).toBe("Basic " + Buffer.from("opencode:créme").toString("base64"));
    expect(w.requests[0].headers.Accept).toBe("text/event-stream");
    let index = 1;
    async function answer(path, status, body) {
        await until(() => w.requests[index]);
        const request = w.requests[index++];
        expect(new URL(request.url).pathname).toBe("/api/" + path);
        w.reply(request.id, status, body);
    }
    await answer("project", 200, []);
    await answer("session", 200, { data: [], cursor: { next: null } });
    await answer("session/active", 200, { data: {} });
    await answer("rpc/superadmin/rooms", 404);
    await answer("debug/location", 200, []);
    for (const path of ["permission/request", "form", "agent", "model"]) await answer(path, 200, { data: [] });
    await until(() => w.packets.at(-1)?.type === "ready");
    expect(w.packets[0].type).toBe("begin");
    expect(w.packets.at(-1).id).toBe(address);
    const packet = { type: "inspect", epoch: 1, serial: 1, id: "ses_a" };
    w.dispatch({ type: "command", packet });
    await answer("session/ses_a/message", 403);
    for (const path of ["permission", "form", "inbox", "diff"])
        await answer("session/ses_a/" + path, 200, { data: [] });
    await answer("experimental/session/ses_a/asset", 200, {
        data: [{ sessionID: "ses_a", mime: "image/png", bytes: 10, blobID: "blob_x" }],
    });
    const png = Uint8Array.of(137, 80, 78, 71, 13, 10, 26, 10, 0, 255);
    await answer("experimental/blob/blob_x/content", 200, png);
    await until(() => w.packets.at(-1)?.type === "result");
    expect([...w.packets.at(-2).data]).toEqual([...png]);
    expect(w.packets.at(-1).code).toBe(403);
    w.dispatch({ type: "command", packet: { ...packet, type: "queue", data: "test", epoch: 0, serial: 2 } });
    expect(w.packets.at(-1).code).toBe(409);
    expect(w.requests.length).toBe(index);
    const prompt = { ...packet, type: "queue", data: "test", serial: 3 };
    w.dispatch({ type: "command", packet: prompt });
    const request = w.requests[index];
    expect(request.method).toBe("POST");
    expect(JSON.parse(request.body).id).toBe("msg_" + "07".repeat(16));
    w.send(request.id, "error");
    await until(() => w.packets.at(-1)?.serial === 3);
    expect(w.packets.at(-1).code).toBe(0);
    expect(w.packets.at(-1).data).toContain("unknown");
    w.dispatch({ type: "command", packet: prompt });
    expect(w.requests.length).toBe(index + 1);
    w.dispatch({ type: "stop" });
    expect(w.cancelled).toContain(w.requests[0].id);
});

test("inventory timeout cancels stream, ignores late data and advances the epoch", async () => {
    const w = worker();
    const id = w.start();
    w.stream(id);
    await until(() => w.requests.length === 2);
    const project = w.requests[1].id;
    w.tick(4000);
    await until(() => w.packets.at(-1)?.type === "offline");
    expect(w.cancelled).toContain(id);
    expect(w.cancelled).toContain(project);
    w.reply(project, 200, []);
    await until(() => { w.tick(1000); return w.requests.length === 3; });
    w.stream(w.requests[2].id);
    await until(() => w.packets.at(-1)?.epoch === 2);
    expect(w.packets.some(p => p.type === "projects")).toBe(false);
    w.dispatch({ type: "stop" });
    w.tick(60000);
    expect(w.requests).toHaveLength(4);
});

test("malformed UTF-8 closes the stream and a refusal stops retries", async () => {
    const w = worker();
    const id = w.start();
    w.send(id, "headers", 200, "text/event-stream");
    w.send(id, "data", Uint8Array.of(255, 10));
    await until(() => w.packets.at(-1)?.type === "offline");
    await until(() => { w.tick(1000); return w.requests.length === 2; });
    w.reply(w.requests[1].id, 401);
    await until(() => w.packets.at(-1)?.code === 401);
    w.tick(60000);
    expect(w.requests).toHaveLength(2);
    expect(JSON.stringify(w.packets)).not.toContain("créme");
});
