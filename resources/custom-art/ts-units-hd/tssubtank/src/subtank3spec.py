"""ndeliver spec: the Devil's Tongue (TSSUBTANK): the HD model of subtank3hd.py on SUBTANK.VXL's layout, in the mod's
113-frame layout (in-mod/): 0-31 driving with its shadow (32 facings counter-clockwise from north); 32-71 diving,
8 facings x 5 steps (frame = 32 + facing x 5 + step, facing 0 N, 1 NW ... 7 NE), nose pitched down 8 ... 40 degrees;
72-111 emerging, nose up 40 ... 8 degrees; no shadow while diving or emerging; 112 the mod's disturbed-earth marker as
it is.  6.256 canvas px per voxel, the unit's position at canvas (192.0, 190.8): the in-mod size and place (v1's
match); the pitch turns about the unit's position on the ground, as in-mod does."""
import numpy as np
from PIL import Image
import nvox as N
import hdv
import subtank6hd as SH

CFG = N.Cfg('09b-TSSUBTANK', [('SUBTANK.VXL', None, None)], 'tssubtank', ppu=6.256, origin=(192.0, 190.8), gz=0)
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
LINEUP = ('scale.png', [("Devil's Tongue (HD)", [24])])
SRC = ['subtank3spec.py', 'subtank6hd.py']
SHARED_EXTRA = ['hdv.py', 'hdlook.py']
FLH = (128, 0, 40)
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
        return (Image.open(HANDOFF + '/09b-TSSUBTANK/in-mod/tssubtank/frames/tssubtank-0112.png').convert('RGBA'),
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
    return Image.open(HANDOFF + '/09b-TSSUBTANK/in-mod/tssubtank/frames/tssubtank-%04d.png' % k).convert('RGBA')


def nozzles():
    u = vunit()
    V = hdv.VoxelFrame(CFG, u, 0)
    return [N.to_unit(CFG, u, 0, list(p)) for p in SH.nozzles(V)]


def muzzle_text():
    flh = N.flh_point(CFG, FLH)
    n = nozzles()
    head = ["Devil's Tongue (TSSUBTANK): its flame's fire points on the %d x %d canvas, for the 32 driving frames (canvas px)." % CANVAS,
            "'right nozzle' and 'left nozzle' are the mouths of the HD model's two side flame cannons.  TS fires it",
            "from PrimaryFireFLH=128,0,40, listed as 'FLH' (taken literally at this canvas's scale: 192 px a cell, 256 leptons",
            "a cell)."]
    return N.muzzle_table(CFG, head, [('right nozzle', n[0]), ('left nozzle', n[1]), ('FLH', flh)])


def GLB(path):
    n = nozzles()
    hdv.export(load(), CFG, path, 'DevilsTongue', markers=[('fire_flh', N.flh_point(CFG, FLH)), ('nozzle_right', n[0]),
                                                           ('nozzle_left', n[1])])


GLB_NAME = 'tssubtank.glb'
GLB_FRAMES = [24]


WHAT_HD = """v3.5: v3.4 without the amber lamps on the roof spine, and in Nod's light grey as the first Nod units (Luke, 12 Oct):
body light grey (150, 152, 156), side frames, spine and hood mid grey (122, 124, 128). v3.4: rebuilt to the standard of the GDI units final in the game, as the other Nod vehicles were, on TS's voxel's
layout ({vxl}), with Luke's reference art (the TS film's Devil's Tongue, Westwood's drawing, a Steam Workshop model).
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
The frames cover the mod's frames (in-mod/) with a silhouette overlap of {iou} (src/ndeliver.py check)."""


def __getattr__(name):
    if name != 'README':
        raise AttributeError(name)
    vunit()
    return N.readme(
        CFG, "Devil's Tongue", 'SUBTANK', 'SUBTANK.VXL, posed by its HVA', what=WHAT_HD,
        look="""- Camera: the RA-grid camera, orthographic, 32 degrees above the ground, looking north; 6.256 canvas px per voxel, the
  unit's position (TS's HVA origin) at canvas (192.0, 190.8): the size, place and ground line the mod's frames have
  (v1's match of TS's voxels to them).  The dive and emerge frames pitch the model about the unit's position on the
  ground, as the mod's frames do.""",
        frames="""frames/     tssubtank-0000.png ... tssubtank-0176.png, 177 frames on the 384 x 384 canvas, each with a -trim.png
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
                       it moves (each step moves the tracks a third of a shoe, so the loop repeats seamlessly).""",
        previews="""previews/   8-driving-facings.png    the mod's frames beside HD, every 4th facing
            dive-east.png            the dive and the emerge facing east, step by step
            dive-east.gif, dive-southwest.gif, emerge-south.gif   a dive and an emerge, the mod's frames beside HD
            tracks-southeast.gif, tracks-east.gif   the track loop running
            turn.gif                 the 32 driving facings in turn
            scale.png                as the game draws it""",
        muzzle_line="muzzle.txt  the flame cannons' nozzle mouths on the canvas for the 32 driving frames, and TS's FLH\n",
        shadow="""Driving and track-loop frames (0-31, 113-176) carry the unit's shadow, black at alpha 191 (75%), blurred, falling
to the right and a little towards the camera, as long as the buildings'.  The dive and emerge frames (32-111) have none,
as in the mod.""",
        extra="""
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
""",
        glb_nodes="""Nodes: DevilsTongue > unit_facing_east > a node per part (track cores, shoes, teeth, links, side frames, panels,
  grinders, their teeth, caps and arms, hull, stripes, spine, side lamps, hood, grilles, flame cannons); the empty marker
  nodes fire_flh, nozzle_right and nozzle_left are the points in muzzle.txt.""",
        glb_nodes_long="""Nodes: DevilsTongue > unit_facing_east > a node per part of the HD model, as in the frames (the tracks at step 0).
Empty marker nodes under unit_facing_east: fire_flh (TS's PrimaryFireFLH=128,0,40), nozzle_right and nozzle_left, as in
the main package's muzzle.txt.""",
        glb_what="the HD model (its parts as in the driving frames, tracks at step 0), in its colours, with the mod's camera.",
        glb_mesh="The meshes are exact (each part's convex solid: planes and cylinders), in each part's colour.",
        glb_mesh3d="The meshes are exact (each part's convex solid), one node per part, the cylinders smooth-shaded.",
        judgement="""- v3.5: the spine's amber roof lamps removed; back to Nod's light grey (Luke: only the Stealth Tank stays dark).
- v3.4 replaces v1 (built straight from the voxel).  During the design: a textured-band track (v3; Luke: not
  acceptable), a track cut by a crossbar and hidden by skirts (v3.1), started again (v3.2), the grinders full width with
  the tracks behind them (v3.3, Luke), the loop made to read from the side and the grinders toothed all round (v3.4, Luke).
- The side flame cannons and their fire points from the film (Luke); TS's FLH is listed beside them.
- The track loop added as frames 113-176 (Luke: so it doesn't glide), 3 steps for file size and memory.
- The marker (frame 112) kept as the mod draws it.
""",
        src="""  hdv.py                 the HD parts (boxes, hulls, cylinders), their materials, the renderer and the .glb
  hdlook.py              the panel detail (joints, bolts, louvres)
  subtank6hd.py          the Devil's Tongue's parts on SUBTANK.VXL's layout, the track loop (build(phase));
                         subtank3spec.py  the frame layout (driving, dive, emerge, marker, track loop), previews, README
    python3 nvox.py subtank3spec frames 0,24,62,113 4 out     draws frames
    PKG=out python3 ndeliver.py subtank3spec render 0 1       renders frames/""")
