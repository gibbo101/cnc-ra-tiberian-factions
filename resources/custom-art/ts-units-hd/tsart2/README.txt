Artillery (TS [ART2]) in HD for Tiberian Factions: TSART2
=========================================================

frames/     tsart2-0000.png ... tsart2-0031.png, 32 frames on a 416 x 416 canvas (grown from 384 x 384 so every facing fits), each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
muzzle.txt  the folded barrel's muzzle on the canvas for each frame
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-art2-hd-3d/   the 3D model, in its own zip (ts-art2-hd-3d.zip) next to this folder:
            tsart2.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3: rebuilt to the standard of the GDI units final in the game (the Titan, the Disruptor, the Hover MLRS, the
Mammoth Mk. II) and the Tick Tank, as the Attack Buggy and the Attack Cycle were.  TS's voxel (ART2.VXL, posed by its HVA) gives the
layout and the sizes; Luke's concept art (TS's cameo, the C&C Reborn model, a TS-style render, a brick model of it
deployed) gives the reading.  Designed with its deploy (the buildings hand-off's 18-GAARTY) in one flow: the gun is
a group of its own in the model, and the outriggers are folded on the skirts, ready for the deployed frames.
- Shape (src/art3hd.py lists the parts): two track pods a side in tandem, as TS's voxel has them (rear x 5-22,
  front x 24-41, joined low by a beam; Luke), dark belts with grousers under armoured skirts (joints, bolts), the
  front pods running forward past the hull as the art's two prongs with the gap between them; TS's house colour on
  the rear pods' top plates, a band and the prong tips, the tips with TS's black slot and two lamps on each face;
  two outriggers folded along each side's skirts.  The light grey hull between the pods: a sloping glacis, a deck
  with vents, a hatch, a tool box, panel joints and bolts, the gun's turret ring, a louvred back plate with tail
  lights; the driver's armoured visor with a vision slit on the glacis (Luke), and the barrel's travel lock on the
  deck in front of it.  The gun as TS's: the breech block between two house-colour trunnion cheeks with steel pins,
  recuperators below the barrel, the recoil sleeve, the barrel, TS's light grey thermal sleeve and a slotted muzzle
  brake, the house-colour counterweight cap at the back and TS's black mast rising back from it.
- Colours: TS's own, from UNITTEM.PAL, brightened by 1.25: light grey hull and skirts, mid grey breech, darker
  barrel, light grey sleeve, dark belts; house colour pure green 0,214,0 x (1 + 1.1 grain) where TS's remap voxels
  are, plain as on the GDI units, and the -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet at a step or a
  fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.88 (src/ndeliver.py check).

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (208, 207) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's lowest voxels dip 1.43 voxels below the HVA origin, so the model is raised onto the ground (by
  7.6 px).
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

Canvas
------
416 x 416, grown from 384 by 16 px on every side, the unit's position still at the centre (208, 207): on a 384 canvas
the black spar at the back reached past the top edge facing south (frames 15-17).

Fire point
----------
muzzle.txt lists, for each frame, the front of the folded barrel's muzzle brake on its centre line.  TS's Artillery
fires deployed, from the deployed gun; driving it doesn't fire, so the table is for completeness (and for a deploy
that starts from these frames).

The deployed gun
----------------
ART2TUR and ART2BARL (the gun the Artillery shows deployed) are not drawn here: they belong to the deployed Artillery
in the buildings hand-off (18-GAARTY), whose build-up starts from this vehicle's frames (and can start from this
.glb).  This vehicle stands 1.43 voxels higher than TS's HVA puts it (below), which that build-up should match.


3D model (ts-art2-hd-3d/)
-------------------------
- Nodes: Artillery > unit_facing_east > a node per part (belts, skirts, plates, tips, lamps, outriggers, hull, ring,
  visor, lock, breech, cheeks, trunnions, recuperators, sleeves, barrel, muzzle brake, cap, mast); the empty marker node barrel_tip is the point in
  muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.993).
- The file passes Khronos's glTF validator with no errors or warnings (its note is the empty marker node).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3 replaces v2 (and v1, the voxel built straight): the rebuild to the GDI standard (Luke, 9 Oct: v2 read as a
  plastic toy).  During the design: two track pods a side (Luke: as the voxel); a cab tried on a prong's black slot
  and reverted (both prongs have it); the driver's vision slit added on the glacis (Luke).
- The canvas stays 416 x 416 so the mast fits facing south.
- TS's voxels dip 1.43 voxels below the HVA origin: the model is raised so its tracks stand on the ground (above).
  The deployed Artillery's build-up starts from these frames.
- The black bands on TS's breech and barrel read as the breech's dark band and the barrel's collars.
- TS's black spar at the back drawn as a stout mast with a tip.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 04-ART2/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), materials, the renderer (the reference look), .glb
  hdlook.py              the reference look's surface detail: joints, bolts, louvres, glass
  art3hd.py              the Artillery's parts in ART2.VXL's layout, the gun as its own group, the deploy's parts;
  art3spec.py            its place, previews, muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py art3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py art3spec render 0 1      renders frames/
