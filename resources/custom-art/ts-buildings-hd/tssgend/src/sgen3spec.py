"""ndeliver spec: the Mobile Stealth Generator (TSSGEN), new to the mod: the HD model of sgenhd.py (parts fitted to
SGEN.VXL's shapes), on the ground at the hand-off's scale and place on a 448 x 448 canvas; TS's voxels drawn as they
are for the previews' left column."""
import numpy as np
import nvox as N
import hdv
import sgen3hd as sgenhd

CFG = N.Cfg('08-SGEN', [('SGEN.VXL', None, None)], 'tssgen', canvas=(448, 448))
NAME, FRAMES, CANVAS = CFG.name, 32, CFG.canvas
FOLDER = CFG.folder
NO_SHADOW = []
CROP = (16, 40, 448, 400)
SHEETS = [('8-facings.png', [('facing %d' % f, [f]) for f in range(0, 32, 4)])]
GIFS = [('turn.gif', [('facing %d' % f, [f]) for f in range(32)], 120)]
LINEUP = ('scale.png', [('Mobile Stealth Generator (HD)', [24])])
SRC = ['sgen3spec.py', 'sgen3hd.py']
SHARED_EXTRA = ['hdv.py', 'hdlook.py']
_VU = None


def vunit():
    global _VU
    if _VU is None:
        _VU = N.load(CFG)
    return _VU


def load():
    return sgenhd.build(CFG, vunit())


def frame(M, k, ss=4, sky=True):
    return hdv.frame(M, CFG, k, ss, sky)


def ref_frame(M, k):
    return N.ref(CFG, vunit(), k)


def dome_top():
    """the top of the generator's dome (SGEN.VXL x 14, y 12, z 19), for a stealth field effect."""
    return N.to_unit(CFG, vunit(), 0, [14.5, 12.0, 19.0])


def GLB(path):
    hdv.export(load(), CFG, path, 'MobileStealthGenerator', markers=[('dome_top', dome_top())])


GLB_NAME = 'tssgen.glb'
GLB_FRAMES = [24]

WHAT_HD = """v3.2: rebuilt to the standard of the GDI units final in the game and the Tick Tank, as the other Nod vehicles were,
on TS's voxel's layout ({vxl}), with Luke's reference art (TS's cameo, the TS film, a Nod 3D model).
- Shape (src/sgen3hd.py lists the parts): TS's ball over the back half as TS's voxel has it (Luke): house colour in
  panels, TS's grey band round its upper half (higher at the back) with bolts along it, its grey back, the house plate
  at its front foot; the light grey body under it with louvres and the two fins sweeping back, tail lights; big tyres
  with rims under dark housings and guards (each with a house stripe), dark struts; two light grey segments, ribbed
  across their tops (the Nod model's), TS's two house stripes on each, a bellows between them, a hatch; TS's open-frame
  cab as a glazed canopy (Luke: match TS's cab) on a low nose: a grey roof with TS's house band across it, dark glass
  on every side, grey pillars, the raked windscreen down to the nose tip, headlamps; the front roller.
- Colours: TS's own, brightened by 1.25: light and mid greys, dark housings, dark glass; house colour pure green
  0,214,0 x (1 + 1.1 grain) where TS's remap voxels are (the ball, the plates, the stripes, the roof band), and the
  -trim masks cover exactly that.
- Light: the buildings' light, satin paint, crisp bevelled edges, a thin dark line where parts meet at a step or a
  fold, ambient occlusion cast from the model itself.
The model covers TS's voxels drawn as they are with a silhouette overlap of {iou} (src/ndeliver.py check)."""


def __getattr__(name):
    if name != 'README':
        raise AttributeError(name)
    vunit()
    return N.readme(
        CFG, 'Mobile Stealth Generator', 'SGEN', 'SGEN.VXL, posed by its HVA', what=WHAT_HD,
        extra="""
Canvas
------
448 x 448, grown from 384 by 32 px on every side, the unit's position still at the centre (224, 223).  The vehicle
is 50 voxels long and sits off-centre along its length (28.8 voxels behind its position, 20.4 ahead): on 384 its
fins came within 3 px of the left edge facing east-south-east (frame 22) and its shadow ran 33 px past the right edge
facing west (frames 6-10).  On 416 the vehicle fits but the shadow still ran 17 px past; on 448 everything fits,
the shadow's tip just reaching the canvas's soft edge facing west.

No muzzle.txt
-------------
TS's Mobile Stealth Generator has no weapon: it deploys into the deployed Mobile Stealth Generator (16-MSTL in the
buildings hand-off), whose build-up starts from this vehicle.  The .glb carries a marker at the top of the dome
(dome_top) in case the stealth field wants one.
""",
        glb_nodes="""Nodes: MobileStealthGenerator > unit_facing_east > a node per part (ball, band, bolts, back, front plate, body,
  fins, tyres, rims, housings, guards, stripes, struts, front roller, belly, segments, bellows, nose, canopy, roof,
  pillars, lamps); the empty
  marker node dome_top is the top of the dome.""",
        glb_nodes_long="""Nodes: MobileStealthGenerator > unit_facing_east > a node per part of the HD model, as in the frames.  An empty
marker node under unit_facing_east: dome_top, the top of the generator's dome.""",
        glb_what="the HD model (its parts as in the frames), in TS's own colours, with the mod's camera.",
        glb_mesh="The meshes are exact (each part's convex solid: planes, cylinders and the dome's ellipsoid), in each part's colour.",
        glb_mesh3d="The meshes are exact (each part's convex solid), one node per part, the cylinders and the dome smooth-shaded.",
        judgement="""- v3.2 replaces v2 (and v1): the rebuild to the GDI standard.  During the design: a dark dome (v3), then an upright
  disc from the art (v3.1); Luke: a ball as the voxel, and TS's cab (v3.2).
- TS's voxel has one frame (SGEN.HVA): nothing on the driving vehicle animates; the deployed generator (16-MSTL,
  buildings) is where any effect goes.
- The wheels' caps drawn as dark guards with a house stripe (TS's are house colour).
- The canvas grown to 448 (above); the model lowered 3.55 voxels onto the ground (TS's voxel floats above its
  position).
- No muzzle.txt (no weapon).
""",
        src="""  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids, wheels), their materials, the renderer
                         and the .glb
  sgen3hd.py             the Mobile Stealth Generator's parts in SGEN.VXL's layout;  sgen3spec.py  its place, previews,
                         README
  (nvox.py loads the voxel and places it; tsvox.py draws TS's voxels for the previews)
    python3 nvox.py sgen3spec frames 0,24 4 out           draws frames
    PKG=out python3 ndeliver.py sgen3spec render 0 1      renders frames/""")
