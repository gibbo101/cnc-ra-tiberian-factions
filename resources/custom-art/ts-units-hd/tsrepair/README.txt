Mobile Repair Vehicle (TS [REPAIR]) in HD for Tiberian Factions: TSREPAIR
=========================================================================

frames/     tsrepair-0000.png ... tsrepair-0031.png, 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
muzzle.txt  the repair beam's start point on the canvas for each frame: the arm's tool tip, and TS's FLH
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-repair-hd-3d/   the 3D model, in its own zip (ts-repair-hd-3d.zip) next to this folder:
            tsrepair.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.1: v3 in Nod's light grey, as the first Nod units (Luke, 12 Oct): hull light grey (150, 152, 156), boom mid grey (122, 124, 128).  v3: rebuilt to the standard of the GDI units final in the game and the Tick Tank, as the Buggy, Cycle, Artillery
and Stealth Tank were, on TS's voxel's layout (REPAIR.VXL, posed by its HVA) with Luke's concept art (the TS film's repair vehicle, the C&C
Reborn model).
- Shape (src/repair3hd.py lists the parts): tracks with four road wheels and a sprocket under TS's grey side skirts
  (bolted panels, TS's white trim along their top); the fenders over the tracks (TS's shape: high at the back, lower
  in front); the dark hull, its back half high, a front deck with TS's light grey block as the driver's cab (a vision
  slit, the art's white sensor dome); the raised deck block with tool lockers along its sides and amber work beacons
  at its back corners; TS's repair arm: a bolted turntable and yoke, the lift strut, the boom with lightening holes
  and a hydraulic ram, the forearm in hazard stripes and a two-fingered repair claw with a small light where TS's
  tool head is (the art's), hoses along the arm.
- Colours: a dark hull, fenders and deck block (the art's), grey skirts, TS's white trim; TS's house colour as the
  art's trim: a stripe along each fender's outer edge, stripes along the deck block's top edges and its sloped front;
  house colour pure green 0,214,0 x (1 + 1.1 grain), plain, and the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet at a step or a
  fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.85 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192, 191) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's voxels sit 1.05 voxels above the HVA origin (the lowest voxels), so the model is lowered onto the
  ground (by 5.5 px): it stands on the ground and the shadow meets it.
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

Repair point
------------
muzzle.txt lists, for each frame, the tip of the repair arm's tool head ('tool': 10.3 voxels forward of the unit's
centre, 19.2 up), where the repair would be seen to come from.  TS repairs from PrimaryFireFLH=110,0,105; taken at
this canvas's scale (192 px a cell, 256 leptons a cell) that is 13.2 voxels forward and 12.6 up, in front of the
hull's nose and below the arm, so it is listed too ('FLH').


3D model (ts-repair-hd-3d/)
---------------------------
- Nodes: MobileRepairVehicle > unit_facing_east > a node per part (belts, road wheels, skirts, trims, fenders,
  stripes, hull, cab, dome, deck block, lockers, beacons, turntable, yoke, strut, boom, ram, forearm, claw, hoses); the empty marker nodes
  repair_tool_tip and fire_flh are the points in muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.976).
- The file passes Khronos's glTF validator with no errors or warnings (its 2 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.1: back to Nod's light grey (Luke, 12 Oct: Nod started light grey; only the Stealth Tank stays dark): hull light grey (150, 152, 156), boom mid grey (122, 124, 128).
- v3 replaces v2 (and v1): the rebuild to the GDI standard (Luke, 9 Oct: v2 read as a plastic toy).
- TS's solid house-colour fenders and deck block drawn dark with house-colour trim (the art's; all house colour read
  as a toy), so less of the unit takes the house colour than TS's voxel.
- TS's tool head as a repair claw (the art's); its black tip as the claw's fingers.
- The fire point at the claw's tip; TS's FLH taken literally is listed beside it.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 06-REPAIR/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), materials, the renderer (the reference look), .glb
  hdlook.py              the reference look's surface detail: joints, bolts, louvres, glass
  repair3hd.py           the Mobile Repair Vehicle's parts in REPAIR.VXL's layout;  repair3spec.py  its place, previews,
                         muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py repair3spec frames 0,24 4 out         draws frames
    PKG=out python3 ndeliver.py repair3spec render 0 1    renders frames/
