Attack Buggy (TS [BGGY]) in HD for Tiberian Factions: TSBGGY
============================================================

frames/     tsbggy-0000.png ... tsbggy-0031.png, 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
muzzle.txt  the gun's muzzle on the canvas for each frame: the two barrels' tips and the point between them
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-bggy-hd-3d/   the 3D model, in its own zip (ts-bggy-hd-3d.zip) next to this folder:
            tsbggy.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.3: rebuilt to the standard of the GDI units final in the game (the Titan, the Disruptor, the Hover MLRS, the
Mammoth Mk. II) and the Tick Tank (Luke, 9 Oct: v2 read as a plastic toy).  TS's voxel (BGGY.VXL, posed by its HVA) is the guide (Luke:
the only buggy art out there strays from TS's design); the parts are modelled clean in its layout, and the shape goes
off the voxel where Luke asked.
- Shape (src/bggy3hd.py lists the parts): four big off-road tyres at TS's size and place (block tread, rounded
  shoulders, dished light rims with five lug nuts and a cap); a faceted tub between them on a darker belly pan,
  tucked in at the top; a hood sloping down to a louvred grille, with a louvred scoop; TS's light grey as a tube
  frame (a rail along each top edge running down to the headlamps, two posts and a step bar a side); TS's big black
  cockpit as a glazed canopy over most of the middle (x 10-23.6 of the voxel; Luke: v2's was too small), a raked
  windscreen, its frame (pillars, roof edges, header, sill) in the body's grey (Luke); round headlamps on posts at the front corners (TS's white voxels); TS's house-colour
  parts: the side pods between the wheels (a dark strap, a filler cap), the front bumper, the gun housing with its
  cheeks; the twin machine guns on a light grey cradle (dark bodies, perforated jackets, flash hiders), ammo boxes
  on the housing's sides; an engine deck with louvres, a grille on the back, two exhausts and red tail lights; the
  aerial on a base.  Panel joints and bolts on the body; house colour plain, as on the GDI units.
- Lower than TS (Luke: TS's is lower than v2; lower again twice): everything above the tub's foot is 1.6 voxels
  lower than the voxel has it, the tub's sides squeezed to match, so the canopy's roof sits below the wheels' tops;
  the wheels keep TS's size.
- Colours: TS's own, from UNITTEM.PAL, brightened by 1.25: a mid grey body, darker belly, light grey frame, dark
  tinted glass with the sky faintly in it, dark rubber, the headlights lit; house colour pure green 0,214,0
  x (1 + 1.1 grain) where TS's remap voxels are, and the -trim masks cover exactly that.
- Light: the buildings' light, satin paint (a third of v2's sheen), crisp bevelled edges, a thin dark line where
  parts meet at a step or a fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.88 (src/ndeliver.py check): lower
than the voxel on purpose.

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192, 191) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's voxels sit 0.26 voxels above the HVA origin (the lowest voxels), so the model is lowered onto the
  ground (by 1.4 px): it stands on the ground and the shadow meets it.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the camera fill on the sides
  facing the camera as on the other units.  The game draws this canvas at two thirds (8 canvas px per classic
  pixel), so the outline, the shadow's blur and the contact shadow are 1.5 times as wide on the canvas.
- Colours brightened by 1.25 from TS's palette so its ochre comes out as the HD buildings' ochre; whites held at white
  paint; grime rising from the ground on the lower hull.


Shadow
------
Every frame has the unit's shadow, black at alpha 191 (75%), blurred, falling to the right and a little towards the
camera, as long as the buildings', the harvester's and the Devil's Tongue's.  The aerial's thin shadow runs furthest:
facing north-west to west it reaches the canvas's last 14 px, where it fades out (below alpha 128 there, so the game
drops it).  The buggy itself is well inside the canvas, so the canvas stays 384 x 384.

Fire point
----------
muzzle.txt lists, for each frame, the tips of the gun's two barrels on the canvas (on their centre lines) and the point
between them, where TS's PrimaryFireFLH=0,0,100 aims: its F 0 is the tips (0.3 voxels behind the unit's centre) and its
L 0 is between the barrels.  Its H, 100 leptons, read at this canvas's scale (192 px a cell, 256 leptons a cell) is 12
voxels up, while the barrels' centre line is about 9.1 voxels up (v3 sits lower); that literal point, about 3 voxels
above the muzzle, is listed too.


3D model (ts-bggy-hd-3d/)
-------------------------
- Nodes: AttackBuggy > unit_facing_east > a node per part (tyres, rims, nuts, belly, tub, hood, frame, pods,
  canopy, pillars, lamps, gun housing, cradle, guns, ammo boxes, exhausts, tail lights, aerial); the empty marker nodes muzzle, muzzle_right_barrel and
  muzzle_left_barrel are the points in muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.979).
- The file passes Khronos's glTF validator with no errors or warnings (its 3 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.3 replaces v2 (and v1, the voxel built straight).  History: v3 the rebuild to the GDI standard; v3.1 less
  glare on the glass and the body 0.9 voxel lower; v3.2 1.6 voxels lower (Luke: lower please); v3.3 the cockpit's
  frame in the body's grey (Luke), signed off.
- The wheels as the voxel has them: the right pair 6 voxels wide, the left pair 7.
- TS's black cockpit read as glass (a canopy), TS's light grey side voxels as a tube frame.
- The lowering (DROP in src/bggy3hd.py) is one number.
- The model lowered 0.26 voxels onto the ground (above).
- The muzzle taken at the barrels' tips; TS's FLH taken literally is listed beside it in muzzle.txt.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 01-BGGY/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders), materials, the renderer (the reference look) and the .glb
  bggy3hd.py             the Attack Buggy's parts, in BGGY.VXL's layout;  bggy3spec.py  its place, previews, muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py bggy3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py bggy3spec render 0 1      renders frames/
