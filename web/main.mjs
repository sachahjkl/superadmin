import {openAudio} from "./audio.mjs";
import {parseOrigin} from "./connection.mjs";
import {gamepadReader, lobbyGamepad} from "./gamepad.mjs";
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
const lobbyButtons = [byId("connect"), byId("training")];
const readPads = gamepadReader(navigator, window);
const lobbyPad = lobbyGamepad();
let audio, storage, network, noticeTimer;
let started = false, ended = false;
let lobbyFocus;

function clearLobbyFocus(blur = false) {
    const button = lobbyFocus;
    lobbyFocus = undefined;
    if (!button) return;
    button.removeAttribute("data-gamepad-focus");
    if (blur && document.activeElement === button) button.blur();
}

function lobbyFrame() {
    if (started || ended) return;
    requestAnimationFrame(lobbyFrame);
    if (document.hidden || !document.hasFocus() || lobby.hidden || byId("training").disabled) return;
    const owner = lobbyPad.owner;
    const action = lobbyPad.update(readPads(), server.open ? "sign-in" : "choices");
    if (owner !== lobbyPad.owner) clearLobbyFocus(true);
    if (action === "back") {
        if (server.open) cancelSignIn();
        else clearLobbyFocus(true);
    } else if (!server.open && (action === "next" || action === "previous")) {
        const choices = lobbyButtons.filter(button => !button.disabled && !button.hidden);
        const current = choices.indexOf(document.activeElement);
        const step = action === "next" ? 1 : -1;
        const index = current === -1 ? (step > 0 ? 0 : choices.length - 1) :
            (current + step + choices.length) % choices.length;
        clearLobbyFocus();
        lobbyFocus = choices[index];
        lobbyFocus?.setAttribute("data-gamepad-focus", "");
        lobbyFocus?.focus({preventScroll: true});
    } else if (!server.open && action === "select" && lobbyFocus && lobbyFocus === document.activeElement &&
        !lobbyFocus.disabled && !lobbyFocus.hidden) {
        lobbyFocus.click();
    }
}

function suspendLobbyPad() {
    lobbyPad.reset();
    clearLobbyFocus();
}

window.addEventListener("blur", suspendLobbyPad);
lobby.addEventListener("pointerdown", () => clearLobbyFocus());
lobby.addEventListener("keydown", () => clearLobbyFocus());
lobby.addEventListener("focusout", event => {
    if (event.target === lobbyFocus) clearLobbyFocus();
});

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
    suspendLobbyPad();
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
        const screen = runtime._sa_web_frame(now);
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
        input.cancel();
        server.showModal();
        password.focus();
    };
    worker.postMessage({type: "start", origin: address, password: secret,
        memory: runtime.HEAPU8.buffer, inbox: runtime._sa_web_inbox()});
}

async function launch(address) {
    if (started || ended) return;
    started = true;
    const launchPad = lobbyFocus === byId("training") ? lobbyPad.owner : undefined;
    suspendLobbyPad();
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
        input.show(Screen.loading, launchPad);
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
const input = controls(runtime, () => audio?.resume(), inform, readPads);
runtime.office = {
    beginInput: input.beginFrame,
    gamepads: input.gamepads,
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
    suspendLobbyPad();
    byId("server-error").textContent = "";
    byId("recent").open = false;
    server.showModal();
    if (origin.value) password.focus();
};
function cancelSignIn() {
    if (picker.busy) return;
    server.close();
    suspendLobbyPad();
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
        input.cancel();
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
        suspendLobbyPad();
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
    requestAnimationFrame(lobbyFrame);
}
