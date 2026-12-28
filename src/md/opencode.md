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
Bind a decision to the exact request the player reviewed. Check it again when the network worker takes it.
If the server refuses a decision, leave the pending request available for review. Never resend it automatically.
Keep an aimed execution locked until the player releases aim. An unrelated error cannot choose a new target.
Clear prepared notes and invalidate open delivery drafts on a change of connection.

The inspector follows the server title until the player edits it. Keep a local edit across remote renames.
When the server reports the draft title, follow later renames again. Opening the Android editor does not
count as an edit. If the player returns the original text, keep the current inspector value.

History and streamed events can describe the same reply in either order. Identify the reply by its server ID.
Show its text once. An earlier history read must not erase a later update. Bound the text kept per session.

Test with generated people and isolated OpenCode services. A training office must identify itself and must never
send its actions to live sessions. The live game must not create training records on any server.

Interactive training follows wall time. The automated workday advances training time explicitly through the
same worker queue as its actions. One second after the note lets the employee read it. Keep training time
fixed during the repair so slow rendering cannot finish the execution before the player interrupts it.
The worker still processes actions immediately. Physics and the scenario deadlines keep their own clocks.

When OpenCode requests a form, keep the types and bounds of its fields. A hidden answer cannot authorize
another action. Validate visible fields before sending them. Read decimal answers with the same decimal
point on every platform. Reject partial numbers and values outside the range of a double.
Always show the destination of an external form.
An external form needs the player's explicit action. Do not fetch it in the background. Keep the session open
while the player reviews it. Report a failed command with an actionable explanation instead of the HTTP code alone.

The total token count measures the lifetime of a session. The context window measures the current conversation.
Show the two separately. Request window use only from the inspector. Use the server's measured value and limit,
with no request for prompt text. A server that has no measurement cannot supply a percentage.
Give every submitted task a unique message ID. Keep that ID with the single HTTP request. Never retry a mutation
after a time limit or a connection loss, even when the server supports duplicate detection.
