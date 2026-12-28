# Superadmin OpenCode plugin

The optional server plugin gives each primary session a permanent room slot. OpenCode V2 runs the plugin.
Install it on the machine that runs the OpenCode server.

## Install

Add the absolute path to this directory to the server's global `$XDG_CONFIG_HOME/opencode/opencode.jsonc`.
If `XDG_CONFIG_HOME` is unset, use `~/.config/opencode/opencode.jsonc`.

```jsonc
{
  "$schema": "https://opencode.ai/config.json",
  "plugins": ["/home/sacha/Projects/superadmin/plugin"]
}
```

Add the path to the existing list if it already contains other plugins.
The path must name the directory. OpenCode provides `@opencode/plugin` at runtime.
You do not need to install development dependencies on the server.

## Call

Send this request using the server's existing HTTP authentication.
Omit the `location` query parameter to use the server's default location.

```http
POST /api/rpc/superadmin/rooms
Content-Type: application/json

{"input":{}}
```

A successful call returns HTTP 200:

```json
{"output":{"rooms":[{"sessionID":"ses_example","projectID":"global","slot":0}]}}
```

If there are no primary sessions, the response is `{"output":{"rooms":[]}}`.
The method includes archived sessions and excludes child sessions. A deleted session disappears from the response.
If you call a cold location, OpenCode can return HTTP 400 with `type: "rpc.unavailable"` while it activates plugins.
Check `GET /api/plugin` at the default location until its `data` array contains `id: "superadmin"`.
Stop checking after a bounded interval if the plugin does not appear.

## Room storage

Each project's slots start at zero. The first call that sees an unassigned session allocates its slot.
Within that inventory, new slots follow session creation time, then session ID.
Renaming or archiving a session keeps its slot. Deleting a session does not release its slot.
If a session changes projects, it gets an address in the destination project. Its original address stays reserved.

The first `rooms` call opens `$XDG_STATE_HOME/opencode/superadmin/rooms.sqlite`. If `XDG_STATE_HOME` is unset,
the plugin uses `~/.local/state`. All plugin instances in the server share this file.

If `OPENCODE_DB` is set, the plugin stores `rooms.sqlite` in a subdirectory named by the SHA-256 hash of that value.
If `OPENCODE_DB` is `:memory:`, the room database lasts for the server process only.
Use separate `XDG_STATE_HOME` values for independent servers that use the same `OPENCODE_DB` setting.
Back up the room database to preserve addresses when you move a server.

If the room database cannot open, the RPC returns an error. After you fix the storage problem, call it again.

## Test

Install the development dependencies and run the checks with Bun available:

```sh
npm ci
npm run check
bun test
```

With OpenCode V2 on `PATH`, run the raw HTTP tests:

```sh
SUPERADMIN_HTTP_TEST=1 bun test http.test.ts
```

Each HTTP test starts a loopback OpenCode server with its own temporary home and database.
The tests create fixture sessions and send no prompts. Each test removes its fixture when it finishes.
