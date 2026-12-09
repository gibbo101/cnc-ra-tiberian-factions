Mobile Stealth Generator (TS [SGEN]) in HD for Tiberian Factions: TSSGEN
========================================================================

frames/     tssgen-0000.png ... tssgen-0031.png, 32 frames on a 448 x 448 canvas (grown from 384 x 384 so every facing fits), each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-sgen-hd-3d/   the 3D model, in its own zip (ts-sgen-hd-3d.zip) next to this folder:
            tssgen.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.3: v3.2 with the deployed generator's four solar panels carried flat on the roof (Luke, 12 Oct); v3.2: rebuilt to the standard of the GDI units final in the game and the Tick Tank, as the other Nod vehicles were,
on TS's voxel's layout (SGEN.VXL, posed by its HVA), with Luke's reference art (TS's cameo, the TS film, a Nod 3D model).
- Shape (src/sgen3hd.py lists the parts): TS's ball over the back half as TS's voxel has it (Luke): house colour in
  panels, TS's grey band round its upper half (higher at the back) with bolts along it, its grey back, the house plate
  at its front foot; the light grey body under it with louvres and the two fins sweeping back, tail lights; big tyres
  with rims under dark housings and guards (each with a house stripe), dark struts; two light grey segments, ribbed
  across their tops (the Nod model's), TS's two house stripes on each, a bellows between them, a hatch; on their roofs
  four house-colour solar panels in dark frames, lying flat (the deploy lifts and tilts them); TS's open-frame
  cab as a glazed canopy (Luke: match TS's cab) on a low nose: a grey roof with TS's house band across it, dark glass
  on every side, grey pillars, the raked windscreen down to the nose tip, headlamps; the front roller.
- Colours: TS's own, brightened by 1.25: light and mid greys, dark housings, dark glass; house colour pure green
  0,214,0 x (1 + 1.1 grain) where TS's remap voxels are (the ball, the plates, the stripes, the roof band), and the
  -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet at a step or a
  fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.90 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (224, 223) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's voxels sit 3.55 voxels above the HVA origin (the lowest voxels), so the model is lowered onto the
  ground (by 18.8 px): it stands on the ground and the shadow meets it.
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

Canvas
------
448 x 448, grown from 384 by 32 px on every side, the unit's position still at the centre (224, 223).  The vehicle
is 50 voxels long and sits off-centre along its length (28.8 voxels behind its position, 20.4 ahead): on 384 its
fins came within 3 px of the left edge facing east-south-east (frame 22) and its shadow ran 33 px past the right edge
facing west (frames 6-10).  On 416 the vehicle fits but the shadow still ran 17 px past; on 448 everything fits,
the shadow's tip just reaching the canvas's soft edge facing west.

No muzzle.txt
-------------
TS's Mobile Stealth Generator has no weapon: it deploys into the deployed Mobile Stealth Generator (16-MSTL in the
buildings hand-off), whose build-up starts from this vehicle.  The .glb carries a marker at the top of the dome
(dome_top) in case the stealth field wants one.


3D model (ts-sgen-hd-3d/)
-------------------------
- Nodes: MobileStealthGenerator > unit_facing_east > a node per part (ball, band, bolts, back, front plate, body,
  fins, tyres, rims, housings, guards, stripes, struts, front roller, belly, segments, bellows, nose, canopy, roof,
  pillars, lamps); the empty
  marker node dome_top is the top of the dome.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes, cylinders and the dome's ellipsoid), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.985).
- The file passes Khronos's glTF validator with no errors or warnings (its note is the empty marker node).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.3: the solar panels the deployed generator raises (16-MSTL) ride flat on the middle segments' roofs, over
  TS's house stripes (Luke).
- v3.2 replaces v2 (and v1): the rebuild to the GDI standard.  During the design: a dark dome (v3), then an upright
  disc from the art (v3.1); Luke: a ball as the voxel, and TS's cab (v3.2).
- TS's voxel has one frame (SGEN.HVA): nothing on the driving vehicle animates; the deployed generator (16-MSTL,
  buildings) is where any effect goes.
- The wheels' caps drawn as dark guards with a house stripe (TS's are house colour).
- The canvas grown to 448 (above); the model lowered 3.55 voxels onto the ground (TS's voxel floats above its
  position).
- No muzzle.txt (no weapon).


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 08-SGEN/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids, wheels), their materials, the renderer
                         and the .glb
  sgen3hd.py             the Mobile Stealth Generator's parts in SGEN.VXL's layout; mstl5hd.py adds the roof panels
                         (and the deploy);  sgen33spec.py  its place, previews,
                         README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py sgen33spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py sgen33spec render 0 1      renders frames/
