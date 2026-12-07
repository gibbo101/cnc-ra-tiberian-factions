# Units drawn live from their models

**Status:** Design. A dev-only probe (`redalert/tf_unit_render.cpp`, `TF_DEV_BUILD` only) draws ten TS GDI ground
units in a match from their HD models on the GPU, in place of their sprite frames, and tilts them on TS ramps. Live
and sprite match: colour within 1 to 4 levels of 255, silhouette overlap 0.976 or better, shadows included. Played on TS maps on
the desktop and the Steam Deck. Not in any release.
**Open:** the Titan (a walker: its legs stay sprites); TS Nod's tilting vehicles; Windows; many live units at once;
the GPU path's extra video memory; the probe's mode and mesh files becoming part of the build; a switch on the
Settings page (`player-settings.md`) before it ships. Only ground units are drawn live; TD and RA units need 3D models
first.

## Why

Tiberian Sun's maps have height. On a slope TS tilts its vehicles to the ground: it draws each voxel model at the
unit's facing, turret angle and tilt into a buffer, shows that buffer like a sprite, and keeps each finished picture
under a key made from its pose, so a pose is drawn once (OpenTS `TechnoClass::Draw_Voxel`, `techno.cpp`). Infantry
are sprites and never tilt; buildings stand on level ground. A landed aircraft is drawn level, only its shadow
following the ground (OpenTS `FlyLocomotionClass::Draw_Matrix`), so aircraft stay sprites. Hovercraft tilt.

Remastered's art is pre-rendered frames, one texture each, all loaded at start-up (`sprite-memory.md`). Tilt as
frames would multiply every vehicle's art by the number of slope directions. Drawn live, a unit needs only its model.

## How a picture reaches the launcher

The launcher fetches every picture it draws through one tile lookup. The probe redirects it, and for a live unit
points the tile's texture at a picture drawn from the model on the launcher's own GPU device, once per tile, at the
tile's first lookup. A tilted pose is an extra shape with a 4x4 placeholder frame. The launcher side, with its
addresses and traps, is the field manual's
[Drawing units live from 3D models](https://github.com/gibbo101/remastered-modding-field-manual/blob/main/clientg-ram/drawing-units-live-from-models.md).

## The units

Each unit's blocks are runs of 32 facing frames; shape n of a block faces north turned n times 11.25 degrees
anticlockwise. Centres are canvas pixels, fitted to the shipped frames (`LIVE_UNITS` in `tf_unit_render.cpp`).

| Unit | Canvas, px a cell | Drawn live | Centre | Shadow |
|---|---|---|---|---|
| Hover MLRS (`TSHVR`) | 192, 96 | hull 0-31, rack 32-63 about its pivot | (95.5, 106) | its shadow frames stay |
| Amphibious APC (`TSAPC`) | 384, 192 | land hull 0-31, water hull 32-63 | (191, 226.35), (191.5, 194) | thrown, land hull |
| Titan (`TSTITN`) | 448, 192 | upper body 96-127; legs 0-95 stay sprites; no tilt | (224, 365) | none |
| Disruptor (`TSSONIC`) | 448, 192 | hull 0-31, dish 32-63 | (222.5, 245.976), (222.5, 246) | thrown, hull |
| MCV (`TSMCV`) | 384, 192 | hull 0-31 | (192, 215) | thrown |
| Mobile Sensor Array (`TSLPST`) | 384, 192 | hull 0-31 | (191.5, 233.08) | thrown |
| Mobile EMP (`TSMEMP`) | 384, 192 | hull 0-31 | (191.01, 216.856) | thrown |
| Mobile War Factory (`TSMWAR`) | 384, 192 | hull 0-31 | (191.65, 240.719) | thrown |
| Harvester (`TSHARV`) | 384, 160 | harvesting 0-31, unloading 32-63 | (188, 214.5) | cast, both |
| Mammoth Mk. I (`TS4TNK`) | 512, 192 | hull 0-31, turret 32-63 | (255.5, 276.149) | thrown, hull |

## The models

**The mesh** (`scripts/probes/ts_way_3d_mesh.py`, Blender) splits a model from
`asset-packs/TS-HD-Graphics-Pack/3d/` into its hull and turret (the node named `rack`, `turret` or `upper_body`; a
second model adds its hull as another part), keeps house-colour faces apart from the rest, thins them, and writes
TFM1: triangles in cell units (x east, y north, z up, facing east, each part about its pivot), plus every sprite
frame's crop as the compressed pack pads it. `ts_way_3d_turn.py` turns a mesh by quarter turns, and
`ts_way_3d_check.py` scores a mesh's 32 headings against the sprite frames.

**The look** (`scripts/probes/ts_way_3d_bake.py`) is baked from each unit's own art renderer (the TS units' HD
hand-off). The script runs the unit's own frame with the renderer's ray cast swapped for the unwrapped model's
texels, so its posing, bevels, sky occlusion and materials fill the atlases, and reads its light, gloss, ambient
occlusion and outline off its shader calls. It writes TFM2: the TFM1 plus, per vertex, u, v and the art's height;
per part, three RGBA8 atlases (paint and bump, glow and gloss, normal and sky occlusion) at 12.5 texels a voxel, and
16 floats of the art's lighting.

**The Harvester** was drawn by a heightfield renderer, not from voxels, so its mesh is that heightfield
(`scripts/probes/ts_way_3d_bake_hd.py`): the art's blurred height and slabs sampled every art pixel at mod frame 24,
each texel evaluated by the renderer's own scene. Its ground footprint is written as extra triangles at an art height
of -1000, flat at z = 0, which the loader keeps apart for its cast shadow.

## Drawing

On the GPU (`redalert/tf_mesh_gpu.cpp`), as the art's renderer draws a sprite frame, for each pose:

1. A 1024 x 1024 depth map from the art's light, for the unit's shadow on itself.
2. The surface at 4 x 4 samples a pixel, lit from the atlases with the part's own light, gloss and sky occlusion.
3. The outline: a dark ring (28 of 255, at least 0.55 alpha) five samples wide round the silhouette.
4. Down to one sample a pixel, straight alpha.
5. The shadow, as the unit's art has it:
   - **thrown**: the silhouette in black, thrown (4, 22) canvas pixels, blurred (sigma 3), at alpha 191, as the pack
     scripts lay it under every ground vehicle;
   - **cast** (the Harvester): the art's own ground shadow, its light's shadow map tested on the tilted ground (bias
     0.8 art pixels), blurred 1.5 pixels at alpha 0.70, with a 7-pixel contact shadow round the footprint at 0.5.

A software rasteriser (`redalert/tf_mesh_raster.cpp`) draws a model flat-coloured; it stays for comparison.

The Deck GPU harness (`scripts/probes/ts_way_3d_gpu_harness.cpp`, run in the game's Proton prefix) draws every
heading of a part as the game does, optionally into the game's own crop. Against the shipped frames:

| | Colour difference (of 255) | Silhouette overlap | Shadow, live / shipped |
|---|---|---|---|
| Fleet | 1.0 to 2.7 | 0.976 (Hover MLRS) to 0.999 | 0.96 to 1.00 |
| Harvester | 4.0, 3.2 | 0.992, 0.991 | 0.94, 0.98 |

The Harvester's gap is the art's blur: it smooths in screen space, so its softness turns with the facing, and one
mesh can't.

## Tilt

The DLL picks the shape. `TF_Tilt_Shape` (called from the map export in `dllinterface.cpp`) turns a live unit's flat
shape on a TS ramp into the flat shape plus the unit's frame count times the ramp type (`TF_Height_Ramp_Type`, TS's
types 1 to 20; 17 to 20 draw untilted, as in TS). `TF_Mesh_Ramp_Tilt` makes the rotation that sets the model flush
on that ramp from TS's corner heights. A turret's seat moves with the tilted hull (`TF_Tilt_Seat` in `unit.cpp`).

A tilted shape has no sprite frame, so `scripts/probes/ts_way_3d_tilt_tiles.py` writes placeholder tiles: a tile per
tilted shape added to the built `RA_UNITS.XML`, and a transparent 4x4 frame per shape added to a copy of `AMCV.ZIP`.
Each `.meta` gives the rectangle the pose is drawn in: the block's 32 crops together, grown by an eighth of the
canvas each side, rounded to multiples of 4 (`Tilt_Rect`).

## Running the probe

In a dev build, with the placeholder tiles deployed:

- `Documents/CnCRemastered/tf_unit_render_mode.txt`: `gpu` (or `cpu`, or `box` for a magenta box), then the asset
  names to draw live. Read once at start-up.
- `Documents/CnCRemastered/tf_unit_render_meshes/<name>.tfm2`, or `.tfm`: the meshes. They are built, not committed
  (tens of MB each).
- `tf_unit_render.log`: each live tile as it is painted, with its ramp and cost, and a bench of every pose of each
  unit at its first live tile.

On the Deck a pose costs 1 to 1.2 ms on the card in a batch, and a pose painted in a match is only submitted
(0.12 ms). With each pose kept, live units cost nothing measurable a frame.

TS maps need `-DTF_THEATRES=1` in `VC_CXX_FLAGS`, or the lobby hides them (`theatres-ra-style.md`).
