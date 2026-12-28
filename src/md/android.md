# Android

The phone runs the same game, physics and office projection as the desktop. Keep the service on its host.
Offer training and a direct connection when the player opens the app. Training never opens a connection.
Give the app its own address book, pins, furniture and graphics preferences in private storage.
The optional shared room registry supplies the same room numbers on both devices.
Resolve the private directory that Android supplies before appending the office paths. On some devices,
`/data/user/0` links to `/data/data`. SQLite must still reject links inside the private directory.

Use the native activity and OpenGL ES 3.0. Keep one set of shaders. Adapt the GLSL version and precision
to the context. Keep text and controls at display resolution when the player reduces the 3D resolution.
Bound resident geometry on phones. A low preset must still show shadowing at the feet of furniture.
Build for ARM64 phones and x86-64 emulators. Use the same pinned raylib and Jolt sources on both.
Ship only game assets and code. Exclude keys, server details and original photos. Include only the
isolated hand cutouts described in [Scene](scene.md).
Leave debug symbols in development builds. A release needs only the public Android entry points.
Use one package name and signing key for both ABIs. Increase the version code for a distributed
update so Android keeps the same private data and Keystore entry.

The left thumb moves the player. A drag on open space turns the camera. Buttons track distinct fingers,
so the player can walk, aim and use an item together. Lifting a finger ends its action. Changing pages or
losing focus clears active touches. Suppress input until the player lifts the fingers that opened a menu.
Adapt the visible controls to the tool. A separate tap must trigger a shot. A look gesture cannot fire.
In Desktop play, capture the external mouse for relative motion. Release it for menus and when focus leaves
the game. Keep mouse events separate from raylib's touch emulation so that a finger drag can only turn
the camera. Discard button transitions on capture changes. In menus, route a primary click through the
same gesture handler as a tap. Keep Android Back available in both layouts.
One press of F5 or F6 must switch the camera or destination once. Raylib stores translated keys
above Android's raw key range. Preserve the previous state for the whole translated range.

Use the system editor for text, including composed characters. The editor only returns the draft.
Only the player can send it. Support a touch route to every session operation.
Offer dictation only for messages, notes and initial tasks. Warn that the speech provider can process audio.
Each tap starts one external recognition activity. The office never opens the microphone or passes draft text.
Android delivers the result before resume. Wait for the original editor to resume and check its session and execution.
Append one successful result within the byte limit. Keep the original text if recognition fails or the player edits it.
Bind a note to the employee under the crosshair when the player presses the control. If that target changes
before release, cancel the delivery. Keep drafts when the player looks at another request or backs out of
a session operation. An edit belongs to one field and one version of a request. Refuse overlong input
without silently removing text. Keep credentials and drafts out of saved Android state. If Android recreates
the game without the original process, return to the launcher. Never silently change servers or enter training.

The editor and the game have separate windows. Request immersive mode on each window before it takes focus.
Use the window controller. The view has no controller until it attaches. Late requests can leave
system buttons over the touch controls when the activity starts.
On Android 11 and later, hide the keyboard before closing the editor. If the editor gives up focus first,
Android can leave visible navigation buttons over the game even when it reports that the bar is hidden.
Keep dismissal asynchronous. Bound the wait in case the input method stops sending updates.
Only the game draws behind the system bars.

The current Formula compiler cannot target Android. Use Android's HTTP and JSON libraries on workers.
Reuse the [packet boundary](transport.md) and the C++ projection that owns session identity, form review
and decisions. Use one reader for the event stream and one serial worker for commands.
During the inventory, let up to six workers read the loaded locations. Bind each command to the
current connection epoch. Invalidate commands across disconnects. Never retry a write.
Give each HTTP call one owner for teardown. Under the state lock, remove the call on completion
or take all remaining calls when the epoch ends. This keeps cancellation away from the next epoch.
Only the worker that removed a call can disconnect it. Release the lock first because socket cleanup can block.
Send authentication only to the selected origin. Disable redirects. Accept HTTP and HTTPS, including
single-label Tailscale names. The player chooses the network that protects HTTP traffic.
Keep credentials outside the scene. Distinguish a name lookup failure from a rejected password without showing raw network errors.
The desktop Tower launcher has no counterpart on Android.
Wait for the game window before connecting. A rejection can arrive before Android creates the surface.
If the server refuses a reconnect during text entry, show the recoverable draft before returning to sign-in.

## Saved servers

Show every saved server, most recent first. Normalize the address once. A shortcut belongs to
one origin, including its scheme and port. Editing the address must never move a password to
another origin. Keep a failed attempt from replacing a working password. Let the player forget
a server or elect not to save its password.

Save the server when both the event stream and the first required inventory reads succeed.
Some services accept the stream but refuse access to the projects. Preserve the previous sign-in
until this check succeeds. Encrypt credentials with an Android Keystore key.
Bind each encrypted record to its origin. Store it
only in the private directory that Android excludes from backup. Perform all storage and key
operations on a serial worker. If a key is unavailable, keep the address and ask for the password.
A temporary encryption failure must leave the previous record intact. Only an explicit opt-out
or removal can discard a saved password without a working replacement.
Never pass a password through an intent, a log, the scene or Android's saved activity state.

A failed sign-in is an action for the player. Stop retrying the same rejected credentials.
Keep the address visible and explain how to change the password. Switching to training must
stop both network workers, even when the previous connection never came online.
Show the training shortcut only when it can be used. Require a complete tap inside its bounds.
