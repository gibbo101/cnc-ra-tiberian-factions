"""gaarty2.py - the deployed Artillery (TS [GAARTY]) for the mod, from the 18-GAARTY hand-off (11 Oct): the same model as
the Artillery v3 unit (art3hd.py), deployed, at the buildings' scale (128 px a cell, 4.17 px a voxel) on RA's grid, in
the hand-off's layout (its Keep list):

  canvas    480 x 480 (256 grown evenly: 112 px a side, steps of 16), the 1x1 plot at x 176-304, y 176-304, the canvas centre on the plot's centre; the unit's position (the cell's centre, on
            the ground) at (240.0, 239.33), where the unit's own frames put it at two thirds
  facing    it deploys facing EAST (the mod's facing 24): broadside to the camera, the outriggers and the gun's length
            in view (TS deploys it facing its own north; the mod turns the vehicle to whatever the art says)
  building  00 healthy, 01 damaged: the deployed base (hull, outriggers down, the empty turret ring), no turret
  turret    00-31: the pedestal and the gun at the mod's 32 facings (00 north, anticlockwise: 08 west, 16 south,
            24 east), drawn in place over the base, cut against the healthy base: its own pixels solid, the shadow it
            casts as black at the darkening's alpha, so one set lies over either state
  build-up  00-15 (TS's GTARTYMK count, 3 ticks a frame): 00 is the unit's frame 24 exactly as its package draws it
            (at two thirds, in place), then outriggers down, the pedestal rising, the gun coming up; 15 is
            building 00 + turret 24.  Played backwards it packs up.
  muzzle    the barrel's tip per turret frame (canvas px and leptons from the cell's centre)

    python3 gaarty2.py states|turret A B|build A B|muzzle OUT [ss]
"""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = ['/home/claude/units/work/vox3', HERE]
import copy
import numpy as np
from PIL import Image
from scipy import ndimage
import nvox as N, hdv
import voxrender as VR
import art3spec as S, art3hd as A
import gaarty as G
from frameio import save
import handover as HO

W, H = 480, 480
FACING = 24
N_BUILD = 16
NAME = 'artillery-deployed'
UNIT_FRAME = '/home/claude/units/work/art2/v3/pkg3/ts-art2-hd/frames/tsart2-%04d.png'
RESUME = os.environ.get('RESUME', '1') == '1'


def cfg():
    G.CANVAS = (W, H)
    return G.bcfg()


# ------------------------------------------------------------------ the damaged state: decals fixed on the hull (world
# coordinates of the deployed base: x east = the hull's front, y south = the camera's side, z up; voxel units)
HOLES = [((-3.2, 10.2, 4.6), 1.0), ((5.8, 10.2, 3.2), 0.75), ((-4.5, -2.0, 7.0), 0.85), ((-17.6, -3.0, 5.2), 0.75),
         ((13.0, 3.0, 7.0), 0.65)]
SOOTS = [((-5.5, 3.0, 7.1), 3.8, 0.9), ((6.0, -3.5, 7.0), 3.2, 0.85), ((1.0, 10.3, 4.4), 3.4, 0.9),
         ((-17.6, 1.5, 5.6), 2.8, 0.85), ((-3.2, 10.2, 4.6), 2.2, 0.95), ((12.5, 3.0, 7.0), 2.0, 0.85),
         ((-15.5, 13.0, 1.5), 2.2, 0.7)]


def _noise(x, y, z, s):
    return (np.sin(1.7 * x + 0.3 * s) * np.sin(2.3 * y + 1.1 + s) * np.sin(1.9 * z + 0.7 * s)
            + 0.5 * np.sin(3.1 * x + 2.0 * y + s) * np.sin(2.7 * z - 1.3 * y + 0.5 * s))


def damage_factor(r, m):
    x, y, z = r.x[m], r.y[m], r.z[m]
    f = np.ones(m.sum(), np.float32)
    for k, ((cx, cy, cz), rad, amt) in enumerate(SOOTS):
        d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2 + (z - cz) ** 2) / rad
        n = _noise(x, y, z, k + 1)
        w = np.clip(1.0 - d + 0.35 * n, 0, 1) ** 1.4 * amt
        f *= 1 - 0.62 * w
    for k, ((cx, cy, cz), rad) in enumerate(HOLES):
        d = np.sqrt((x - cx) ** 2 + (y - cy) ** 2 + (z - cz) ** 2)
        n = _noise(x * 2.0, y * 2.0, z * 2.0, k + 7)
        dd = d / rad + 0.18 * n
        f = np.where(dd < 0.55, 0.1, f)                                 # the charred core
        f = np.where((dd >= 0.55) & (dd < 0.75), 1.75, f)              # a bright ragged rim of bare metal
        f = np.where((dd >= 0.75) & (dd < 1.35), f * (0.35 + 0.5 * (dd - 0.75) / 0.6), f)   # the scorched ring
    return f


def damaged_mats(mats):
    out = {}
    for k, mt in mats.items():
        mt = dict(mt)
        if not mt.get('house') and not mt.get('emit'):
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
    """a few angular steel chunks blown off onto the ground south of the hull (world points, posed back into the
    unit frame)."""
    Mx = VR.facing_cw(VR.mod_to_cw(FACING))
    items = []
    rng = np.random.default_rng(5)
    for k, (x, y, s) in enumerate(((-6.0, 11.6, 0.9), (3.5, 12.4, 0.7), (-1.0, 13.6, 0.55), (8.0, 11.2, 0.6),
                                   (-10.0, 12.0, 0.5))):
        pts = []
        for j in range(7):
            v = rng.normal(0, 1, 3) * np.array([1.0, 0.8, 0.45]) * s
            v[2] = abs(v[2])
            pts.append(Mx.T @ np.array([x + v[0], y + v[1], v[2]]))
        items.append(hdv.hull('dark', pts, 'debris%d' % k, rnd=0.15))
    return items


def model(t=1.0, yaw=0.0, parts='all', damaged=False):
    M = G.model(t, yaw, parts)
    if damaged:
        M.mats = damaged_mats(M.mats)
        V = hdv.VoxelFrame(S.CFG, S.vunit(), 0)
        for it in debris(V):
            M.add(it)
    return M


def path(out, sub, name):
    d = os.path.join(out, 'ra-grid', sub); os.makedirs(d, exist_ok=True)
    return os.path.join(d, name + '.png')


def done(p):
    return RESUME and os.path.exists(p) and os.path.exists(p[:-4] + '-trim.png')


def states(out, ss=4):
    c = cfg()
    for lv in (0, 1):
        p = path(out, 'building', '%s-%02d' % (NAME, lv))
        if done(p):
            continue
        img, trim, _ = G.render(model(1.0, parts='base', damaged=bool(lv)), c, ss)
        save(img, trim, p)
        print('building', lv, flush=True)


def turret(out, a, b, ss=4):
    """turret frames a..b: the full deployed model with the gun at facing f, against the healthy base: where the gun
    is, its pixels solid; elsewhere, where the frame is darker than the base (the gun's shadow), black at the
    darkening's alpha."""
    c = cfg()
    base = np.asarray(Image.open(path(out, 'building', '%s-00' % NAME)).convert('RGBA'), np.float32)
    for f in range(a, b + 1):
        p = path(out, 'turret', '%s-turret-%02d' % (NAME, f))
        if done(p):
            continue
        M = model(1.0, G.turret_yaw(f))
        img, trim, r = G.render(M, c, ss)
        F = np.asarray(img, np.float32)
        names = [it.name or '' for it in M.items]
        gun_ids = np.array([i for i, n in enumerate(names) if n.startswith(G.GUN_PREFIX)])
        x0, y0, x1, y1 = r.win
        g = np.zeros((H * ss, W * ss), np.float32)
        who = np.where(r.hitmask, r.who, -1)
        g[y0 * ss:y1 * ss, x0 * ss:x1 * ss] = np.isin(who, gun_ids)
        cov = g.reshape(H, ss, W, ss).mean(axis=(1, 3))
        gunpx = cov > 0
        # the gun's own pixels (and its outline ring where it isn't over the base's own pixels): solid as drawn
        ring = ndimage.binary_dilation(gunpx, iterations=2) & ~gunpx & (base[..., 3] < 250) & (np.abs(F - base).sum(-1) > 6)
        out_a = np.zeros_like(F)
        sel = gunpx | ring
        out_a[sel] = F[sel]
        # the shadow it casts: darker than the base, not the gun
        lb = base[..., :3].mean(-1) * base[..., 3] / 255.0
        lf = F[..., :3].mean(-1) * F[..., 3] / 255.0
        on_base = (~sel) & (base[..., 3] > 250) & (lf < lb - 10)
        a_s = np.clip(1.0 - lf / np.maximum(lb, 1e-3), 0, 1)
        on_base &= a_s > 0.12
        out_a[on_base, :3] = 0; out_a[on_base, 3] = a_s[on_base] * 255.0
        off_base = (~sel) & (base[..., 3] <= 250) & (F[..., 3] > base[..., 3] + 12)
        # on the ground (or over the base's see-through edge): the extra darkening as black
        extra = np.clip((F[..., 3] - base[..., 3]) / np.maximum(255.0 - base[..., 3], 1.0), 0, 1)
        out_a[off_base, :3] = 0; out_a[off_base, 3] = extra[off_base] * 255.0
        tr = np.asarray(trim, np.float32) * (cov > 0)
        save(Image.fromarray(out_a.round().clip(0, 255).astype(np.uint8), 'RGBA'),
             Image.fromarray(tr.round().astype(np.uint8), 'L'), p)
        print('turret', f, flush=True)


def scene(out, level=0, f=FACING):
    b = Image.open(path(out, 'building', '%s-%02d' % (NAME, level))).convert('RGBA')
    b.alpha_composite(Image.open(path(out, 'turret', '%s-turret-%02d' % (NAME, f))).convert('RGBA'))
    bt = Image.open(path(out, 'building', '%s-%02d' % (NAME, level))[:-4] + '-trim.png')
    tt = Image.open(path(out, 'turret', '%s-turret-%02d' % (NAME, f))[:-4] + '-trim.png')
    return b, Image.fromarray(np.maximum(np.asarray(bt), np.asarray(tt)))


def build(out, a, b, ss=4):
    c = cfg()
    for k in range(a, b + 1):
        p = path(out, 'build-up', '%s-build-%02d' % (NAME, k))
        if done(p):
            continue
        if k == 0:
            # the unit's own frame 24 at two thirds, its position on (240, 239.33): exactly as its package draws it
            u = Image.open(UNIT_FRAME % FACING).convert('RGBA')
            ut = Image.open((UNIT_FRAME % FACING)[:-4] + '-trim.png')
            img = HO.two_thirds(u, S.CFG.origin, (W, H), c.origin)
            trim = HO.two_thirds(ut, S.CFG.origin, (W, H), c.origin, mode='L')
        elif k == N_BUILD - 1:
            img, trim = scene(out, 0, FACING)
        else:
            img, trim, _ = G.render(model(k / (N_BUILD - 1.0)), c, ss)
        save(img, trim, p)
        print('build', k, flush=True)


def muzzle(out):
    c = cfg()
    cx, cy = W / 2.0, H / 2.0 - 0.67
    lines = ["Deployed Artillery (TSGAARTY): the barrel's tip for each turret frame on the %d x %d canvas (canvas px), and" % (W, H),
             "from the cell's centre in leptons (256 a cell: x east, y south on the ground, z up), for techno.cpp Fire_Coord.",
             "The hull faces east (the mod's facing 24); turret frame f is the gun at mod facing f (00 north, anticlockwise).",
             "The tip is the muzzle brake's mouth at the deployed gun's elevation (65 degrees).", '',
             'frame  canvas x  canvas y     lep x    lep y    lep z']
    Mx = VR.facing_cw(VR.mod_to_cw(FACING))
    upc = S.CFG.ppu * 192.0 / 192.0
    for f in range(32):
        tp = G.tip(G.turret_yaw(f))
        x, y = N.project(c, tp, FACING)
        w = Mx @ np.asarray(tp, float)                      # world, voxels; a cell = 192 / 6.25 voxels
        vpc = 192.0 / S.CFG.ppu
        lines.append('%5d  %8.1f  %8.1f  %8.0f %8.0f %8.0f' % (f, x, y, w[0] / vpc * 256, w[1] / vpc * 256, w[2] / vpc * 256))
    open(os.path.join(out, 'muzzle.txt'), 'w').write('\n'.join(lines) + '\n')
    print('muzzle done')


if __name__ == '__main__':
    cmd, out = sys.argv[1], os.environ.get('PKG', 'out')
    if cmd == 'states':
        states(out, int(sys.argv[2]) if len(sys.argv) > 2 else 4)
    elif cmd == 'turret':
        turret(out, int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]) if len(sys.argv) > 4 else 4)
    elif cmd == 'build':
        build(out, int(sys.argv[2]), int(sys.argv[3]), int(sys.argv[4]) if len(sys.argv) > 4 else 4)
    elif cmd == 'muzzle':
        muzzle(out)
