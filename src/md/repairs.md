# Field repairs

## Passive joints

Keep the animated anchors at handoff. Measure elbow and knee flexion from straight in the plane
of the two segments. A straight arm bends forward and a straight leg bends back. Use trunk axes
for the other joints. A seated worker and a standing worker share the same relaxed posture.
Give the trunk enough stiffness to transmit a blow to the rest of the body. Gravity and contacts
can still bend the limbs. Brake the approach to each stop while letting a limb spring back.
Jolt solves the capped torques with contacts at 120 Hz. Changing damping must never wake a body.

The animated pose must fit the passive joint limits throughout the rise and stride. Otherwise the
solver corrects the pose on the first tick and adds a kick even when there is no impact.
Keep the bracing hands ahead of the shoulders so the elbows stay below their flexion limit.
Reduce wrist recoil while the hands bear weight. Pulling a braced hand back can twist the
upper arm past its stop as the sleeve turns around the shoulder.

[Margison](https://www.youtube.com/watch?v=yY6vck8SuCY) and
[NASA](https://www.nasa.gov/image-article/neutral-body-posture-specifications/) inform the relaxed curl.
These are game settings. K is in N·m/rad, D in N·m·s/rad and the torque cap in N·m per axis.
Positive rest angles mean forward flexion except at the knee.

Test a fall from rest, a sideways blow and a pull by the wrist. The head must follow the chest
before the neck reaches its limit. A bent knee must lose speed before it runs out of travel.
Check the free response as well as the landing. Ground friction can hide a weak spring.
Keep the applied impulse and the total mass unchanged when comparing two sets of springs.

The winch supports a whole employee through the chosen point. Using only the forearm's mass
limits the lift force to less than the weight of the torso. Bound the force on a small bone
and damp motion at the grab point so the rest of the body can follow without vibration.

| Joint | Rest (degrees) | K | D | Cap |
| --- | ---: | ---: | ---: | ---: |
| Spine | 7 | 120 | 10.6 | 122 |
| Neck | 6 | 15 | 1.30 | 26 |
| Shoulder | 18 | 20 | 2.0 | 37 |
| Elbow | 38 | 13 | 0.86 | 22 |
| Hip | 24 | 48 | 5.3 | 82 |
| Knee | 32 | 36 | 2.8 | 60 |

Halve K, D and the cap for axial rotation. Ramp K from 10% to full tension over 59 ms.
This keeps a seated worker from kicking off the desk at the first tick. Above 60% of the
distance from the centre to either stop, raise D quadratically to 19 times its base value.
Raise the cap to 2.5 times its base value there. The lower cap cut off most of the braking.
Release the brake when a hinge reverses. Keep K independent of angle to avoid storing
extra energy at a stop. Measure swing and twist in Jolt's half-angle coordinates.
A fast limb can pull the anchors apart in one tick. Give its island more solver iterations
above 7 m/s or 20 rad/s.

The [arm](https://pmc.ncbi.nlm.nih.gov/articles/PMC5541859/),
[neck](https://pmc.ncbi.nlm.nih.gov/articles/PMC6023174/) and
[knee](https://pmc.ncbi.nlm.nih.gov/articles/PMC1693559/) studies describe different loads,
postures and scales. They inform the relative resistance of the joints. The table gives
values tuned for the eleven bodies and their contact geometry.

## Impact and recovery

A shot reveals a machine under the uniform. Preserve the employee's silhouette and face away from
the impact. Fit a broken synthetic shell, bright metal, wiring and contacts at the point of impact.
Keep the opening on the struck body part when it rotates or falls. A brief electrical discharge and
dry crackle distinguish the hit from a collision with furniture. Keep the exposed mechanism readable
with optical effects off. Grumbo is the facilities goblin. Let him keep his own reactions.

Keep each opening until the employee gets up or the paddles make contact. Use the physics pose
at impact because the displayed pose can lag a falling body by one step. A second shot into the
same opening renews its discharge without moving the hole. Other openings keep their own clocks.
Group openings by bone so a fragment only searches the parts that influence its skin. Where holes
overlap, show the nearest mechanism once. Keep the first 60 distinct openings per employee to fit
the mobile shader uniform budget. At capacity, preserve the existing holes instead of cycling them.

A fallen employee has one local action: restart the robot. Show the defibrillator paddles and a short
charge, contact and return sequence. Keep the same target throughout. A restart cannot resume a session,
interrupt a turn, deliver a note or change the selected session. Cancel the gesture on a change of floor.
Keep the pistol's existing lock and interrupt checks separate from the repair.

The paddles finish before the employee stands. At contact, keep the eleven transforms that Jolt
solved. Start the same get-up motion when a fall ends on its own. Never restore the pose from
before the fall. A second hit or a grab must take the body from the pose on screen.

Let the chest react first. Use the direction of the fall to choose which side takes the weight.
Bring a hand and a knee under the body, plant the leading foot and extend the legs before the
shoulders settle. A worker still upright catches their balance without dropping to the floor.
Keep the joints connected as the trunk turns. Let the shoes follow the shins until the feet plant.
Finish with both arms free. A new question can arrive during the last step. Changing the arm
target then can move a wrist from the knee to the head in one frame. Once the employee has
balance, blend into the latest duty. Keep paper and tools out of the hands until the gesture ends.

Find space to stand near the fallen hips. Check the floor, headroom, furniture and the player.
Keep the return walk separate from the rise. The employee can wait for a clear path to the chair
while remaining visible and selectable at the place of recovery. The desk address never moves.
If the employee is held, wait for release. A stopped execution still needs the paddles or new work.

A throw can put someone behind a desk or outside the suite. A direct walk to either side of
the chair can then cross a wall. If both approaches fail, search for a detour in the current
physics world. Share this search with Grumbo. Check support under each step and sweep a capsule
between steps. Recheck each leg against the player and moved furniture before taking it.
Spread the search over simulation ticks and bound its storage. If there is no way through,
wait in place. A second fall cancels the route.

A bent limb can sweep through its stop even if both endpoints are legal. Check the elbow
and knee after the floor correction. Unwind excess flexion at the hinge without separating
the segments. Include falls that are still moving at paddle contact in this check.

During a roll, two short turns in world space can send the head and chest around opposite
sides of a half turn. Turn the chest relative to the hips and the head relative to the chest.
Carry the neck's initial bend through the first jolt. Raise the face as the body takes its
weight, then settle into the standing gaze.

## Shot and collision feedback

The eyes choose a destination. The barrel can still meet an obstacle beside the sight line.
Test the short path from the eyes to the barrel and the path from the barrel to that destination.
An obstruction gets the local impact. It cannot inherit permission to interrupt the selected employee.
At point-blank range skip a backwards trace.

Confirm a physical hit at the centre of the sight. Leave a gap for the aiming dot, the lock and
the next target. Four short diagonal strokes open and fade. A warm accent distinguishes a head hit.
Use the body part that absorbed the impact. A pressure wave only confirms when it arrives.
Group pellets from a shot. Exclude furniture, stamps and other office actions. The mark says
nothing about an execution or a server reply. Never turn an interruption into a kill indicator.

Keep the flash on the moving barrel through recoil, including the avatar's hand. Project a held
weapon through its own field of view. Leave smoke, the casing and a brief streak in world space.
Use the same contact for the physical impulse, sound and visible damage. Project chips onto the
visible surface near the contact. Attach damage to the prop so that moving or removing it leaves
no suspended mark. A hard collision can throw dust or sparks once. It cannot make a bullet hole.

A desk includes its own task chair. When the employee returns, place that chair upright at its original
position and clear its momentum. Record the correction in the same store as furniture edits. Use the
station's chair index and its original home pose. Keep this pose separate from the last saved position.
Avoid moving a seat through a player, another worker or a held object. Once clear, let the employee sit
again. Repair only the station that needs it.

The cloth between the chair uprights must support a falling head and stop an incoming shot.
Follow the lumbar curve with thin solid panels inside the upholstery, as on the freestanding
office chair. Keep the opening above the cushion clear. A single solid box around the frame
can catch the employee's legs and block a shot through the opening.

The impact can roll the chair back while the head still rests on it. Restoring it at the
first frame of the rise can push the backrest through the head. Check the chest and head
against the actual chair at its destination. A seated worker first leans forward to
unload the backrest, then brings the hips under the shoulders. Arms can overlap the armrests.
A sideways slump above the cushion can clear a tilted chair sooner than a fall under its wheels.

One fall often produces contacts on several parts of a chair, then another set as the wheels settle.
Play a distinct impact for a new collision. Do not make a contact that persists or chatters into a
loop of sound or repeated knockdowns. Keep nearby unrelated collisions audible. Bound the work and
memory used to group contacts. Clear that state with the physics world.
