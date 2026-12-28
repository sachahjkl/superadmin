# Transport

The Formula entry point owns the Linux service connection. On Android, the activity starts two Java workers.
Both use the same packet contract. The C++ office owns the 3D client, a projection worker
and a bounded mailbox. Never pass an OpenCode credential to the native scene. The native entry gets the CLI
arguments after argv[0]. A training run starts no service workers.

The types in `native/bridge.h` pass UTF-8 by pointer and length. `sa_post` copies before returning.
Only one request worker calls `sa_take`. Its strings stay valid until that worker's next call.
The stream and request workers can both post. `sa_run` returns on quit. Stop the workers before destroying
the mailbox. Keep the stream's epoch monotonically increasing, including after server restart.

## Inventory latency

The session list contains historical locations, including deleted worktrees. A request at a
location can start services there. Do not start them just to prove that nobody is waiting.
Use the V2 list of loaded locations to reconcile pending forms and permissions, including
locations whose session is missing from the pages. Keep the default location in the scan.
Subscribe before taking that list to cover new locations that open during the scan.

On a mobile connection, use bounded parallel reads and reuse connections. Publish progress
while the player waits. A late read from an old connection cannot publish into a later one.
Keep write commands serial and disallow them until inventory and pending requests agree.

## Service to office

`data` carries the complete API JSON response or event. `code` holds the HTTP status. For `offline`, `data` is a
safe description of the connection problem. The worker emits these packet types:

- `offline`: invalidate the previous snapshot immediately. Do not retry mutations.
- `begin`: the event stream is connected. The `id` is a stable non-secret server key (local, saved name or
  URL without user info); `data` is a short display name. Reset the staged snapshot. Subsequent stream packets
  have this epoch. Buffer them during the initial inventory.
- `progress`: display the current inventory step. Never publish staged records or allow commands on progress.
- `projects`, `sessions` (one per page, including archived sessions), `active`, `rooms` (optional RPC response),
  `permissions` and `forms` (one per location with work), `agents`, `models`: snapshot inputs.
  Use the raw result of GET /api/project, /api/session, /api/session/active, POST /api/rpc/superadmin/rooms,
  GET /api/permission/request, /api/form, /api/agent and /api/model respectively.
- `ready`: inventory and active set complete. Reconcile buffered events. Accept actions in this epoch.
- `event`: one SSE event as JSON. Use its top-level `type`, `id` and `data`. Discard duplicate IDs.
- `person`, `messages`, `diff`, `inbox`, `requests`, `questions`: individual session results. Set `id` to
  the session ID. Use `/api/session/{id}` with no suffix, `/message`, `/diff`, `/inbox`, `/permission`, `/form`.
- `usage`: the measured context window and limit from the experimental session context usage endpoint.
  Bind the result to the requested ID. Request one item per bucket and exclude prompt text.
- `asset`: a bounded PNG/JPEG/WebP image from a selected session asset. Set `id` to the session ID and
  `arg` to the MIME type. Keep bytes in memory and decode off the render thread.
- `result`: reply to a command. Echo the command serial and session ID. Set `arg` to the verb. Put the API
  response in `data`. Use a non-2xx code on failure. Never include request headers. A successful `create`,
  `child` or `fork` returns the new session as `{"data":{...}}` even after an optional initial task.

## Office to service

The office sends the epoch of the observation that the command refers to. `id` is the exact session ID,
except for a new root. The C++ worker checks the session and execution before handing commands to Formula.
Formula refuses commands outside the live epoch. Use the existing OpenCode V2 service selected at launch.

- `inspect`: fetch recent messages, requests, forms, inbox, the latest diff and an available image.
  `usage`: fetch context occupancy on demand when the player opens the inspector or requests an update.
  `refresh`: fetch just this session's info. `messages`: fetch recent messages. `catalog`: fetch agents and
  models for the directory in `data`. The `agents` and `models` packets echo the directory in `arg`.
  A blank directory identifies the server default. `rooms`: refresh the optional shared address table.
- `steer` and `queue`: `data` is the exact prompt. `interrupt`: stop without resuming pending input.
- `create`: `data` is an absolute directory. `child`: use `id` as parent. For both, `arg` is the new title,
  `extra` is the first task, and `option` is an optional agent ID. `fork` copies the current history.
- `rename`, `agent`, `model`: `data` is the title, agent ID or `provider/model` respectively. `archive` and
  `restore` set the archive flag. `cancel`: `arg` is the queued inbox item ID.
- `permission`: `arg` is the request ID, `data` is `once` or `reject`. `answer`: `arg` is the form ID,
  `data` is the JSON answer object (wrap it in `{"answer":...}`). No other message grants permission.
- `tower`: open Tower at `id` on the selected server. Use a worker, an argument vector and a saved name.
  Reject an arbitrary endpoint without a matching saved name. Never pass credentials.

Inspect calls and event reads must not block work on the render thread. A transfer failure during a mutation
has an unknown result. Inform the player. Never resubmit the same action automatically.
