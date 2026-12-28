# Scene

The office is an original, first-person 3D place with the dry humour of an overfunded maintenance department.
Take cues from modern French software offices at Catamania and AViSTO. Daylight enters through large windows.
Use light timber, white ceilings, glass, acoustic fabric, dark window frames, plants and warm orange task lights.
Give every room a reason to exist. Include a working staff washroom, break area and an equipment counter labelled
Human Resources. Keep walkways readable even when the player throws the furnishings around.

The HR safety board has one number. Enamel carries the fixed wording and a safety cross.
Only the recessed digits need a display. Count complete 24-hour periods from the first visit or latest local incident.
The worker supplies Unix time so midnight and daylight saving changes never award a day.
If the clock moves behind the start, show zero until it catches up.
All departments and cached floors of a server share the same start. Store it separately from furniture
so a room reset cannot erase an incident. Training opens with an illustrative 127 days.

A monitor is a lit surface with actual session information. Resolve the subpixel mask only up close to avoid
shimmer. In focus, show the text at screen resolution. The spatial display and the focused one share data.
Spend light, movement and sound on the status of real work. A lost connection affects the entire building.

Use Formula for the program, session workers and automation. Keep raylib's native drawing and Jolt's C++
physics on the same side of one narrow interface. This avoids a second wrapper around Jolt. Retain static
geometry and give moving objects independent poses. Use a fixed physics step and bound catch-up work.
Define original jointed employees, first-person tools and prop detail procedurally so the artwork and collision
dimensions agree. Do not require a separate editor or a large game runtime.

A thrown chair and a direct shot have different meanings. Incidental contact changes only the simulation.
An intentional interrupt uses an identified target and immediate local impact. Show its actual server result.
The same principle applies to loaded notes, the in tray, hiring, copying and coffee.

## Light and legibility

Use the official green icon on both printed and illuminated surfaces. A white mug needs black lettering.
The architectural signs need white light on dark enamel so daylight and shadow cannot wash out the name.
Derive the lit lettering and its halo from the same artwork as the print. Bake the halo into the artwork.
It stays visible at a distance and when the player disables optical effects.

The contrast between cool daylight and amber pools of light guides the eye toward a desk. Use the same
material coordinates on neighbouring pieces. A player can see a wall both from the court and at arm's length.
Give it texture at both distances. Keep moving objects' grain in their own frame.

Two types of shadow solve different problems. Sunlight must stop at a roof. Overhead office lights must reach
the desks below that roof. Limit the second shadow pass to the occupied storey. Use depth for contact shadows.
The executive gallery has a higher ceiling. Include its chandelier and pilasters below the coffers.
Keep text and the dispatch board out of the optical effects pass. A nearby panel resolves into an LCD: its
pixel grid fades with distance before the grid can beat against the player's display.
Sample the finished desk, wall and register images in the LCD shader. Keep the glass, grid and bezel still.
Limit colour separation and vibration in both source texels and output pixels. Fade both when the view
compresses either axis. Clamp samples inside the panel so the opposite edge cannot enter the image.
Give the LCD its own page inside Graphics. Each effect remembers its strength when switched off.
Zero strength also disables the effect. Presets leave all three LCD controls alone.
The office windows look out over a business park. Use the viewing angle and floor height to give the view
depth without adding a second city to the simulation. Keep the sky brighter than the buildings. Prevent white
panes and repeated hard silhouettes in contact shadows. A wall clock and a wristwatch must agree.

An unlit part of a room receives less light than the work surface. A broad source at the window gives
an employee a light side and a shadow side. Restrict the warm light of a task lamp to the desk below it.
Keep the colour and texture of paving in direct sunlight. Use ambient occlusion for contact at different
scales. Reconstruct the visible surface from depth, reject samples across silhouettes and filter the result
before applying it. A moving chair must take its shadow with it. Avoid halos on the hands and the LCD.
Keep stable indirect light in the building when a surface goes out of view.

Faces and work clothes need the broad light reflected by the white walls and ceiling. Give skin soft
diffuse highlights and let daylight reach the side of the face that faces away from the sun.
Keep real shadows under the chin and cuffs. The lamp and window positions stay fixed when the viewer turns.

The worker bakes the direction and strength of daylight, ceiling light and proximity to walls into a
horizontal light map for each floor. This office has one occupied storey. A height term can separate
the floor from the ceiling without storing a volume. Sample that field for moving staff as well as walls.
Keep switched lamps, displays and the muzzle flash live. Index their locations during floor preparation.
Attach the task light to its station and point it along the shade. Turning the camera must not change
the position of a light or the identity of the desk that signals a request.
Use a half-resolution depth spiral for contact at short distances. Filter its samples against the depth
of the final pixel. Keep this pass available when shadow maps are off.

Offer graphics presets and let the player adjust resolution, shadows, ambient occlusion, effects, the LCD
grid, brightness, field of view and frame rate independently. Remember the selection on the device.
Keep the interface at full resolution. Measure completed frames, including the optical effects.

Cache a bounded number of visited floors as complete worlds. Reuse a world only for the same building and
department. Check a layout signature on the building worker after a snapshot changes. Activity alone does
not invalidate a floor. A visit can reuse a prepared desk while the worker checks the rest of the floor.

## Staff

The seat remains an employee's address when they stand, signal, pace, greet the player or fall over.
Keep an aisle open beside it. A moving chair cannot teleport the employee or leave them sitting in mid-air.
The office can return someone to their desk without starting a turn. A completion, permission or failure
has a sound and a visible cue. Never infer the session state from an animation or a physics contact.
An employee who asks a question must keep the raised hand clear of their face. Employees who wait for
permission carry the request on a board. They can look at the player without walking through a desk.
Give an idle employee something to read. A prop in an animation belongs to the gesture and cannot submit work.

Keep the keyboard fixed. Alternate key presses with glances at the screen. Stagger short walks by session ID.
Use two legs so the employee clears the chair before turning into the aisle. Check each leg against the
player and the physics world. Retrace the route when a request arrives or the way ahead closes.
Keep routine walks near the desk. Drive the stride from distance so a greeting stops the feet.
Resolve a conversation from the body under the pointer. Keep the greeting in a local notice, outside the transcript.

Use one reversible movement for getting up and sitting down. Set the feet before lifting the hips.
Transfer weight over the feet, clear the cushion and then straighten. Keep the sole contact fixed during the lift.
The chair rolls back only while it belongs to the employee and its path is clear. Never pull a displaced chair
out of the player's hands. Let the arms settle into a new duty before showing its paper.
Give the shoes their own render transforms so bent knees do not tip the heels off the floor.
Keep the shin as the physics body for the shoe. After a fall, let the shoe follow that body.

## Staff notices

Draw original illustrated notices in the style of a French workshop safety poster. A player must
see the joke before reading the caption. Keep the caption short and the lettering large.
Place each framed illustration near its subject. Choose the suite pair by permanent room address.
Keep real safety signs, room numbers and OpenCode data distinct from the jokes. Prepare the artwork
once on the worker. Use mipmaps so details remain legible as the player walks past.

## Art direction

Keep the equipment ordinary and specific to the workplace. At a glance, the player sees a compact blued
service pistol, a portable lifting tool and a mechanical label maker. Close the casings, recess the controls
and keep wear near the grips. Remove exposed gears, coils, glowing parts and extra rails. Let a few useful
details carry the scale: a roller, a seam, a screw head or a tape cutter. The preview on the label maker
shows the selected address. An express door looks like a real oak office door, with a sign and a lever.
Use a thin cable during a lift. A bell, a ratchet and a latch fit this building better than electronic sweeps.
Use measured profiles for leather, folded fabric and cast metal. Avoid inflated forms.
Use contemporary furniture dimensions. The monitor has a slim shell and a narrow bezel. Keep the desk top,
chair frame, casters and lamp arms close to manufactured thicknesses. At eye level the tools must leave the
employee's face and monitor unobstructed. Use perspective and hand position to control their apparent size.
Fit the grip to each handle, including the opening of the mug. Leave a line of sight along a raised pistol.
Skin, hair, cloth, leather and ceramic need different highlights. A hairline follows the head, with a part,
temples and ends that break the silhouette. At a desk, the cuff ends before the knuckles. A hand wraps a
handle, with the thumb resting on its top or side. Leave space between the fingers and a pistol trigger.

On Wayland, a player who closes dispatch must regain relative mouse control. Test the transition on an isolated
compositor, with the pointer locked in the office and released in a menu. Focus loss must disarm held actions.
Measure frames in training with the frame cap disabled. For this test only, wait for the GPU at each swap.
Otherwise a hidden window can measure submissions while the GPU still draws previous frames. Include the
first complete destination frame in the travel time.

Froment Software owns the building. Superadmin is the name of the game. Keep project names on department
signs and session names on doors. Show the company from the arrival point, across the atrium and behind
reception. Use the same identity on the lift, office walls, staff badges and display headers. A company
sign must leave directions and addresses legible. The player can recognise the workplace without a HUD.
Use the [Froment Software icon](https://froment.software/brand/icon-192.png). Keep the white F, its shadow
and the green square intact. Set the two lines of lettering in black beside it. Use the same artwork
on the signs and on both sides of each white mug.
Across the courtyard, give the company sign enough span to dominate the arrival view. Set the official
icon and individual illuminated letters proud of the backplate. Their returns, bevels and shadows must
remain visible from the side. Use the outline of the printed artwork. Keep the overhead beam and all
direction signs clear. Use the smaller signs as secondary wayfinding.

The large sign needs both depth and neon light in daylight. Keep a polished return behind a
narrow luminous edge. Let the green tile and cold white lettering cast light on the backplate.
A second, weaker halo follows the raised faces. Prepare both from the same artwork at build time.
Depth must cut off both layers at real obstructions. Keep the glow visible without full-screen bloom.

Use the visual hierarchy of airport and road signs for navigation. Keep a deep navy field, large mixed-case
white destination names and a single, clear direction for each group. Make arrows a shape, independent
of the font. Reserve a contrasting identification panel for a floor or suite code. Align the letters
and arrows to one grid. A visitor must read the next turn at a distance, even without bloom.
Use the building's own identity throughout. Reserve jokes for the illustrated notices.
Prepare the company mark and typefaces before the other artwork. Start the loading animation immediately.
Show the title and connection status in the same typefaces as the game as soon as they are ready.
Use one blurred, continuous view of an occupied training office behind all three launch screens.
Render four square views from one fixed eye, with no interface, at a right angle to each other.
Project them onto a cylinder. Wrap both edges during the blur. One full turn takes 95 seconds.
Never use a live office for this picture. The launch screen appears before the player selects a server.

The player's own hands reach into the office. Use photographic cutouts for the hands, watch and sleeves.
Keep tools in 3D. A hand grips a tool in its projected position, so it follows recoil, aim, movement and use.
Split the fingers and palm around a handle where needed. A punch, a grab and a time check have distinct poses.
Draw the hands at display resolution even at low graphics settings. The deliberate contrast between a photograph
and the 3D office is part of the joke. Preserve the wedding band, wrist hair, nail edges and knit fabric.
Use the photographed Casio. Fit the digits to its glass. Use the same worker clock as the building clock.
Keep originals outside the project. Strip metadata and clear the colour of transparent background pixels.
Display a hand symbol at the equipment counter.
Make the clipboard useful at a glance. Its top sheet shows the selected employee, activity, address and cost.
Resolve the employee in the same snapshot used for the inspector. Looking at the sheet cannot change the session.

Keep the compact, dark industrial desktop on the monitors and in the menus. Use icons, coloured text or a
background fill to show status and focus. Never use a coloured edge accent, a decorative rule or a selection
outline. Keep labels on equipment in the same frame as the surface.

The inspector is a conversation window. The session title identifies it. Keep the employee, address and
current state beside the title. Give the conversation the available width. Identify each speaker visually
and leave the words of the message intact. Keep the composer below the conversation. Reserve room for
review and the full destination of a request. Each action needs one visible control. Put secondary
operations and accounting on the session tab. Use hover and keyboard focus for hints. Move the control
list to Help. Adapt the window to the content and the viewport so a short exchange stays compact.

The staff have adult proportions, a consistent skeleton and individual faces. Fit a shared anatomical mesh
to the employee's profile. Preserve the shape of the eye sockets, nose, cheeks, jaw and ears at close range.
Give them tailored clothes, hairlines and expressions that hold up at a talking distance.
Keep the same identity across turns and reconnects.
Use more geometry near the player. A distant employee must still have a recognisable outline and a readable sign.

Each suite has a different mix of fixtures, project boards, equipment and personal objects. Keep the
aisles clear and leave space on walls for express doors. Let the address choose the decoration. Use slatted
shades, hanging plants, vents and cast shadows to break up long expanses of wall and ceiling. The courtyard
uses irregular, branching trees and beds. A department's motif must be easy to recognise from the lift.

An LCD emits light. Write depth at the screen surface so the glass behind the screen cannot obscure the text.
Apply the display pattern before the final optical pass. Keep the task light warm without clipping white paper.
The second monitor shows a different view of the same session. Use it for the most recent image, patch or log.
Both monitors open the same inspector. Separate the panels so that one can be read from either side of the seat.
At arm's length the desk has to stand up to inspection. Run cables in curves toward the back of the desk.
Give the keyboard, mouse, paper and tape their working details. Put small objects on the desk surface.
Preserve the aisle, the controls and enough space to put down a mug.

Use the proportions of a compact mechanical keyboard. Leave space between the plate, switches
and sculpted keycaps. Match fingertip contact and sound to the key tops. Keep AZERTY legends
readable. Give the mouse a palm arch, distinct buttons, a textured wheel and thumb controls.
Use a stitched mat and one restrained accent per desk. Keep the warm work lamp as the main light.
The same workstation repeats across large teams. Budget detail according to its size on screen.

Give the offices a set of original computer science prints. Start from the idea behind each
algorithm and draw an example that can be checked at the wall. A large diagram identifies the
subject from the aisle. Put the construction, notation and source credit close to the diagram.
Keep the existing illustrated office notices. Only the original artwork ships with the game.

## Visibility and monitor storage

The floor worker groups nearby bounds in balanced trees. Separate trees let the camera use the
long exterior view for masonry and shorter ranges for desk objects and lettering. A range limits
forward depth. A wide lens can see much farther at the edges. Keep shadow casters behind the eye.
Test the current snapshot when drawing a sign. A spatial index cannot cache its colour or text.

Index the swing of a hinged door and the monitor beside each seat. Query physics for loose objects
and people because they can cross the floor. Use one hip per person, including Grumbo. A person
who gets up far from a desk stays visible on the return walk. Shortcut doors have their own live
positions. A floor switch must replace all these candidate sets.

Share one set of monitor targets across floors. Give the nearest eight panels full resolution for
reading at a desk. Keep up to 120 more at quarter width for distant desks. This covers 64 pairs
of screens. If more panels face a wide lens, keep the nearest ones. Reserve each visible target before
reusing any other slot. A new assignment must paint before display, even when revisions match.
Release an uploaded work image after painting. The target already contains its pixels.
