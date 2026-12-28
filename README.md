# Superadmin

Run your OpenCode sessions from a first-person office. Visit employees, assign work and jump to requests that need you.

## Try Superadmin

On x86-64 Linux with Nix flakes enabled, run the training office from the public repository:

```sh
nix run --accept-flake-config github:sachahjkl/superadmin -- --training
```

You can also [build from source](#build-and-run) or download a [GitHub Actions artifact](https://github.com/sachahjkl/superadmin/actions/workflows/build.yml).
Sign in to GitHub to download an artifact. The Android artifact is unsigned.
If you already use the signed Android app, install updates from the same channel to keep your saved servers.

## Signed downloads

If you have access to the owner's Tailscale network, open the [download directory](https://workhorse.panthera-python.ts.net/superadmin-updates/).
The `build` field in [latest.json](https://workhorse.panthera-python.ts.net/superadmin-updates/latest.json) identifies the current directory.

- **Android 9 or later:** Open `Superadmin.apk`. To keep your saved servers, install it over the previous release.
  When the launcher offers **Update**, tap it. If Android asks for permission, allow Superadmin to install apps.
  Review the system prompt and confirm the installation.
- **Linux x86-64:** Install `superadmin-linux-x86_64` as `~/.local/bin/superadmin` with mode `0755`.
  Keep the directory writable only by your user. Install `curl`, the X11 and Wayland client libraries and an OpenGL driver.
  A live launch checks for a signed update in the background. Restart the game to use the new build.
  Run `superadmin --update` to check now. On NixOS, use the [portable launcher](#nixos-launcher-for-the-portable-download).
- **Apple silicon, macOS 14 or later:** Open `Superadmin-macos-arm64.zip`. Move **Superadmin** to **Applications**.
  The app has an ad hoc signature and no Apple notarization. If macOS blocks the first launch, verify the download first.
  Use **System Settings → Privacy & Security → Open Anyway** for this app. Sparkle checks for updates during live play.

The clients need no GitHub token. If workhorse is offline, you can still open the training office.

## Hosted office

Open [Superadmin](https://superadmin.sacha.house) and sign in with the site password.
Training needs only this password. A live connection to workhorse also needs Tailscale and the OpenCode password.
Allow local network access and enter `https://workhorse.panthera-python.ts.net:9443`.
Reload the page to use a new deployment.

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

### Dictate a draft

Open a message, a note or the first task for a new session. Select **Dictate**.
If prompted, allow speech and microphone access. Speak, then select **Stop** or finish in the system recognizer.
Review the draft before sending it. **Cancel** discards the recording. Dictation never submits a request.

- **Android and browser:** Open the text editor first. The speech provider can process your audio. Keep secrets out of recordings.
- **Mac:** Use a language that supports on-device speech recognition.
- **Linux:** The Nix package and launcher include PipeWire, Whisper and a multilingual model.
  For a standalone download, install `pw-record` and `whisper-cli`. Set `SUPERADMIN_WHISPER_MODEL` to a local multilingual model file.

## Controls

| Action | Keyboard and mouse | Touch |
| --- | --- | --- |
| Move and look | WASD and mouse. Hold Shift to run. | Drag the lower-left stick. Push farther to run. Drag open space to look. |
| Jump, crouch, fly through walls | Space, Ctrl, V | Jump, Crouch, Noclip |
| Switch first and third person | F5 | Camera |
| Use an object or inspect a session | E to use, T to inspect | Tap the action label or the Use or Inspect icon. |
| Dispatch, next request, return | Tab, F, Backspace or Mouse 4 | Dispatch, Attention, Back |
| Check the time | Hold C. | Hold the watch. |
| Choose equipment | Q, number keys 1–9 or wheel | Tools |
| Visit the executive office | F6 | Dispatch → Places → Executive office |
| Sit on a chair or stand up | E to sit. Move to stand. | Tap Sit. Move to stand. |
| Lift a chair or another object, then release it | G, then G again | Pick up, then Drop |
| Rotate or throw a load | Hold E and move the mouse. Right-click to throw. | Drag Rotate or tap Throw. |
| Settings and help | Esc and F1 | Settings → Help |

In Dispatch, press / to search. Select a row with the arrow keys. Press Enter to visit or Space to inspect.
Use Shift + 1–9 to pin a session. During play, use Alt + 1–9 to visit it. On touch, use **Set a pin**.

## Around the office

### Travel and the executive office

- **Passenger lift:** Press **Call**. Walk fully inside and clear the threshold.
  Select an occupied floor with **−** or **+**, then press **Go**. Use **Open** to reopen the doors.
  Press the burgundy **Executive office** button inside the car to ride upstairs.
  The crown outside the lift takes the express route.
- **Express doors:** Equip the label maker. Right-click or tap **Destination** and select a session.
  Face a clear wall. Left-click or tap **Fit**. Use the handle, wait for the panels to fold, then walk through.
  If you opened the door at the threshold, step back first. Use the handle again to close it.
- **Executive office:** Sit on the throne. The 15 screens show requests first, followed by active work and available employees.
  Aim at a screen and press E or tap **Inspect**. Use Page Up and Page Down or the desk buttons to change pages.
- **Screens and seat:** While seated, press M or tap **Arrange**. Use **Raise** and **Lower** or the arrow keys to adjust the seat.
  Select a screen. Select another to swap their feeds, or use the controls to move the arm.
  **Read** zooms in. Tap or click the picture to return. **Return** retracts that arm. **Done** closes the controls.
  The office saves the arrangement and seat height.
- **Gallery:** Enter the trophy room through the gilt doorway. The grandfather clock hides a second passage.
  Use the winding key to open it. Inside the bunker, use **Exit** to reopen it.

### Equipment and employees

- **Employees:** Inspect a session at its desk or follow its employee into the aisle. Walking does not change the session.
- **Desks:** Watch the employee type on a mechanical AZERTY keyboard. Each desk has a matching mouse and stitched mat.
  Look for French posters on Bézier curves, Hilbert curves, syntax trees and shortest paths. Larger offices have all four.
- **Pump shotgun (8):** Fire a spread of pellets. Hold aim for a narrower spread.
- **Impulse cannon (9):** Fire to charge a pressure wave. The wave pushes people and furniture.
  Both weapons affect only the office. Only the aimed service pistol can interrupt an execution.
- **Hit markers:** Four white strokes flash around the sight when a blow, shot or pressure wave hits someone.
  Orange marks a head hit. Check the session in Dispatch to confirm an interruption.
- **Coffee:** Equip the mug. Look away from employees and left-click or tap the mug for a sprint boost.
  Aim away from monitors and in trays too. They also target sessions.
  Offer coffee to a nearby idle employee to open a Steer draft. Only **Send steer** submits it.
  Walk to keep the coffee in the mug. Sprint, jump or turn sharply to spill it.
  Use the winch to tilt a desk mug. Coffee pours over the low side. The level stays lower when you turn it upright.
  Splashes leave temporary puddles on desks and floors. Coffee runs down walls.
- **Rubber stamp:** Right-click or tap Mode to switch between ACCEPTÉ and REFUSÉ. Left-click or tap the stamp to leave a mark.
  Press X or tap Remove to remove a placed prop. Neither ink answers a permission request.
- **Defibrillator:** Release the fallen employee. Press E or tap **Revive**. Step back to give them room.
  The employee pushes up from the floor or chair and walks back to work. Clear any obstacles around the assigned chair.
  After an ordinary fall, employees can get up on their own. After an interruption, they wait for help or new work.
  Reviving an employee leaves the OpenCode execution unchanged.
- **Grumbo:** Follow the facilities goblin on his rounds. Use the interaction button to tease him or help him up.
  Coffee speeds up his errands. Grumbo has no OpenCode session.

The safety sign at HR counts full days since the last incident in this building. Training starts with a sample count.

## Diagnostics, graphics and sound

On Linux, run `superadmin --check-service` with the same server options to check session, running and attention counts.
If sign-in fails, check the address and password. If only shared addresses fail, check the plugin.
If Tailscale cannot resolve a short name, use the full Tailscale name or the server's Tailscale IP address.
Keep the port number. On Android, a new address needs a separate sign-in.
If a connection drops during an action, reopen the session and check its state before repeating the action.

In **Settings**, choose **Auto**, **Desktop** or **Touch** for the controls.
Auto uses touch on Android and a mouse on Linux. In the browser, Auto follows the primary pointer.
In **Settings → Graphics**, choose **Economy**, **Balanced** or **High**.
If movement stutters, lower the render scale or disable shadows and ambient occlusion.
Set a frame limit to reduce GPU use.

In **Graphics → LCD settings**, adjust **Chromatic aberration** and **Image vibration** separately.
Disable either effect or set its strength to zero. These controls affect the screens inside the office.

In **Controls → Audio mixer**, adjust the master volume, effects, ambience, radio and alerts.
**Reset mix** restores the four channel levels and keeps your master volume.
On Linux, use `--no-audio` to start without an audio device.

## Build and run

Use x86-64 Linux with Nix flakes enabled. Start each block in a fresh shell at the repository root.
The flake offers the [Froment binary cache](https://cache.froment.software) for downloads.
Only builders with an upload service publish their outputs. Keep credentials and original photographs outside the checkout.

### Linux (Wayland or X11)

```sh
nix develop --accept-flake-config
./build.sh
./build/superadmin --training
```

### NixOS launcher for the portable download

Enable `programs.nix-ld.enable` on the host. From the repository root, install the signed download and the launcher:

```sh
install -Dm700 ~/Downloads/superadmin-linux-x86_64 ~/.local/bin/superadmin-linux-x86_64
nix profile add --accept-flake-config .#launcher
superadmin --version
```

The launcher supplies the runtime libraries and speech tools. The portable game updates its own file on the next live launch.
If you install the full `.#superadmin` package instead, update it through Nix.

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

### Signed updates

GitHub Actions builds all three downloads on pushes to `master` and on pull requests.
The workhorse service signs only successful pushes to the current `master` commit of `sachahjkl/superadmin`.
It checks the repository ID, workflow, commit and artifact digests.
It signs the APK, the shared update manifest and the Mac update archive locally.
See [signed updates](src/md/updates.md) for the checks and file names.

Use `./build/admintool portable` in `nix develop --accept-flake-config .#desktop` for a debug build with embedded assets.
The CI release uses the target system compiler. The Apple silicon runner also verifies the application signature.
Keep the signing files outside the checkout and all Nix inputs. Never upload local build directories.

### Contribute

Read the [contributor rules](AGENTS.md) and [design notes](src/md/README.md).
In the Linux development shell, run `./build/admintool test` for fast tests and `./build/admintool check` before delivery.
The checks include a workday and 124 training views. Use isolated headless displays for graphics checks.
Test live changes only against an isolated server with synthetic sessions.
