# Superadmin

Run your OpenCode sessions from a first-person office. Visit employees, assign work and jump to requests that need you.

## Install a private build

Connect to Tailscale. Open the [download directory](https://workhorse.panthera-python.ts.net/superadmin-updates/).
The `build` field in [latest.json](https://workhorse.panthera-python.ts.net/superadmin-updates/latest.json) identifies the current directory.

- **Android 9 or later:** Open `Superadmin.apk`. To keep your saved servers, install it over the previous release.
  When the launcher offers **Update**, tap it. If Android asks for permission, allow Superadmin to install apps.
  Review the system prompt and confirm the installation.
- **Linux x86-64:** Install `superadmin-linux-x86_64` as `~/.local/bin/superadmin` with mode `0755`.
  Keep the directory writable only by your user. Install `curl`, the X11 and Wayland client libraries and an OpenGL driver.
  A live launch checks for a signed update in the background. Restart the game to use the new build.
  Run `superadmin --update` to check now. Nix installations use the Nix package manager instead.
- **Apple silicon, macOS 14 or later:** Open `Superadmin-macos-arm64.zip`. Move **Superadmin** to **Applications**.
  The app has an ad hoc signature and no Apple notarization. If macOS blocks the first launch, verify the download first.
  Use **System Settings → Privacy & Security → Open Anyway** for this app. Sparkle checks for updates during live play.
- **Browser:** Open [Superadmin](https://superadmin.sacha.house) and sign in to the site.
  To connect to workhorse, allow local network access and enter `https://workhorse.panthera-python.ts.net:9443`.
  Reload the page to use a new deployment.

The clients need no GitHub token. If workhorse is offline, you can still open the training office.

## Start in training

On Linux, run `superadmin --training`. For a [local build](#build-and-run), use `./build/superadmin` in place of `superadmin`.
On Mac, choose **Training**. On Android or in a browser, choose **Training office**.
Training uses simulated sessions and never connects to OpenCode.

Open **Dispatch** and select **Needs you**. Choose **Visit** to go to a desk or **Inspect** to work from anywhere.
Each project has a department. Each primary session has a room, and child sessions share its suite.
The floor number and door letter identify the room.

## Connect to OpenCode V2

Start OpenCode on the machine that runs your projects. Check the **Live** indicator before you send work.

- **Linux:** Run `superadmin` for the local server. For a remote server, use an origin without a path or credentials.
  For example, if both machines use Tailscale, run `superadmin --url=http://workhorse:4096`.
  Supply the password separately through `OPENCODE_SERVER_PASSWORD`.
- **Mac:** Open **Superadmin**. Select a recent address or enter the server address.
  Enter the password and choose **Connect**. The launcher saves the address after a successful connection.
  Use **Forget** to remove it. Enter the password each time.
- **Android:** Choose **Connect to OpenCode**. Enter the origin and password. Clear **Remember password** on a shared device.
  After the first successful connection, **Recent servers** lists every saved address, with the most recent first.
  Tap a server to reconnect. Use **Edit** to change it or **Forget** to remove it.
  Android protects saved passwords with a Keystore key. If you clear **Remember password**, Android saves only the address.
- **Browser:** Choose **Connect to OpenCode**. Enter the server address or select it under **Recent servers**.
  The launcher fills in the last successful address. Choose **Forget** to remove an address from the list.
  Enter the OpenCode password each time. The page login is separate. See [browser requirements](#browser).

**Protect the server.** Require a password before allowing LAN access. Plain HTTP exposes credentials on an unencrypted network.
Use HTTPS or an encrypted private connection. Limit access to trusted devices.

### Optional integrations

- **Tower on Linux:** Save a server in Tower. Run `superadmin --server="Office"` with your saved name in place of `Office`.
  Unlock the keyring to use the saved password. Add `--session=ID` to visit a specific session.
  For **Open Tower**, put `tower` on your PATH and use a local or Tower-saved server.
  To start from Tower, put `superadmin` on your PATH. Select a V2 session and choose **Open in Superadmin** in the command palette.
- **Shared room numbers:** By default, each device keeps its own assignments.
  On the server, add the absolute path of the [plugin directory](plugin/README.md) to `plugins` in the global OpenCode configuration.
  Restart OpenCode. In **Dispatch → Floor map**, select **Sync**. The plugin shares addresses. Pins and furniture stay local.

## Work with a live session

**Live actions change OpenCode.** Check the server in Dispatch and the session title in the inspector.

| Inspector tab | What you can do |
| --- | --- |
| Conversation | Read replies. **Queue** sends work after the current task. **Steer** adds instructions before the next model call. |
| Changes | Review the session's file changes. |
| Requests | Read the full request. Choose **Allow once** or **Reject**, or complete the requested form. |
| Inbox | Review pending messages or cancel a queued item. |
| Session | Rename, change agent or model, hire a child, copy, interrupt, archive or restore the session. |

Use **Hire** in Dispatch to create a session. Enter an absolute project directory on the server.
At a desk, the in tray opens a queue draft. The copier asks for confirmation before it forks a session.
On touch screens, **Done** keeps a draft. Use **Queue** or **Steer** to send it.

Two tools can act immediately:

- **Hands:** Press R or tap the note icon to prepare a note. With hands equipped, strike a nearby employee or tap Deliver.
  This sends the note as a steer. Press Delete to discard a prepared note on desktop.
- **Service pistol:** Hold the right mouse button or the left sights button over a running employee.
  When locked, left-click or tap Fire to interrupt that execution. Release aim to change targets.
  An interrupt keeps session history and queued input. An unaimed shot only affects the office.

## Controls

| Action | Keyboard and mouse | Touch |
| --- | --- | --- |
| Move and look | WASD and mouse. Hold Shift to run. | Drag the lower-left stick. Push farther to run. Drag open space to look. |
| Jump, crouch, fly through walls | Space, Ctrl, V | Jump, Crouch, Noclip |
| Switch first and third person | F5 | Camera |
| Use an object or inspect a session | E to use, T to inspect | Use or Inspect |
| Dispatch, next request, return | Tab, F, Backspace or Mouse 4 | Dispatch, Attention, Back |
| Check the time | Hold C. | Hold the watch. |
| Choose equipment | Q, number keys 1–7 or wheel | Tools |
| Visit the executive office | F6 | Dispatch → Places → Executive office |
| Sit on a chair or stand up | E to sit. Move to stand. | Tap Sit. Move to stand. |
| Lift a chair or another object, then release it | G, then G again | Pick up, then Drop |
| Rotate or throw a load | Hold E and move the mouse. Right-click to throw. | Drag Rotate or tap Throw. |
| Settings and help | Esc and F1 | Settings → Help |

In Dispatch, press / to search. Select a row with the arrow keys. Press Enter to visit or Space to inspect.
Use Shift + 1–9 to pin a session. During play, use Alt + 1–9 to visit it. On touch, use **Set a pin**.

## Around the office

- **Executive office:** Sit on the throne.
  The 15 screens show requests first, then running work and available employees. Aim at a screen and press E or tap Inspect.
  Change pages with Page Up and Page Down or the desk buttons. Press F6 to return to the atrium.
- **Coffee:** Equip the mug. Look away from employees and left-click or tap the mug for a sprint boost.
  Aim away from monitors and in trays too. They also target sessions.
  Offer coffee to a nearby idle employee to open a Steer draft. Only **Send steer** submits it.
  If you jump with a full mug, coffee can splash out. Stains fade as they dry.
- **Rubber stamp:** Right-click or tap Mode to switch between ACCEPTÉ and REFUSÉ. Left-click or tap the stamp to leave a mark.
  Press X or tap Remove to remove a placed prop. Neither ink answers a permission request.
- **Defibrillator:** Approach a fallen robot. Press E or tap Revive. This repairs the robot without changing its OpenCode execution.
  If something blocks the assigned chair, move it away. The chair returns when the space is clear.
- **Grumbo:** Follow the facilities goblin on his rounds. Use the interaction button to tease him or help him up.
  Coffee speeds up his errands. Grumbo has no OpenCode session.

## Diagnostics and graphics

On Linux, run `superadmin --check-service` with the same server options to check session, running and attention counts.
If sign-in fails, check the address and password. If only shared addresses fail, check the plugin.
If Tailscale cannot resolve a short name, use the full Tailscale name or the server's Tailscale IP address.
Keep the port number. On Android, a new address needs a separate sign-in.
If a connection drops during an action, reopen the session and check its state before repeating the action.

In **Settings**, choose **Auto**, **Desktop** or **Touch** for the controls.
Auto uses touch on Android and a mouse on Linux. In the browser, Auto follows the primary pointer.
In **Settings → Graphics**, choose **Economy**, **Balanced** or **High**.
If movement stutters, lower the render scale or disable shadows and ambient occlusion.
Set a frame limit to reduce GPU use. On Linux, use `--no-audio` to start without an audio device.

## Build and run

Use x86-64 Linux with Nix flakes enabled. Start each block in a fresh shell at the repository root.
The artwork includes private photographs. Accept this flake's settings to disable automatic cache uploads.

### Linux (Wayland or X11)

```sh
nix develop --accept-flake-config
./build.sh
./build/superadmin --training
```

### Android

Connect an authorized Android 9 or newer device or emulator. The default development APK includes ARM64 and x86-64.

```sh
nix develop --accept-flake-config .#android
./build.sh android
adb install -r build/superadmin.apk
```

Open **Superadmin** on the device. The development build uses a local test key.
The separate `nix build --accept-flake-config .#apk` output is unsigned.

### Browser

```sh
nix develop --accept-flake-config .#web
./build.sh web
```

Serve `build/web/` as a static site over HTTPS. Set these response headers:

```http
Cross-Origin-Opener-Policy: same-origin
Cross-Origin-Embedder-Policy: require-corp
```

Open the site in a browser with WebGL 2, workers and shared WebAssembly memory.
Opening the HTML file directly cannot provide isolation. For live play, allow the game's origin in OpenCode's CORS settings.
The browser connects directly to OpenCode. If HTTPS blocks an HTTP server as mixed content, use the server's HTTPS origin.

### Private releases

Push to `master` to build all three downloads. GitHub stores unsigned Android packages and native desktop builds.
The workhorse service checks the repository, current commit, workflow result and artifact digests.
It signs the APK, the Linux update manifest and the Mac update archive locally.
See [private updates](src/md/updates.md) for the trust boundary and file names.

Use `./build/admintool portable` in `nix develop .#desktop` for a debug build with embedded artwork.
The CI release uses the target system compiler. The Apple silicon runner also verifies the application signature.
Keep the signing files outside the checkout and all Nix inputs. Never upload local build directories.

### Contribute

Read the [contributor rules](AGENTS.md) and [design notes](src/md/README.md).
In the Linux development shell, run `./build/admintool test` for fast tests and `./build/admintool check` before delivery.
Use isolated headless displays for graphics checks. Test live changes only against an isolated server with synthetic sessions.
