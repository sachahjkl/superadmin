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
  The bar shows the size received, total size and percentage. Tap **Cancel update** to stop the download.
  If the download or verification fails, tap **Retry update**.
  After verification, review the system prompt and confirm the installation.
- **Linux x86-64:** Install `superadmin-linux-x86_64` as `~/.local/bin/superadmin` with mode `0755`.
  Keep the directory writable only by your user. Install `curl`, the X11 and Wayland client libraries and an OpenGL driver.
  A live launch checks for a signed update in the background. You can follow the download while playing or using a menu.
  When **Update ready** appears, restart the game to use the new build.
  Run `superadmin --update` to check now. On NixOS, use the [portable launcher](#nixos-launcher-for-the-portable-download).
- **Apple silicon, macOS 14 or later:** Open `Superadmin-macos-arm64.zip`. Move **Superadmin** to **Applications**.
  The app has an ad hoc signature and no Apple notarization. If macOS blocks the first launch, verify the download first.
  Use **System Settings → Privacy & Security → Open Anyway** for this app. Sparkle checks for updates during live play.

The clients need no GitHub token. If workhorse is offline, you can still open the training office.

### Verify a download

From version 0.2.0, each numbered directory contains a Minisign 2 signature for each download, `CHANGELOG.md` and `latest.json`.
Get the matching `.minisig2` file. Keep both files together with their original names.
Use a trusted checkout of Superadmin on Linux. For example, to check the APK:

```sh
nix develop --accept-flake-config
./build.sh verify ~/Downloads/Superadmin.apk
```

The tool uses the [public key](minisign2.pub) embedded at build time. It needs no network access to verify a file.
Check the printed filename, version, build and platform against the release you chose.
If verification fails or the details differ, discard the download.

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

Check the server in Dispatch and the session title in the inspector before you act.
If the execution changes, review the new state. Choose **Use current execution** to keep editing the draft.
If the folder changes, reopen the session.
In **Live**, sending work, answering requests, managing sessions and interrupting execution act on OpenCode.
Moving furniture or people, racing, using office toys and running lab experiments only affect the office.

| Inspector tab | What you can do |
| --- | --- |
| Conversation | Read replies. **Queue** sends work after the current task. **Steer** adds instructions before the next model call. |
| Changes | Review the session's file changes. |
| Requests | Read the full request. Choose **Allow once** or **Reject**, or complete the requested form. |
| Inbox | Review pending messages or cancel a queued item. |
| Session | Rename, change agent or model, hire a child, copy, compare forks, interrupt, archive or restore the session. |

Use **Hire** in Dispatch to create a session. Enter an absolute project directory on the server.
At a desk, the in tray opens a draft. Select **Queue task** to send it.
On touch screens, **Done** keeps the draft. Select the send button when the text is ready.

Two tools can act immediately:

- **Hands:** Press R or tap the note icon. Write a note and select **Prepare note**.
  With **Hands** equipped, strike a nearby employee or tap **Deliver** to send the note as a steer.
  Press Delete to discard a prepared note. With **Hands** equipped, you can also press D-pad down.
- **Service pistol:** Aim at an employee with a running session. Wait for the lock before you fire.
  On a gamepad, hold LT and press RT. With a mouse, hold the right button and left-click.
  On a touch screen, hold the sights on the left and tap **Fire**.
  If you mix gamepad triggers with mouse or touch controls, release all controls and aim again.
  Release aim to change targets.
  An interrupt keeps session history and queued input. An unaimed shot only affects the office.

### Compare two session copies

Choose a session with at least one message. Open it in the inspector and select **Session**, then **Forks**.
At the copier, use **Copy current conversation**, then select **Compare forks**.
To make a single copy, select **Confirm copy** instead.
In the basement, follow the **FORKS** sign and use **Compare forks** on the big screen or the **COMPARE** button.
If the room shows the wrong source, select **Change source**.

1. Select **New fork A**, then **Create fork A**. Repeat with **New fork B** and **Create fork B**.
   The copies keep the source conversation. They wait for instructions.
2. Select **Write to A**, enter a prompt and select **Queue for A**. Repeat with **Write to B** and **Queue for B**.
   To compare answers to the same question, enter the same prompt in both.
3. Read each fork's latest instruction and reply side by side. The big screen shows the same comparison.
4. To compare other copies, select **Choose** under A or B. Use the office address to distinguish identical titles.

**New forks share the source folder.** Edits from either fork affect the same files.
Before you send work, check the destination folder above the two columns.
To read a long session name or path, select **Show details**. Select **Comparison** to return to the replies.
Your draft stays open.
To compare answers without changing files, ask each fork for a read-only analysis.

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
| Move and look | Use WASD to move. Move the mouse to look. Hold Shift to run. | Drag the lower-left stick. Push farther to run. Drag open space to look. |
| Jump | Space | Jump |
| Crouch | Ctrl | Crouch |
| Fly through walls | V | Noclip |
| Switch first and third person | F5 | Camera |
| Use an object | E | Tap its action label. |
| Inspect a session | T | Inspect |
| Open Dispatch | Tab | Dispatch |
| Visit the next request | F | Attention |
| Go back | Backspace or Mouse 4 | Back |
| Check the time | Hold C. | Hold the watch. |
| Open Equipment | Q | Tools |
| Switch tools | Press 1–9 for the numbered tools. Scroll to cycle through all tools. | Select a tool in Equipment. |
| Visit the executive office | F6 | Dispatch → Places → Executive office |
| Sit down or get up | Press E to sit. Press E again or jump to get up. | Tap **Sit down** or **Ride chair**. Tap **Jump** to get up. |
| Lift or drop an object | Press G to pick up. Press G again to drop. | Tap **Pick up** or **Drop**. |
| Rotate a load | Hold E and move the mouse. | Hold **Rotate** and drag. |
| Throw a load | Right-click. | Tap **Throw**. |
| Open Settings | Esc | Settings |
| Open Help | F1 | Settings → Help |

In Dispatch, press / to search. Select a row with the arrow keys. Press Enter to visit or Space to inspect.
Use Shift + 1–9 to pin a session. During play, use Alt + 1–9 to visit it. On touch, use **Set a pin**.

### Equipment wheel

1. Hold **LB** on the gamepad or **Z** on the keyboard. You can keep moving while the wheel is open.
2. With **LB** held, aim with the right stick. With **Z** held, move the mouse.
   The centre shows what the highlighted item does.
3. On the gamepad, change pages with **RB** or D-pad left or right. Centre the stick before aiming again.
   With **Z** held, scroll the mouse wheel to change pages.
4. Release **LB** or **Z** to apply the highlighted choice once.

To cancel, return to the centre, press **B** or **Escape**, or right-click.
The first page equips a tool. The next two pages place props in front of you.
The last page opens Equipment, Help or the note editor, changes your view, toggles flight or takes you to another location.
Equipping a tool never fires it or sends a note. Release the triggers before using your choice.

### Gamepad on desktop and in the browser

Connect a mapped gamepad. Release the buttons and triggers. Centre both sticks.
If you change controllers, release the controls on the new gamepad before using it.

On desktop, if the server is offline, press **A** to open the training office or **B** to quit.
In a browser, use a controller with the standard Gamepad API mapping.
Press and release a button to let the browser detect it.
On the browser launch screen, use the D-pad and **A** to choose **Training office** or **Connect to OpenCode**.
Use the keyboard for text and passwords. The gamepad works without mouse capture.
To switch to the mouse in the browser, double-click the game.

Button names follow the Xbox layout: A is the bottom button, B the right, X the left and Y the top.

| Control | Action |
| --- | --- |
| Left stick / right stick | Move / look. Click the left stick to sprint or the right stick to inspect. |
| A / B | Jump / crouch or brake. |
| X / Y | Interact / lift or drop. Hold X and move the right stick to rotate a load. |
| RT / LT | Use the primary action / aim or use the alternate action. |
| LB | Hold to open the [equipment wheel](#equipment-wheel). |
| RB | Switch label maker modes, call Grumbo at the cart, arrange the desk or open Equipment. |
| D-pad left / right | Cycle tools or adjust the distance of a load. |
| D-pad up / down | Check the watch / clear portals or remove a placed prop with the stamp. |
| View / Start | Open Dispatch / Settings. |

In menus, use the left stick or D-pad to move the outline. Press **A** to select.
In Dispatch, select a session first. Then select **Visit** or **Inspect**.
Scroll with the right stick. Use **LB** and **RB** to turn pages or adjust a slider.
Press **B** to go back or **Start** to close the menu. For the controls in play, open **Help → Gamepad and wheel**.

## Around the office

### Travel and the executive office

- **Passenger lift:** Press **Call**. Walk fully inside and clear the threshold.
  Select an occupied floor with **−** or **+**, then press **GO**. Use **OPEN** to reopen the doors.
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
- **Arrange with a gamepad:** On the throne, press RB. Use the D-pad to focus a screen.
  Press A to select it. Press A on another screen to swap feeds.
  Use the right stick to move the screen and LT or RT to adjust depth.
  Press X to read or Y to return the arm. Use the left stick to change seat height.
  Press LB or RB to change pages. View resets the desk. B goes back. Start finishes the adjustment.
- **Gallery:** Enter the trophy room through the gilt doorway. The grandfather clock hides a second passage.
  Use the winding key to open it. Inside the bunker, use **Exit** to reopen it.

### Print a pair of portals

1. Press **4** or select **Equipment → Label maker**. Press **P** or **RB**, or tap **Portals**.
2. Aim at a clear, upright wall within 38 metres. The dashed outline shows where the label fits.
3. Press **RT**, left-click or tap **A** for the cyan opening. Press **LT**, right-click or tap **B** for the amber opening.
4. Look through either opening. Walk through it to come out at the other end. You keep your speed and direction relative to the opening.

A green outline accepts either letter. A cyan or amber outline accepts only the matching letter.
A red outline marks a blocked position. A ring around a letter at the crosshair shows which end you have placed.

Print the same letter again to move that end. If the new position is blocked, the original pair stays in place.
If the exit is blocked, clear it first. To send a loose prop through, throw it. Release the winch before walking through.
Drivers, passengers and loaded carts stay together on the starting side.

To clear the pair, step out of the opening. Press **X** on the keyboard or D-pad down, or tap **Clear**.
Press **P** or **RB**, or tap **Doors** to return to express doors. The label maker remembers your selected session.
Changing tools keeps both openings. You can link the atrium to the research hall for a return trip.
When you visit another floor of offices, both labels disappear. The research hall has a separate pair of fixed openings.

### Grumbo’s cart

Look near the lift for **Grumbo's cart**, or place one from **Equipment → Office props**.
Stand behind the handle and press E or tap **Push cart**. Use W to roll forward and S to reverse.
Turn with A and D or the mouse. On touch, use the stick to roll and turn.
Hold Ctrl or **Crouch** to brake.
Press E again or tap **Let go** to release the handle.

To ask Grumbo to push the cart to the lift, aim at the cart and press B or tap **Call Grumbo**.
You can also aim at its red bell and use **Ring for Grumbo**. Ring again to cancel, or take the handle yourself.
Leave room for Grumbo to reach the handle and push.

Use **Pick up** or the **Winch** to load furniture, boxes or fallen passengers.
Fallen employees and Grumbo can ride if the deck supports them. They stay down while the cart supports them.
Roll one upright cart all the way into the lift, with every part of the load inside.
Let go before choosing a destination. Loose cargo or a blocked landing stops the ride.
Employees visiting another staff floor return to their own department when you leave that floor without them.
Moving a passenger changes neither the session’s address nor its work.

### Equipment and employees

- **Employees:** Inspect a session at its desk or follow its employee into the aisle. Walking does not change the session.
- **Balance:** With no note prepared, equip **Hands** and strike to see how employees catch their balance.
  A seated employee can brace against the chair. A standing employee can take a step if there is room.
  Give them time to recover, or land repeated slaps in quick succession to topple them.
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

### Office toys and chair racing

In **Equipment → Tools**, equip **Stapler**, **Rubber bands**, **Paper plane** or **Extinguisher**.
Left-click or tap the main tool icon to fire staples, bounce bands off walls, throw a gliding plane or spray foam.
Hold the main control for a continuous spray. Right-click or tap **Stow** to return to **Hands**.

In the basement, follow **CHAIR CIRCUIT** to the Caster Cup. Press E or tap **Ride chair** on an upright office chair.
Use W to roll forward and S to reverse. Use A and D to turn, Shift to sprint and Ctrl to brake.
On touch, steer with the stick and push farther to sprint. Hold **Crouch** to brake.
Press E or tap **Get off** to leave the chair. You can also jump off.
Cross the start line, pass the numbered gates in order and cross the line again to finish.
The timer shows your best lap. Getting off, leaving the course or teleporting cancels the lap.
If the grid is clear, use **Return chair to grid** at the **RESET** button.

### Research basement

Inside the lift, press **R&D** to ride to the basement. Use the test hall controls to run these experiments:

- **GRAVITY** cycles through Earth, lunar, zero and 1.8 g. In zero gravity, jump to rise and crouch to descend.
- **MAGNET** cycles through attraction, repulsion and off. Try it with a metal prop.
- **PORTALS** links the two fixed openings. Look through either one, walk through it or throw a loose prop through it.
  Press the button again to turn off this pair. Your [printed portals](#print-a-pair-of-portals) stay open.
- **3D PRINTER:** Use **PREV** and **NEXT** to choose a model. Clear the bed, then press **PRINT**. Press it again to cancel.
  Try the **Spring duck**, which bounces, and the **Froment cable drum**, which rolls and responds to the magnet.
  Pick up a finished print to test it or load it onto the cart to take it upstairs.

Follow **LIFT** back to the cabin. Select a staff floor and press **GO**.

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
It reads `VERSION` and `CHANGELOG.md` from that commit. It signs the three downloads, changelog and manifest with Minisign 2.
Android keeps the original installation certificate. Sparkle verifies the signed Mac archive.
The portable Linux updater requires both the Ed25519 and Minisign 2 manifest signatures.
See [signed updates](src/md/updates.md) for the checks and file names.

`VERSION` identifies the changes in the [changelog](CHANGELOG.md). The build number orders installations across releases.
To prepare a release, run `./build/admintool changelog preview`. Then run `./build/admintool changelog assemble X.Y.Z` with the new version.
This command updates both files. Use `./build/admintool changelog check` to check them together.

Use `./build/admintool portable` in `nix develop --accept-flake-config .#desktop` for a debug build with embedded assets.
The CI release uses the target system compiler. The Apple silicon runner also verifies the application signature.
Keep the signing files outside the checkout and all Nix inputs. Never upload local build directories.

### Contribute

Read the [contributor rules](AGENTS.md) and [design notes](src/md/README.md).
In the Linux development shell, run `./build/admintool test` for fast tests and `./build/admintool check` before delivery.
The checks run a training workday and capture views of the office, including both sides of a portal.
Use isolated headless displays for graphics checks.
Test live changes only against an isolated server with synthetic sessions.
