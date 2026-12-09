"""ndeliver spec: the Artillery (TSART2) driving, its gun folded, new to the mod: the HD model of art2hd.py (parts fitted
to ART2.VXL's shapes), on the ground at the hand-off's scale and place; TS's voxels drawn as they are for the previews'
left column.  ART2TUR/ART2BARL are the deployed gun (the buildings hand-off, 18-GAARTY): not drawn here."""
import numpy as np
import nvox as N
import hdv
import art3hd as art2hd

CFG = N.Cfg('04-ART2', [('ART2.VXL', None, None)], 'tsart2', canvas=(416, 416))
NAME, FRAMES, CANVAS = CFG.name, 32, CFG.canvas
FOLDER = CFG.folder
NO_SHADOW = []
CROP = (24, 16, 416, 340)
SHEETS = [('8-facings.png', [('facing %d' % f, [f]) for f in range(0, 32, 4)])]
GIFS = [('turn.gif', [('facing %d' % f, [f]) for f in range(32)], 120)]
LINEUP = ('scale.png', [('Artillery (HD)', [24])])
SRC = ['art3spec.py', 'art3hd.py']
SHARED_EXTRA = ['hdv.py', 'hdlook.py']
_VU = None


def vunit():
    global _VU
    if _VU is None:
        _VU = N.load(CFG)
    return _VU


def load():
    return art2hd.build(CFG, vunit())


def frame(M, k, ss=4, sky=True):
    return hdv.frame(M, CFG, k, ss, sky)


def ref_frame(M, k):
    return N.ref(CFG, vunit(), k)


def tip():
    """the folded barrel's muzzle (ART2.VXL: the muzzle brake's front, x 46, at y 9-11, z 12-15), on its centre line."""
    import hdv as _h
    V = _h.VoxelFrame(CFG, vunit(), 0)
    return art2hd.gun_point(V, (47.0, 10.5, 13.7))


def muzzle_text():
    t = tip()
    head = ["Artillery (TSART2): the folded barrel's muzzle on the %d x %d canvas, for each frame (canvas px)." % CFG.canvas,
            "'barrel tip' is the front of the muzzle brake (ART2.VXL: x 46, at y 9-11, z 12-15) on the barrel's centre line.",
            "TS's Artillery fires deployed, from the deployed gun (ART2TUR/ART2BARL, the buildings hand-off's 18-GAARTY); driving",
            "it doesn't fire, so this is for completeness (and for a deploy that starts from the driving frames)."]
    return N.muzzle_table(CFG, head, [('barrel tip', t)])


def GLB(path):
    hdv.export(load(), CFG, path, 'Artillery', markers=[('barrel_tip', tip())])


GLB_NAME = 'tsart2.glb'
GLB_FRAMES = [24]

WHAT_HD = """v3: rebuilt to the standard of the GDI units final in the game (the Titan, the Disruptor, the Hover MLRS, the
Mammoth Mk. II) and the Tick Tank, as the Attack Buggy and the Attack Cycle were.  TS's voxel ({vxl}) gives the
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
The model covers TS's voxels drawn as they are with a silhouette overlap of {iou} (src/ndeliver.py check)."""


def __getattr__(name):
    if name != 'README':
        raise AttributeError(name)
    vunit()
    return N.readme(
        CFG, 'Artillery', 'ART2', 'ART2.VXL, posed by its HVA', what=WHAT_HD,
        muzzle_line="muzzle.txt  the folded barrel's muzzle on the canvas for each frame\n",
        shadow="""Every frame has the unit's shadow, black at alpha 191 (75%), blurred, falling to the right and a little towards the
camera, as long as the buildings', the harvester's and the Devil's Tongue's.  Within 14 px of the canvas edge it fades
out.

Canvas
------
416 x 416, grown from 384 by 16 px on every side, the unit's position still at the centre (208, 207): on a 384 canvas
the black spar at the back reached past the top edge facing south (frames 15-17).""",
        extra="""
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
""",
        glb_nodes="""Nodes: Artillery > unit_facing_east > a node per part (belts, skirts, plates, tips, lamps, outriggers, hull, ring,
  visor, lock, breech, cheeks, trunnions, recuperators, sleeves, barrel, muzzle brake, cap, mast); the empty marker node barrel_tip is the point in
  muzzle.txt.""",
        glb_nodes_long="""Nodes: Artillery > unit_facing_east > a node per part of the HD model, as in the frames (driving, the gun folded).
Empty marker node under unit_facing_east: barrel_tip, the folded barrel's muzzle, as in the main package's muzzle.txt.""",
        glb_what="the HD model (its parts as in the frames), in TS's own colours, with the mod's camera.",
        glb_mesh="The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.",
        glb_mesh3d="The meshes are exact (each part's convex solid), one node per part, the cylinders smooth-shaded.",
        judgement="""- v3 replaces v2 (and v1, the voxel built straight): the rebuild to the GDI standard (Luke, 9 Oct: v2 read as a
  plastic toy).  During the design: two track pods a side (Luke: as the voxel); a cab tried on a prong's black slot
  and reverted (both prongs have it); the driver's vision slit added on the glacis (Luke).
- The canvas stays 416 x 416 so the mast fits facing south.
- TS's voxels dip 1.43 voxels below the HVA origin: the model is raised so its tracks stand on the ground (above).
  The deployed Artillery's build-up starts from these frames.
- The black bands on TS's breech and barrel read as the breech's dark band and the barrel's collars.
- TS's black spar at the back drawn as a stout mast with a tip.
""",
        src="""  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), materials, the renderer (the reference look), .glb
  hdlook.py              the reference look's surface detail: joints, bolts, louvres, glass
  art3hd.py              the Artillery's parts in ART2.VXL's layout, the gun as its own group, the deploy's parts;
  art3spec.py            its place, previews, muzzle.txt, README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py art3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py art3spec render 0 1      renders frames/""")
