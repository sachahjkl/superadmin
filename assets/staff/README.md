# Staff anatomy

`native/staff_anatomy.hpp` contains a reduced half head and scalp radii from
[MakeHuman hm08, MPFB2 base.obj](https://raw.githubusercontent.com/makehumancommunity/mpfb2/30c159e4632ce72a6c0c6ec9650987cf432608cc/src/mpfb/data/3dobjs/base.obj).
Data Collection AB, Joel Palmius and Jonas Hauquier released the mesh under
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) in September 2020.

The source is the positive X half of the body group above Y = 6.15.
The conversion split quads into triangles and collapsed edges with a quadric error metric.
It preserved extra detail around the eyelids and mouth. An elliptical cap closes the cut at the neck.
The coordinates use
(0, 7.29, 0.55) as the origin. Radial samples exclude the ears to fit the hair.
The game mirrors the mesh and fits the features to each employee.
