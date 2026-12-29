# Gamepads and the equipment wheel

The player can move from a mouse to a gamepad without changing the layout or reopening the office.
Desktop and browser inputs share one set of actions and one selection wheel. Keep the existing equipment
grid for descriptions and direct selection. A player can choose every tool or normal prop without using it first.

## Input ownership

Read standard gamepad positions once per game frame. Raylib supplies the desktop samples.
The browser supplies standard Gamepad API samples. Never guess a layout for an unmapped web device.
Keep the browser reader in charge of connection events and sampling. Disable raylib's second reader on the web.
Carry a gamepad choice from the launch screen into training without asking for mouse capture.
After a resize, cancel the current gesture. Keep the last input hints until the player changes devices.
One controller owns movement, aiming and buttons together. A second controller cannot fire through the first one's sights.
If another controller takes over, discard the input that claimed control. Wait for neutral before accepting a new action.
If the player uses mouse or touch weapon controls and gamepad triggers together, clear the pistol lock until release.
Require neutral controls after connection, loss of focus or a device change. Treat disconnection as cancellation.
Never synthesize a release action from missing hardware. Keep button edges out of browser text fields.
The browser can play with a controller without locking the mouse. Request pointer lock only from a user gesture.

Use a radial dead zone and preserve partial stick travel. Scale look by elapsed time, the existing sensitivity
and the aiming factor. Small deflections give fine control. Keep the existing pitch inversion.
Use two thresholds for analog triggers. A partly released trigger must not fire repeatedly.
Use the last deliberate input for hints. An idle controller cannot hide mouse or touch instructions.

Use left stick for movement, right stick for view, left stick click for sprint and right stick click for inspection.
South jumps, east crouches or brakes, west interacts or rotates a load, and north lifts or drops it.
Right trigger is primary. Left trigger aims or uses the alternate action. Preserve the aimed execution check.
Start opens Settings. View opens Dispatch. D-pad left and right cycle tools or adjust reach.
Up shows the watch. Down clears portals or removes a placed prop with the stamp.
Right bumper switches the label maker, calls Grumbo at the cart or arranges the command desk.
Otherwise it opens Equipment. Keep current context visible in the hints.

Menus use the same controls and session bindings as keyboard, mouse and touch.
Move focus with the D-pad or left stick. South selects. East goes back. Start closes the menu.
Navigation can repeat. Selection cannot repeat. A changed row, confirmation or execution invalidates a pending press.
Keep the outline visible at high resolutions. It marks the next action. The existing amber label marks the current selection.
Keep text input in the editor. Moving focus must never submit a draft. Require a new press for every live action.

## Selection

Hold the left bumper or Z to open the wheel. The right stick or mouse moves a pointer from its centre.
The fixed order starts at the top and runs clockwise. Use the existing rendered item previews.
Show the selected name and effect at the centre, with an explicit warning for the service pistol.
Distinguish the equipped tool from the prospective choice. Keep the office visible around the graphite ring.
Use the right bumper, D-pad or mouse wheel to change pages. Each page needs a fresh direction.
Keep the printer's two special objects out of the catalogue.

Release the opening control to apply the visible choice once. The centre, east button, Escape and right mouse
button cancel. The wheel owns look and tool controls until it closes. Keep physics and movement running.
Discard any held attack, pending target or tap when the wheel changes ownership.
If focus, layout, floor or device changes, close the wheel without applying its choice.
Local shortcuts can change the camera, travel or open an existing panel. A wheel selection cannot
send a prompt, grant permission, interrupt an execution, hire staff or change server data.
