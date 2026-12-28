import { expect, test } from "bun:test";
import { serverPicker } from "../servers.mjs";

const first = "https://one.test";
const second = "http://two.test:4096";

function form(remove) {
    const element = () => ({
        value: "", children: [], focus() {}, setAttribute() {},
        append(...nodes) { this.children.push(...nodes); },
        replaceChildren() { this.children = []; },
    });
    const fields = {};
    const picker = serverPicker({
        createElement: element,
        getElementById: id => fields[id] ??= element(),
    }, remove);
    return { picker, ...fields };
}

test("selecting or editing a server clears the password", () => {
    const { picker, origin, password, addresses } = form();
    picker.load([first, second]);
    expect(origin.value).toBe(first);
    password.value = "private";
    addresses.children[1].children[0].onclick();
    expect(origin.value).toBe(second);
    expect(password.value).toBe("");
    password.value = "other";
    origin.value = first;
    origin.oninput();
    expect(password.value).toBe("");
});

test("a late list cannot restore a cleared address or pair a password with a new server", () => {
    const edited = form();
    edited.origin.oninput();
    edited.picker.load([first]);
    expect(edited.origin.value).toBe("");
    const filled = form();
    filled.password.value = "private";
    filled.picker.load([first]);
    expect(filled.origin.value).toBe("");
});

test("a failed forget keeps the selected server and allows a retry", async () => {
    let blocked = true;
    const fields = form(async () => {
        if (blocked) throw new Error("Another tab");
        return [];
    });
    fields.picker.load([first]);
    const forget = fields.addresses.children[0].children[1];
    await forget.onclick();
    expect(fields.picker.busy).toBe(false);
    expect(fields["server-error"].textContent).toContain("Cannot forget");
    expect(fields.origin.value).toBe(first);
    expect(fields.recent.hidden).toBe(false);
    blocked = false;
    await forget.onclick();
    expect(fields.recent.hidden).toBe(true);
    expect(fields.origin.value).toBe("");
});

test("forget serializes clicks and clears the matching address only after commit", async () => {
    const removed = [];
    const { picker, origin, password, addresses } = form(async address => {
        removed.push(address);
        return [second];
    });
    picker.load([first, second]);
    origin.value = "HTTPS://ONE.TEST:443/";
    password.value = "private";
    const pending = addresses.children[0].children[1].onclick();
    expect(picker.busy).toBe(true);
    addresses.children[1].children[1].onclick();
    expect(password.value).toBe("private");
    await pending;
    expect(removed).toEqual([first]);
    expect(picker.busy).toBe(false);
    expect(origin.value).toBe("");
    expect(password.value).toBe("");
    expect(addresses.children).toHaveLength(1);
});
