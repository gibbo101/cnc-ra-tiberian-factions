"""sgen3hd.py - the Mobile Stealth Generator (TS [SGEN]) v3: rebuilt to the GDI reference units' standard and the Tick
Tank's, as the other Nod vehicles were, on SGEN.VXL's layout (index space: x 0-49 back to front, y 0-23 right to left,
z 0-18 up; the centre line y 12).  It deploys into the deployed Mobile Stealth Generator (16-MSTL, buildings).

  dome        the generator's dome over the back half (TS: x 7-21, y 5-18, z 4-18): dark armoured shell in segments, TS's
              grey band as an emitter ring glowing faint cyan (the cloak's colour, as the Stealth Tank's lenses), TS's
              house colour as a cap on its crown and the plate at its front foot; vents round its back
  rear        TS's light grey body under it and the two fins sweeping back from its corners, tail lights
  wheels      big off-road tyres: the rear pair each side in a dark housing under a house-colour cap, the two middle
              wheels each side under house-colour mudguards with dark struts, the wide front roller under the nose
  middle      two light grey segments on a black belly, joined by a bellows; TS's house-colour stripes on their tops as
              a plate each; panel joints, bolts, a hatch
  nose        TS's light grey cab sloping down to its front, a house-colour band across its top, the round dark port as a
              windscreen, lamps
"""
import numpy as np
import hdv
from hdlook import detail, deco, glass, tyre, rim

YC = 12.0


def M_(y):
    return 2 * YC - y


def segs(r, m, it):
    """the dome's armour: meridian joints and a horizontal one (a pattern on the ellipsoid)."""
    f = np.ones(m.sum(), np.float32)
    a = np.arctan2(r.lv[m], r.lu[m])
    f[hdv.phase(a * 8 / (2 * np.pi), 1.0) < 0.035] = 0.5
    return f


def mats():
    return {
        'house': dict(house=True, spec=0.3, power=20, pattern=detail),
        'body': dict(col=(150, 152, 156), spec=0.25, power=22, pattern=detail),
        'mid': dict(col=(112, 114, 118), spec=0.25, power=22, pattern=detail),
        'shell': dict(col=(64, 66, 70), spec=0.35, power=28, pattern=segs),
        'ball': dict(house=True, spec=0.3, power=22, pattern=segs),
        'steel': dict(col=(186, 186, 190), spec=0.6, power=36),
        'dark': dict(col=(48, 49, 52), spec=0.3, power=26, pattern=detail),
        'black': dict(col=(26, 26, 29), spec=0.3, power=26),
        'rubber': dict(col=(48, 48, 50), spec=0.12, power=10, pattern=tyre),
        'rim': dict(col=(170, 172, 176), spec=0.5, power=30, pattern=rim),
        'cyan': dict(col=(90, 230, 240), emit=0.75, spec=0.6, power=40),
        'field': dict(col=(110, 170, 255), emit=0.75, spec=0.8, power=50,
                      pattern=lambda r, m, it: np.clip(0.75 + 0.35 * np.cos(np.hypot(r.lv[m], r.lw[m]) * 2.2), 0.4, 1.2).astype(np.float32)),
        'glass': dict(col=(30, 36, 46), spec=0.3, power=40, pattern=glass),
        'lamp': dict(col=(255, 244, 214), emit=0.7, spec=0.6, power=40),
        'tail': dict(col=(220, 40, 30), emit=0.5, spec=0.5, power=40),
        'bellows': dict(col=(40, 40, 42), spec=0.2, power=14,
                        pattern=lambda r, m, it: np.where(hdv.phase(r.lu[m], 0.4) < 0.12, 0.55, 1.0).astype(np.float32)),
    }


def _plane(V, a, b, c, toward):
    A, B, C = V.p(*a), V.p(*b), V.p(*c)
    n = np.cross(B - A, C - A); n = n / np.linalg.norm(n)
    t = V.p(*(np.add(a, toward))) - A
    return (n if n @ t >= 0 else -n), A


def build(cfg, unit):
    V = hdv.VoxelFrame(cfg, unit, 0)
    M = hdv.Model(mats())
    add = M.add
    sx = V.sc[0]
    # ------------------------------------------------------------ the generator: TS's ball (Luke: a ball, as the voxel), in
    # the voxel's colours: house colour in panels, TS's grey band round its upper half (high at the back, lower at the
    # front), its grey back, the house plate at its front foot
    c = V.p(14.5, YC, 11.5)
    rad = np.array([7.5 * sx, 7.0 * V.sc[1], 7.5 * V.sc[2]])
    add(hdv.ellip('ball', c, rad, name='ball', rnd=0.0))
    band = hdv.ellip('mid', c, rad * 1.022, name='ball_band', rnd=0.0)
    n, p = _plane(V, (10, 0, 17.0), (18, 0, 15.5), (10, 1, 17.0), (0, 0, 1)); hdv.cut(band, n, p)
    n, p = _plane(V, (10, 0, 15.0), (18, 0, 13.0), (10, 1, 15.0), (0, 0, -1)); hdv.cut(band, n, p)
    add(band)
    for k, a_ in enumerate(np.linspace(0, 2 * np.pi, 13)[:-1]):        # bolts round the band
        x = 14.5 + 7.62 * np.cos(a_) * 0.97; y = YC + 7.12 * np.sin(a_) * 0.97
        z = 16.0 - (x - 10) / 8 * 1.5
        q = np.array([(x - 14.5) / 7.5, (y - YC) / 7.0])
        if (q ** 2).sum() > 0.0:
            zz = 11.5 + 7.5 * np.sqrt(max(1 - ((x - 14.5) / 7.5) ** 2 - ((y - YC) / 7.0) ** 2, 0.0))
            if abs(zz - z) < 1.2:
                add(hdv.ellip('steel', V.p(x, y, zz + 0.05), (0.22 * sx,) * 3, name='band_bolt%d' % k, rnd=0.6))
    back = hdv.ellip('mid', c, rad * 1.012, name='ball_back', rnd=0.0)
    hdv.cut(back, (1.0, 0, 0), V.p(9.6, YC, 11.5))
    add(back)
    add(deco(V, V.slab('house', 19.6, 22.0, 9.0, 15.0, 6.0, 13.0, ch=0.4, name='ball_front_plate'),
             joints_z=(9.5,), bolts=[(22.0, 9.6, 12.4), (22.0, 14.4, 12.4), (22.0, 9.6, 6.6), (22.0, 14.4, 6.6)]))
    # ------------------------------------------------------------ the rear body and fins
    rb = V.hull('body', [(5.5, 5.4, 5), (5.5, 18.6, 5), (5.5, 5, 9), (5.5, 19, 9), (12, 5, 9.2), (12, 19, 9.2),
                         (21, 5.2, 8.2), (21, 18.8, 8.2), (21, 5.6, 4.4), (21, 18.4, 4.4), (8, 7, 4), (8, 17, 4),
                         (21, 7, 4), (21, 17, 4)], 'rear_body', rnd=0.25)
    add(deco(V, rb, joints_x=(9.0, 15.0), louvres=[(2, 0.5, 0.5, (5.2, 5.8, 8.0, 16.0, 5.6, 8.4))]))
    fin = [(0, 7.2), (0, 9), (8, 9), (9, 8), (8, 5), (4, 5)]
    for y0, y1, s in ((4.0, 6.0, '_r'), (M_(6.0), M_(4.0), '_l')):
        add(deco(V, V.prism_span('mid', fin, y0, y1, name='fin' + s, rnd=0.2), joints_x=(4.0,)))
        add(V.slab('tail', -0.2, 0.08, y0 + 0.4, y1 - 0.4, 7.6, 8.6, ch=0.04, name='tail' + s))
    # ------------------------------------------------------------ wheels
    for side, (ya, yb) in (('_r', (0.0, 5.0)), ('_l', (M_(5.0), M_(0.0)))):
        out = ya if side == '_r' else yb
        sgn = -1.0 if side == '_r' else 1.0
        add(deco(V, V.slab('dark', 9.1, 18.9, min(ya, yb) + 0.3, max(ya, yb) - 0.3, 2.6, 4.6, ch=0.3, name='rear_housing' + side),
                 joints_x=(14.0,)))
        for i, xc in enumerate((11.5, 16.5)):
            add(hdv.cyl('rubber', V.p(xc, ya + 0.2, 2.5), V.p(xc, yb - 0.2, 2.5), 2.5 * sx, 'rear_tyre%d%s' % (i, side), rnd=0.5))
            add(hdv.cyl('rim', V.p(xc, out - 0.05 * sgn, 2.5), V.p(xc, out + 0.12 * sgn, 2.5), 1.45 * sx, 'rear_rim%d%s' % (i, side)))
        cap = V.slab('mid', 9.0, 19.0, min(ya, yb) + (1.0 if side == '_r' else 0.0), max(ya, yb) - (0.0 if side == '_r' else 1.0),
                     4.4, 5.4, ch=0.3, name='rear_cap' + side)
        add(deco(V, cap, joints_x=(14.0,)))
        yo0, yo1 = (min(ya, yb) + 1.1, min(ya, yb) + 1.8) if side == '_r' else (max(ya, yb) - 1.8, max(ya, yb) - 1.1)
        add(V.slab('house', 9.4, 18.6, yo0, yo1, 5.38, 5.55, ch=0.05, name='rear_cap_stripe' + side))
        y0, y1 = (1.0, 7.0) if side == '_r' else (M_(7.0), M_(1.0))
        o = y0 if side == '_r' else y1
        for xc, nm in ((26.0, 'mid_a'), (34.0, 'mid_b')):
            add(hdv.cyl('rubber', V.p(xc, y0, 2.8), V.p(xc, y1, 2.8), 2.8 * sx, nm + '_tyre' + side, rnd=0.5))
            add(hdv.cyl('rim', V.p(xc, o - 0.05 * sgn, 2.8), V.p(xc, o + 0.12 * sgn, 2.8), 1.6 * sx, nm + '_rim' + side))
            gd = V.hull('mid', [(xc - 3.0, y0 + 0.4, 4.6), (xc + 3.0, y0 + 0.4, 4.6), (xc - 3.0, y1 - 0.4, 4.6), (xc + 3.0, y1 - 0.4, 4.6),
                                  (xc - 2.0, y0 + 0.4, 6.0), (xc + 2.0, y0 + 0.4, 6.0), (xc - 2.0, y1 - 0.4, 6.0), (xc + 2.0, y1 - 0.4, 6.0)],
                         nm + '_guard' + side, rnd=0.2)
            add(gd)
            yo0, yo1 = (y0 + 0.3, y0 + 0.9) if side == '_r' else (y1 - 0.9, y1 - 0.3)
            add(V.slab('house', xc - 2.0, xc + 2.0, yo0, yo1, 5.98, 6.15, ch=0.05, name=nm + '_guard_stripe' + side))
            sy0, sy1 = (4.6, 7.2) if side == '_r' else (M_(7.2), M_(4.6))
            add(V.slab('dark', xc - 4.0, xc - 1.2, sy0, sy1, 5.6, 8.6, ch=0.3, name=nm + '_strut' + side))
    add(hdv.cyl('rubber', V.p(42.5, 7.5, 2.5), V.p(42.5, 16.5, 2.5), 2.5 * sx, 'front_roller', rnd=0.5))
    for y, nm in ((7.5, '_r'), (16.5, '_l')):
        s = -1.0 if nm == '_r' else 1.0
        add(hdv.cyl('rim', V.p(42.5, y - 0.05 * s, 2.5), V.p(42.5, y + 0.12 * s, 2.5), 1.4 * sx, 'front_rim' + nm))
    # ------------------------------------------------------------ the middle
    add(V.slab('black', 21.6, 40.5, 9.0, 15.0, 2.0, 4.4, ch=0.4, name='belly'))
    sec = [(6, 4), (18, 4), (6, 8), (18, 8), (7, 9), (17, 9), (9, 10), (15, 10)]
    for (x0, x1), nm in (((22.6, 29.4), 'seg_a'), ((30.6, 37.6), 'seg_b')):
        sg = V.hull('body', [(x, y, z) for x in (x0, x1) for y, z in sec], nm, rnd=0.25)
        add(deco(V, sg, joints_z=(8.0,), joints_x=tuple(np.arange(x0 + 1.1, x1 - 0.6, 1.1)), jw=0.09, bolts=[(x, 6.0, 6.6) for x in (x0 + 0.8, x1 - 0.8)] + [(x, 18.0, 6.6) for x in (x0 + 0.8, x1 - 0.8)]))
        for ys, s2 in ((9.7, '_r'), (13.4, '_l')):            # TS's two house stripes along the top
            add(V.slab('house', x0 + 0.6, x1 - 0.6, ys, ys + 0.9, 9.85, 10.15, ch=0.08, name=nm + '_stripe' + s2))
    add(V.slab('bellows', 29.2, 30.8, 7.5, 16.5, 4.5, 9.4, ch=0.4, name='bellows'))
    add(hdv.cyl('dark', V.p(26.0, 12.0, 10.1), V.p(26.0, 12.0, 10.45), 1.0 * sx, 'hatch', rnd=0.15))
    # ------------------------------------------------------------ the nose: TS's cab, a glazed canopy (TS's is an open frame:
    # a roof at z 9-10 over x 38-44, open sides, a raked dark windscreen down to the nose tip) on a low nose
    nose = V.hull('body', [(37.6, 6.2, 4), (37.6, 17.8, 4), (37.6, 6.2, 6.6), (37.6, 17.8, 6.6),
                           (46.4, 6.4, 4), (46.4, 17.6, 4), (46.4, 6.4, 6.4), (46.4, 17.6, 6.4),
                           (49.6, 8.4, 4), (49.6, 15.6, 4), (49.6, 8.4, 5.8), (49.6, 15.6, 5.8)], 'nose', rnd=0.2)
    add(deco(V, nose, joints_x=(41.0, 45.0), bolts=[(48.6, 9.4, 5.85), (48.6, 14.6, 5.85)]))
    can = [(37.8, 6.8, 6.6), (37.8, 17.2, 6.6), (46.2, 7.0, 6.4), (46.2, 17.0, 6.4), (48.6, 8.6, 5.9), (48.6, 15.4, 5.9),
           (38.2, 7.8, 9.6), (38.2, 16.2, 9.6), (44.2, 7.8, 9.6), (44.2, 16.2, 9.6)]
    add(V.hull('glass', can, 'canopy', rnd=0.05))
    roof = V.hull('body', [(37.8, 7.6, 9.55), (44.6, 7.6, 9.55), (37.8, 16.4, 9.55), (44.6, 16.4, 9.55),
                           (38.1, 8.0, 10.4), (44.0, 8.0, 10.4), (38.1, 16.0, 10.4), (44.0, 16.0, 10.4)], 'cab_roof')
    add(deco(V, roof, bolts=[(38.6, 8.5, 10.4), (38.6, 15.5, 10.4)]))
    add(V.slab('house', 41.6, 43.2, 9.4, 14.6, 10.35, 10.6, ch=0.06, name='roof_band'))
    for y_, yt in ((6.85, 7.85), (17.15, 16.15)):
        add(V.rod('body', (46.2, y_ + (0.15 if y_ < 12 else -0.15), 6.5), (44.2, yt, 9.55), 0.24, 'a_pillar%d' % int(y_)))
        add(V.rod('body', (41.0, y_ + (0.1 if y_ < 12 else -0.1), 6.55), (41.0, yt, 9.55), 0.22, 'b_pillar%d' % int(y_)))
        add(V.rod('body', (37.85, y_, 6.6), (38.2, yt, 9.55), 0.24, 'c_pillar%d' % int(y_)))
    add(V.rod('body', (48.6, 12.0, 5.95), (44.2, 12.0, 9.55), 0.2, 'windscreen_bar'))
    for y in (7.6, 16.4):
        add(hdv.cyl('black', V.p(49.1, y, 4.9), V.p(49.7, y, 4.9), 0.62 * sx, 'lamp_ring%d' % int(y)))
        add(hdv.cyl('lamp', V.p(49.6, y, 4.9), V.p(49.85, y, 4.9), 0.45 * sx, 'lamp%d' % int(y)))
    return M
