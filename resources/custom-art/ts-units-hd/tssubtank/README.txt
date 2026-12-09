Devil's Tongue (TS [SUBTANK]) in HD for Tiberian Factions: TSSUBTANK
====================================================================

frames/     tssubtank-0000.png ... tssubtank-0176.png, 177 frames on the 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased).  0-112 are the mod's layout, unchanged:
              0-31     driving, with its shadow, 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E):
                       the track loop's step 0
              32-71    diving: 8 facings x 5 steps (frame = 32 + facing x 5 + step; facing 0 N, 1 NW ... 7 NE, each
                       the driving facing x 4), nose pitched down 8, 16, 24, 32, 40 degrees; no shadow
              72-111   emerging: the same, nose pitched up 40, 32, 24, 16, 8 degrees; no shadow
              112      the disturbed-earth marker, the mod's own, as it is
            new, the track loop (the tracks and grinders running, so it doesn't glide):
              113-176  steps 1 and 2 of the 3-step loop for each driving facing: frame = 113 + facing x 2 + (step - 1),
                       facing of 32; step 0 is the driving frame itself.  Cycle driving frame, 113 + 2f, 114 + 2f while
                       it moves (each step moves the tracks a third of a shoe, so the loop repeats seamlessly).
muzzle.txt  the flame cannons' nozzle mouths on the canvas for the 32 driving frames, and TS's FLH
previews/   8-driving-facings.png    the mod's frames beside HD, every 4th facing
            dive-east.png            the dive and the emerge facing east, step by step
            dive-east.gif, dive-southwest.gif, emerge-south.gif   a dive and an emerge, the mod's frames beside HD
            tracks-southeast.gif, tracks-east.gif   the track loop running
            turn.gif                 the 32 driving facings in turn
            scale.png                as the game draws it
ts-subtank-hd-3d/   the 3D model, in its own zip (ts-subtank-hd-3d.zip) next to this folder:
            tssubtank.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.5: v3.4 without the amber lamps on the roof spine, and in Nod's light grey as the first Nod units (Luke, 12 Oct):
body light grey (150, 152, 156), side frames, spine and hood mid grey (122, 124, 128). v3.4: rebuilt to the standard of the GDI units final in the game, as the other Nod vehicles were, on TS's voxel's
layout (SUBTANK.VXL, posed by its HVA), with Luke's reference art (the TS film's Devil's Tongue, Westwood's drawing, a Steam Workshop model).
- Shape (src/subtank6hd.py lists the parts): a continuous track loop down each side, behind the grinders (Luke): over
  the top, round two front wheels, along the bottom, up the sloping back, round the rear idler; steel shoes over a dark
  core, two pyramid teeth on each (the film's spiked tracks), a steel link plate on each shoe's outer edge so the loop
  rings the side frame; the dark side frame inside each loop with two house panels, a louvred vent, bolts and TS's lamp;
  the two stacked grinders across the whole front (Luke), toothed all the way round, dark end caps with house rings,
  on two arms; the dark hull between the tracks with TS's house stripes along its deck edges, a raised spine with house
  stripes (the film's; no lamps since v3.5), a front hood with a house strip, engine grilles at the back; a flame cannon on
  each side (the film's arms): a bracket out of the side frame, the barrel outside the track past the grinders, house
  bands, a steel nozzle.
- Colours: dark gunmetal hull and frames, steel tracks and teeth, house colour pure green 0,214,0 x (1 + 1.1 grain) on
  the side panels, deck and spine stripes, hood strip, grinder rings and cannon bands; the -trim masks cover exactly
  that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet, ambient occlusion
  cast from the model itself.
The frames cover the mod's frames (in-mod/) with a silhouette overlap of 0.84 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.256 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192.0, 190.8): the size, place and ground line the mod's frames have
  (v1's match of TS's voxels to them).  The dive and emerge frames pitch the model about the unit's position on the
  ground, as the mod's frames do.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the camera fill on the sides
  facing the camera as on the other units.  The game draws this canvas at two thirds (8 canvas px per classic
  pixel), so the outline, the shadow's blur and the contact shadow are 1.5 times as wide on the canvas.
- Colours brightened by 1.25 from TS's palette so its ochre comes out as the HD buildings' ochre; whites held at white
  paint; grime rising from the ground on the lower hull.


Shadow
------
Driving and track-loop frames (0-31, 113-176) carry the unit's shadow, black at alpha 191 (75%), blurred, falling
to the right and a little towards the camera, as long as the buildings'.  The dive and emerge frames (32-111) have none,
as in the mod.

Track animation
---------------
The tracks run as a 3-step loop: step 0 is the driving frame (0-31), steps 1 and 2 are frames 113-176 (113 + facing
x 2 + step - 1).  Each step moves every track shoe a third of a shoe along the loop and turns the grinders by the same
distance, so the three frames repeat without a seam.  Only driving has it (the dive and emerge are short and mostly
underground).  Three steps keep the extra frames to 64 (two per facing).

Fire points
-----------
The HD model has a flame cannon on each side; muzzle.txt lists their nozzle mouths for the driving frames, and TS's own
PrimaryFireFLH=128,0,40 taken literally at this canvas's scale (192 px a cell, 256 leptons a cell).


3D model (ts-subtank-hd-3d/)
----------------------------
- Nodes: DevilsTongue > unit_facing_east > a node per part (track cores, shoes, teeth, links, side frames, panels,
  grinders, their teeth, caps and arms, hull, stripes, spine, side lamps, hood, grilles, flame cannons); the empty marker
  nodes fire_flh, nozzle_right and nozzle_left are the points in muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.985).
- The file passes Khronos's glTF validator with no errors or warnings (its 3 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.5: the spine's amber roof lamps removed; back to Nod's light grey (Luke: only the Stealth Tank stays dark).
- v3.4 replaces v1 (built straight from the voxel).  During the design: a textured-band track (v3; Luke: not
  acceptable), a track cut by a crossbar and hidden by skirts (v3.1), started again (v3.2), the grinders full width with
  the tracks behind them (v3.3, Luke), the loop made to read from the side and the grinders toothed all round (v3.4, Luke).
- The side flame cannons and their fire points from the film (Luke); TS's FLH is listed beside them.
- The track loop added as frames 113-176 (Luke: so it doesn't glide), 3 steps for file size and memory.
- The marker (frame 112) kept as the mod draws it.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 09b-TSSUBTANK/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders), their materials, the renderer and the .glb
  hdlook.py              the panel detail (joints, bolts, louvres)
  subtank6hd.py          the Devil's Tongue's parts on SUBTANK.VXL's layout, the track loop (build(phase));
                         subtank3spec.py  the frame layout (driving, dive, emerge, marker, track loop), previews, README
    python3 nvox.py subtank3spec frames 0,24,62,113 4 out     draws frames
    PKG=out python3 ndeliver.py subtank3spec render 0 1       renders frames/
