"""gaarty.py - the deployed Artillery (TS [GAARTY], the buildings hand-off's 18-GAARTY) as a CONCEPT, built from the
Artillery v3 unit's model (art3hd.py) at the buildings' scale (128 px a cell, 4.17 px a voxel; the unit's canvas is
192 px a cell, drawn by the game at two thirds), on RA's grid, while TS's deployed sprite and build-up (18-GAARTY) are
still to come (Luke, 9 Oct: "do concept for now").

  place     the unit's position (TS's HVA origin) on the canvas centre's ground point, as the units hand-off draws it
            (192, 191 on its 384 canvas = W/2, H/2 - 0.67 at two thirds), so nothing moves when it deploys; the hull
            faces east (facing 24), TS's way round for a deployed vehicle (a judgement call until 18-GAARTY says)
  building  00: the deployed base: the hull with its outriggers down, the turret ring empty (no pedestal, no gun)
  turret    00-31: the pedestal (TS's ART2TUR) and the gun (TS's ART2BARL) turned to each mod facing (00 N,
            anticlockwise, 08 W, 16 S, 24 E), drawn in place, cut against the base, no shadow of its own
  build-up  00-15: driving (00 = the unit's frame 24 at two thirds) -> outriggers down -> the pedestal rises -> the gun
            comes up; 15 = building 00 + turret 24
  muzzle    the barrel tip for each turret facing (canvas px)

    python3 gaarty.py OUT [ss]
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = ['/home/claude/units/work/vox3', HERE]
import copy
import numpy as np
from PIL import Image
from scipy import ndimage
import nvox as N, hdv, hd
import art3spec as S, art3hd as A
from hdlook import deco

VOX_PX = 6.25 * 128.0 / 192.0
CANVAS = (int(os.environ.get('GA_W', 448)), int(os.environ.get('GA_H', 320)))
FACING = 24                      # the hull's facing when deployed (east)
N_BUILD = 16
GUN_PREFIX = ('breech', 'cheek', 'trunnion', 'cap', 'mast', 'recuperator', 'recoil_sleeve', 'sleeve_collar', 'barrel',
              'thermal_sleeve', 'muzzle_brake', 'bore', 'turntable', 'bearing')


def bcfg():
    S.vunit()
    c = copy.copy(S.CFG)
    W, H = CANVAS
    c.canvas, c.ppu = CANVAS, VOX_PX
    c.origin = (W / 2.0, H / 2.0 + 191.0 * 2.0 / 3.0 - 128.0)
    c.px_scale = 1.0
    return c


# the deployed gun fires at a high angle (Luke, 11 Oct: "almost vertical"; TS's ART2BARL itself stays level): it slides
# SLIDE voxels forward through its cradle, rides a yoke YOKE voxels above TS's pedestal, and comes up to PITCH degrees,
# so its breech and counterweight clear the pedestal and the deck at every facing
PITCH, SLIDE, YOKE = 65.0, 8.0, 4.0
SLIDE_END = 0.8


def pose(t):
    """(pedestal lift, gun lift, slide, pitch) at deploy progress t."""
    u = A.ease(A.stage(t, A.LEGS, A.LIFT))
    return (A.LIFT_V * u, (A.LIFT_V + YOKE) * u, SLIDE * A.ease(A.stage(t, A.LIFT, SLIDE_END)),
            PITCH * A.ease(A.stage(t, A.LIFT, A.RAISE)))


def yoke_items(V, yaw, ped, lift):
    """the yoke on the pedestal's bearing: a plate across it and an arm up each side to the gun's trunnion cheeks."""
    if lift - ped < 0.05:
        return []
    z0 = A.DECK + 0.4 + ped                 # the bearing's top
    zc = 7.6 + lift + 0.6                   # into the cheeks' feet
    out = [deco(V, V.slab('dark', 12.4, 17.8, 6.0, 15.0, z0 - 0.1, z0 + 0.7, ch=0.2, name='cheek_yoke_plate'),
                bolts=[(x, y, z0 + 0.7) for x in (12.9, 17.3) for y in (6.5, 14.5)])]
    for y0, y1, s in ((6.0, 7.0, '_r'), (14.0, 15.0, '_l')):
        out.append(deco(V, V.hull('body', [(12.6, y0, z0 + 0.6), (17.6, y0, z0 + 0.6), (12.6, y1, z0 + 0.6), (17.6, y1, z0 + 0.6),
                                           (13.8, y0, zc), (17.2, y0, zc), (13.8, y1, zc), (17.2, y1, zc)], 'cheek_yoke' + s),
                        joints_z=((z0 + zc) / 2,)))
        yo = y0 if s == '_r' else y1
        out.append(hdv.cyl('steel', V.p(A.PIVOT[0], yo, A.PIVOT[2] + lift), V.p(A.PIVOT[0], yo + (-0.4 if s == '_r' else 0.4),
                                                                               A.PIVOT[2] + lift), 0.95 * V.sc[0],
                           'trunnion_pin' + s, rnd=0.2))
    b = np.deg2rad(yaw)
    Ry = np.array([[np.cos(b), -np.sin(b), 0], [np.sin(b), np.cos(b), 0], [0, 0, 1]])
    R, t = A.rot_about(Ry, V.p(A.RING_C[0], A.RING_C[1], A.DECK))
    return [hdv.moved_item(it, R, t) for it in out]


def model(t, yaw=0.0, parts='all'):
    V = hdv.VoxelFrame(S.CFG, S.vunit(), 0)
    M = hdv.Model(A.mats())
    ped, lift, slide, pitch = pose(t)
    base = A.hull_items(V) + A.outrigger_items(V, t)
    gun = A.turntable_items(V, ped) + yoke_items(V, yaw, ped, lift) + A.gun_items(V, yaw, pitch, lift, slide)
    for it in (base + gun if parts == 'all' else base if parts == 'base' else gun):
        M.add(it)
    return M


def turret_yaw(f):
    """the gun's yaw against the hull for turret facing f (mod facings, anticlockwise from north; the hull faces 24)."""
    return (f - FACING) * 11.25


def render(M, c, ss, shadow=True):
    return hdv.frame(M, c, FACING, ss, True, shadow=shadow, return_r=True)


def turret_frame(c, f, ss):
    """the turret alone at facing f: the full deployed model drawn, the pixels where the pedestal or the gun is in
    front kept (their coverage as alpha, the outline ring round them kept where it isn't over the base)."""
    M = model(1.0, turret_yaw(f))
    img, trim, r = render(M, c, ss, shadow=False)
    names = [it.name or '' for it in M.items]
    gun_ids = np.array([i for i, n in enumerate(names) if n.startswith(GUN_PREFIX)])
    x0, y0, x1, y1 = r.win
    H, W = c.canvas[1] * ss, c.canvas[0] * ss
    g = np.zeros((H, W), np.float32); b = np.zeros((H, W), np.float32)
    who = np.where(r.hitmask, r.who, -1)
    g[y0 * ss:y1 * ss, x0 * ss:x1 * ss] = np.isin(who, gun_ids)
    b[y0 * ss:y1 * ss, x0 * ss:x1 * ss] = r.hitmask & ~np.isin(who, gun_ids)
    cov = g.reshape(c.canvas[1], ss, c.canvas[0], ss).mean(axis=(1, 3))
    bcov = b.reshape(c.canvas[1], ss, c.canvas[0], ss).mean(axis=(1, 3))
    a = np.asarray(img, np.float32)
    ring = ndimage.binary_dilation(cov > 0, iterations=2) & (cov <= 0) & (bcov <= 0) & (a[..., 3] > 0)
    alpha = np.where(ring, a[..., 3], cov * 255.0)
    out = a.copy(); out[..., 3] = alpha
    out[alpha <= 0] = 0
    tr = np.asarray(trim, np.float32) * (cov > 0)
    return Image.fromarray(out.round().astype(np.uint8), 'RGBA'), Image.fromarray(tr.round().astype(np.uint8), 'L')


def tip(yaw):
    V = hdv.VoxelFrame(S.CFG, S.vunit(), 0)
    return A.gun_point(V, (47.0, 10.5, 13.7), yaw, PITCH, A.LIFT_V + YOKE, SLIDE)


def main(out, ss=4):
    c = bcfg()
    for d in ('building', 'turret', 'build-up'):
        os.makedirs(os.path.join(out, d), exist_ok=True)
    img, trim, _ = render(model(1.0, parts='base'), c, ss)
    img.save(os.path.join(out, 'building', 'artillery-deployed-building-00.png'))
    trim.save(os.path.join(out, 'building', 'artillery-deployed-building-00-trim.png'))
    print('building 00')
    for f in range(32):
        im, tr = turret_frame(c, f, ss)
        im.save(os.path.join(out, 'turret', 'artillery-deployed-turret-%02d.png' % f))
        tr.save(os.path.join(out, 'turret', 'artillery-deployed-turret-%02d-trim.png' % f))
        print('turret', f)
    for k in range(N_BUILD):
        t = k / (N_BUILD - 1.0)
        img, trim, _ = render(model(t), c, ss)
        img.save(os.path.join(out, 'build-up', 'artillery-deployed-build-%02d.png' % k))
        trim.save(os.path.join(out, 'build-up', 'artillery-deployed-build-%02d-trim.png' % k))
        print('build', k)
    lines = ["Deployed Artillery (concept): the barrel tip on the %d x %d canvas for each turret frame (canvas px)," % c.canvas,
             "the hull facing east (24); the turret frame's facing is the gun's (mod facings: 00 N, anticlockwise).", '',
             'frame      x        y']
    for f in range(32):
        x, y = N.project(c, tip(turret_yaw(f)), FACING)
        lines.append('%5d  %7.1f  %7.1f' % (f, x, y))
    open(os.path.join(out, 'muzzle.txt'), 'w').write('\n'.join(lines) + '\n')
    print('done')


if __name__ == '__main__':
    main(sys.argv[1], int(sys.argv[2]) if len(sys.argv) > 2 else 4)
