Tiberian Sun Mobile Stealth Generator, deployed (MSTL; art MSTL, MSTLMK, MSTL_A) for Tiberian Factions, in HD on RA's grid
=========================================================================================================================

The deployed Mobile Stealth Generator: the HD vehicle (ts-sgen-hd v3.3) with a minimal deploy, in the Artillery's
manner (Luke, 11-12 Oct).  The deploy is src/mstl5hd.py on the vehicle's own model (src/sgen3hd.py); at t = 0 it draws
the unit exactly, so the unit, the deploy and the building always match.  From the 16-MSTL hand-off.

ra-grid/     the frames, RA's square grid only (the .glb keeps the camera); canvas 288 x 256
  building/  stealth-generator-deployed-00, -01               healthy, damaged (= idle 00 and idle 10)
  idle/      stealth-generator-deployed-idle-00 .. 19         the idle loop as full frames (building + loop): 00-09 healthy, 10-19
                                          damaged, MSTL_A's 10 frames each (4 ticks a frame): {.., BSTATE_IDLE, 0, 10, 4}
  build-up/  stealth-generator-deployed-build-00 .. 19        the deploy, one frame per MSTLMK frame (TS's 20: 2 ticks a frame at .06 min):
                                          00 is the unit's frame 24 exactly as its package draws it (at two
                                          thirds, in place; overlap 1.000); 19 is building 00 (= idle 00).
                                          Played backwards it packs up.
  every frame has a -trim.png (white = house colour)
previews/    states-vs-ts.png (beside TS's MSTL with MSTL_A), build-up-vs-ts.png (each frame beside MSTLMK's),
             idle-20-frames.png, idle-healthy-vs-ts.gif and idle-damaged-vs-ts.gif (beside TS's MSTL_A at its rate),
             deploy-vs-unit.png (build 00 against the unit's own frame), deploy.gif (deploy, idle, pack up)
src/         everything that renders it (below)
3D           ts-nod-stealth-generator-deployed-hd-3d/ (zipped on its own): stealth-generator-deployed.glb

DEPLOY FACING: EAST (the mod's facing 24)
  Broadside to the camera, as the Artillery and the Sensor Array deploy (TS deploys it facing its own south; the mod
  turns the vehicle to whatever the art is drawn for, one constant in unit.cpp and building.cpp).

THE DEPLOY
  - Four stability legs (two a side, the Artillery's outriggers) telescope out of the body between the wheels and
    swing down onto spade feet beyond the tyres.
  - TS's 2 x 2 solar panels, which the vehicle carries flat on its middle segments' roofs, rise on posts and tilt up
    to face the vehicle's right side (the camera): its power source on show.
  - The ball is the unit's, unchanged (its house panels, seams, grey band and bolts); its house panels light up from
    within.
  Every part moves in place, so it reads backwards as the pack-up.

THE IDLE LOOP (as MSTL_A)
  The ball's house panels pulse: brightest at idle 00, the unit's own look at idle 05, once round in the 10 frames.
  The light is green only (R and B stay 0 on the house pixels), so the house remap still holds; the -trim masks cover
  the ball as on the unit.  The damaged run is the same loop on the damaged building.  TS gives the stealth field no
  art of its own (a red range circle only); the .glb's ball_centre marker is there for an effect if one is wanted.

PLACE AND CANVAS
  288 x 256: 256 grown evenly (16 px a side across, 0 a side down, in steps of 16) to hold the vehicle broadside with
  its shadow.  The 1x1 plot is at x 80-208, y 64-192, the canvas centre on the plot's centre.  The unit's
  position (the cell's centre, on the ground) is at canvas (144.00, 127.33), where the unit's own frames put it at
  two thirds, so nothing jumps at the hand-over.

LOOK
  The units' renderer (src/hdv.py, src/rcrender.py) at the buildings' scale (128 px a cell, 4.17 px a voxel): the
  RA-grid camera (orthographic, 32 degrees above the ground, looking north), the buildings' light, ~75% shadow baked
  in, house colour (0, 214, 0) x (1 + 1.1 grain), damage in greys and browns.

DAMAGED (01, idle 10-19)
  TS's MSTL draws no damage (its frames 0 and 1 are the same picture), so it is mine: shell holes with charred cores,
  bright ragged rims and scorched rings (rear body, segments, nose), soot, a few fragments on the ground on the
  camera's side.  The house colour is untouched.

3D MODEL (stealth-generator-deployed.glb)
  StealthGeneratorDeployed > unit_facing_east > the deployed building's parts; markers ball_centre, cell_centre;
  camera camera_mod (orthographic, 32 degrees, framing the 288 x 256 canvas exactly: drawn through it the mesh covers
  building 00 with an overlap of 0.969).  Axes glTF's: x east, y up, z south; 1.0 = one cell; origin the
  cell's centre on the ground.  Vertex colours: COLOR_0 albedo, COLOR_1 house colour; the glow and the damage are in
  the frames only.  The file passes Khronos's glTF validator with no errors or warnings (its 2 notes are the empty marker nodes).

JUDGEMENT CALLS
  - A minimal deploy from the vehicle (Luke): legs, panels, the ball's light; no new body shapes.
  - The panels face the vehicle's right (the camera when deployed east).
  - The ball's light is green only, so it recolours with the house (above).
  - The damaged state is mine (TS draws none).

REBUILDING (src/)
  Python 3 with numpy, scipy, Pillow.  Needs the units hand-off (ts-nod-units-hd-handoff, 08-SGEN: TS's SGEN.VXL) and
  the unit package's frame 24 (ts-sgen-hd v3.3, frames/tssgen-0024.png, path in mstl.UNIT_FRAME) for build 00.
    PKG=out python3 mstl.py loop 0 19 4 ; PKG=out python3 mstl.py build 0 19 4 ; PKG=out python3 mspack.py
  The deploy's stages, legs, panels and glow are in mstl5hd.py (pose(), leg_items(), panel_items(), pulse());
  the damage decals in mstl.py.
