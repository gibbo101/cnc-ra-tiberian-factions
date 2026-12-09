Tiberian Sun Artillery, deployed (GAARTY; art GTARTY, GTARTYMK) for Tiberian Factions, in HD on RA's grid: v3
==================================================================================================================

The deployed Artillery, built from the same model as the unit (ts-art2-hd v3, src/art3hd.py), so the unit, the deploy
and the deployed building always match.  Made from the 18-GAARTY hand-off (11 Oct); the 9 Oct concept is replaced.

ra-grid/     the frames, RA's square grid only (the .glb keeps the camera)
  building/  artillery-deployed-00, -01            the deployed base, no turret: healthy, damaged
  turret/    artillery-deployed-turret-00 .. 31   the pedestal and the gun at the mod's 32 facings (00 north,
                                         anticlockwise: 08 west, 16 south, 24 east), drawn in place, cut against the
                                         healthy base: its own pixels solid, the shadow it casts as black at the
                                         darkening's alpha, so one set lies over either state
  build-up/  artillery-deployed-build-00 .. 15    the deploy, one frame per GTARTYMK frame (TS's 16: 3 ticks a frame at
                                         .06 min): 00 is the unit's frame 24 exactly as its package draws it (at two
                                         thirds, in place; overlap 1.000); 15 is building-00 with turret-24.
                                         Played backwards it packs up.
  every frame has a -trim.png (white = house colour)
muzzle.txt   the barrel's tip per turret facing: canvas px, and leptons from the cell's centre
previews/    states-vs-ts.png (both states beside TS's GTARTY with its gun), build-up-vs-ts.png (each frame beside
             GTARTYMK's), turret-8-facings.png, deploy-vs-unit.png (build 00 against the unit's own frame), deploy.gif
             (deploy, the gun turning a full circle, pack up)
src/         everything that renders it (below)
3D           ts-nod-artillery-deployed-hd-3d/ (zipped on its own): artillery-deployed.glb

DEPLOY FACING: EAST (the mod's facing 24)
  The game turns the vehicle to face east, broadside to the camera, before it deploys (TS deploys it facing its own
  north, up-right on TS's screen; the mod turns it to whatever the art is drawn for, one constant in unit.cpp and
  building.cpp).  East shows the outriggers and the gun's whole length; north or south would put the gun end-on.
  The turret starts at facing 24 (along the hull) when the build-up ends.

THE DEPLOY (as TS's GTARTYMK, on the HD unit)
  The four outriggers swing down out of the skirts onto their spade feet; TS's deployed turret block (ART2TUR) rises
  out of the turret ring as a house-colour pedestal, lifting the gun (ART2BARL, the same gun as the vehicle's) clear of
  the deck; a yoke carries the gun 4 voxels higher, the gun slides forward 8 voxels through its cradle and comes up
  to 65 degrees, so the breech and its counterweight clear the pedestal at every facing (Luke: the deployed gun fires
  almost vertically; TS's ART2BARL itself stays level, as TS can't pitch a voxel barrel).  The mast is hinged at its
  foot and keeps its lean.  TS hides the gun during its build-up and draws it again afterwards; here
  it stays on the model through the build-up (the mod's turret layer is off then, so the build-up frames carry it),
  so nothing pops at either end.

PLACE AND CANVAS
  480 x 480: 256 grown evenly to hold the raised gun at every facing with its shadow (112 px a side, in steps of 16).
  The 1x1 plot is at x 176-304, y 176-304, the canvas centre on the plot's centre.  The unit's position (the cell's
  centre, on the ground) is at canvas (240.0, 239.33), where the unit's own frames put it at two
  thirds, so nothing jumps at the hand-over (on a 256 canvas it would be (128.0, 127.33)).

LOOK
  The units' renderer (src/hdv.py, src/rcrender.py) at the buildings' scale (128 px a cell, 4.17 px a voxel): the
  RA-grid camera (orthographic, 32 degrees above the ground, looking north), the buildings' light, ~75% shadow baked
  in, house colour exactly (0, 214, 0) x (1 + 1.1 grain), damage in greys and browns.

DAMAGED (01)
  TS's GTARTY draws no damage (its frames 0 and 1 are the same picture), so it is mine, kept light: five shell holes
  (two in the south skirt, two in the deck, one in the rear plate) with charred cores, bright ragged rims and
  scorched rings; soot blotches on the deck, the south skirt and the rear plate; a few steel fragments on the ground
  south of the hull.  The house colour is untouched.

RECOIL
  No recoil frames: the game reuses the 32 idle frames while the gun recoils.  32 recoil frames (the barrel run back
  in its sleeve) can be added as turret 32-63.

3D MODEL (artillery-deployed.glb)
  ArtilleryDeployed > unit_facing_east > the deployed base's parts and turret (a node at the turret's pivot, the gun
  along the hull: turn it about up to aim; the mod's facing = 24 + angle / 11.25 degrees anticlockwise from above);
  markers turret_pivot, muzzle (a child of turret: the barrel's tip), cell_centre; camera camera_mod (orthographic,
  32 degrees, framing the 480 x 480 canvas exactly: drawn through it the mesh covers building 00 + turret 24 with an
  overlap of 0.978).  Axes glTF's: x east, y up, z south; 1.0 = one cell; origin the cell's centre on the ground.
  Vertex colours: COLOR_0 albedo, COLOR_1 house colour; the damage is in the frames only.
  The file passes Khronos's glTF validator with no errors or warnings (its 3 notes are the empty marker nodes).

JUDGEMENT CALLS
  - Deploy facing east (above), the turret starting along the hull.
  - The gun kept on through the build-up (above).
  - The damaged state is mine (TS draws none), kept light.
  - The gun at a fixed 65 degrees on a yoke, slid forward in its cradle (Luke's call over TS's level barrel).
  - Canvas 480 x 480 (grown from 256 for the raised gun's reach and its shadow).

REBUILDING (src/)
  Python 3 with numpy, scipy, Pillow.  Needs the units hand-off (ts-nod-units-hd-handoff, 04-ART2: TS's ART2.VXL) and
  the unit package's frame 24 (ts-art2-hd/frames/tsart2-0024.png, path in gaarty2.UNIT_FRAME) for build 00.
    PKG=out python3 gaarty2.py states 4 ; python3 gaarty2.py turret 0 31 4 ; python3 gaarty2.py build 0 15 4
    PKG=out python3 gaarty2.py muzzle ; PKG=out python3 gapack.py
  The deploy's stages, the outriggers, the pedestal's height are in art3hd.py; the gun's elevation, slide and yoke in gaarty.py (PITCH, SLIDE, YOKE); the damage
  decals in gaarty2.py.
