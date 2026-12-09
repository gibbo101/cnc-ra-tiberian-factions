Weed Eater (TS [WEED]) in HD for Tiberian Factions: TSWEED
==========================================================

frames/     tsweed-0000.png ... tsweed-0031.png, 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-weed-hd-3d/   the 3D model, in its own zip (ts-weed-hd-3d.zip) next to this folder:
            tsweed.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.1: v3 in Nod's light grey, as the first Nod units (Luke, 12 Oct): tank light grey (150, 152, 156), hull mid grey (122, 124, 128).  v3: rebuilt to the standard of the GDI units final in the game and the Tick Tank, as the other Nod vehicles were,
on TS's voxel's layout (WEED.VXL, posed by its HVA) with Luke's reference art (TS's cameo, a fan-art sheet of it).
- Shape (src/weed3hd.py lists the parts): TS's big tank at the back as a domed hopper (a loft) with banded ribs, a
  mesh vent and a hatch on top, an antenna; under it a dark deck with a house-colour trim, the house-colour tool locker
  TS's plate reaches out to on the left, the light grey engine block with a louvred grille, tail lights and the two
  rear wheels; the black chassis and the dark body (bolted), TS's light grey block on its front left as an armoured
  panel, TS's dirty hopper mouth on its top as a grated intake glowing faint Tiberium green, the cab on its front right
  with dark windows and an amber beacon; the dark front fender over four small wheels with a house-colour trim along
  its sides; the cutter across the front as two toothed scoops (the art's): dark armoured hoods (Luke: no house colour,
  no lights there), dark mouths, steel cheeks, a row of steel teeth along each lip; the runners at the ends.
- Colours: dark body and tank, light grey panels and engine, steel teeth and runners; TS's large house-colour areas
  (the plate, the tray, the fender) as trims (all house colour read as a toy), house colour pure green 0,214,0
  x (1 + 1.1 grain), plain, and the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet at a step or a
  fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.90 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192, 191) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's Weed Eater stands on the tips of its cutter's runners, its wheels a voxel above the
  ground; the model is lowered 1.0 voxel (5.3 px) so its wheels and cutter stand on the ground and the shadow meets
  them, the runners' tips raised to the ground.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the camera fill on the sides
  facing the camera as on the other units.  The game draws this canvas at two thirds (8 canvas px per classic
  pixel), so the outline, the shadow's blur and the contact shadow are 1.5 times as wide on the canvas.
- Colours brightened by 1.25 from TS's palette so its ochre comes out as the HD buildings' ochre; whites held at white
  paint; grime rising from the ground on the lower hull.


Shadow
------
Every frame has the unit's shadow, black at alpha 191 (75%), blurred, falling to the right and a little towards the
camera, as long as the buildings', the harvester's and the Devil's Tongue's.  Within 14 px of the canvas edge it fades
out.

No muzzle.txt
-------------
TS's Weed Eater has no weapon (it gathers Tiberium veins and unloads at the Tiberium Waste Facility, 15-NAWAST in the
buildings hand-off), so there is no fire point to list.  The .glb carries a marker at the cutter's front edge
(cutter_edge) in case a gathering effect wants one.

Off-centre, as in TS
--------------------
WEED.HVA places the Weed Eater 3.5 voxels to its right of the unit's position (and 2 forward); TS draws it there,
so it turns about a point beside its centre line.  The frames keep that (the unit's position is the HVA origin at
the canvas centre, as the hand-off asks); if it reads oddly in game, centring it is a one-line change in
src/weed3spec.py (shift the model) and a re-render.


3D model (ts-weed-hd-3d/)
-------------------------
- Nodes: WeedEater > unit_facing_east > a node per part (tank, ribs, vent, hatch, deck, trims, locker,
  engine, wheels, chassis, body, panel, intake, cab, windows, beacon, fender, scoops, hoods, cheeks, teeth, runners); the empty marker node cutter_edge is the
  cutter's front edge.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.975).
- The file passes Khronos's glTF validator with no errors or warnings (its note is the empty marker node).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.1: back to Nod's light grey (Luke, 12 Oct: Nod started light grey; only the Stealth Tank stays dark): tank light grey (150, 152, 156), hull mid grey (122, 124, 128).
- v3 replaces v2 (and v1): the rebuild to the GDI standard (Luke, 9 Oct: v2 read as a plastic toy); the scoops' house-
  colour hoods and work lights taken off (Luke).
- Kept TS's asymmetry (the tank and cab right of the centre line, the locker on the left, the light grey block on the
  front left) and the HVA's offset (above).
- TS's cutter as two toothed scoops (the art's); TS's large house-colour areas as trims.
- Lowered a voxel onto its wheels, the runners' tips raised to the ground (above).
- No muzzle.txt (no weapon).


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 07-WEED/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), materials, the renderer (the reference look), .glb
  hdlook.py              the reference look's surface detail: joints, bolts, louvres, glass
  weed3hd.py             the Weed Eater's parts in WEED.VXL's layout;  weed3spec.py  its place, previews, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py weed3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py weed3spec render 0 1      renders frames/
