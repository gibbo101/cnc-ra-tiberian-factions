Stealth Tank (TS [STNK]) in HD for Tiberian Factions: TSSTNK
============================================================

frames/     tsstnk-0000.png ... tsstnk-0031.png, 32 frames on a 384 x 384 canvas, each with a -trim.png
            (white = house colour, antialiased): 32 facings counter-clockwise from north (0 N, 8 W, 16 S, 24 E), each with its shadow
muzzle.txt  the missiles' fire point on the canvas for each frame (TS's FLH), and the launcher's lids
previews/   8-facings.png    TS's voxels drawn as they are, beside HD, every 4th facing
            turn.gif         the 32 facings in turn, TS's voxels beside HD
            scale.png        next to the HD harvester and the Devil's Tongue, as the game draws them
ts-stnk-hd-3d/   the 3D model, in its own zip (ts-stnk-hd-3d.zip) next to this folder:
            tsstnk.glb   the model in TS's own colours, with the mod's camera
src/        the model builder, the renderer and the checks (see Rebuilding below)


What it is
----------
v3.6: redrawn to the standard of the GDI units final in the game and the Tick Tank, from Luke's concept art (the
TS film's stealth tank, Westwood's drawing, the Tiberian Sun Rising model) on TS's voxel's footprint (STNK.VXL, posed by its HVA): a low,
flat, dark stealth tank (Luke).  The game draws the cloak; this is the plain tank.
- Shape (src/stnk4hd.py lists the parts): a low flat-topped hull with upright sides, a narrow chamfer to a flat deck
  and a raked glacis at the front carrying a green-tinted windscreen cut from the same shape; a thin house-colour
  line along each side (Luke; TS's dark red there); panel joints, bolts; two exhausts out of the back, a thin antenna.  A low flat
  launcher on the deck with TS's two house-colour strips as its lids and four red-tipped missiles across its front
  (Westwood's).  Four long, low, ribbed track pods (TS's corners, pulled in toward the hull: Luke) over dark tracks,
  a cyan cloak lens set into each outer end (the film's lights), TS's house-colour strip as a band across each; each
  pod joined to the hull's corner by a broad, flat, low armoured plate with a vent in its top.
- Lower than TS's voxel: the deck at 6.1 voxels and the launcher 7.2 against TS's 11, the pods 5.2 against 7.
- Colours: near-black hull and pods, cyan lenses, red-tipped missiles; house colour pure green
  0,214,0 x (1 + 1.1 grain) where TS's remap voxels are (the pod strips, the lids) and on the side lines, plain, and the -trim masks cover
  exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet at a step or a
  fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of 0.55 (src/ndeliver.py check): lower and
a little narrower than the voxel on purpose.

Look
----
- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.25 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192, 191) on the ground: the scale and place the hand-off gives (the
  GDI voxel units').  TS's lowest voxels dip 0.40 voxels below the HVA origin, so the model is raised onto the ground (by
  2.1 px).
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
TS's missiles start from PrimaryFireFLH=40,0,104 (TS's tank has no tubes to see; this one has four).  muzzle.txt lists that point
for each frame, taken at this canvas's scale (192 px a cell, 256 leptons a cell): 4.8 voxels forward of the unit's centre and
12.5 up, well above this low tank; and 'tubes', the middle of the launcher's four missile tubes on its front face,
where the missiles leave in this model (the better fire point).

The cloak
---------
The game draws the Stealth Tank's cloak itself; these frames are the plain tank, as TS's voxel is.


3D model (ts-stnk-hd-3d/)
-------------------------
- Nodes: StealthTank > unit_facing_east > a node per part (hull, stripe, windscreen, launcher, lids, tubes, missiles,
  pods, belts, lenses, pod strips, sponsons, vents, exhausts, antenna); the empty marker nodes fire_flh and launcher_lids are the points in
  muzzle.txt.
- Axes: glTF's own (y up): x east, y up, z south.  1.0 = one cell (192 px on this canvas, 128 px in the game).
  Origin: the unit's position on the ground.  The unit faces east (the mod's facing 24).
- The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.
- Camera "camera_mod": orthographic, the mod's camera, framing the canvas exactly (checked by drawing the mesh
  through it over frame 24: overlap 0.979).
- The file passes Khronos's glTF validator with no errors or warnings (its 2 notes are the empty marker nodes).
- Vertex colours: COLOR_0 albedo (no light or shadow), COLOR_1 house colour (white = house colour).


Judgement calls (each one easy to change)
-----------------------------------------
- v3.5 replaces v2 (and v1).  History: v3 the voxel's layout rebuilt; v3.1 the art's details on it (Luke: "bulkier,
  bigger and still looks like a toy"); v3.2 redrawn sleek from the art (rounded hull, swan-neck arms); v3.3 the arms
  as broad sponsons (Luke: a pond skater); v3.4 flat and low (Luke: joined too high, no slopes, a low-profile
  stealth tank); v3.5 the pods pulled in toward the hull (Luke); v3.6 the side line in house colour (Luke).
- TS's dark red side plates read as a thin house-colour line (Luke); TS's open-framed pods as ribbed shells with the cloak's lens.
- The fire point is TS's FLH; the launcher's tubes (its front face) are listed beside it.


Rebuilding (src/)
-----------------
Python 3 with numpy, scipy and Pillow.  The renderer files from the buildings (hd.py, walls2.py, wnoise.py,
export3d.py) and the voxel reader (vxl.py) are included; paths.py says where the hand-off folder is (TS_HANDOFF: the
folder holding 05-STNK/ and examples/).
  rc.py, rcrender.py     the ray caster and the buildings' look for models made of convex parts
  tsvox.py               TS's voxels drawn as they are (the previews' left column)
  vexport.py, rcexport.py   the .glb;  glbcheck.py  draws the .glb through its camera to check it
  ndeliver.py            renders, previews and checks a unit from its spec;  npackage.py  this package
  (vxlunit.py, tsnormals.py and voxrender.py, the voxel builder the GDI units used, come with the shared files; this
  unit's HD model doesn't use them)
  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), materials, the renderer (the reference look), .glb
  hdlook.py              the reference look's surface detail: joints, bolts, louvres, glass
  stnk4hd.py             the Stealth Tank's parts on STNK.VXL's footprint;  stnk3spec.py  its place, previews, muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py stnk3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py stnk3spec render 0 1      renders frames/
