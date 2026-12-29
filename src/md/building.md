# Building

Each server is a building. Give each project a department and each primary session a permanent suite.
Allocate six doors per floor, in three pairs around a central court. Fill unopened spaces with wall panels.
Extend the building at the next free address. Keep the assigned index across renames, archives and restarts.
Derive stable detail from the address and persistent identity. Never seed the building from a changing row count.
Give every entrance a letter from A to F, clockwise from the left of the lift. The map shows the same arrangement.
The floor number and this letter form the address on the plaques, on the displays and in dispatch.

One observed team had more than 1,300 children. Only 22 of its recorded final work intervals overlapped.
Keep an employee file for each child. Reserve desks for working, waiting, selected and pinned staff. Add banks
of eight as needed. Staff can clock out without destroying a record or rearranging the rest of the team.
History and standby workers stay accessible through dispatch. Recall alone must never start a paid turn.

Six doors do not bound the number of desks. Group consecutive stations during floor preparation so sound
and simulation can skip distant groups without changing station order. Only settled standby groups can sleep.
Keep their bodies in physics. Check chairs on schedule and wake on approach, a new snapshot or a fall.
Grumbo has a separate body after the last station and never belongs to a desk group.
Build a session-to-station index on the floor worker. A chair refers to its assigned employee.
Use the same spatial index for nearby desk inspection and rendering. Activity at a distant desk
must not make a local inspection walk every station.

Use the physics broad phase for moved furniture and fallen staff. A desk no longer bounds their position
if a player carries them through a door. Query one body per prop and only the hips of a fallen person.
Read the physics world between steps. Remove a shortcut from the live index when its door disappears.

Only a small neighbourhood needs geometry, sound and physics. Save intentional changes by stable object key.
Keep arrival points clear. A jump targets an employee or room, not raw coordinates in an unloaded scene.
Return to the old position and gaze unless the destination became unsafe. A service door records the target ID.
If the target goes away, show the closed door. Never substitute a different person.
Exercise the same route through a shortcut and the return stack. Test that the door, moved furniture and pins
survive a cold start. A jump cost includes the command, projection and arrival. Measure it only on request.
An express door fits over an existing wall. Four folding panels keep the swing clear of a player at the sill.
The wall stays solid. A shallow stage with layers of scenery suggests the office beyond it.
Use releases the latch. Only a fresh inward crossing through the open centre requests a visit.
If the player opens the door at the sill, step back first. Consume the crossing before the visit starts.
Keep placement and session identity on disk. Discard motion and crossing state on travel or connection changes.
If the room assignment changes, close the door and require a new opening.
If the connection drops during travel, keep the current floor playable. Discard arrivals for a former
connection. If no floor is ready, resume the initial visit when a fresh inventory arrives.

Use large signs at decisions. Repeat a project motif in the floor band and the landmark. Use an icon or pose
in addition to colour. Give dispatch a stable selection as sessions start and stop. Navigation must work with
the sound muted. Use a door, express jump, noclip or return history according to distance.

Furniture can move while a player is away. Check the standing space on arrival, on return, when leaving a
chair and when switching off noclip. If something blocks the view's old position, keep the direction and
find the nearest clear floor. If there is no supported position nearby, use the atrium. A change to the
player's position must never move furniture, reset a desk or throw another person out of the way.

The passenger lift connects occupied department floors and the executive office. Build the stop list on
the inventory worker. Select a department and floor by identity. A change of directory order cannot redirect a ride.
Keep the call button and the cabin controls separate from the express links. Both touch and keyboard use the same buttons.
Repeat the landing's burgundy enamel and raised crown inside the car. This identifies the executive office
at a glance. Give the crown and the title one full-width target below Go and Open. The landing plaque
takes the express route. Its twin inside the car requests a physical ride.
F6 and express doors use the quick travel effect. Physical lift rides never start that effect.

Simulate travel in the cabin frame. The shaft moves past the window as the car accelerates and brakes.
Each physics world has the same cabin. Exchange worlds only at rest behind closed doors. Preserve the passenger's
position relative to the cabin and the direction of view. Only a contained [cart and its load](cart.md) can travel.
Reverse closing doors on obstruction. Reject an occupied destination cabin. If a load fails or the connection changes,
invalidate the ride ticket and reopen at the source. Never save a door halfway through a ride.

A new suite does not end a visit. Keep the lab controls and the visiting employees when the worker replaces the layout.
Wait for a driver to release the cart or chair before an automatic replacement. Never replace a more recent furniture change
with a floor the worker prepared before the change.
