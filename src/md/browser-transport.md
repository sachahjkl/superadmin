# Browser transport

The browser worker owns the OpenCode connection. The Wasm office keeps session, turn and review
identity through the existing [packet boundary](transport.md). The host passes the selected origin
and password to the worker in memory. It never gives the password to Wasm.

Use streaming Fetch for the V2 event feed. EventSource cannot attach the OpenCode Basic authorization
header or control redirects. Requests go directly to the selected origin. They need the service's
CORS approval. The game host does not proxy them and never receives the password. Keep the browser's
standard TLS and mixed content checks. Accept HTTP and HTTPS server addresses, including Tailscale names.
If the browser blocks HTTP from a secure page, offer the server's HTTPS address in the connection error.

Open the event feed before inventory. Publish events while staging the pages. Resolve active and
request owners missing from the pages before publishing ready. An event gap invalidates the epoch
and aborts its requests. Reconnect for a fresh observation. Do not reuse commands across epochs.

A refusal on the stream or a required inventory read ends automatic retries. Forget the credential.
Before the first successful inventory, reopen the sign-in form with the address and an empty password.
Keep the same worker so that a new sign-in advances the epoch of the existing mailbox. After a successful
inventory, preserve the offline office and any open draft if a reconnect fails authentication. The player
can copy the draft before leaving. A missing optional room registry does not prevent sign-in.

Use a bounded command queue and one request at a time. Admit each command serial once. Give each
prompt its own message ID. If Fetch loses a mutation response, report an unknown outcome. Never
resubmit that mutation. The WASM office validates the turn before sending the command. V2 interrupt
accepts a session ID and has no turn precondition.

A stop aborts the stream and pending requests, discards queued commands and releases the
connection state. The host clears its view at stop because the worker sends no final packet.
A later start in the same worker gets a newer epoch. If the host replaces the worker, it also
replaces or resets the native mailbox. Only session assets use transferable binary data.
Tower remains a desktop operation.
