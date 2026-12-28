# Field repairs

## Passive joints

Keep the animated anchors at handoff. Measure elbow and knee flexion from straight in the plane
of the two segments. A straight arm bends forward and a straight leg bends back. Use trunk axes
for the other joints. A seated worker and a standing worker share the same relaxed posture.
Let contacts and gravity overcome the weak pull. Increase viscous damping near each hard stop.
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

| Joint | Rest (degrees) | K | D | Cap |
| --- | ---: | ---: | ---: | ---: |
| Spine | 7 | 17 | 3.2 | 32 |
| Neck | 6 | 1.7 | 0.34 | 6 |
| Shoulder | 18 | 4 | 0.75 | 12 |
| Elbow | 38 | 2.6 | 0.32 | 7 |
| Hip | 24 | 8 | 1.8 | 24 |
| Knee | 32 | 5 | 0.85 | 16 |

Halve K, D and the cap for axial rotation. Above 75% of the distance from the centre to a stop,
raise D quadratically to five times its base value. Measure swing and twist in Jolt's half-angle
coordinates. Keep K constant to avoid storing extra energy at a stop. A fast limb can pull the
anchors apart in one tick. Give its island more solver iterations above 7 m/s or 20 rad/s.

- [Upper limb simulation, table 1](https://pmc.ncbi.nlm.nih.gov/articles/PMC5541859/):
  shoulder flexion 10.80/0.756 and elbow 8.67/0.607 give scales for K/D. Use about a third of K.
- [Neck model, table 1](https://pmc.ncbi.nlm.nih.gov/articles/PMC6023174/):
  eight springs in series give about 1.72/0.172 for slow bending. Double D for the single head body.
- [Pendulum test, table 2](https://pmc.ncbi.nlm.nih.gov/articles/PMC1693559/):
  scaling 1.32/0.014 by 1.70⁵ gives 18.74/0.199. Effective stiffness can include gravity.
  Use about a quarter of K because Jolt applies gravity separately. Tune D for contact and settling.
  The spine and hip values and all caps come from game tuning.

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

## Shot and collision feedback

The eyes choose a destination. The barrel can still meet an obstacle beside the sight line.
Test the short path from the eyes to the barrel and the path from the barrel to that destination.
An obstruction gets the local impact. It cannot inherit permission to interrupt the selected employee.
At point-blank range skip a backwards trace.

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

One fall often produces contacts on several parts of a chair, then another set as the wheels settle.
Play a distinct impact for a new collision. Do not make a contact that persists or chatters into a
loop of sound or repeated knockdowns. Keep nearby unrelated collisions audible. Bound the work and
memory used to group contacts. Clear that state with the physics world.
