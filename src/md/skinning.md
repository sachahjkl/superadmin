# Articulated surfaces

A physics joint and a visible seam serve different purposes. Keep eleven rigid bodies for picking,
impulses and ragdolls. Skin the visible character across those joints. A bend must not expose a cap
or a gap between adjacent cylinders. Preserve actual clothing edges, stitched panels and cuff bands.

The floor worker joins the contours of a sleeve or trouser leg before it sends the mesh to the GPU.
It gives the bend a set of cross sections shared by both bones. Interpolate the bone poses as rigid
transforms. Linear interpolation of the vertex positions pinches a tube shut as the bend approaches
a half turn. Keep hand tools, badges, fingers and shoes fixed to their own bones.

Use the same skinning calculation for depth and colour. Transfer a small palette of bone transforms
for each visible character. Do not send vertex arrays again when a pose changes. The worker makes
Grumbo once because he has the same body on every floor.

## The neck

A separate neck cylinder can pierce the back of the skull when the head turns. Extend the skull
surface down to the inside of the collar. Keep the chin and the throat on different curves, with
a shorter transition under the jaw and a long shallow curve through the nape. The first ring inside
the collar follows the chest. The jaw, expression and ears follow the head. Adjacent rings share both
positions and normals, even when the head turns to look past a stack of papers.

Use one rest frame for all eleven bones. The worker combines them into one vertex stream per material pass.
The second texture coordinate can hold two bone indices and one weight because only held tools need edge
coordinates. Blend dual quaternions on the same hemisphere. This preserves the thickness of a bent elbow
and keeps the collar fixed when a ragdoll moves. Badge and patch lettering stays on the chest.
