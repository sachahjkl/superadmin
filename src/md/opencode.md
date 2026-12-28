# OpenCode

Use the V2 HTTP API and server-sent events. Treat the server as authoritative. Keep the render thread free of
network calls. After a stream gap, invalidate targets, subscribe again and reconcile the inventory, running
set and open requests. An absent connection is not an idle server. Deduplicate observations and retire stale
responses. A slow or offline server must leave the room navigable.

Use stable server and session identity throughout. Addresses and pins are office data. Do not change a session's
metadata or edit OpenCode's database. Keep credentials out of arguments, logs, screenshots and saved office data.
Use the existing plugin host for shared addresses. Local installations can keep their own building.

Steering sends an instruction before the next model call. Queuing waits for the current work to finish.
An interrupt stops the targeted execution and leaves its history and working files alone. V2 accepts a session
ID without a turn ID. Invalidate an observed change of execution before sending. Never replay an interrupt.
Ask for an explicit decision on the full permission request. Do not turn game mechanics into blanket permission.
Keep the review of forms and permission details separate from aiming. Return a clear outcome to the player.

Test with generated people and isolated OpenCode services. A training office must identify itself and must never
send its actions to live sessions. The live game must not create training records on any server.
