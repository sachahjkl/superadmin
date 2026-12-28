# Ceramic mugs

A highlight travels from the wall across the lip into the cup. Turn one section around the axis.
Close the underside inside a narrow foot. Keep the print on the straight taper so its edges stay above the glaze.

The right thumb fixes the upper grip. Sweep an oval section around the opening and flare both ends against the curved wall.
Sink only the last edge into the glaze. Match the wall normal there so light crosses the joint without a dark line.

Desk mugs share the profile and grip construction. Reduce the shell and handle samples because
each desk holds a copy. Keep the desk footprint inside the pickup bounds. Draw the coffee separately.
One surface mesh fits both cup sizes. Carry the taper to the new wall radius.

## Coffee break

Keep the white porcelain and the black Froment Software print. Give the vessel a curved shoulder,
a rolled lip, a recessed foot and a sculpted grip. Use the same silhouette on a desk, on the rack
and in the player's hand. Preserve a clear opening and a believable wall thickness.

The rim must reach the mouth. Draw the cup in, then raise and tip the base around the near lip.
Leave time to drink. Lower the cup through a different arc. The hand stays on the handle. Sound
and the drop in liquid level follow the swallow. A break gives the same sprint boost as before.

Turn the wrist against the camera pitch around the near lip. This keeps the rim on its path to
the mouth. The cup can still tip during a sip.
A change of camera can move the drawn hand in one frame. Discard its previous velocity at that cut.

Keep the surface close to the world horizon. Motion excites waves that settle when the mug is
still. Make the meniscus, crema, bubbles and window reflections visible at arm's length. Sprinting,
sharp turns, jumping and knocking a mug over can send drops over the rim. Reserve a sip for drinking.
Do not spill during an ordinary steady sip. A spill makes a small sound at the lip and leaves
brown splashes where the drops land. Let the stains dry and disappear. Limit the number of drops
and stains. They belong to the current game and do not modify any OpenCode data.

The hand uses a fixed field of view. Project each launch point on the curved lip into the scene
at the same eye depth. Keep the eye-relative point until the first physics step because a still
capture can set its lens after the hand moves. Once airborne, drops follow gravity in world space.
Changing the lens must neither shake the liquid nor steer a drop. Desk and avatar mugs already
use the scene projection.

A wave must keep moving after the hand stops. A quick turn with a full cup can send a sheet
of coffee over the rim. Let it break into drops. Carry the motion of the cup into their launch
velocity. Remove the spilled volume and leave less to spill on the next turn. Keep a steady hand,
a gentle walk and an ordinary sip clean.

Give each spill a visible wet centre and a scatter of smaller drops. Scale the footprint with
the liquid that lands. A tipped desk mug leaves a wider pool than a stray drop. Let the edges
dry unevenly. Keep the first impact audible without playing a sound for every drop. The pool
must remain visible from a standing player's eye height as the player walks past.

An upright desk mug can lose coffee on a hard impact. A winch can also pour from it without
any impact. Keep the free surface level. The low point of the rim limits how much coffee
stays in the mug. Start the spray there. Ignore the source mug's box when tracing the drops:
it fills the entire opening and the space inside the handle. After a spill, keep the lower
level when the mug returns upright. A second impact cannot spill an empty mug.

A mug can turn sideways and right itself between two furniture saves. Follow the moving
mugs on each physics tick, including after the player releases one. Use the velocity at
the low point of the rim so that spin carries the spray. Sleeping mugs need no updates.
