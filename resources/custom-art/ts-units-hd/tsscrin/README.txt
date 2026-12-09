Banshee (TS [SCRIN]) in HD for Tiberian Factions: TSSCRIN
=========================================================

frames/     tsscrin-0000.png ... tsscrin-0031.png, 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), no shadow
muzzle.txt  the two cannons' muzzles on the canvas for each frame, and TS's FLH
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the Orca Fighter (HD), the HD harvester and EA's TD Orca, as the game draws them
ts-scrin-hd-3d/   the 3D model, in its own zip (ts-scrin-hd-3d.zip) next to this folder:
            tsscrin.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.3 (Luke, 12 Oct, from the Banshee render he sent): the wings shaped a little more like a shell (the outer rim
drooping, the top fuller, the prongs lower at their tips), two lamps between the plasma cannons, and the engines' glow
as an overlay for flight (engine/, below), and lift jets for take-off and landing (lift/).  v3.2: rebuilt to the standard of the GDI units final in the game, as the other Nod vehicles were, on TS's
voxel's layout (SCRIN.VXL, posed by its HVA), with Luke's reference art (the Reborn Banshee, the Tiberium Icestorm Banshee MkII, a C&C3-style
model).
- Shape (src/scrin3hd.py lists the parts): the horseshoe wing curved like the art's, a thin rim drooping low and the
  top rounding up to the body, the prongs thinning and drooping to dark tips (claws), panel joints; TS's black vents as
  louvred intakes on the prongs, a louvred vent panel on each wing's rear flank, nav lights; TS's cockpit (Luke) as its
  long rounded capsule, high and wide at the back, its top sloping down the front into the notch, light grey behind and
  mid grey on the slope with a black hexagonal window where TS's black eye is; two engine nacelles on top at the back
  where TS's dark ridges are (intakes in front, nozzles behind); the dark body under it with TS's twin exhausts; twin
  plasma cannons under the nose in the notch (the art's).
- Colours: the Harpy's dark gunmetal on the wing, darker greys on the body, nacelles, cannons and prong tips, TS's
  light grey on the cockpit; house colour pure green 0,214,0 x (1 + 1.1 grain) as trims only: a line along each wing,
  a ring round each nacelle's intake, a band round the cockpit's back; the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet, ambient occlusion
  cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.86 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  voxel's origin (TS's HVA origin) at canvas (192, 191): the scale and place the hand-off gives (the Orca Fighter's).
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the camera fill on the sides
  facing the camera as on the other units.  The game draws this canvas at two thirds (8 canvas px per classic
  pixel), so the outline is 1.5 times as wide on the canvas.
- Colours brightened by 1.25 from TS's palette so its ochre comes out as the HD buildings' ochre; whites held at white
  paint.  It flies, so none of the ground's grime or occlusion that the ground units carry low on the hull.


Shadow
------
None baked: in flight the game lifts the frame by the aircraft's height and draws its shadow from the same
frame, darkened, on the ground.  The outline is the units' dark outline, so the silhouette reads as a shadow too.

Engine glow (engine/)
---------------------
engine/tsscrin-engine-0000.png ... -0127.png: the engines' plumes for flight, an overlay drawn over the body frame:
frame = facing x 4 + step (0-3), the four plumes (the two nacelle nozzles on top at the back, the two body exhausts)
flickering over the 4 steps.  Each is on the body frames' canvas and place, drawn exactly over its body frame (the
body hides what is behind it): a hot cyan-white core and a soft blue glow round it.  Draw it while the Banshee flies,
stepping the 4 frames (about 2 ticks a step looks right), and leave it off when it lands.  previews/engine.gif shows it.

lift/tsscrin-lift-0000.png ... -0127.png: the lift jets for take-off and landing (Luke), the same layout (facing x 4 +
step): four jets of light pointing down out of ports under the belly and the wing roots, their glow spilling out from
under the craft.  Draw it over the body (with the engine glow) while it rises or settles; previews/lift.gif.

Fire points
-----------
The HD model has two plasma cannons under its nose (the art's); muzzle.txt lists their muzzles, and TS's own
PrimaryFireFLH=0,32,0 taken literally at this canvas's scale (192 px a cell, 256 leptons a cell): the unit's centre,
3.8 voxels to its right, at the height of its position.  L is read as positive to the unit's right.


3D model (ts-scrin-hd-3d/)
--------------------------
- Nodes: Banshee > unit_facing_east > a node per part (wings, prong tips, lines, vents, body, exhausts, nacelles,
  cockpit, its front, window, cannons); the empty marker nodes fire_flh, muzzle_right_cannon and muzzle_left_cannon
  are the points in muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and ellipsoids), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.982).
- The file passes Khronos's glTF validator with no errors or warnings (its 3 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.3: shape adjusted towards the Banshee render (wing rim drooping, fuller top, lower prong tips); two white lamps
  on a dark bridge between the plasma cannons; the engine glow as its own overlay (engine/), so it can show only in
  flight (the colour stays the dark v3.2 scheme, Luke).
- v3.2 replaces v2 (and v1): the rebuild to the GDI standard.  During the design: a flat sleek wing with an egg pod
  (v3), curved wings and the art's details (v3.1); Luke: TS's cockpit shape (v3.2).
- TS's house-colour prongs as a line along each wing (Luke: trims, not areas); the art's red wings likewise.
- TS's olive-brown edge speckle left out.
- Twin cannons added under the nose (the art's; TS's voxel shows none); muzzle.txt lists them and TS's FLH.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 10-SCRIN/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), their materials, the renderer and the .glb
  hdlook.py              the panel detail (joints, bolts, louvres) and the glass
  scrin3hd.py            the Banshee's parts on SCRIN.VXL's layout (and the engines' plumes);  scrin3spec.py  its place,
                         previews, muzzle.txt, README;  scrinengine.py  the engine overlay (engine/)
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py scrin3spec frames 0,24 4 out          draws frames
    PKG=out python3 ndeliver.py scrin3spec render 0 1     renders frames/
