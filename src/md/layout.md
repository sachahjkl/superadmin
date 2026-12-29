# Interface layout

## Equipment and actions

Use the compact graphite desktop of an early 2000s game client. A window has a title bar, a small object
icon, raised controls and inset lists. Pair a fine highlight with a dark border around each raised face.
Reverse the light when the player presses a button. Recess text fields, list wells and status panels.
Reserve amber text for an active selection. Do not use coloured edge accents.
Reserve space for the icon as well as the full action label. Truncate variable session titles only
when they exceed the available space.

At touch size, use fewer columns to leave room for every tool name. Keep the same order and the full preview.
Show the shape and finish of each tool and each office prop before a player
chooses one. Use the office models for props and tools. Use a clenched hand for the unarmed slot.
Render these small 3D images in advance. Share the resulting two sheets between menus and actions.
A defibrillator with paddles identifies a restart. Separate picking up a chair from sitting down.
Show both choices when both make sense. A player can lift a chair without first selecting a tool.
Keep the image of the action next to its name when the result is easy to confuse.
Use the three preview lines to distinguish lifting a chair from sitting, drinking coffee from offering it,
and the two stamp impressions. Fit the full description at touch size. Both sandbox weapons keep
sessions running. Leave this distinction visible before a player equips one.

## Reading order

A slash, a run of spaces or a change of colour cannot explain what a value means.
Use position and shape first. Align fields across rows. Separate an address from a project,
a speaker from their message and an action from its shortcut. Give a changing status a fixed place.
Use labelled sections when the same object has several kinds of information. Use a short sentence
for an alert with one fact. Give each form constraint its own line.
Keep literal paths, URLs, source text and keyboard input intact.
A completed subagent report arrives inside a synthetic message. Show its author role and the report body.
Keep the envelope if it is incomplete. Never interpret markup from a user or an assistant as a report.
If the execution changes while the inspector is open, keep the same confirmation in the title bar on every tab.
Bind it to the displayed execution. Preserve the draft and clear any pending action. A folder change requires a fresh inspector.

The same rules apply to the touch hints, signs and monitors. A player must recognise a target
before choosing an action. Show the useful name first. Keep identifiers for binding and for
places where the player needs to copy them. Keep text readable without a colour distinction.

## Status display

Use one compact graphite panel for the connection, project, floor and activity counts.
Match the Settings title bar. Draw the highlight, lower edge and separator grooves at display
resolution. Each line stays one pixel wide. A lamp shows the connection state beside its name.
Recess the floor number and keep it visible when the project name is long.
Keep the touch controls clear of the panel. Separate live counts from the last known offline state.
Use the same page label in the office and between the page buttons at the throne.

## Connection and action notices

Show the current connection in the menu header or the office HUD. Sound an alert on disconnect.
Queued connection messages can contradict the current state after a quick reconnect.
Keep action errors, including unknown outcomes, visible across a reconnect to the same server.
Use the free space beside the footer buttons or the inspector's error area. Give panel errors priority,
then show the newest active error before routine notices. Keep notices clear of the layout selector.

The target label must leave the character or object visible in motion. Fit its translucent background to
the text. Outline the letters so a bright desk and a dark jacket both keep enough contrast. Leave the
touch areas in place when the label changes size.

## Touch controls

Show the rendered objects directly over the office. A pale inner outline separates each icon from
dark furniture. A charcoal outer outline keeps the same silhouette legible over windows and signs.
Cast a soft shadow below it. Bake all three into the action atlas so each control needs one draw and
keeps its contrast on small screens. Reserve the unoutlined models for the equipment shelves.
Give the mug, stamp and door tool their own action cells. Keep the existing launcher cell numbers.
Leave the circular hit areas invisible and retain their full size. Pressing a button lowers its icon.
A small light identifies a latched control. Keep the movement stick hollow so the floor remains visible.

A player with a phone has two thumbs. Keep the pistol sights above the stick on the left. Keep fire
on the right. Either thumb can adjust aim. Leave a free area for looking around. Moving the view while
pressing an action must not move that action to another object or employee. Keep the controls stable
when a target disappears. Release a carried object explicitly after a tap to pick it up.

Give each action in the touch hint its own invisible tap area. Draw the text inside that same area.
Keep the choices clear of the stick and tool icons. A finger that starts on a choice owns only that
choice. Other fingers can still walk and turn. Cancel the tap on a drag or a change of target,
assignment, action or layout. Check the target again after the last movement of the release frame.
An employee label can open an editor or inspector. Only the dedicated controls can send work,
answer a permission request or interrupt execution.

## Start screen

Put the player in front of a slowly turning, softly blurred panorama of the training office.
A continuous horizontal panorama loops without a cut. A baked blur keeps the cost independent
of the office size. Keep the title, controls and saved servers sharp at display resolution.
Use large controls with a neutral graphite finish. Avoid a solid green screen. Keep the company
icon green. A saved server takes one tap to open. Offer other servers and training separately.
Draw the launch buttons directly over the panorama. Their own raised edges mark the hit areas.
An outer bevel makes the group look like another button. Keep the layout group transparent.
Use the same treatment for saved server buttons. Keep a surface behind fields that need text contrast.
Show the installed version once, clear of the controls and any download progress.

## Audio mixer

Keep the master level on the main Settings page for quick changes. Put the mixer beside it.
Use the same master value on both pages. Give effects, ambience, radio and alerts independent levels.
Start each channel at full level so existing players keep their saved volume.
Reset only the four channels. A player who muted the master must stay muted after a reset.

## Input

The layout sets the density of the interface. Touch gives controls more space. Desktop fits more information in the same window.
Auto follows the platform default. An explicit choice belongs to the device and stays selected after it restarts.
Keep the selector at the top of Settings in both layouts so the player can always switch back.

The layout does not determine the input source. Keep mouse and keyboard interaction available on desktop in either layout.
On Android, keep the same touch gesture rules, system editor, Back action and clipboard handling in both layouts.
A release must belong to a press that started in the current layout. Clear focus and discard active gestures when the layout changes.
Desktop locks the cursor for first-person movement. In Touch, the pointer remains visible. A player with a
mouse can press the on-screen controls or drag a free area to look around. Preserve the keyboard shortcuts
and spare mouse buttons. Never treat a touch on an interface control as an additional primary attack.

Apply the choice in memory before the next menu frame. Save it through the existing settings worker.
An existing settings row without a layout keeps its other values and starts in Auto.

On Android and in the browser, keep touch transitions that occur between frames.
Coalesce moves, but preserve the start and end of a tap. Cancel pending touches on
a focus change, a resize or an overflow. A mouse click on a menu follows the same
press and release rule. In a desktop office, collect relative movement until the
next frame. A lost pointer lock ends the gesture and opens Settings.

Use the system editor on Android and a modal HTML editor in the browser. Done
only replaces the draft. The game must check the session, field and request again
before it accepts the draft. Invalidate the editor token when the field goes away.
Route keyboard events to one editor at a time. Never interpret a return from the
editor as an action in the office.

Desktop dictation appends speech to a message, prepared note or first task. Only
Dictate can start capture. Stop requests a transcript. Cancel discards it.
Keep submission separate so a recognition error cannot authorize an action.
Bind each recording to the visible field, original text, byte limit, connection
and, for a session, execution. Discard the result if any of them changes.

Keep audio in memory. Use PipeWire and local multilingual Whisper on Linux.
The Nix package supplies both tools and the model. Portable builds can use
installed tools without downloading anything. On macOS, require on-device
recognition. Ask for microphone and speech access only after Dictate.
Bound recording and recognition separately so a stalled service cannot hold
the microphone or block the next request indefinitely.
