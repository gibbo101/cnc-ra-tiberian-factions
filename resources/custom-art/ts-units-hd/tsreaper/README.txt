Cyborg Reaper (TS [REAPER], Firestorm) in HD for Tiberian Factions: TSREAPER
============================================================================

frames/     tsreaper-0000.png ... tsreaper-0116.png, 117 frames on the 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased), in the hand-off's layout:
              0-95     the walk: frame = facing x 12 + step, facings counter-clockwise from north
                       (0 N, 1 NW, 2 W, 3 SW, 4 S, 5 SE, 6 E, 7 NE).  2 ticks a step.
              96-103   standing, one per facing (TS's FiringFrames=0: it fires standing)
              104-116  the death, TS's 13 frames, drawn once (facing south, as TS's are)
muzzle.txt  where its missiles leave (the launcher's two tube mouths), per facing
previews/   standing-8-facings.png   TS's sprite beside HD, standing, all 8 facings
            walk-east-south.gif, walk-southeast-northwest.gif   the walk in two pairs of facings, TS's sprite
                                     beside HD
            death.gif                the death, TS's sprite beside HD
            scale.png                next to the HD harvester, the HD Titan and the Wolverine, as the game draws them
ts-reaper-hd-3d/   the 3D model, in its own zip (ts-reaper-hd-3d.zip) next to this folder:
            tsreaper.glb   the model in vertex colours, rigged, with the walk and the death as animations, the
                           missile tubes' mouths as marker nodes, the mod's camera
src/        the model, the fitting, the renderer and the checks (see Rebuilding below)


What it is
----------
v3: rebuilt to the standard of the GDI units final in the game, as the other Nod units were, with Luke's reference
art (the TS film's Reaper, the Reborn model): one 3D model fitted to TS's own sprite (Firestorm's REAPER, all 117
frames), the Wolverine's way, built from clean armoured parts and drawn with the reference look.
TS's Reaper is about 35 x 40 TS pixels: a cyborg's torso on a round green body with four black spider legs, two
arms reaching forward, and a black T standing on a mast above its head.  Read as:
- the carapace: the body the legs hang from, in dark armour plates with seams and panel joints, a house-colour
  stripe down its back, a glowing cyan line round its lower rim (the art's), a dark ridge and a dark belly;
- the cyborg: Nod's cyborg torso, its segmented spine exposed between the carapace and the chest (three armour rings
  with glowing cyan lines between them, the art's), the dark chest with a lighter breast plate, a collar; a human
  head made machine (Luke: a cyborg, not an android): bald, gaunt, grey dead skin, a steel plate bolted over the left
  of the skull, the left eye a red lens in a steel ring, cables from the skull into the collar; angular layered
  shoulder plates with a house-colour edge (Luke: no round pads); the arms (armoured upper arms, hinged elbows,
  forearms with a guard and a cyan line) each ending in a curved steel scythe;
- the launcher: the mast rising from the black pack on the cyborg's back, with a steel piston, to the twin missile
  pod on a pivot at its top (TS's T): a dark pod with a cyan ring, house-colour side plates, two black tube mouths;
- the legs: hinged joints; armoured thighs with a lighter top plate and a steel piston under them; shins with a
  cyan line down them and a steel spike at the knee, tapering to steel claws.
The layout is TS's: the body fitted to TS's 8 standing frames, the walk to all 96 of TS's walk frames (below).
Overlap with TS's sprite (drawn at 6.4 canvas px a TS px on the same unit position; TS's legs are one or two TS px
wide, so a pixel's difference round them costs much): standing 0.63 on average (min 0.60), walking
0.54.


Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.4 canvas px per TS pixel
  (the Wolverine's scale, 8 canvas px per classic pixel), as the hand-off gives.
- Place: the unit's position (its turning axis) at canvas x 192; the walk's lowest feet on canvas y 307 (their
  lowest pixel row is 306: the hand-off's walk ground line).  The unit's position on the ground is at canvas
  y 230.9: TS's frames put the Reaper's position 11.8 TS px above its lowest walking feet (its legs reach
  far round it), and the HD frames keep that.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the camera fill on the sides
  facing the camera as on the harvester and the Titan, a soft sheen on paint and metal and ambient occlusion cast
  from the model itself.  The game draws this canvas at two thirds, so the outline is 1.5 times as wide on the
  canvas.
- Colours: dark gunmetal armour (the Harpy's and the Banshee's), lighter plates, grey joints, the grey skin, steel
  blades, spikes, claws and pistons, the red eye, glowing cyan lines (the art's).  House colour is pure green 0,214,0
  x (1 + 1.1 grain) as trims (Luke: trims, not areas): the carapace's back stripe, the shoulder plates' edges and the
  launcher's side plates; the -trim masks cover exactly those.


Shadow
------
Every frame carries the unit's shadow (its legs' too), black at alpha 191 (75%), blurred, falling to the right and a
little towards the camera, 62% as long as the buildings' (the Titan's and the Wolverine's length, so the TS units'
shadows match).


Walk
----
TS's own 12 walk frames are the mod's 12 steps (2 ticks a step), and the HD walk follows them step for step: the
legs move in diagonal pairs (front right with back left, front left with back right) 161 degrees of the
cycle apart, as the fit to TS's 96 walk frames put them; each foot slides back under the body on the ground, then
lifts 1.7 TS px and swings forward; the front feet stride 3.0 TS px either side of their place, the back
feet 4.0.  The legs are rigid: thighs and shins keep their lengths and the knees are placed by two-bone IK, so
the legs never stretch (the .glb's rig is the same).


Death
-----
TS's 13 frames, drawn once, facing south (TS's DeathFrames=13, DeathFrameRate=3).  As TS draws it: the first frame
throws the legs out flat in a star; then the body drops onto the ground, the cyborg falls forward onto its face over
the carapace's front, the launcher's mast swings back upright, and the legs curl up into the air (a dead spider's)
and twitch, weaker and weaker, until frame 114; the last two frames lie still.


Fire point
----------
TS fires it standing (FiringFrames=0), so muzzle.txt lists, for each facing, the mouths of the launcher's two
missile tubes on the standing frame (96-103).  Walking, the body bobs by under a canvas px.


3D model (ts-reaper-hd-3d/)
---------------------------
- Nodes: CyborgReaper > unit_facing_east > body (the carapace's parts) > cyborg (on the waist: chest, plates, spine, head,
  shoulder plates, arms, scythes) > launcher (on the mast's root: mast, piston, pivot, pod, plates, tubes; the empty
  marker nodes missile_right and missile_left are the points in muzzle.txt); and legs > thigh_<leg> (hip joint,
  thigh, plate, piston) and shin_<leg> (knee joint, shin, claw) for each leg (fr, fl, br, bl: front/back,
  right/left).
- Animations: "walk", the 12 walk steps, 0.133 s each (2 ticks at 15 a second), looping; "death", TS's 13 death
  frames, 0.2 s each (3 ticks).  The rest pose is standing.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 6).
- The meshes are exact (each part's convex solid: planes, cylinders and ellipsoids, the curved ones at 40 points
  round), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 102, standing east: overlap 0.949).
- The file passes Khronos's glTF validator with no errors or warnings (its 2 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3 replaces v1: the rebuild to the GDI standard.  During the design: a robot head (Luke: a cyborg, not an android)
  and round shoulder pads (Luke: no round blobs) replaced.
- The anatomy read from TS's 35 px sprite (above): a Nod cyborg's torso on a four-legged spider carapace, the T as
  its twin missile pod on a mast.  The scythe blades on its hands are an addition (TS's arms end in black points; the
  name is the Reaper).
- TS's house-colour body and shoulders as trims (a back stripe, the plates' edges), the launcher's side plates too.
- The glowing cyan lines and the exposed spine from the art.
- The legs rigid with IK knees (above); the knees bend up and out like a spider's.
- The death as TS draws it (the star, then the dead spider with its legs in the air); the cyborg falls forward, the
  mast swings back up.
- The walk's diagonal pairs 161 degrees apart, not exactly half a cycle: the fit to TS's frames put them so.
- The fire points on the standing frame (it fires standing).


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy, Pillow and cma.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the folder holding 11-REAPER/ and
examples/).
  rc.py, rcrender.py      the ray caster and the buildings' look for models made of convex parts
  hdv.py                  the HD parts (boxes, hulls, cylinders, ellipsoids), their materials and the renderer
  reaper.py               the fitting model (the layout's parts and its numbers);  reaperhd.py  the HD model: its
                          parts, the legs' IK, the death
  rts.py                  TS's sprite and the model drawn through TS's own camera;  rfit.py  the body's fit to TS's
                          8 standing frames;  rgait.py  the walk, and its fit to TS's 96 walk frames
  reaper_fit.json         the fit: the body (fit_stand4.json), the walk (gait1.json), the canvas place
  rspec.py                the frame layout and the canvas place;  rrender.py  the frames, previews, checks and
                          muzzle.txt;  rexport.py  the .glb;  rpackage.py  this package
  rcexport.py, vexport.py, export3d.py   the .glb's meshes and file;  glbcheck.py  draws the .glb through its camera
  (nvox.py, voxrender.py, vxl.py, vxlunit.py, tsnormals.py, tsvox.py, vplace.py, ndeliver.py, npackage.py are the
  vehicles' shared files; the Reaper uses their camera, previews and packing helpers)
    python3 rrender.py render 0 1 out               renders all 117 frames into out/frames/ (0 2 and 1 2: in two halves)
    python3 rexport.py tsreaper.glb                 the .glb
    python3 rfit.py ... ; python3 rgait.py fit fit_stand4.json gait1.json 60     the fits
