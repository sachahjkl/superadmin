# Portals

The label maker prints a pair of openings on the current floor. Its other mode still fits express doors.
A door takes the player to a session. A portal connects two places in the physical office. It never selects
a session, changes floors or calls the server. Keep the two destinations independent.

Use P to switch modes. The two triggers place A and B. X clears both labels. Give touch users the same
actions. Distinguish the ends by letter, colour and position. Show where the opening fits before the shot.
A rejected shot leaves the pair intact. Derive the placement hints from the two current labels.
A queued hint to place B can outlive that action and cover the open view.
One label alone cannot move anything. Keep the pair when changing
tools or rebuilding the same visit. Do not write a temporary experiment to the saved office layout.
The research hall has its own pair. The two pairs use the same geometry, camera and passage rules.

## Space

An opening faces local +Z. Map the source into the destination with a half turn about local Y.
Use the same rigid transform for the eye, the view axes, linear and angular velocity, and object poses.
A reflection would reverse the handedness of the room. A fixed camera would make the far room slide
when the player steps sideways.

Use upright walls and snap the sill to the floor. Every office has the same vertical axis. This keeps
the character upright at any turn angle. Restrict collision filtering to the player's capsule within
the opening. Never remove the supporting wall from the physics world.

A full frame must rest on architecture. Exclude the lift, movable bodies, edges, other openings and
occupied approaches. Check the exit again at passage. Keep the wall solid outside the opening.
Pass a walking player through the plane without resetting the stride, crouch or view. Reject blocked
exits. Keep the driver, a held load and its operator together. Never transfer half a stack.
Cancel a stale tap or a pending aim at the crossing. Preserve a thumb that is already walking.
An exit needs room before it can become an entry.

## View

Draw the destination from the transformed eye in the same frame as the office. Clip at the far opening
so the backing wall and objects behind that wall cannot cover the view. Clip the visible aperture
against the source frustum. The player's screen and the aperture bound the destination frustum together.
Depth at the entry must keep a nearer wall, body or prop in front. The opening must stay visible
when the camera comes within the ordinary near distance.

Reject back faces, off-screen openings and complete solid occluders before drawing another view.
Bound nested views and reuse the render targets. Never sample the current draw target. Keep the player's
hands, HUD and final display effects in the outer view. A remote camera can see the player's body.
A camera pass cannot advance the simulation or consume input.

Plan the views from the outside in. Draw them in reverse order so a parent only reads completed targets.
Keep two levels of live views. The four physical openings have priority over nested views. Clip the
opening polygon before allocating a view. Only a solid box that covers the entire visible polygon can
reject a view on the CPU. Let the depth buffer handle foreground objects and partial occlusion.

A cropped image uses the same pixel coordinates as the full camera. Keep the crop origin on a pixel
boundary. Reserve a margin for the filter and reuse the storage as the opening shrinks. Tilt the near
plane of the destination projection onto the exit. This cuts even a wall in a mesh that also contains
the room. The aperture writes its own depth, including when the eye passes the normal near plane.
