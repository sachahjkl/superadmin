# Browser

Keep a single game, including collision, the directory, settings, menus and training. The browser
owns the tab, pointer lock, keyboard focus, touch event order and credentials. Only the game knows
when play can resume after a menu closes. Never fire a tool from a click that locks the pointer.
If the browser releases the pointer, stop movement and let the player reopen Settings.
Auto selects Touch for a coarse primary pointer. An explicit choice must survive an office change.

Drive one game frame from a browser callback. A synchronous desktop loop blocks input and prevents
the browser from presenting the scene. The native background threads prepare floors, reconcile
OpenCode events and index menus. Keep the network worker separate and bound its packet queue.
A service password belongs to that worker alone after launch. A hosted page has its own access
control, independent of the selected OpenCode account.

Offer one speech request per click in message, note and initial task editors. Warn about provider processing.
The host can allow the microphone for its own origin. If browser support or permission is missing, keep typing available.
Wait for a final transcript and a clean end. Cancel on edits, focus loss, page exit or target change.
Check the editor and execution again before appending. Keep a disconnected draft available for copying only.
Speech never submits a form or answers a permission request.

## Audio

Open the 48 kHz context on a launch gesture. If the browser cannot start a stereo worklet,
keep the office silent. The mixer thread fills the same queue as on native devices.
Only the worklet consumes it. An empty queue gives silence, even during mixer startup.

Keep the queue in static WebAssembly memory. The worklet can outlive the mixer and the game.
Memory growth preserves the shared bytes covered by the original view. Close the context before
releasing the game so that only one worklet can advance the read position.

## Storage

Take an exclusive Web Lock before reading either database from the origin's IndexedDB.
If another tab owns the lock or storage fails, warn the player and keep changes in memory.
Persist room assignments, pins, settings, floor changes and recent server addresses.
Never persist passwords, form answers or live transcripts.

Load both images before starting the game. Each database worker owns its SQLite connection.
Publish a complete image after a successful mutation. A newer image can replace a pending image
of the same database. Serialize IndexedDB transactions and wait for completion before releasing
the lock. Drain pending images after the workers stop because their notifications can arrive late.
This avoids a filesystem scan and lets the workers exit without waiting for the browser thread.

## Browser mailbox

Each page owns its workers. The connection worker writes a complete packet into one
bounded slot in shared memory. Encode text in private memory first. Chromium rejects a shared
destination for `TextEncoder.encodeInto`. Copy the bytes and lengths before publishing the packet.
A native worker copies the packet and releases the slot. The connection worker can wait for room
without blocking a frame. This bounds the number of pending packets on the interface thread.
Only the connection worker sees the service password after launch. A command keeps
its epoch and serial across the worker boundary. The receiver checks both again.

Use the browser's animation callback as the clock. Frame limits skip scheduled
draws. A busy wait in a frame delays input, networking and the next paint.
An interrupted launch has no active controls. A normal exit drains the saved
office changes and releases the storage lock before a new launch.

## Launch

Use the office panorama from [Layout](layout.md) at launch. Keep controls sharp over the blurred office.

Keep a list of server origins on this device. Move an origin to the front only when the first inventory
succeeds. The launch form can offer it before the office opens. An IndexedDB transaction changes the
whole list so an older tab cannot put a forgotten address back when it saves office data.
Changing the address always clears the password. Never use a website login for an OpenCode server.
Keep the training button separate from the server form. Do not send a server request on page load.

Provide an explicit launch screen. It offers an offline training office and a direct connection
to the player's OpenCode server. The game host only serves static assets. It must send the isolation
headers needed by WebAssembly workers. A same-origin password challenge protects all assets,
including the game data. Do not proxy arbitrary service URLs through the host.
