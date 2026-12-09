Harpy (TS [APACHE]) in HD for Tiberian Factions: TSAPACHE
=========================================================

frames/     tsapache-0000.png ... tsapache-0031.png, the body's 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased), no shadow, no rotor blades (the mast and hub are on): 32 facings
            counter-clockwise from north (0 N, 8 W, 16 S, 24 E)
rotor/      tsapache-rotor-0000.png ... -0007.png, the main rotor turning, on the same canvas, its hub at (192, 191)
rotor.txt   for each body frame, where the rotor's hub goes on the canvas
muzzle.txt  the gun's fire point on the canvas for each frame (TS's FLH), and the rocket pods' fronts
previews/   8-facings.png    TS's voxels drawn as they are, beside HD (the body with the rotor on), every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD, the rotor turning
            rotor.gif        the rotor's 8 frames, looping
            scale.png        next to the Orca Fighter (HD), the HD harvester, EA's TD Orca and EA's TD Apache, as the
                             game draws them
ts-apache-hd-3d/   the 3D model, in its own zip (ts-apache-hd-3d.zip) next to this folder:
            tsapache.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.2: v3.1 in Nod's light grey, as the first Nod units (Luke, 12 Oct): body light grey (150, 152, 156), dark parts (56, 57, 60).  v3.1: rebuilt to the standard of the GDI units final in the game, as the other Nod vehicles were, on TS's
voxel's layout (APACHE.VXL, posed by its HVA), redrawn sleek from Luke's reference art (the TS film's Harpy, the Tiberian Aftermath and
Tiberian Eclipse models, a Renegade-style model); with the main rotor TS couldn't give it.
- Shape (src/apache4hd.py lists the parts): one smooth lofted shell from the boom root to a pointed nose, a tandem
  canopy cut from it (smoked glass with a faint red tint, a frame bar between the seats); an engine fairing with two
  nacelles (intakes in front, exhausts behind), the mast and hub; a slim boom sweeping into a ducted tail rotor ring
  (TS's fin with its hole, the film's ring) with the fan inside it, small stabilisers; short stub wings with nav
  lights, a boxed four-rocket pod under each; a small rotary gun under the nose; slim skids on raked struts.
- The main rotor: four blades, 19 voxels from the hub, as an overlay of their own (rotor/, rotor.txt), the way
  the game draws EA's helicopters' rotors over their bodies (below).
- Colours: a dark gunmetal body (the art's), darker greys on the nacelles, pods and gun; house colour pure green
  0,214,0 x (1 + 1.1 grain) as trims only: a line along each flank and the boom, a circle on each face of the tail
  ring, the stabilisers' tips; the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet, ambient occlusion
  cast from the model itself.
The body covers TS's voxels drawn as they are with a silhouette overlap of 0.70 (src/ndeliver.py check).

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

The main rotor
--------------
TS drew the Harpy without blades; RA Remastered draws a helicopter's rotor as a sprite of its own over the body, so
the blades here are an overlay: rotor/ holds 8 frames of the four blades turning (counter-clockwise seen from above,
11.25 degrees a frame, each with a motion trail 25 degrees long; 8 frames are a quarter turn and, the blades being
four, they loop), drawn through the same camera with the hub at the canvas centre (192, 191).  rotor.txt gives, for
each of the 32 body frames, the hub's canvas px: draw any rotor frame with its centre there and cycle the 8 to turn
it.  The rotor disc is horizontal, so one set of frames serves every facing.  The trail's fainter copies are drawn at
50-81% of the blades' alpha, so the trail stays at alpha 128 or more and survives where the game drops pixels under
about 128 (only the antialiased edges go lower, as on every frame).

Fire point
----------
TS fires the Harpy's gun from PrimaryFireFLH=0,32,0: taken literally at this canvas's scale (192 px a cell, 256
leptons a cell) that is the unit's centre, 3.8 voxels to its right, at the height of its position (its skids').
TS's voxel shows no gun barrel, so muzzle.txt lists that point and the fronts of the two rocket pods.  L is read as
positive to the unit's right.


3D model (ts-apache-hd-3d/)
---------------------------
- Nodes: Harpy > unit_facing_east > a node per part (fuselage, canopy, frames, flank lines, engine fairing,
  nacelles, exhausts, mast, hub, boom, ring, fan, stabilisers, wings, pods, rockets, chin gun, skids, struts) and main_rotor (at the hub: the four blades and the
  rotor head under it, at rest; turn main_rotor about its own y axis to spin them); the empty marker nodes fire_flh,
  muzzle_right_pod and muzzle_left_pod are the points in muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour; the overlap below is the body's (the rotor left out, as in the frames).
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.954).
- The file passes Khronos's glTF validator with no errors or warnings (its 3 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.2: back to Nod's light grey (Luke, 12 Oct: Nod started light grey; only the Stealth Tank stays dark): body light grey (150, 152, 156), dark parts (56, 57, 60).
- v3.1 replaces v2 (and v1): the rebuild to the GDI standard, from Luke's art.  A first v3 pass (apache3hd.py, the v2
  shapes with detail) was boxy and dropped before it was shown.
- TS's house-colour fin with its hole drawn as a ducted tail rotor ring (the film's), house colour as a circle on it.
- TS's mid greys replaced by the art's dark gunmetal; TS's house-colour sides as thin lines (Luke: trims, not areas).
- A chin gun added (the Aftermath model's; TS fires a gun, its voxel shows none); muzzle.txt still lists TS's FLH.
- A main rotor added: four blades 19 voxels long, dark grey, on the mast (x 27.5); as an overlay (above), so the game
  can turn it.
- Kept at the voxel's own height (an aircraft: the game lifts it); its skids are the lowest part.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 09-APACHE/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders), their materials, the renderer and the .glb
  apache4hd.py           the Harpy's body on APACHE.VXL's layout;  apacherotor.py  the main rotor's frames, rotor.txt and
                         the previews with the rotor on;  apache3spec.py  its place, previews, muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py apache3spec frames 0,24 4 out         draws body frames
    PKG=out python3 ndeliver.py apache3spec render 0 1    renders frames/
    SPEC=apache3spec python3 apacherotor.py out out/ref                  the rotor's frames, rotor.txt, the previews
