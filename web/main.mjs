import {openAudio} from "./audio.mjs";
import {parseOrigin} from "./connection.mjs";
import {controls, Screen, viewport} from "./input.mjs";
import {serverPicker} from "./servers.mjs";
import {forgetServer, openStorage, recentServers} from "./storage.mjs";

const byId = id => document.getElementById(id);
const lobby = byId("lobby");
const canvas = byId("canvas");
const status = byId("status");
const server = byId("server");
const password = byId("password");
const origin = byId("origin");
const notice = byId("notice");
let audio, storage, network, noticeTimer;
let started = false, ended = false;

function inform(message) {
    notice.textContent = message;
    notice.hidden = false;
    clearTimeout(noticeTimer);
    noticeTimer = setTimeout(() => { notice.hidden = true; }, 7500);
}

function disconnect() {
    network?.terminate();
    network = undefined;
}

async function end(message) {
    if (ended) return;
    ended = true;
    input.show(Screen.ended);
    input.closeEdit();
    disconnect();
    password.value = "";
    server.close();
    canvas.hidden = notice.hidden = true;
    lobby.hidden = false;
    byId("choices").hidden = true;
    status.textContent = message || "Saving the office…";
    await Promise.allSettled([audio?.close(), storage?.close()]);
    if (!message) location.reload();
    else byId("retry").hidden = false;
}

function frame(now) {
    if (ended) return;
    try {
        const screen = runtime._sa_web_frame(now, +input.playing());
        if (screen <= Screen.ended) {
            void end(screen < 0 ? "The office stopped unexpectedly." : "");
            return;
        }
        input.show(screen);
        requestAnimationFrame(frame);
    } catch {
        void end("The office stopped. Reload the page to try again.");
    }
}

function connect(address, secret) {
    const worker = network = new Worker(new URL("./worker.mjs", import.meta.url), {type: "module"});
    worker.onerror = worker.onmessageerror = () => {
        if (worker === network) runtime._sa_web_disconnected();
    };
    worker.onmessage = ({data}) => {
        if (worker !== network) return;
        if (data?.type === "entered") {
            if (storage.persistent) storage.rememberServer(data.origin).catch(() => {
                if (!ended) inform("The browser could not save this server address.");
            });
            return;
        }
        if (data?.type !== "refused") return runtime._sa_web_disconnected();
        if (data.entered) {
            input.cancelEdit("Sign-in failed. Copy your draft, then quit and sign in again.");
            inform("OpenCode denied the new connection. Copy any draft, then quit and sign in again.");
            return;
        }
        password.value = "";
        byId("server-error").textContent = data.reason;
        server.showModal();
        password.focus();
    };
    worker.postMessage({type: "start", origin: address, password: secret,
        memory: runtime.HEAPU8.buffer, inbox: runtime._sa_web_inbox()});
}

async function launch(address) {
    if (started || ended) return;
    started = true;
    const training = !address;
    const secret = training ? "" : password.value;
    password.value = "";
    server.close();
    byId("connect").disabled = byId("training").disabled = true;
    status.textContent = "Opening the office…";
    try {
        [audio, storage] = await Promise.all([openAudio(runtime), openStorage(runtime, inform)]);
        if (ended) {
            await Promise.allSettled([audio?.close(), storage.close()]);
            return;
        }
        canvas.hidden = false;
        lobby.hidden = true;
        canvas.focus({preventScroll: true});
        if (!runtime._sa_web_start(+training, +Boolean(audio), ...viewport())) {
            void end("Cannot start the office. Check WebGL 2 support in this browser.");
            return;
        }
        if (!training) connect(address, secret);
        if (!storage.persistent) inform(storage.reason);
        else if (!audio) inform("Audio is unavailable. The office will run without sound.");
        input.show(Screen.loading);
        requestAnimationFrame(frame);
    } catch {
        void end("Cannot open the office. Check WebGL 2 and worker support in this browser.");
    }
}

const runtime = window.Module = {
    canvas,
    onAbort() { void end("The game stopped. Reload the page to try again."); },
    onRuntimeInitialized() {
        if (ended) return;
        runtime._main(0, 0);
        status.textContent = "";
        byId("connect").disabled = byId("training").disabled = false;
    },
};
const input = controls(runtime, () => audio?.resume(), inform);
runtime.office = {
    edit: input.edit,
    cancelEdit: input.cancelEdit,
    command(packet) { network?.postMessage({type: "command", packet}); },
    disconnect,
    error: end,
    async copy(text) {
        try {
            await navigator.clipboard.writeText(text);
        } catch {
            inform("The browser denied clipboard access.");
        }
    },
};

const picker = serverPicker(document, address => storage ? storage.forgetServer(address) : forgetServer(address));
void recentServers().then(servers => {
    if (!ended) picker.load(servers);
}).catch(() => { /* The game can start without browser storage. */ });

byId("retry").onclick = () => location.reload();
byId("connect").onclick = () => {
    byId("server-error").textContent = "";
    byId("recent").open = false;
    server.showModal();
    if (origin.value) password.focus();
};
function cancelSignIn() {
    if (picker.busy) return;
    server.close();
    if (started) input.cancel(true);
}
byId("cancel").onclick = cancelSignIn;
server.oncancel = event => {
    event.preventDefault();
    cancelSignIn();
};
server.onclose = () => { if (!server.open) password.value = ""; };
byId("login").onsubmit = event => {
    event.preventDefault();
    if (picker.busy) return;
    // Browser credentials belong to the game host, independent of the selected server.
    if (password.value && password.matches(":is(:autofill, :-webkit-autofill)")) {
        password.value = "";
        byId("server-error").textContent = "Enter the server password manually. The browser filled a password for this page.";
        password.focus();
        return;
    }
    try {
        const address = parseOrigin(origin.value.trim());
        if (!started) return void launch(address);
        // Keep the worker's epoch and the native mailbox in step after a rejected sign-in.
        network.postMessage({type: "start", origin: address, password: password.value});
        password.value = "";
        server.close();
        canvas.focus({preventScroll: true});
    } catch {
        byId("server-error").textContent = "Enter an HTTP or HTTPS address without a path or credentials.";
        origin.focus();
    }
};
byId("training").onclick = () => launch("");
byId("full").hidden = !document.fullscreenEnabled;
byId("full").onclick = async () => {
    try {
        if (document.fullscreenElement) await document.exitFullscreen();
        else await document.documentElement.requestFullscreen();
    } catch {
        inform("The browser denied fullscreen access.");
    }
};

canvas.addEventListener("webglcontextlost", () => void end("The graphics context was lost. Reload the office."));
document.addEventListener("visibilitychange", () => {
    if (document.hidden && !ended) {
        input.cancel();
        void storage?.flush();
    }
});
window.addEventListener("pagehide", () => {
    password.value = "";
    disconnect();
    void storage?.flush();
});
window.addEventListener("pageshow", event => {
    if (event.persisted) location.reload();
});

if (!window.crossOriginIsolated || typeof SharedArrayBuffer === "undefined") {
    void end("The office needs HTTPS and cross-origin isolation. Check the game host’s response headers.");
} else if (!window.WebGL2RenderingContext || !window.Worker) {
    void end("This browser needs WebGL 2 and web workers to run the office.");
} else {
    status.textContent = "Loading the office…";
    const script = document.createElement("script");
    script.src = "superadmin.js";
    script.onerror = () => void end("Cannot load the game files. Reload the page to try again.");
    document.head.append(script);
}
