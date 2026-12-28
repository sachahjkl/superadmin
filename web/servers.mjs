import {parseOrigin} from "./connection.mjs";

export function serverPicker(document, remove) {
    const byId = id => document.getElementById(id);
    const origin = byId("origin");
    const password = byId("password");
    const error = byId("server-error");
    const recent = byId("recent");
    const addresses = byId("addresses");
    const login = byId("login");
    let edited = false;

    origin.oninput = () => {
        edited = true;
        password.value = "";
        error.textContent = "";
    };

    function select(address) {
        origin.value = address;
        origin.oninput();
        recent.open = false;
        (address ? password : origin).focus();
    }

    async function forget(address) {
        if (login.inert) return;
        login.inert = true;
        error.textContent = "";
        let remaining;
        try {
            remaining = await remove(address);
        } catch {
            error.textContent = "Cannot forget this address. Check browser storage and close other office tabs.";
            return;
        } finally {
            login.inert = false;
        }
        show(remaining);
        try {
            if (parseOrigin(origin.value.trim()) === address) select("");
        } catch {
            // Leave an incomplete address alone.
        }
    }

    function show(servers) {
        addresses.replaceChildren();
        recent.hidden = !servers.length;
        for (const address of servers) {
            const row = document.createElement("div");
            const choose = document.createElement("button");
            const erase = document.createElement("button");
            choose.type = erase.type = "button";
            choose.textContent = address;
            choose.onclick = () => select(address);
            erase.textContent = "Forget";
            erase.setAttribute("aria-label", "Forget " + address);
            erase.onclick = () => forget(address);
            row.append(choose, erase);
            addresses.append(row);
        }
    }

    return {
        get busy() { return login.inert; },
        load(servers) {
            if (!edited && !origin.value && !password.value && servers.length) origin.value = servers[0];
            show(servers);
        },
    };
}
