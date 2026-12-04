# Units drawn live from their models

**Status:** Design. A dev-only probe (`redalert/tf_unit_render.cpp`) draws three TS GDI units in a running match from
their HD models, in software or on the GPU, in place of their sprite frames: the Hover MLRS, the Amphibious APC and
the Titan's upper body.
**Open:** waits for a TS map with height (`theatres-ra-style.md`); then slope tilt from the DLL, a pose cache filled at
the loading screen, many units, the Steam Deck, Windows, the sprites' dark outline, the GPU path's extra video memory.
If maps and models prove out together, every ground vehicle (TS, TD and RA) is drawn from a model; aircraft, ships,
infantry and buildings stay sprites.

## Why

Tiberian Sun's maps have height. On a slope TS tilts its vehicles to the ground: it draws each voxel model at the
unit's facing, turret angle and tilt into a buffer, shows that buffer like a sprite, and keeps each finished picture
under a key made from its pose, so a pose is drawn once (OpenTS `TechnoClass::Draw_Voxel`, `techno.cpp`). Infantry
are sprites and never tilt; buildings stand on level ground.

Remastered's art is pre-rendered frames, one texture each, all loaded at start-up (`sprite-memory.md`). Tilt as
frames would multiply every vehicle's art by the number of slope directions. Drawn live, a unit needs only its model.

## How the launcher picks a unit's picture

The launcher is built on Petroglyph's GlyphX engine, a 3D engine: `SHADERS.MEG` ships its mesh, skinned-mesh,
house-colour and terrain shaders, and ClientG keeps its model loader (`ModelComponentClass::Load_Model`). C&C's
objects never use it. They are sprites looked up by name and shape: `RA_UNITS.XML` and `TILESETS.XML` map each
`AssetName` and `ShapeIndex` to frames, with no field for a model.

Every picture the HD renderer draws comes from one function, `CNC::TileMapClass::Get_Tile` at `0x174F4E0` in ClientG
1.153.745903 (`__thiscall`, a pointer to an interned name, the shape, a report flag; returns the tile). Fourteen call
sites reach it: terrain templates, overlays, smudges, infantry, vehicles, buildings and their build-up, and effects
all pass through. The probe redirects all fourteen.

A tile (0x1C bytes, vtable `0x1DEA0E0`, constructor `0x1748E90`) holds its frame set at `+0x08`, an animation at
`+0x0C`, and the frame's index at `+0x14`; `0x1749570` returns the frame's launcher texture, loading it on first
use. That texture keeps its D3D11 shader view at `+0x80`. Unit frames are trimmed to their art (the Hover MLRS's are
56 to 72 pixels wide) and load as BC7 sRGB from the compressed pack (`sprite-memory.md`), so a live frame is a new
RGBA texture of the same size, never a write into the BC7 one.

Names reach the lookup as name-table entries. `0x96D820` (cdecl) interns a name; it takes an MSVC `std::string`, not
a C string. `0x6F06F0` (`__thiscall` on the name reference) returns its characters.

What the probe shows:

- **A swap works live.** Handing back another name's tile draws that art in place of the unit's for the whole match.
- **A texture of our own draws.** Pointing a tile's shader view at a texture made in the DLL draws it in the unit's
  place, at the unit's position and facing.
- **House colour comes from the art's own colours.** The remap works on the house green the art paints its team areas
  in, not on the whole texture; a model's house areas drawn in that green take the owner's colour.
- **The lookup is cheap.** About 2,500 lookups a frame in a 1080p skirmish, together about 0.5 ms of a frame.
- **The launcher is limited by its CPU, not the GPU.** A TS GDI skirmish at 1080p on the desktop runs at 42 to 46 fps
  with the GPU at about 4% and ClientG using about 1.2 cores, in 3.4 GB of video memory.

## Drawing a model

**The mesh.** `scripts/probes/ts_way_3d_mesh.py` (Blender) splits a model into its hull and its turret (the node
named `rack`, `turret` or `upper_body`; a second model adds its hull as another part), splits each into its house-colour faces and the rest so thinning never blends the two,
thins them, and writes TFM1: triangles with one colour each, plus every sprite frame's crop as the compressed pack
pads it. The Hover MLRS keeps 8,000 triangles in its hull and 12,000 in its rack; fewer lose the rack's antennas.
Colours are the model's `COLOR_0` as stored.

**The camera and light** are the models' own: orthographic, 32 degrees above the ground, looking north, and the mod's
one light (`remastered-modding-field-manual`'s rebuilding page) at 0.81 of its strength, which matches the shipped
sprites. Shape n of a block faces north turned n times 11.25 degrees anticlockwise. Each unit's blocks, fitted to its
shipped frames by `scripts/probes/ts_way_3d_harness.cpp` and `ts_way_3d_check.py`:

| Unit | Canvas, px a cell | Drawn live | Centre | Overlap |
|---|---|---|---|---|
| Hover MLRS | 192, 96 | hull 0-31, rack 32-63 about its pivot | (95.5, 106) | 0.98, 0.97 |
| Amphibious APC | 384, 192 | land hull 0-31 with its shadow, water hull 32-63 (`apc-water.glb`) | (190.5, 226), (191.5, 194) | 0.98, 0.96 |
| Titan | 448, 192 | upper body 96-127 about its pivot; the walking legs 0-95 stay sprites | (224, 365) | 0.93 |

A ground hull's baked shadow is drawn as the pack scripts lay it: its silhouette in black at alpha 191, thrown
(4, 22) canvas pixels. Turrets and the water hull carry none, and the Hover MLRS keeps its shadow frames.

**The two drawers** share that maths:

- **Software** (`redalert/tf_mesh_raster.cpp`), as TS did: a depth-buffered rasteriser, 2x2 supersampled, its float
  maths on SSE2.
- **GPU** (`redalert/tf_mesh_gpu.cpp`): D3D11 shaders compiled at start-up by `d3dcompiler_47.dll` (Proton ships
  one), drawn 4x multisampled on a deferred context whose command list is executed with the launcher's state restored.

Measured in a TS GDI skirmish on the desktop, every live pose of each unit drawn once:

| Unit | Software, a pose | GPU, waiting for the card each time | GPU, one batch |
|---|---|---|---|
| Hover MLRS (64 poses) | 4.0 ms | 0.24 ms | 0.10 ms |
| Amphibious APC (64 poses) | 7.6 ms | 0.25 ms | 0.23 ms |
| Titan's upper body (32 poses) | 10.2 ms | 0.29 ms | 0.09 ms |

The software cost grows with the frame's size; the GPU's barely moves. The GPU's first draw of a session takes 12 to
34 ms while the driver builds its pipeline. A pose drawn in a match is only submitted (0.1 to 0.4 ms) and the card
draws it with the frame: waiting for the card there instead stalls about a whole frame, 20 ms, behind the launcher's
own queued work. With each pose drawn once and kept, the live units cost nothing measurable per frame: the same
match held 41.9 fps with sprites, 41.8 drawn in software and 42.1 on the GPU. ClientG's video memory read 3,432 MiB
with sprites and in software, and 3,688 MiB, exactly 256 MiB more, on the GPU; the textures it draws come to a few
MB, so the rest is to be explained.

## The plan

1. **Tilt from the DLL:** the DLL encodes slope in the shape it exports (facing plus 32 times the slope type), and the
   hook decodes it into the model's rotation.
2. **A pose cache, as TS's:** each pose drawn once and kept; the common poses drawn at the loading screen, so a match
   never waits on a draw, including the GPU's first.
3. **More units:** the Disruptor next; then many units turning at once, measured on the desktop and a Steam Deck.
   The GPU path's extra 256 MiB of video memory measured there too.
4. **Windows:** the same build on Windows, where `d3dcompiler_47.dll` comes with the system.
5. **The outline:** the sprites' thin dark ring round every silhouette.

The HD sprites were rendered from the models in `asset-packs/TS-HD-Graphics-Pack/3d/`, whose turrets, racks and
legs are separate parts. Drawn live through the camera that made the sprites, a pose fills the same trimmed frame the
sprite did, so the launcher's draw offsets still hold.

TS's Titan and Wolverine are sprites with a voxel gun on top (`ART.INI [MMCH] Voxel=no`, `WalkFrames=15`; OpenTS
draws `AuxVoxel2` over the body). Done TS's way, a walker keeps its sprite walk and only its gun is drawn live.

Units without a model keep their sprites. They still rise with the ground by the height shift every raised object
uses; only the tilt needs a model.
