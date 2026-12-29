# Changelog

This project follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/) and
[Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [0.2.0] - 2026-12-29 13:12

### Added
- **Choose equipment while moving.** Hold LB or Z to open the wheel.
Choose from 13 tools, 23 props and eight shortcuts. Release to apply the highlighted choice, or return to the centre to cancel.
- **Play with a gamepad on desktop and in the browser.** Move and aim with the sticks.
Use the D-pad and face buttons to navigate menus, arrange screens and interact with the office.
In the browser, you can play without capturing the mouse.

### Changed
- **The launch screen shows the installed version.** On Android and the web, the buttons now sit directly over the office panorama.
The connection editor keeps its own background.

### Security
- **Verify releases with Minisign 2.** Check each download, changelog and update manifest with `admintool verify`.
The portable Linux updater now requires two signatures on the manifest before it downloads a new build.

## [0.1.0] - 2026-12-29 12:25

### Added
- **Print two portals with the label maker.** Switch modes with P or tap Portals.
Place A and B on clear walls. Look through either opening, walk through it or throw a loose object.
The research hall has its own pair. Clear your pair with X or tap Clear.
- **Follow update downloads.** Android and portable Linux show received bytes, the total size and a progress bar.
Separate messages show verification and installation. Android also shows when it needs your confirmation.
- **Caster Cup.** Ride a rolling chair through the four gates in the basement. Brake before a bend and try to beat your best lap.
- **Office warfare.** Use the stapler, rubber bands, paper planes and extinguisher. These toys only affect the office.
- **Research basement.** Ride the lift to R&D. Change gravity, switch the electromagnet, open the portals or print a bouncing duck and a rolling cable drum.
- **Grumbo’s cart.** Ring the bell for a delivery to the lift, or push the cart yourself. Take furniture, boxes and colleagues to another floor.
- **Compare session forks.** Copy a conversation, give each fork its own instruction and read the replies side by side. Check the folder before sending work. New forks share the source files. Empty sessions cannot be copied.
- **Computer science posters.** Explore four illustrated examples in French: Bézier curves, Hilbert curves, syntax trees and Dijkstra's algorithm. Larger offices display all four.
- **Hit markers.** Four white strokes flash when a blow, shot or pressure wave reaches someone. Orange marks a head hit. The marker confirms physical contact only.
- **Getting back up.** Employees brace themselves where they fell, plant their feet and stand up. They walk around obstacles to reach their desks. Grumbo resumes his errand.
- **Audio mixer.** Adjust effects, ambience, radio and alerts separately in Settings. Reset the mix without changing the master volume.
- **NixOS launcher.** Run the portable Linux download with the graphics libraries and local speech model it needs. Keep signed updates enabled.
- **Dictate drafts on desktop.** On Linux and Apple silicon, select Dictate to record a message, prepared note or first task. Select Stop to transcribe it locally. Review the draft before you submit it.
- **Two sandbox weapons.** Press 8 for the pump shotgun or 9 for the impulse cannon.
Scatter office props or knock employees over. Both weapons leave sessions running.
- **Executive office secrets.** Visit the trophy room and inspect seven awards. Turn the grandfather clock key to enter the bunker. The clock shows local time and has a swinging pendulum.
- **Meet employees in the aisle.** Employees type, take short walks and stop to greet you.
Talk to a passing employee to open their session. The greeting stays in the office.
Employees plant their feet and lean forward before standing to present a request. They ease back into the chair when they sit.
- **Tap action labels.** In Touch mode, tap the action below the crosshair. You can sit on a chair or pick it up.
- **Dictate a draft on Android or in a browser.** Append speech to a message, note or initial task. Review the text before sending it.
- **Adjustable executive desk.** Swap feeds between fifteen monitors in three curved rows. Extend a monitor to read it. Raise or lower the throne. The office remembers the layout and seat height.
- **Apple silicon.** Open the training office or connect to a recent OpenCode server from the Mac launcher.
- **Private updates.** Get Android, Linux and Apple silicon builds over Tailscale. Android and macOS ask before installation. The Linux download updates on the next launch.
- **LCD settings.** Open Graphics → LCD settings to adjust chromatic aberration and image vibration separately.
You can switch either effect off and keep the subpixel pattern.
- **Ride the passenger lift.** Call the car, walk in and select an occupied floor or the CEO office. The doors reopen if something blocks them.
- **Equipment and props.** Preview items, stamp surfaces in two colours and spill coffee. Revive a robot with the defibrillator to restore its assigned chair.
- **Training office.** Try the tools, move furniture and follow Grumbo on his rounds without connecting to a server. Switch to third person to see the avatar.
- **Shared room numbers.** Install the optional OpenCode plugin to give a session the same room on every device.
- **A permanent office for OpenCode.** Visit a session, pin its desk or jump to its next request.
The room keeps its address when other projects arrive. Menus show connection status and action errors without covering controls.
- **Session inspector.** Read conversations and changes, answer requests and queue work. Prepare a note to steer a session or aim the pistol to interrupt it.
- **Executive office.** Inspect employees on fifteen live screens from the throne. Requests appear first.
Use the desk buttons to see the rest of the team. The gallery has a founder's portrait, a library
and an archive above a checkerboard of mother-of-pearl and black onyx.
- **Browser.** Play in a tab with WebGL 2. Keep the layout and recent server addresses on the device.
If OpenCode refuses a connection, correct the password without reloading the game.
- **Android.** Choose touch or desktop controls and adjust graphics. Touch icons float over the office without button backgrounds.
Reconnect from the list of recent servers and save passwords with Android Keystore.
Use F5 and F6 on an external keyboard to change the camera and visit the executive office.

### Changed
- **Push Grumbo's cart with both hands.** The new photographed hands follow the handle as you steer.
The watch stays on the left wrist, and the bell remains visible between the grips.
- **See the person behind the label.** The target label now fits its text and has a translucent background.
Outlined text stays legible against light and dark surfaces on desktop and touch screens.
- **Employees try to stay upright.** A slap can make an employee guard their face, lean into the chair or step back. Repeated blows can knock them down.
- **Clearer office controls.** Read session names, rooms and status in separate fields. Read subagent reports without the surrounding tags. Confirm a change of execution from any inspector tab. Keycaps and touch buttons show which action is available.
- **Coffee spills.** A sprint, jump or sharp turn sends coffee over the rim. Tilt a desk mug to pour it. Larger stains spread across desks and floors or run down walls before drying.
- **Desk equipment.** Employees type on a mechanical AZERTY keyboard. Each desk has one of four colour schemes with a matching gaming mouse, sleeved cables and stitched mat.
- **Firmer joints.** A blow moves the torso and limbs together. Knees and elbows slow down before they reach their limits. The winch can lift an employee by the wrist.
- **Public builds.** You can get the source and build artifacts on GitHub and download Nix packages from the Froment cache. Signed updates still use Tailscale.
- **More natural falls.** Elbows and knees bend in one direction. Limbs slow near their limits and relax as the body settles.
- **The HR safety board shows full days without an incident.** The illuminated counter resets after a local incident.
Each building keeps its count across floors and visits.
- **Walk through express doors.** Press E or tap Use to open or close the folding panels.
Check the destination and its live status. Walk through the open door to visit the desk.
- **Recorded office sounds.** Hear employees type and move their chairs. Casings ring where they land. Footsteps, impacts and machinery use recorded takes. Room acoustics change as you walk.
- **Quick travel.** A tunnel of light and a stereo sweep follow each jump. In third person, a luminous scan dissolves and rebuilds your avatar, hands and tool.
- **Executive office button.** The lift now has a full-width burgundy button with the same raised gold crown as the landing. Press the crown or the title to ride upstairs.
- **Courtyard neon.** The raised Froment Software sign casts blue and green light around its metal letters and icon, even with effects off.
- **Action icons.** Light and dark outlines and a soft shadow keep the controls visible over windows, signs and furniture. The touch areas stay transparent.

### Fixed
- **Chair backrests.** The fabric stops shots and supports a falling employee. The chair waits until the employee clears the backrest before rolling back into place.
- **Consistent gunfire.** Each weapon keeps its own sound across repeated shots. You still hear slight changes in pitch, the pump action and the casings landing.
- **Falls while standing up.** Employees no longer jerk their arms when they fall while rising from a chair.
- **Equipment previews.** The full weapon and door descriptions fit on touch screens. The shotgun and impulse cannon leave sessions running.
- **Android disconnects.** Fixed a crash when leaving an office or losing the connection during a request.
- **Robot damage persists.** Shooting an employee again leaves earlier holes visible, even on the same body part. The holes close when the employee gets up or you restart the robot.
- **Pistol and collision effects.** The flash follows the barrel in both views. A shot stops at the first obstacle. Dents stay on moving objects. Hard collisions throw brief sparks or dust.

[0.2.0]: https://github.com/sachahjkl/superadmin/releases/tag/v0.2.0
[0.1.0]: https://github.com/sachahjkl/superadmin/releases/tag/v0.1.0
