"""sapc3hd.py - the Subterranean APC (TS [SAPC]) v3: rebuilt to the GDI standard from clean parts on SAPC.VXL's layout
(index space: x 0-41 back to front, y 0-17.6 right to left, z 0-15 up; the centre line y 8.8), with Luke's reference art
(TS's cameo, a fan sheet of the Nod Subterranean APC, an ArtStation model).

  hull        one long rounded armoured capsule (TS: x 0-24, y 0-17, z 4-15), high over its middle and rounded at the
              back, panel joints and bolts; TS's house-colour saddle over the top of the back half (the art's red
              saddle); a ribbed troop door down each side (the fan sheet's), small red lamps, a top hatch
  collar      TS's house-colour collar tapering from the hull to the drill (x 24-31), a steel ring at the drill's base
  drill       the big conical drill on the nose (TS: x 31-41, its axis at z 7.4): a dark steel cone with two spiral
              flutes winding to its point (the art's), turning with the tracks
  tracks      a low track down each side under the hull (TS: y 0-4 and 13-17, x 2-23, z 0-3.6): steel shoes with teeth
              over a dark core, steel link plates on the outer edge, round two wheels
"""
import numpy as np
from scipy.spatial import ConvexHull
import hdv
from hdlook import detail, deco

YM = 17.6
YC = YM / 2
DZ = 7.4                       # the drill's axis height


def mats():
    return {
        'house': dict(house=True, spec=0.3, power=20, pattern=detail),
        'body': dict(col=(150, 152, 156), spec=0.35, power=28, pattern=detail),
        'dark': dict(col=(52, 53, 58), spec=0.3, power=26, pattern=detail),
        'core': dict(col=(32, 32, 35), spec=0.2, power=16),
        'shoe': dict(col=(130, 128, 122), spec=0.45, power=34),
        'link': dict(col=(146, 144, 138), spec=0.5, power=38),
        'tooth': dict(col=(168, 166, 158), spec=0.6, power=44),
        'drill': dict(col=(122, 124, 128), spec=0.5, power=40),
        'flute': dict(col=(150, 150, 156), spec=0.6, power=48),
        'steel': dict(col=(170, 170, 176), spec=0.6, power=44),
        'red': dict(col=(230, 40, 30), emit=0.8, spec=0.5, power=40),
    }


def mir(y):
    return YM - y


def cutI(V, it, n, pt):
    n = np.asarray(n, float) / V.sc
    return hdv.cut(it, V.R @ n, V.p(*pt))


def section(x, top, bot, w, grow=0.0, n=22, q=0.72):
    zm, hz = (top + bot) / 2, (top - bot) / 2 + grow
    w = w + grow
    return [(x, YC + w * np.sign(c) * abs(c) ** q, zm + hz * np.sign(s) * abs(s) ** q)
            for c, s in ((np.cos(a), np.sin(a)) for a in np.linspace(0, 2 * np.pi, n, endpoint=False))]


def loft(st, grow=0.0, **kw):
    pts = []
    for x, t, b, w in st:
        pts += section(x, t, b, w, grow=grow, **kw)
    return pts


# the hull: x, top, bottom, half-width
HULL = [(0.2, 10.6, 5.4, 5.6), (1.6, 12.8, 3.8, 8.0), (4.0, 14.2, 3.6, 8.7), (9.0, 15.0, 3.6, 8.8), (16.0, 14.8, 3.6, 8.8),
        (21.5, 14.2, 3.6, 8.7), (24.4, 13.4, 3.8, 8.3)]
# the collar: x, radius (round, about the drill's axis)
COLLAR = [(24.2, 6.4), (27.5, 5.6), (31.0, 4.6)]

# ------------------------------------------------------------------ the tracks
WHEELS = [(21.6, 1.8, 1.8), (4.4, 1.8, 1.8)]


def loop(dr=0.0, n=400):
    pts = []
    for x, z, r in WHEELS:
        for a in np.linspace(0, 2 * np.pi, n // 2, endpoint=False):
            pts.append((x + (r + dr) * np.cos(a), z + (r + dr) * np.sin(a)))
    pts = np.array(pts)
    P = pts[ConvexHull(pts).vertices][::-1]
    i0 = np.argmax(P[:, 1] - 0.001 * P[:, 0])
    return np.roll(P, -i0, axis=0)


def samples(step, phase=0.0):
    P = loop()
    P = np.vstack([P, P[:1]])
    seg = np.diff(P, axis=0); L = np.linalg.norm(seg, axis=1)
    keep = L > 1e-9; P2 = np.vstack([P[:-1][keep], P[:1]]); seg = seg[keep]; L = L[keep]
    cum = np.r_[0, np.cumsum(L)]
    total = cum[-1]
    n_sh = int(round(total / step)); step = total / n_sh
    out = []
    for k in range(n_sh):
        s = ((k + 0.5 + phase) * step) % total
        i = min(np.searchsorted(cum, s, side='right') - 1, len(L) - 1)
        t = seg[i] / L[i]
        out.append((P2[i] + t * (s - cum[i]), t, np.array([-t[1], t[0]])))
    return out, step


def track_items(V, y0, y1, yo, nm, phase=0.0, step=1.05, th=0.38):
    items = []
    S, step = samples(step, phase)
    sg = 1.0 if yo > (y0 + y1) / 2 else -1.0
    for k, (p, t, n) in enumerate(S):
        a = step * 0.47
        pts = [(q[0], y, q[1]) for da in (-a, a) for dn in (0.0, th) for q in [p + t * da + n * dn] for y in (y0, y1)]
        items.append(V.hull('shoe', pts, 'shoe%s_%03d' % (nm, k), rnd=0.1))
        lp = [(q[0], y, q[1]) for da in (-a * 0.92, a * 0.92) for dn in (-0.55, th + 0.1) for q in [p + t * da + n * dn]
              for y in (yo - sg * 0.3, yo + sg * 0.1)]
        items.append(V.hull('link', lp, 'link%s_%03d' % (nm, k), rnd=0.12))
        b = p + n * th
        for j, yt in enumerate((y0 + (y1 - y0) * 0.3, y0 + (y1 - y0) * 0.7)):
            base = [(b[0] + t[0] * da, yt + dy, b[1] + t[1] * da) for da in (-0.34, 0.34) for dy in (-0.45, 0.45)]
            tip = b + n * 0.6
            items.append(V.hull('tooth', base + [(tip[0], yt, tip[1])], 'tooth%s_%03d_%d' % (nm, k, j), rnd=0.04))
    return items


# ------------------------------------------------------------------ the drill
def cone_r(x):
    return 4.3 + (0.35 - 4.3) * (x - 31.0) / (41.8 - 31.0)


def drill_items(V, phase=0.0, starts=2, turns=2.6, n=34):
    items = []
    rings = []
    for x in np.linspace(31.0, 41.8, 7):
        r = cone_r(x)
        rings += [(x, YC + r * np.cos(a), DZ + r * np.sin(a)) for a in np.linspace(0, 2 * np.pi, 20, endpoint=False)]
    items.append(V.hull('drill', rings, 'drill', rnd=0.25))
    spin = phase * np.pi / 3                      # a third of half a turn a step: two flutes, so 3 steps loop
    for s_ in range(starts):
        for k in range(n):
            t0, t1 = k / n, (k + 1) / n
            pts = []
            for t in (t0, t1):
                x = 31.2 + t * (41.2 - 31.2)
                a = s_ * 2 * np.pi / starts + turns * 2 * np.pi * t + spin
                r = cone_r(x)
                h = 0.75 * (1 - 0.6 * t)
                for rr in (r - 0.1, r + h):
                    for dx in (-0.14, 0.14):
                        pts.append((x + dx, YC + rr * np.cos(a), DZ + rr * np.sin(a)))
            items.append(V.hull('flute', pts, 'flute_%d_%02d' % (s_, k), rnd=0.08))
    items.append(hdv.ellip('flute', V.p(41.9, YC, DZ), (0.5 * V.sc[0],) * 3, name='drill_tip'))
    return items


def build(cfg, unit, phase=0.0):
    """phase (0-1): the track loop's step (tracks run, the drill turns)."""
    V = hdv.VoxelFrame(cfg, unit, 0)
    M = hdv.Model(mats())
    add = M.add
    sx = V.sc[0]
    # ------------------------------------------------------------ the hull
    hull = V.hull('body', loft(HULL), 'hull', rnd=0.3)
    add(deco(V, hull, joints_x=(6.0, 12.5, 19.0), bolts=[(x, YC + dy, 15.0) for x in (13.5, 18.0) for dy in (-2.0, 2.0)]))
    sad = V.hull('house', loft(HULL, grow=0.06), 'saddle', rnd=0.3)        # TS's house saddle over the back's top
    cutI(V, sad, (0, 0, -1.0), (0, 0, 12.0)); cutI(V, sad, (1.0, 0, 0), (11.9, 0, 0)); cutI(V, sad, (-1.0, 0, 0), (1.4, 0, 0))
    cutI(V, sad, (0, 1.0, 0), (0, YC + 4.6, 0)); cutI(V, sad, (0, -1.0, 0), (0, YC - 4.6, 0))
    add(deco(V, sad, joints_x=(6.0,)))
    # raised armour bands round the hull between its plates, and a skirt rail along each lower side
    for k, (x0, x1) in enumerate(((5.7, 6.5), (12.2, 13.0), (18.7, 19.5))):
        bd = V.hull('dark', loft(HULL, grow=0.16), 'band%d' % k, rnd=0.2)
        cutI(V, bd, (-1.0, 0, 0), (x0, 0, 0)); cutI(V, bd, (1.0, 0, 0), (x1, 0, 0)); cutI(V, bd, (0, 0, -1.0), (0, 0, 4.0))
        add(bd)
    for s_, sg in (('_r', -1.0), ('_l', 1.0)):
        rail = V.hull('dark', loft(HULL, grow=0.22), 'skirt_rail' + s_, rnd=0.2)
        cutI(V, rail, (0, 0, 1.0), (0, 0, 5.4)); cutI(V, rail, (0, 0, -1.0), (0, 0, 3.9))
        cutI(V, rail, (0, -sg, 0), (0, YC + sg * 5.0, 0)); cutI(V, rail, (-1.0, 0, 0), (2.2, 0, 0)); cutI(V, rail, (1.0, 0, 0), (23.8, 0, 0))
        add(deco(V, rail, bolts=[(x, YC + sg * 9.0, 4.7) for x in (4.0, 8.0, 12.0, 16.0, 20.0)]))
    # the rear: a door with a house frame, two exhausts on the back's top
    add(V.slab('house', 0.0, 0.45, YC - 3.4, YC + 3.4, 5.4, 10.4, ch=0.1, name='rear_door_frame'))
    add(deco(V, V.slab('dark', -0.15, 0.4, YC - 2.8, YC + 2.8, 5.8, 10.0, ch=0.1, name='rear_door'), joints_y=(YC,),
             bolts=[(-0.15, YC - 2.3, 9.4), (-0.15, YC + 2.3, 9.4), (-0.15, YC - 2.3, 6.4), (-0.15, YC + 2.3, 6.4)]))
    for dy in (-3.2, 3.2):
        add(hdv.cyl('dark', V.p(2.2, YC + dy, 11.6), V.p(2.2, YC + dy, 13.6), 0.7 * sx, 'exhaust_%d' % (dy > 0), rnd=0.2))
        add(hdv.cyl('core', V.p(2.2, YC + dy, 13.55), V.p(2.2, YC + dy, 13.65), 0.5 * sx, 'exhaust_mouth_%d' % (dy > 0)))
    for (ya, yb), s in (((0.0, YC - 6.0), '_r'), ((YC + 6.0, YM), '_l')):     # the troop doors, ribbed
        sg = -1.0 if s == '_r' else 1.0
        d = V.hull('dark', loft(HULL, grow=0.05), 'door' + s, rnd=0.2)
        cutI(V, d, (-1.0, 0, 0), (7.0, 0, 0)); cutI(V, d, (1.0, 0, 0), (19.5, 0, 0))
        cutI(V, d, (0, 0, 1.0), (0, 0, 11.6)); cutI(V, d, (0, 0, -1.0), (0, 0, 5.4))
        cutI(V, d, (0, -sg, 0), (0, YC + sg * 6.0, 0))
        add(deco(V, d, louvres=[(0, 0.7, 0.35, (7.2, 19.3, -1, YM + 1, 5.5, 11.5))]))
        for x in (21.0, 22.4):
            add(hdv.ellip('red', V.p(x, YC + sg * 8.6, 10.6), (0.3 * sx, 0.3 * sx, 0.3 * sx), name='lamp_%d%s' % (int(x), s)))
    add(deco(V, V.slab('dark', 14.2, 17.4, YC - 1.6, YC + 1.6, 14.6, 15.25, ch=0.2, name='top_hatch'),
             bolts=[(14.7, YC - 1.1, 15.25), (16.9, YC + 1.1, 15.25)]))
    # ------------------------------------------------------------ the collar and the drill
    col = []
    for x, r in COLLAR:
        col += [(x, YC + r * np.cos(a), DZ + 0.3 + r * np.sin(a) * 1.05) for a in np.linspace(0, 2 * np.pi, 24, endpoint=False)]
    add(deco(V, V.hull('house', col, 'collar', rnd=0.3), joints_x=(27.5,)))
    add(hdv.cyl('steel', V.p(30.7, YC, DZ), V.p(31.3, YC, DZ), 4.75 * sx, 'drill_ring', rnd=0.2))
    for it in drill_items(V, phase):
        add(it)
    # ------------------------------------------------------------ the tracks
    for (y0, y1), s in (((0.0, 4.4), '_r'), ((mir(4.4), YM), '_l')):
        yo = y0 if s == '_r' else y1
        add(V.prism_span('core', [tuple(p) for p in loop(-0.05)], y0 + 0.5, y1 - 0.5, name='track_core' + s, rnd=0.2))
        for it in track_items(V, y0, y1, yo, s, phase):
            add(it)
        for x, z, r in WHEELS:
            add(hdv.cyl('dark', V.p(x, yo, z), V.p(x, yo - (1 if s == '_r' else -1) * 0.6, z), (r - 0.4) * sx,
                        'wheel%s_%d' % (s, int(x)), rnd=0.2))
    return M
