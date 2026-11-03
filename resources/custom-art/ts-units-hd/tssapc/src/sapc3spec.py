"""ndeliver spec: the Subterranean APC (TSSAPC): the HD model of sapc3hd.py on SAPC.VXL's layout, in the mod's
113-frame layout (in-mod/): 0-31 driving with its shadow (32 facings counter-clockwise from north); 32-71 diving,
8 facings x 5 steps (frame = 32 + facing x 5 + step, facing 0 N, 1 NW ... 7 NE), nose pitched down 8 ... 40 degrees;
72-111 emerging, nose up 40 ... 8 degrees; no shadow while diving or emerging; 112 the mod's disturbed-earth marker as
it is.  6.256 canvas px per voxel, the unit's position at canvas (192.0, 190.8): the in-mod size and place (v1's
match); the pitch turns about the unit's position on the ground, as in-mod does."""
import numpy as np
from PIL import Image
import nvox as N
import hdv
import sapc3hd as SH

CFG = N.Cfg('10b-TSSAPC', [('SAPC.VXL', None, None)], 'tssapc', ppu=6.256, origin=(192.0, 190.8), gz=0)
NAME, FRAMES, CANVAS = CFG.name, 177, CFG.canvas
TRACK_STEPS = 3                 # the track loop: step 0 is the driving frame, steps 1-2 are frames 113-176
FOLDER = CFG.folder
NO_SHADOW = [(32, 112)]
CROP = (24, 20, 360, 340)
SHEETS = [('8-driving-facings.png', [('driving %d' % f, [f]) for f in range(0, 32, 4)]),
          ('dive-east.png', [('dive %d' % (32 + 6 * 5 + s), [32 + 6 * 5 + s]) for s in range(5)] +
                            [('emerge %d' % (72 + 6 * 5 + s), [72 + 6 * 5 + s]) for s in range(5)])]
GIFS = [('dive-east.gif', [('driving 24', [24])] + [('dive %d' % (62 + s), [62 + s]) for s in range(5)], 260),
        ('emerge-south.gif', [('emerge %d' % (92 + s), [92 + s]) for s in range(5)] + [('driving 16', [16])], 260),
        ('dive-southwest.gif', [('driving 12', [12])] + [('dive %d' % (47 + s), [47 + s]) for s in range(5)], 260),
        ('turn.gif', [('driving %d' % f, [f]) for f in range(32)], 120),
        ('tracks-southeast.gif', [('tracks %d' % k, [k]) for k in (20, 113 + 20 * 2, 114 + 20 * 2)] * 4, 110),
        ('tracks-east.gif', [('tracks %d' % k, [k]) for k in (24, 113 + 24 * 2, 114 + 24 * 2)] * 4, 110)]
LINEUP = ('scale.png', [('Subterranean APC (HD)', [24])])
SRC = ['sapc3spec.py', 'sapc3hd.py']
SHARED_EXTRA = ['hdv.py', 'hdlook.py']
_VU = None


def vunit():
    global _VU
    if _VU is None:
        _VU = N.load(CFG)
    return _VU


def load():
    return SH.build(CFG, vunit())


def layout(k):
    """frame k -> (facing of 32, nose-down degrees, with shadow, track step)."""
    if k >= 113:
        f, st = divmod(k - 113, TRACK_STEPS - 1)
        return f, 0.0, True, st + 1
    if k < 32:
        return k, 0.0, True, 0
    if k < 72:
        f8, s = divmod(k - 32, 5)
        return f8 * 4, 8.0 * (s + 1), False, 0
    f8, s = divmod(k - 72, 5)
    return f8 * 4, -(40.0 - 8.0 * s), False, 0


def pitch(deg):
    """nose down by deg about the unit's position on the ground (the unit frame's left axis)."""
    a = np.deg2rad(deg)
    return np.array([[np.cos(a), 0.0, np.sin(a)], [0.0, 1.0, 0.0], [-np.sin(a), 0.0, np.cos(a)]])


def posed(M, deg):
    if not deg:
        return M
    R = pitch(deg)
    P = hdv.Model(M.mats)
    P.items = [hdv.moved_item(it, R) for it in M.items]
    for a in ('house',):
        if hasattr(M, a):
            setattr(P, a, getattr(M, a))
    return P


MARKER = None


def frame(M, k, ss=4, sky=True):
    if k == 112:
        from paths import HANDOFF
        return (Image.open(HANDOFF + '/10b-TSSAPC/in-mod/tssapc/frames/tssapc-0112.png').convert('RGBA'),
                Image.new('L', CANVAS, 0))
    f, deg, sh, st = layout(k)
    if st:
        M = SH.build(CFG, vunit(), phase=st / TRACK_STEPS)
    return hdv.frame(posed(M, deg), CFG, f, ss, sky, shadow=sh)


def ref_frame(M, k):
    """the mod's own frame k (in-mod/), for the previews' left column and the overlap check (the track-loop frames
    against the mod's driving frame of their facing)."""
    from paths import HANDOFF
    if k >= 113:
        k = layout(k)[0]
    return Image.open(HANDOFF + '/10b-TSSAPC/in-mod/tssapc/frames/tssapc-%04d.png' % k).convert('RGBA')


def GLB(path):
    hdv.export(load(), CFG, path, 'SubterraneanAPC')


GLB_NAME = 'tssapc.glb'
GLB_FRAMES = [24]


WHAT_HD = """v3.1: v3 in Nod's light grey, as the first Nod units (Luke, 12 Oct): body light grey (150, 152, 156), drill mid grey (122, 124, 128).  v3: rebuilt to the standard of the GDI units final in the game, as the other Nod vehicles were, on TS's voxel's
layout ({vxl}), with Luke's reference art (TS's cameo, a fan sheet of the Nod Subterranean APC, an ArtStation model).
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
The frames cover the mod's frames (in-mod/) with a silhouette overlap of {iou} (src/ndeliver.py check)."""


def __getattr__(name):
    if name != 'README':
        raise AttributeError(name)
    vunit()
    return N.readme(
        CFG, 'Subterranean APC', 'SAPC', 'SAPC.VXL, posed by its HVA', what=WHAT_HD,
        look="""- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.256 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192.0, 190.8): the size, place and ground line the mod's frames have (the
  Devil's Tongue's).  The dive and emerge frames pitch the model about the unit's position on the ground, as the mod's
  frames do.""",
        frames="""frames/     tssapc-0000.png ... tssapc-0176.png, 177 frames on the 384 x 384 canvas, each with a -trim.png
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
                       flutes make three steps loop).""",
        previews="""previews/   8-driving-facings.png    the mod's frames beside HD, every 4th facing
            dive-east.png            the dive and the emerge facing east, step by step
            dive-east.gif, dive-southwest.gif, emerge-south.gif   a dive and an emerge, the mod's frames beside HD
            tracks-southeast.gif, tracks-east.gif   the track and drill loop running
            turn.gif                 the 32 driving facings in turn
            scale.png                as the game draws it""",
        shadow="""Driving and loop frames (0-31, 113-176) carry the unit's shadow, black at alpha 191 (75%), blurred, falling to the
right and a little towards the camera, as long as the buildings'.  The dive and emerge frames (32-111) have none, as in
the mod.""",
        extra="""
Track and drill animation
-------------------------
A 3-step loop, as on the Devil's Tongue: step 0 is the driving frame (0-31), steps 1 and 2 are frames 113-176 (113 +
facing x 2 + step - 1).  Each step runs the track shoes a third of a shoe along their loop and turns the drill a sixth
of a turn; with two flutes the drill looks the same after half a turn, so the three frames repeat without a seam.

No muzzle.txt
-------------
The Subterranean APC is unarmed (the hand-off: no fire points).
""",
        glb_nodes="""Nodes: SubterraneanAPC > unit_facing_east > a node per part (hull, saddle, bands, rails, doors, lamps, hatch, rear
  door, exhausts, collar, drill ring, drill, flutes, tip, track cores, shoes, links, teeth, wheels).""",
        glb_nodes_long="""Nodes: SubterraneanAPC > unit_facing_east > a node per part of the HD model, as in the frames (the loop at step 0).""",
        glb_what="the HD model (its parts as in the driving frames, the loop at step 0), in its colours, with the mod's camera.",
        glb_mesh="The meshes are exact (each part's convex solid: planes, cylinders and ellipsoids), in each part's colour.",
        glb_mesh3d="The meshes are exact (each part's convex solid), one node per part, the cylinders smooth-shaded.",
        judgement="""- v3.1: back to Nod's light grey (Luke, 12 Oct: Nod started light grey; only the Stealth Tank stays dark): body light grey (150, 152, 156), drill mid grey (122, 124, 128).
- v3 replaces v1 (built straight from the voxel).
- TS's big house-colour saddle as a strip over the back's top (trims, not areas); the collar kept house colour as TS has it.
- The drill's two spiral flutes and the troop doors from the art.
- The track and drill loop added as frames 113-176, the Devil's Tongue's layout.
- The marker (frame 112) kept as the mod draws it.
""",
        src="""  hdv.py                 the HD parts (boxes, hulls, cylinders, ellipsoids), their materials, the renderer and the .glb
  hdlook.py              the panel detail (joints, bolts, louvres)
  sapc3hd.py             the Subterranean APC's parts on SAPC.VXL's layout, the track and drill loop (build(phase));
                         sapc3spec.py  the frame layout (driving, dive, emerge, marker, loop), previews, README
    python3 nvox.py sapc3spec frames 0,24,62,113 4 out     draws frames
    PKG=out python3 ndeliver.py sapc3spec render 0 1       renders frames/""")
