"""subtank5hd.py - the Devil's Tongue (TS [SUBTANK]) v3.2, started again (Luke on v3.1: the tracks aren't a continuous
loop, a black bar cuts them off).  On SUBTANK.VXL's layout (index space: x 0-46 back to front, y 0-27 right to left,
z 0-12 up; the centre line y 13.5), with Luke's reference art (the TS film's Devil's Tongue, Westwood's drawing, a Steam
Workshop model).

  tracks      a continuous track loop down each side (TS: y 2-7, z 0-12), behind the grinders (Luke): the belt runs over
              the top, round two front wheels, along the bottom, up the sloping back and round the rear idler, every shoe of it
              visible: steel shoes over a dark core, each with two pyramid teeth (the film's spiked tracks); nothing
              covers the loop
  side frames the dark frame inside each loop (set in from the shoes, so the loop rings it): house-colour panels, panel
              joints, bolts, a louvred vent and TS's lamp
  grinders    the two stacked digging drums across the whole front, in front of the tracks (TS: x 39-46, z 0-6 and
              6-12; Luke: full width), wrapped in the same toothed shoes, house rings on their end caps, held on arms
  body        the dark hull between the tracks (TS: y 8-18) with TS's two house stripes along its deck edges, a raised
              armoured spine down the deck with house stripes (v3.5: its amber lamps removed, Luke), a front hood over the
              drums with a house strip, engine grilles at the back
  flamers     a flame cannon on each side (the film's arms): a bracket out of the side frame between the track's runs,
              an armoured barrel outside the track reaching past the drums, house bands, a steel nozzle (the fire points)
"""
import numpy as np
from scipy.spatial import ConvexHull
import hdv
from hdlook import detail, deco

YM = 27.0
YC = YM / 2


def mats():
    return {
        'house': dict(house=True, spec=0.3, power=20, pattern=detail),
        'body': dict(col=(150, 152, 156), spec=0.35, power=28, pattern=detail),
        'panel': dict(col=(122, 124, 128), spec=0.3, power=26, pattern=detail),
        'dark': dict(col=(56, 57, 60), spec=0.3, power=26, pattern=detail),
        'core': dict(col=(32, 32, 35), spec=0.2, power=16),
        'shoe': dict(col=(136, 134, 128), spec=0.45, power=34),
        'link': dict(col=(150, 148, 142), spec=0.5, power=38),
        'link': dict(col=(150, 148, 142), spec=0.5, power=38),
        'tooth': dict(col=(172, 170, 162), spec=0.6, power=44),
        'steel': dict(col=(176, 174, 166), spec=0.6, power=44),
        'black': dict(col=(20, 20, 23), spec=0.3, power=26),
        'lamp': dict(col=(255, 250, 230), emit=0.9, spec=0.5, power=40),
        'amber': dict(col=(255, 190, 60), emit=0.85, spec=0.5, power=40),
    }


def mir(y):
    return YM - y


def cutI(V, it, n, pt):
    n = np.asarray(n, float) / V.sc
    return hdv.cut(it, V.R @ n, V.p(*pt))


# ------------------------------------------------------------------ the track's loop: the belt round four wheels (x, z, r)
# the track loop's wheels (Luke: the tracks go behind the grinders, which are full width): two front wheels behind the
# grinders, the rear low wheel, the idler
WHEELS = [(36.0, 9.1, 3.0), (36.0, 3.1, 3.0), (14.5, 2.6, 2.6), (6.6, 9.6, 2.5)]
UP, LO = (43.0, 9.1, 3.0), (43.0, 3.1, 3.0)          # the grinders, full width across the front
GY0, GY1 = 1.4, 25.6                                 # the grinders' width (the tracks run y 1.9-25.1)


def loop(dr=0.0, n=720):
    """the belt's line round the wheels (their radii + dr), clockwise seen from the right (x right, z up), starting at
    the top of the idler; a dense closed polyline."""
    pts = []
    for x, z, r in WHEELS:
        for a in np.linspace(0, 2 * np.pi, n // 4, endpoint=False):
            pts.append((x + (r + dr) * np.cos(a), z + (r + dr) * np.sin(a)))
    pts = np.array(pts)
    h = ConvexHull(pts)
    P = pts[h.vertices]                                  # counter-clockwise
    P = P[::-1]                                          # clockwise
    i0 = np.argmax(P[:, 1] - 0.001 * P[:, 0])            # the top, at the back
    return np.roll(P, -i0, axis=0)


def samples(step, phase=0.0):
    """(point, tangent, outward normal) every `step` along the closed loop, shifted by phase (in steps)."""
    P = loop()
    P = np.vstack([P, P[:1]])
    seg = np.diff(P, axis=0); L = np.linalg.norm(seg, axis=1)
    keep = L > 1e-9; P2 = np.vstack([P[:-1][keep], P[:1]]); seg = seg[keep]; L = L[keep]
    cum = np.r_[0, np.cumsum(L)]
    total = cum[-1]
    n_sh = int(round(total / step)); step = total / n_sh          # a whole number of shoes: the loop closes
    out = []
    for k in range(n_sh):
        s = ((k + 0.5 + phase) * step) % total
        i = min(np.searchsorted(cum, s, side='right') - 1, len(L) - 1)
        t = seg[i] / L[i]
        p = P2[i] + t * (s - cum[i])
        out.append((p, t, np.array([-t[1], t[0]])))
    return out, step


def track_items(V, y0, y1, nm, phase=0.0, step=1.3, th=0.45, yo=None):
    items = []
    S, step = samples(step, phase)
    for k, (p, t, n) in enumerate(S):
        a = step * 0.47
        pts = []
        for da in (-a, a):
            for dn in (0.0, th):
                q = p + t * da + n * dn
                for y in (y0, y1):
                    pts.append((q[0], y, q[1]))
        items.append(V.hull('shoe', pts, 'shoe%s_%03d' % (nm, k), rnd=0.12))
        if yo is not None:
            # the link's side plate on the outer edge, taller than the shoe and reaching in towards the wheels: the
            # chain of them rings the side frame, so the loop reads from the side
            sg = 1.0 if yo > (y0 + y1) / 2 else -1.0
            lp = []
            for da in (-a * 0.92, a * 0.92):
                for dn in (-0.7, th + 0.12):
                    q = p + t * da + n * dn
                    for y in (yo - sg * 0.35, yo + sg * 0.12):
                        lp.append((q[0], y, q[1]))
            items.append(V.hull('link', lp, 'link%s_%03d' % (nm, k), rnd=0.15))
        b = p + n * th
        for j, yt in enumerate((y0 + (y1 - y0) * 0.27, y0 + (y1 - y0) * 0.73)):
            base = [(b[0] + t[0] * da, yt + dy, b[1] + t[1] * da) for da in (-0.44, 0.44) for dy in (-0.62, 0.62)]
            tip = b + n * 0.95
            items.append(V.hull('tooth', base + [(tip[0], yt, tip[1])], 'tooth%s_%03d_%d' % (nm, k, j), rnd=0.05))
    return items


def drum_items(V, w, nm, phase, y0, y1):
    """a drum's toothed shoes across y0..y1, all the way round, turning with phase."""
    x, z, r = w
    items = []
    # the teeth all the way round (Luke: they dig, so the whole drum is toothed as it turns); an even number of rows so
    # the staggered pattern closes
    nrow = int(round(2 * np.pi * r / 1.3 / 2)) * 2
    da_ = 2 * np.pi / nrow
    for k in range(nrow):
        a = (k - phase) * da_                             # clockwise as the drums turn with the tracks
        n = np.array([np.cos(a), np.sin(a)]); t = np.array([n[1], -n[0]])
        p = np.array([x, z]) + n * r
        pts = []
        for d in (-0.6, 0.6):
            for dn in (0.0, 0.45):
                q = p + t * d + n * dn
                for y in (y0, y1):
                    pts.append((q[0], y, q[1]))
        items.append(V.hull('shoe', pts, 'drum_shoe_%s_%d' % (nm, k), rnd=0.12))
        b = p + n * 0.45
        for j, yt in enumerate(np.arange(y0 + 0.9 + (0.85 if k % 2 else 0.0), y1 - 0.6, 1.7)):
            base = [(b[0] + t[0] * d, yt + dy, b[1] + t[1] * d) for d in (-0.44, 0.44) for dy in (-0.6, 0.6)]
            tip = b + n * 1.0
            items.append(V.hull('tooth', base + [(tip[0], yt, tip[1])], 'drum_tooth_%s_%d_%d' % (nm, k, j), rnd=0.05))
    return items


def build(cfg, unit, phase=0.0):
    """phase (0-1): how far the tracks have run, in shoes (the track animation)."""
    V = hdv.VoxelFrame(cfg, unit, 0)
    M = hdv.Model(mats())
    add = M.add
    sx = V.sc[0]
    TY = ((1.9, 7.9), (mir(7.9), mir(1.9)))
    # ------------------------------------------------------------ the tracks and the frames inside them
    for (y0, y1), s in zip(TY, ('_r', '_l')):
        sg = -1.0 if s == '_r' else 1.0                   # outward
        yo = y0 if s == '_r' else y1                      # the track's outer face
        add(V.prism_span('core', [tuple(p) for p in loop(-0.05)], *((y0 + 0.9, y1 - 0.3) if s == '_r' else (y0 + 0.3, y1 - 0.9)), name='track_core' + s, rnd=0.2))
        for it in track_items(V, y0, y1, s, phase, yo=(y0 if s == '_r' else y1)):
            add(it)
        # the side frame inside the loop, its face 0.35 in from the shoes' outer edge so the loop rings it
        yf = yo - sg * 0.55
        fr = V.prism_span('panel', [tuple(p) for p in loop(-1.0, 240)], min(yf, yf - sg * 0.6), max(yf, yf - sg * 0.6),
                          name='side_frame' + s, rnd=0.25)
        add(deco(V, fr, joints_x=(18.0, 27.0), bolts=[(x, yf, z) for x in (10.0, 17.0, 26.0, 34.0) for z in (9.6, 3.2)]))
        def panel(x0, x1, z0, z1, mat, name, dz=0.0):
            ya, yb = sorted((yf + sg * 0.0, yf + sg * 0.08))
            return V.slab(mat, x0, x1, ya, yb, z0, z1, ch=0.06, name=name)
        add(panel(19.0, 26.0, 7.8, 10.4, 'house', 'side_panel_a' + s))
        add(panel(27.5, 33.0, 7.8, 10.4, 'house', 'side_panel_b' + s))
        add(deco(V, panel(19.0, 33.0, 2.4, 5.0, 'body', 'side_vent' + s),
                 louvres=[(0, 0.5, 0.5, (19.2, 32.8, yf - 0.3, yf + 0.3, 2.6, 5.2))]))
        add(hdv.cyl('black', V.p(11.5, yf, 7.6), V.p(11.5, yf + sg * 0.3, 7.6), 0.9 * sx, 'lamp_housing' + s, rnd=0.2))
        add(hdv.cyl('lamp', V.p(11.5, yf + sg * 0.25, 7.6), V.p(11.5, yf + sg * 0.38, 7.6), 0.6 * sx, 'lamp' + s))
        # the flame cannon: a bracket out of the frame between the runs, the barrel outside the track
        ya = yo + sg * 1.75
        add(deco(V, V.hull('dark', [(x, y, z) for x in (29.0, 33.0) for y in (yf, ya) for z in (5.0, 7.8)], 'cannon_bracket' + s, rnd=0.2),
                 bolts=[(31.0, ya, 7.2), (31.0, ya, 5.6)]))
        add(deco(V, hdv.cyl('dark', V.p(27.5, ya, 6.4), V.p(46.8, ya, 6.4), 1.0 * sx, 'cannon' + s, rnd=0.25), joints_x=(37.0,)))
        for x0, x1 in ((33.5, 34.9), (42.6, 44.0)):
            add(hdv.cyl('house', V.p(x0, ya, 6.4), V.p(x1, ya, 6.4), 1.12 * sx, 'cannon_band_%d%s' % (int(x0), s), rnd=0.2))
        add(hdv.cyl('dark', V.p(27.0, ya, 6.4), V.p(27.6, ya, 6.4), 0.8 * sx, 'cannon_back' + s, rnd=0.2))
        add(hdv.cyl('steel', V.p(46.6, ya, 6.4), V.p(49.0, ya, 6.4), 0.62 * sx, 'nozzle' + s, rnd=0.2))
        add(hdv.cyl('dark', V.p(48.6, ya, 6.4), V.p(49.3, ya, 6.4), 0.8 * sx, 'nozzle_ring' + s, rnd=0.2))
        add(hdv.cyl('black', V.p(49.25, ya, 6.4), V.p(49.35, ya, 6.4), 0.46 * sx, 'nozzle_mouth' + s))
    # ------------------------------------------------------------ the grinders: two stacked toothed drums across the whole
    # front, in front of the tracks, house rings on their end caps
    for w, nm in ((UP, 'high'), (LO, 'low')):
        add(hdv.cyl('core', V.p(w[0], GY0, w[1]), V.p(w[0], GY1, w[1]), (w[2] - 0.05) * sx, 'grinder_' + nm, rnd=0.2))
        for it in drum_items(V, w, nm, phase, GY0 + 0.05, GY1 - 0.05):
            add(it)
        for yc, sg in ((GY0, -1.0), (GY1, 1.0)):
            add(hdv.cyl('dark', V.p(w[0], yc - sg * 0.1, w[1]), V.p(w[0], yc + sg * 0.5, w[1]), (w[2] + 0.3) * sx, 'grinder_cap_%s_%d' % (nm, int(yc)), rnd=0.3))
            add(hdv.cyl('house', V.p(w[0], yc + sg * 0.45, w[1]), V.p(w[0], yc + sg * 0.6, w[1]), 2.0 * sx, 'grinder_ring_%s_%d' % (nm, int(yc)), rnd=0.2))
            add(hdv.cyl('steel', V.p(w[0], yc + sg * 0.55, w[1]), V.p(w[0], yc + sg * 0.75, w[1]), 0.8 * sx, 'grinder_axle_%s_%d' % (nm, int(yc)), rnd=0.2))
        # the arms holding the grinders, from the hull between the tracks
    for yc in (8.6, mir(8.6)):
        add(V.hull('dark', [(x, y, z) for x in (37.5, 43.0) for y in (yc - 0.6, yc + 0.6) for z in (2.2, 10.0)], 'grinder_arm_%d' % int(yc), rnd=0.2))
    # ------------------------------------------------------------ the body between the tracks
    body = V.prism_span('body', [(2.6, 11.4), (39.6, 11.4), (39.6, 1.0), (12.5, 1.0), (2.6, 8.4)], 8.0, mir(8.0), name='hull', rnd=0.3)
    add(deco(V, body, joints_x=(10.0, 20.0, 30.0)))
    for ya_, yb_, s in ((8.0, 9.3, '_r'), (mir(9.3), mir(8.0), '_l')):
        add(V.slab('house', 2.5, 39.7, ya_ - 0.05, yb_, 11.15, 11.55, ch=0.12, name='deck_stripe' + s))
    # the raised spine with its house stripes (the film's); v3.5: no lamps on it (Luke, 12 Oct)
    sp = []
    for x, h, w_ in ((5.0, 12.1, 1.6), (7.2, 12.9, 2.7), (29.0, 12.9, 2.7), (31.6, 12.1, 1.8)):
        for a in np.linspace(0, np.pi, 11):
            sp.append((x, YC - w_ * np.cos(a), 11.2 + (h - 11.2) * np.sin(a) ** 0.6))
    add(deco(V, V.hull('panel', sp, 'spine', rnd=0.3), joints_x=(13.0, 18.0, 23.0)))
    spc = np.mean(sp, axis=0)
    sl = V.hull('house', [tuple(spc + (np.array(q) - spc) * np.array([1.0, 1.04, 1.0]) + np.array([0, 0, 0.04])) for q in sp],
                'spine_stripes', rnd=0.3)
    cutI(V, sl, (0, 0, 1.0), (0, 0, 12.2)); cutI(V, sl, (0, 0, -1.0), (0, 0, 11.55))
    cutI(V, sl, (-1.0, 0, 0), (7.8, 0, 0)); cutI(V, sl, (1.0, 0, 0), (28.4, 0, 0))
    add(sl)
    # the front hood over the drums, a house strip on its nose
    add(deco(V, V.slab('panel', 33.0, 39.6, 8.0, mir(8.0), 10.6, 12.4, ch=0.35, name='hood'), joints_x=(36.0,),
             bolts=[(x, y, 12.4) for x in (34.0, 38.6) for y in (9.0, mir(9.0))]))
    add(V.slab('house', 39.45, 39.8, 9.0, mir(9.0), 10.9, 12.0, ch=0.08, name='hood_strip'))
    # the engine grilles at the back
    for yc in (10.9, mir(10.9)):
        add(deco(V, V.slab('dark', 2.2, 2.75, yc - 1.6, yc + 1.6, 8.7, 11.0, ch=0.1, name='rear_grille_%d' % int(yc)),
                 louvres=[(2, 0.5, 0.5, (2.1, 2.85, yc - 1.4, yc + 1.4, 8.8, 10.9))]))
    return M


def nozzles(V):
    """the two flame cannons' mouths (index space), right and left."""
    return [(49.35, 1.9 - 1.75, 6.4), (49.35, mir(1.9) + 1.75, 6.4)]
