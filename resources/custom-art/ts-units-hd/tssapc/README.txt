Subterranean APC (TS [SAPC]) in HD for Tiberian Factions: TSSAPC
================================================================

frames/     tssapc-0000.png ... tssapc-0176.png, 177 frames on the 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased).  0-112 are the mod's layout, unchanged:
              0-31     driving, with its shadow, 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E):
                       the loop's step 0
              32-71    diving: 8 facings x 5 steps (frame = 32 + facing x 5 + step; facing 0 N, 1 NW ... 7 NE, each
                       the driving facing x 4), nose pitched down 8, 16, 24, 32, 40 degrees; no shadow
              72-111   emerging: the same, nose pitched up 40, 32, 24, 16, 8 degrees; no shadow
              112      the disturbed-earth marker, the mod's own, as it is
            new, the track and drill loop (as on the Devil's Tongue):
              113-176  steps 1 and 2 of the 3-step loop for each driving facing: frame = 113 + facing x 2 + (step - 1),
                       facing of 32; step 0 is the driving frame itself.  Cycle driving frame, 113 + 2f, 114 + 2f while
                       it moves: the tracks run a third of a shoe a step and the drill turns a sixth of a turn (its two
                       flutes make three steps loop).
previews/   8-driving-facings.png    the mod's frames beside HD, every 4th facing
            dive-east.png            the dive and the emerge facing east, step by step
            dive-east.gif, dive-southwest.gif, emerge-south.gif   a dive and an emerge, the mod's frames beside HD
            tracks-southeast.gif, tracks-east.gif   the track and drill loop running
            turn.gif                 the 32 driving facings in turn
            scale.png                as the game draws it
ts-sapc-hd-3d/   the 3D model, in its own zip (ts-sapc-hd-3d.zip) next to this folder:
            tssapc.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.1: v3 in Nod's light grey, as the first Nod units (Luke, 12 Oct): body light grey (150, 152, 156), drill mid grey (122, 124, 128).  v3: rebuilt to the standard of the GDI units final in the game, as the other Nod vehicles were, on TS's voxel's
layout (SAPC.VXL, posed by its HVA), with Luke's reference art (TS's cameo, a fan sheet of the Nod Subterranean APC, an ArtStation model).
- Shape (src/sapc3hd.py lists the parts): one long rounded armoured capsule, high over its middle and rounded at the
  back, raised dark armour bands between its plates, a bolted skirt rail along each lower side, a ribbed troop door down
  each side (the fan sheet's), small red lamps, a top hatch, a rear door and two exhausts; TS's house-colour collar
  tapering to the drill, a steel ring at its base; the conical drill with two spiral flutes winding to its point (the
  art's); two low tracks under the hull: steel shoes with teeth over a dark core, steel link plates, round two wheels.
- Colours: mid grey armour, dark bands, rails and doors, dark steel drill with bright flute edges, steel tracks; house
  colour pure green 0,214,0 x (1 + 1.1 grain) on TS's saddle (a strip over the back's top), the collar and the rear
  door's frame; the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet, ambient occlusion
  cast from the model itself.
The frames cover the mod's frames (in-mod/) with a silhouette overlap of 0.81 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.256 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192.0, 190.8): the size, place and ground line the mod's frames have (the
  Devil's Tongue's).  The dive and emerge frames pitch the model about the unit's position on the ground, as the mod's
  frames do.
- Light, sky, ambient, outline and supersampling are the buildings' (hd.py), with the camera fill on the sides
  facing the camera as on the other units.  The game draws this canvas at two thirds (8 canvas px per classic
  pixel), so the outline, the shadow's blur and the contact shadow are 1.5 times as wide on the canvas.
- Colours brightened by 1.25 from TS's palette so its ochre comes out as the HD buildings' ochre; whites held at white
  paint; grime rising from the ground on the lower hull.


Shadow
------
Driving and loop frames (0-31, 113-176) carry the unit's shadow, black at alpha 191 (75%), blurred, falling to the
right and a little towards the camera, as long as the buildings'.  The dive and emerge frames (32-111) have none, as in
the mod.

Track and drill animation
-------------------------
A 3-step loop, as on the Devil's Tongue: step 0 is the driving frame (0-31), steps 1 and 2 are frames 113-176 (113 +
facing x 2 + step - 1).  Each step runs the track shoes a third of a shoe along their loop and turns the drill a sixth
of a turn; with two flutes the drill looks the same after half a turn, so the three frames repeat without a seam.

No muzzle.txt
-------------
The Subterranean APC is unarmed (the hand-off: no fire points).


3D model (ts-sapc-hd-3d/)
-------------------------
- Nodes: SubterraneanAPC > unit_facing_east > a node per part (hull, saddle, bands, rails, doors, lamps, hatch, rear
  door, exhausts, collar, drill ring, drill, flutes, tip, track cores, shoes, links, teeth, wheels).
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes, cylinders and ellipsoids), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.982).
- The file passes Khronos's glTF validator with no errors or warnings.
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.1: back to Nod's light grey (Luke, 12 Oct: Nod started light grey; only the Stealth Tank stays dark): body light grey (150, 152, 156), drill mid grey (122, 124, 128).
- v3 replaces v1 (built straight from the voxel).
- TS's big house-colour saddle as a strip over the back's top (trims, not areas); the collar kept house colour as TS has it.
- The drill's two spiral flutes and the troop doors from the art.
- The track and drill loop added as frames 113-176, the Devil's Tongue's layout.
- The marker (frame 112) kept as the mod draws it.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 10b-TSSAPC/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), their materials, the renderer and the .glb
  hdlook.py              the panel detail (joints, bolts, louvres)
  sapc3hd.py             the Subterranean APC's parts on SAPC.VXL's layout, the track and drill loop (build(phase));
                         sapc3spec.py  the frame layout (driving, dive, emerge, marker, loop), previews, README
    python3 nvox.py sapc3spec frames 0,24,62,113 4 out     draws frames
    PKG=out python3 ndeliver.py sapc3spec render 0 1       renders frames/
