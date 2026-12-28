# Office artwork

`froment.svg` combines the [official icon](https://froment.software/brand/icon-192.png) with the black
lettering from the owner's two-line polo artwork (`logo-lettre-deux-lignes-noir.svg`). The coffee mugs use
this print on both sides. `icon-192.png` is the original file. The logo belongs to Froment Software.
The lit signs use `neon.css` to apply white lettering and a soft halo. Both versions use the same icon.
`courtyard.svg` diffuses the same artwork to light the backplate and the air around the raised letters.

`panorama.jpg` joins four views of the training office. Regenerate it with
`./build/admintool panorama assets/panorama.jpg` after building the game.
The office posters in `notices/`, the paintings and the rug in `executive/` were made for this game.
The four technical posters use original diagrams and examples. Their sources are:

- `curves.svg`: Eric Lengyel, [GPU-Centered Font Rendering Directly from Glyph Outlines](https://jcgt.org/published/0006/02/02/), 2017.
- `hilbert.svg`: David Hilbert, [the construction of the space-filling curve](https://doi.org/10.1007/BF01199431), 1891.
- `syntax.svg`: Aho, Lam, Sethi and Ullman, *Compilateurs*, second edition. The example uses a postorder traversal.
- `dijkstra.svg`: E. W. Dijkstra, [A note on two problems in connexion with graphs](https://doi.org/10.1007/BF01386390), 1959.

The owner supplied the photograph for `executive/founder.jpg` and retains its rights. The painted
costume and background replace the room and clothing in the photograph. Keep the original private.
`executive/portrait.svg` is the portrait of Grumbo in the company archives.
The action icons and equipment previews use the original models in `tools/` and `native/`.

The first-person hand cutouts come from photographs the owner supplied for Superadmin. The owner retains
the rights to these photographs. The packaged images contain only the hands, sleeves and wristwatch.

## Surface scans

These are the original 1K JPEG diffuse and OpenGL normal maps from [Poly Haven](https://polyhaven.com/license).
The artists published them under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).

| Asset | Artist |
| --- | --- |
| [Blue Metal Plate](https://polyhaven.com/a/blue_metal_plate) | Rob Tuytel |
| [Cotton Jersey](https://polyhaven.com/a/cotton_jersey) | colormass and Rico Cilliers |
| [Brown Leather](https://polyhaven.com/a/brown_leather) | Rob Tuytel |
| [Denim Fabric 04](https://polyhaven.com/a/denim_fabric_04) | colormass and Rico Cilliers |
| [Painted Plaster Wall](https://polyhaven.com/a/painted_plaster_wall) | Amal Kumar |
| [Poly Wool Herringbone](https://polyhaven.com/a/poly_wool_herringbone) | colormass and Rico Cilliers |
| [White Oak Veneer](https://polyhaven.com/a/white_oak_veneer) | Jenelle van Heerden |
| [Terrazzo Tiles](https://polyhaven.com/a/terrazzo_tiles) | Amal Kumar |

`native/building.cpp` places each pair of maps in matching atlas cells. Keep the two files together.

## Sound recordings

The game uses 48 kHz mono Ogg Vorbis recordings. The source lists give each creator, licence and edit.

- [Weapons, impacts and electricity](sound/action/SOURCES.md)
- [Footsteps, clothing and contact sounds](sound/foley/SOURCES.md)
- [Keyboards, doors and office equipment](sound/office/SOURCES.md)
- [Ambience, machinery and radio](sound/rooms/SOURCES.md)
- [Coffee, water and Grumbo](sound/water/SOURCES.md)
