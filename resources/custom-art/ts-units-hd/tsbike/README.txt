Attack Cycle (TS [BIKE]) in HD for Tiberian Factions: TSBIKE
============================================================

frames/     tsbike-0000.png ... tsbike-0031.png, 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
muzzle.txt  the rockets' muzzles on the canvas for each frame: the two pods' tube mouths, and TS's FLH
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-bike-hd-3d/   the 3D model, in its own zip (ts-bike-hd-3d.zip) next to this folder:
            tsbike.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.1: rebuilt to the standard of the GDI units final in the game (the Titan, the Disruptor, the Hover MLRS, the
Mammoth Mk. II) and the Tick Tank, as the Attack Buggy v3.3 was (Luke, 9 Oct: v2 read as a plastic toy).  TS's voxel
(BIKE.VXL, posed by its HVA) gives the layout and the sizes; Luke's concept art (the TS film's attack cycles, the C&C Reborn bike, a
cameo-style painting) gives the shapes: a streamlined capsule, chunky arms to the wheels, red-tipped rockets.
- Shape (src/bike3hd.py lists the parts): canopy and nose as one streamlined shell (Luke: blend them), lofted from
  the tail to a tapered nose tip over TS's black top (x 8-21) and light grey nose (x 19-29); the glass is cut from
  the same surface where TS's black is (above the sill, behind a raked windscreen line), framed in the body's grey
  along the sill, the windscreen's edge and a hoop across the middle; two warm white headlamp lenses set flush into
  the nose's top (TS's white voxels); louvres on the nose's flanks; a dark mudguard over the front wheel.  Below the
  shell: TS's light grey engine with cooling fins and a sump, mid grey side covers (joints, bolts), a chrome
  exhaust and muffler on the right.  The wheels at TS's size and place (rounded motorcycle tyres with tread, light
  disc rims with five bolts), each held by a chunky rounded gunmetal arm a side ending in a big domed hub cap (the
  art's).  At the back TS's light grey tail with louvres and a tail light, the dark crossbar, and TS's two
  house-colour rocket pods, each with four tubes in a grey front frame, the rockets' red tips and white bands
  showing; an end cap on each pod; the aerial on a base.
- Colours: TS's own, from UNITTEM.PAL, brightened by 1.25: light and mid greys, gunmetal arms, dark tinted glass with
  the sky faintly in it; house colour pure green 0,214,0 x (1 + 1.1 grain) on the pods (TS's remap voxels), plain as
  on the GDI units, and the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges where parts are flat, a thin dark line where parts
  meet at a step or a fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.88 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192, 191) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's lowest voxels dip 0.12 voxels below the HVA origin, so the model is raised onto the ground (by
  0.6 px).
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

Fire point
----------
muzzle.txt lists, for each frame, the middle of each rocket pod's four tubes on its front face.
TS's PrimaryFireFLH=0,48,48 fires from one side; taken literally at this canvas's scale it is 5.8 voxels to the side
(the pods' tubes are 5.7) but at the bike's centre, low (5.8 voxels up; the tubes are about 10.7 up and 5.4 back), so it is
listed too.  L is read as positive to the unit's right.


3D model (ts-bike-hd-3d/)
-------------------------
- Nodes: AttackCycle > unit_facing_east > a node per part (shell, canopy, frame rods, lamps, arms, hub caps,
  tyres, rims, engine, side covers, exhaust, tail, pods, tubes, rockets, aerial, ...); the empty marker nodes muzzle_right_pod and muzzle_left_pod are the pods' mouths.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.987).
- The file passes Khronos's glTF validator with no errors or warnings (its 2 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.1 replaces v2 (and v1, the voxel built straight).  History: v3 the rebuild to the GDI standard with Luke's
  concept art; v3.1 the canopy and the nose one streamlined shell (Luke: v3's would fit Tiberian Dawn better),
  the headlamps flush.
- TS's black top read as the canopy over the rider (the film's and EA's TD bike's), its light grey sides as the
  engine; TS's front fork plates and the mid grey beside the rear tyre as the art's arms.
- TS's colours kept (grey and black, house-colour pods), not the art's all-black or red, to match the Nod set.
- The muzzles taken at the middle of each pod's four tubes; TS's FLH taken literally is listed beside them.
- L of TS's FLH read as positive to the unit's right.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 02-BIKE/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), materials, the renderer (the reference look), .glb
  hdlook.py              the reference look's surface detail: joints, bolts, louvres, tyres, rims, glass
  bike3hd.py             the Attack Cycle's parts, in BIKE.VXL's layout;  bike3spec.py  its place, previews, muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py bike3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py bike3spec render 0 1      renders frames/
