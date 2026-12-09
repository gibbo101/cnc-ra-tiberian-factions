"""mstl.py - the deployed Mobile Stealth Generator (TS [MSTL], Firestorm) for the mod, from the 16-MSTL hand-off: the
same model as the Mobile Stealth Generator v3.2 unit (sgen3hd.py, here mstlhd.py with its deploy), deployed, at the
buildings' scale (128 px a cell, 4.17 px a voxel) on RA's grid.

    python3 mstl.py states|loop A B|build A B [ss]     (PKG= the package folder)
"""
import os, sys, copy, shutil
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = ['/home/claude/units/work/vox3', HERE]
import numpy as np
from PIL import Image
import nvox as N, hdv
import voxrender as VR
import sgen3spec as S
import mstlhd as MH
import mstl5hd as M5
import handover as HO
from frameio import save

W, H = int(os.environ.get('MS_W', 288)), int(os.environ.get('MS_H', 256))
FACING = 24                      # east, broadside to the camera, as the Artillery and the Sensor Array (Luke, 12 Oct)
N_BUILD = 20
NAME = 'stealth-generator-deployed'
UNIT_FRAME = '/home/claude/units/work/sgen/v3/pkg33/ts-sgen-hd/frames/tssgen-%04d.png'
VOX_PX = 6.25 * 128.0 / 192.0
RESUME = os.environ.get('RESUME', '1') == '1'


def cfg():
    S.vunit()
    c = copy.copy(S.CFG)
    c.canvas, c.ppu = (W, H), VOX_PX
    ux, uy = S.CFG.origin
    c.origin = (W / 2.0 + (ux - S.CFG.canvas[0] / 2.0) * 2 / 3, H / 2.0 + (uy - S.CFG.canvas[1] / 2.0) * 2 / 3)
    c.px_scale = 1.0
    return c


def render(M, c, ss, shadow=True):
    return hdv.frame(M, c, FACING, ss, True, shadow=shadow, return_r=True)


# ------------------------------------------------------------------ the damaged state: decals on the deployed body, given
# on its surfaces in SGEN.VXL's index space (x back to front, y right to left, z up) and posed into the world
HOLES_I = [((16.0, 5.0, 7.0), 1.6), ((26.0, 6.0, 6.0), 1.3), ((34.5, 6.0, 6.5), 1.2), ((34.0, 11.8, 10.0), 1.0),
           ((43.0, 6.4, 5.2), 1.0), ((10.0, 5.0, 7.8), 1.0), ((46.0, 6.6, 5.0), 0.9), ((3.0, 4.0, 7.2), 0.9)]
SOOTS_I = [((8.0, 12.0, 9.0), 4.4, 0.9), ((15.0, 5.0, 6.6), 4.4, 0.95), ((27.0, 6.0, 5.5), 4.0, 0.9),
           ((35.0, 9.0, 9.0), 3.6, 0.85), ((44.5, 7.0, 6.0), 3.4, 0.9), ((38.0, 5.8, 3.0), 3.0, 0.8),
           ((41.0, 12.0, 10.4), 2.6, 0.85)]


def _world(p):
    V = hdv.VoxelFrame(S.CFG, S.vunit(), 0)
    Mx = VR.facing_cw(VR.mod_to_cw(FACING))
    return Mx @ V.p(*p)


def _noise(x, y, z, s):
    return (np.sin(1.7 * x + 0.3 * s) * np.sin(2.3 * y + 1.1 + s) * np.sin(1.9 * z + 0.7 * s)
            + 0.5 * np.sin(3.1 * x + 2.0 * y + s) * np.sin(2.7 * z - 1.3 * y + 0.5 * s))


_DEC = None


def decals():
    global _DEC
    if _DEC is None:
        _DEC = ([(_world(p), r) for p, r in HOLES_I], [(_world(p), r, a) for p, r, a in SOOTS_I])
    return _DEC


def damage_factor(r, m):
    holes, soots = decals()
    x, y, z = r.x[m], r.y[m], r.z[m]
    f = np.ones(m.sum(), np.float32)
    for k, ((cx, cy, cz), rad, amt) in enumerate(soots):
        d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2 + (z - cz) ** 2) / rad
        w = np.clip(1.15 - d + 0.35 * _noise(x, y, z, k + 1), 0, 1) ** 1.1 * amt
        f *= 1 - 0.72 * w
    for k, ((cx, cy, cz), rad) in enumerate(holes):
        d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2 + (z - cz) ** 2)
        dd = d / rad + 0.18 * _noise(x * 2.0, y * 2.0, z * 2.0, k + 7)
        f = np.where(dd < 0.55, 0.1, f)                                 # the charred core
        f = np.where((dd >= 0.55) & (dd < 0.75), 1.75, f)              # a bright ragged rim of bare metal
        f = np.where((dd >= 0.75) & (dd < 1.35), f * (0.35 + 0.5 * (dd - 0.75) / 0.6), f)   # the scorched ring
    return f


def damaged_mats(mats):
    out = {}
    for k, mt in mats.items():
        mt = dict(mt)
        if not mt.get('house') and not mt.get('emit') and mt.get('house_mask') is None and k not in ('glass', 'lamp', 'tail'):
            orig = mt.get('pattern')

            def pat(r, m, it, orig=orig):
                base = orig(r, m, it) if orig is not None else None
                d = damage_factor(r, m)
                if base is None:
                    return d
                base = np.asarray(base, np.float32)
                return base * d if base.ndim <= 1 else base * d[:, None]
            mt['pattern'] = pat
        out[k] = mt
    return out


def debris(V):
    """a few angular chunks blown off onto the ground on the camera's side (the vehicle's right, facing east)."""
    items = []
    rng = np.random.default_rng(11)
    for k, (x, y, s) in enumerate(((14.0, -3.0, 0.9), (25.5, -6.5, 0.7), (33.0, -2.6, 0.6), (6.0, -2.0, 0.55), (43.0, -3.4, 0.5))):
        pts = []
        for j in range(7):
            v = rng.normal(0, 1, 3) * np.array([1.0, 0.8, 0.45]) * s * 1.6
            v[2] = abs(v[2])
            pts.append((x + v[0], y + v[1], v[2]))
        items.append(V.hull('dark', pts, 'debris%d' % k, rnd=0.15))
    return items


def model(t=1.0, idle=0, damaged=False):
    M = M5.build(S.CFG, S.vunit(), t, idle)
    if damaged:
        M.mats = damaged_mats(M.mats)
        V = hdv.VoxelFrame(S.CFG, S.vunit(), 0)
        for it in debris(V):
            M.add(it)
    return M


# ------------------------------------------------------------------ the frames
def path(out, sub, name):
    d = os.path.join(out, 'ra-grid', sub); os.makedirs(d, exist_ok=True)
    return os.path.join(d, name + '.png')


def done(p):
    return RESUME and os.path.exists(p) and os.path.exists(p[:-4] + '-trim.png')


def loop(out, a, b, ss=4):
    """idle 00-09 healthy, 10-19 damaged (MSTL_A's 10 frames each), full frames; building 00 / 01 = idle 00 / 10."""
    c = cfg()
    for k in range(a, b + 1):
        p = path(out, 'idle', '%s-idle-%02d' % (NAME, k))
        if not done(p):
            img, trim, _ = render(model(1.0, k % MH.N_IDLE, damaged=k >= MH.N_IDLE), c, ss)
            save(img, trim, p)
            print('idle', k, flush=True)
        if k in (0, MH.N_IDLE):
            q = path(out, 'building', '%s-%02d' % (NAME, k // MH.N_IDLE))
            shutil.copy(p, q); shutil.copy(p[:-4] + '-trim.png', q[:-4] + '-trim.png')


def build(out, a, b, ss=4):
    c = cfg()
    for k in range(a, b + 1):
        p = path(out, 'build-up', '%s-build-%02d' % (NAME, k))
        if done(p):
            continue
        if k == 0:
            u = Image.open(UNIT_FRAME % FACING).convert('RGBA')
            ut = Image.open((UNIT_FRAME % FACING)[:-4] + '-trim.png')
            img = HO.two_thirds(u, S.CFG.origin, (W, H), c.origin)
            trim = HO.two_thirds(ut, S.CFG.origin, (W, H), c.origin, mode='L')
        else:
            img, trim, _ = render(model(k / (N_BUILD - 1.0)), c, ss)
        save(img, trim, p)
        print('build', k, flush=True)


if __name__ == '__main__':
    cmd, out = sys.argv[1], os.environ.get('PKG', 'out')
    ss = int(sys.argv[4]) if len(sys.argv) > 4 else 4
    if cmd == 'loop':
        loop(out, int(sys.argv[2]), int(sys.argv[3]), ss)
    elif cmd == 'build':
        build(out, int(sys.argv[2]), int(sys.argv[3]), ss)
