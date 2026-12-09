"""art3hd.py - the Artillery (TS [ART2]) v3: rebuilt to the GDI reference units' standard and the Tick Tank's, with
Luke's concept art (TS's cameo, the C&C Reborn model, a TS-style render, a brick model of it deployed) on ART2.VXL's
layout, read in its index space (x 0-46 back to front, y 0-20 right to left, z 0-21 up; a voxel i spans i..i+1; the
centre line y 10.5).  Designed with its deploy (the buildings hand-off's 18-GAARTY) in mind: the gun is a group of
its own (gun_items), folded forward along the deck for driving, which the deploy lifts onto a turntable, raises and
turns (TS's ART2TUR turntable + ART2BARL gun).

  prongs      the two track pods (TS: x 5-40, y 0-5 and 15-20, z 0-7) running forward past the hull as the art's two
              prongs, a gap between their front ends: dark track belts with grousers under armoured skirts (joints,
              bolts), house-colour plates on top at the back (TS's x 7-15) and a house band at x 33-35, and the
              house-colour tips (TS's x 36-41) with TS's black slot and two lamps on each front face
  hull        TS's light grey hull between them (x 7-35, y 5-15, z 2-6), its glacis sloping down at the front (the
              gap between the prongs shows ahead of it), a deck with vents, a hatch, panel joints and bolts, the gun's
              turret ring, a louvred back plate with tail lights
  gun         TS's gun (ART2.VXL, the same as ART2BARL): the breech block (x 6-20, y 8-13, z 9-14) between two
              house-colour trunnion cheeks (TS's x 14-17), recuperators below the barrel, the recoil sleeve, the barrel,
              TS's light grey thermal sleeve (x 36-42) and a slotted muzzle brake (x 42-47); the house-colour
              counterweight cap at the back (TS's x 2-5) and TS's black mast rising back from it
  lock        a travel lock on the deck's front: two posts and a saddle under the barrel (the TS-style render's rest)
  driver      an armoured visor block on the glacis under the barrel with a vision slit across its face (Luke)
"""
import numpy as np
import hdv
from hdlook import detail, deco, glass

YM = 21.0          # mirror: y' = YM - y
PIVOT = (15.5, 10.5, 9.8)        # the trunnion (index space): the gun pitches about it
RING_C = (14.5, 10.5)            # the turret ring's centre on the deck: the deployed gun turns about it
DECK = 6.2


def grousers(r, m, it):
    f = np.ones(m.sum(), np.float32)
    f[hdv.phase(r.lu[m], 0.9) < 0.22] = 0.55
    return f


def brake(r, m, it):
    """the muzzle brake's side ports: dark slots round it."""
    a = np.arctan2(r.lw[m], r.lv[m])
    f = np.ones(m.sum(), np.float32)
    f[(np.abs(r.lu[m]) < it.h[0] * 0.55) & (hdv.phase(a * 6 / (2 * np.pi), 1.0) < 0.2)] = 0.25
    return f


def mats():
    return {
        'house': dict(house=True, spec=0.3, power=20, pattern=detail),
        'hull': dict(col=(158, 160, 164), spec=0.25, power=22, pattern=detail),
        'body': dict(col=(122, 124, 128), spec=0.25, power=20, pattern=detail),
        'dark': dict(col=(56, 57, 60), spec=0.3, power=26, pattern=detail),
        'black': dict(col=(28, 28, 31), spec=0.35, power=30),
        'track': dict(col=(52, 52, 54), spec=0.15, power=12, pattern=grousers),
        'barrel': dict(col=(112, 114, 120), spec=0.45, power=34, pattern=detail),
        'sleeve': dict(col=(200, 200, 206), spec=0.45, power=34, pattern=detail),
        'brake': dict(col=(96, 98, 104), spec=0.45, power=34, pattern=brake),
        'steel': dict(col=(176, 176, 182), spec=0.55, power=34),
        'bore': dict(col=(14, 14, 16), spec=0.05, power=10),
        'glass': dict(col=(30, 36, 46), spec=0.3, power=40, pattern=glass),
        'lamp': dict(col=(255, 244, 214), emit=0.7, spec=0.6, power=40),
        'tail': dict(col=(220, 40, 30), emit=0.5, spec=0.5, power=40),
    }


def mir(pts):
    return [(x, YM - y, z) for x, y, z in pts]


# ------------------------------------------------------------------------------------------------ the hull
def hull_items(V):
    out = []
    add = out.append
    sc = V.sc[0]
    # ------------------------------------------------------------ the prongs: track belt, skirt, house plates, tips
    for s in ('_r', '_l'):
        def Y(y):
            return y if s == '_r' else YM - y

        def P(pts):
            return pts if s == '_r' else mir(pts)
        # two track pods in tandem a side, as TS's voxel has them (rear x 5-22, front x 24-41, a gap at x 22-24),
        # joined by a dark beam low between them (TS: z 3-4)
        for x0, x1, nmp in ((5.0, 22.3, 'rear'), (23.7, 41.6, 'front')):
            belt = [(x, y, z) for x, z in ((x0 + 1.4, 0.2), (x1 - 1.4, 0.2), (x1 - 0.2, 1.6), (x1 - 0.4, 3.2), (x0 + 1.4, 3.2), (x0, 1.6))
                    for y in (0.4, 5.2)]
            add(V.hull('track', P(belt), 'belt_%s%s' % (nmp, s), rnd=0.35))
            ztop = 6.6 if nmp == 'rear' else 6.9
            skirt = [(x, y, z) for x, z in ((x0 + 0.6, 2.2), (x1 - 0.8, 2.2), (x1, 3.6), (x1, 5.4), (x1 - 1.2, ztop), (x0 + 1.2, ztop),
                                              (x0, 5.6), (x0, 3.2)) for y in (0.0, 5.6)]
            it = V.hull('hull', P(skirt), 'skirt_%s%s' % (nmp, s))
            ys = Y(0.0)
            jx = (13.5,) if nmp == 'rear' else (32.0,)
            add(deco(V, it, joints_x=jx, joints_z=(5.0,),
                     bolts=[(x, ys, 2.75) for x in np.arange(x0 + 2.0, x1 - 1.2, 3.0)]))
        add(V.slab('dark', 21.6, 24.4, min(Y(0.6), Y(5.0)), max(Y(0.6), Y(5.0)), 2.9, 4.7, ch=0.15, name='pod_beam' + s))
        add(deco(V, V.slab('house', 7.0, 15.4, Y(0.2) if s == '_r' else Y(5.4), Y(5.4) if s == '_r' else Y(0.2), 6.55, 7.05, ch=0.15,
                           name='rear_plate' + s), joints_x=(11.2,)))
        add(V.slab('house', 33.0, 35.2, min(Y(0.0), Y(5.6)), max(Y(0.0), Y(5.6)), 6.7, 7.05, ch=0.1, name='band' + s))
        tip = [(x, y, z) for x, z in ((35.6, 5.7), (35.6, 7.1), (38.0, 7.1), (41.7, 5.6), (41.7, 4.4), (36.6, 4.4)) for y in (-0.05, 5.65)]
        add(deco(V, V.hull('house', P(tip), 'tip' + s), joints_x=(36.2,)))
        add(V.slab('black', 37.0, 39.4, min(Y(1.0), Y(4.6)), max(Y(1.0), Y(4.6)), 6.55, 7.18, ch=0.05, name='tip_slot' + s))
        for yl in (1.5, 4.1):
            add(hdv.cyl('black', V.p(41.2, Y(yl), 4.95), V.p(41.85, Y(yl), 4.95), 0.62 * sc, 'lamp_ring%s%d' % (s, int(yl))))
            add(hdv.cyl('lamp', V.p(41.6, Y(yl), 4.95), V.p(41.95, Y(yl), 4.95), 0.45 * sc, 'lamp%s%d' % (s, int(yl))))
    # ------------------------------------------------------------ the hull between them
    sec = [(5.6, 1.6), (15.4, 1.6), (15.4, DECK), (5.6, DECK)]
    hull = V.hull('hull', [(7.0, y, z) for y, z in sec] + [(31.0, y, z) for y, z in sec] +
                  [(35.6, 5.6, 1.8), (35.6, 15.4, 1.8), (35.6, 5.6, 2.8), (35.6, 15.4, 2.8)], 'hull')
    add(deco(V, hull, joints_x=(10.0, 20.8, 27.8), joints_y=(8.0, 13.0),
             bolts=[(x, y, DECK) for x in (21.4, 27.2) for y in (6.3, 9.0, 12.0, 14.7)] + [(30.4, 6.3, DECK), (30.4, 14.7, DECK)],
             louvres=[(0, 0.55, 0.5, (22.0, 27.0, 13.4, 15.0, DECK - 0.3, DECK + 0.3)),
                      (2, 0.55, 0.5, (6.7, 7.4, 6.4, 14.6, 2.2, 5.6))]))
    add(hdv.cyl('dark', V.p(25.0, 9.4, DECK - 0.1), V.p(25.0, 9.4, DECK + 0.38), 1.35 * sc, 'hatch', rnd=0.15))
    add(hdv.cyl('steel', V.p(25.0, 9.4, DECK + 0.3), V.p(25.0, 9.4, DECK + 0.5), 0.35 * sc, 'hatch_handle'))
    add(deco(V, V.slab('dark', 28.6, 30.6, 6.2, 8.4, DECK - 0.1, DECK + 0.7, ch=0.12, name='tool_box'), joints_x=(29.6,)))
    for y0, y1, s in ((6.0, 7.4, '_r'), (YM - 7.4, YM - 6.0, '_l')):
        add(V.slab('tail', 6.75, 7.02, y0, y1, 4.6, 5.3, ch=0.05, name='tail' + s))
    # the turret ring: where the deployed gun turns
    add(deco(V, hdv.cyl('dark', V.p(RING_C[0], RING_C[1], DECK - 0.1), V.p(RING_C[0], RING_C[1], DECK + 0.45), 3.3 * sc, 'ring', rnd=0.1),
             bolts=[(RING_C[0] + 2.9 * np.cos(a), RING_C[1] + 2.9 * np.sin(a), DECK + 0.45) for a in np.linspace(0, 2 * np.pi, 13)[:-1]],
             bolt_r=0.18))
    # the travel lock on the glacis
    for y in (9.3, 11.7):
        add(V.rod('steel', (29.9, y, 5.0), (29.9, y, 10.85), 0.32, 'lock_post%d' % int(y)))
    add(deco(V, V.slab('dark', 29.2, 30.6, 8.8, 12.2, 10.75, 11.3, ch=0.1, name='lock_saddle'), bolts=[(29.9, 9.2, 11.3), (29.9, 11.8, 11.3)]))
    # the driver's station (Luke): an armoured visor block on the glacis under the barrel, a vision slit across its face
    vis = V.hull('body', [(31.0, 8.2, 6.0), (31.0, 12.8, 6.0), (33.5, 8.2, 4.55), (33.5, 12.8, 4.55),
                          (31.0, 8.4, 7.35), (31.0, 12.6, 7.35), (32.45, 8.4, 7.35), (32.45, 12.6, 7.35)], 'visor')
    add(deco(V, vis, bolts=[(31.5, 8.6, 7.35), (31.5, 12.4, 7.35)]))
    fa, fb = np.array([33.5, 4.55]), np.array([32.45, 7.35])          # the face, foot to top (x, z)
    nrm = np.array([fb[1] - fa[1], -(fb[0] - fa[0])]); nrm /= np.linalg.norm(nrm)
    pa, pb = fa + 0.56 * (fb - fa) + 0.05 * nrm, fa + 0.72 * (fb - fa) + 0.05 * nrm
    add(V.hull('glass', [(pa[0], 8.9, pa[1]), (pa[0], 12.1, pa[1]), (pb[0], 8.9, pb[1]), (pb[0], 12.1, pb[1]),
                         (pa[0] - 0.12 * nrm[0], 8.9, pa[1] - 0.12 * nrm[1]), (pa[0] - 0.12 * nrm[0], 12.1, pa[1] - 0.12 * nrm[1]),
                         (pb[0] - 0.12 * nrm[0], 8.9, pb[1] - 0.12 * nrm[1]), (pb[0] - 0.12 * nrm[0], 12.1, pb[1] - 0.12 * nrm[1])],
                   'vision_slit', rnd=0.0))
    ph = fa + 0.8 * (fb - fa) + 0.1 * nrm                                 # a brow over the slit
    add(V.seg('dark', (ph[0] + 0.15, 8.7, ph[1] + 0.05), (ph[0] + 0.15, 12.3, ph[1] + 0.05), 0.35, 0.25, 'visor_brow', up=(1.0, 0, 0)))
    return out


def cab_items(V):
    """the operator's cab on the left prong's front (Luke: TS's black there is the cab): glazed all round, a raked
    windscreen, its frame and roof in the body's grey, a roof hatch, on the house-colour tip."""
    out = []
    y0, y1 = YM - 5.3, YM - 0.3                     # the left prong, inset a little
    zb, zt = 7.05, 9.5
    xb, xf, xr = 35.8, 40.9, 39.4                   # back, windscreen foot, roof front
    gl = V.hull('glass', [(xb, y0, zb), (xf, y0, zb), (xb, y1, zb), (xf, y1, zb),
                          (xb, y0 + 0.25, zt), (xr, y0 + 0.25, zt), (xb, y1 - 0.25, zt), (xr, y1 - 0.25, zt)], 'cab_glass', rnd=0.05)
    out.append(gl)
    # the frame: pillars at the corners, a sill, the roof
    for y in (y0 + 0.12, y1 - 0.12):
        yt = y0 + 0.3 if y < 11 else y1 - 0.3
        out.append(V.rod('body', (xf - 0.05, y, zb + 0.05), (xr, yt, zt - 0.05), 0.24, 'cab_a_pillar%d' % int(y)))
        out.append(V.rod('body', (xb + 0.05, y, zb + 0.05), (xb + 0.05, yt, zt - 0.05), 0.24, 'cab_c_pillar%d' % int(y)))
        out.append(V.rod('body', (37.9, y, zb + 0.05), (37.9, yt, zt - 0.05), 0.2, 'cab_b_pillar%d' % int(y)))
    out.append(V.slab('body', xb - 0.1, xf + 0.15, y0 - 0.1, y1 + 0.1, zb - 0.15, zb + 0.3, ch=0.08, name='cab_sill'))
    roof = V.hull('body', [(xb - 0.15, y0 + 0.05, zt - 0.1), (xr + 0.2, y0 + 0.05, zt - 0.1), (xb - 0.15, y1 - 0.05, zt - 0.1),
                           (xr + 0.2, y1 - 0.05, zt - 0.1), (xb, y0 + 0.3, zt + 0.35), (xr, y0 + 0.3, zt + 0.35),
                           (xb, y1 - 0.3, zt + 0.35), (xr, y1 - 0.3, zt + 0.35)], 'cab_roof')
    out.append(deco(V, roof, bolts=[(xb + 0.4, y0 + 0.6, zt + 0.35), (xb + 0.4, y1 - 0.6, zt + 0.35)]))
    out.append(hdv.cyl('dark', V.p(37.4, YM - 2.8, zt + 0.3), V.p(37.4, YM - 2.8, zt + 0.55), 0.9 * V.sc[0], 'cab_hatch', rnd=0.15))
    return out


# ------------------------------------------------------------------------------------------------ the gun
def gun_local(V):
    """the gun as it lies driving (folded forward), in index space: TS's ART2.VXL gun (= ART2BARL)."""
    out = []
    add = out.append
    sc = V.sc[0]
    # the breech block and its trunnion cheeks
    br = V.hull('body', [(6.0, 8.0, 8.8), (20.2, 8.0, 8.8), (6.0, 13.0, 8.8), (20.2, 13.0, 8.8),
                         (6.6, 8.3, 13.9), (19.6, 8.3, 13.9), (6.6, 12.7, 13.9), (19.6, 12.7, 13.9)], 'breech')
    add(deco(V, br, joints_x=(11.0, 17.0), joints_z=(11.4,), bolts=[(x, y, 13.9) for x in (7.4, 18.8) for y in (8.9, 12.1)]))
    add(V.slab('black', 6.4, 19.8, 7.9, 13.1, 11.0, 11.8, name='breech_band'))
    for y0, y1, s in ((7.0, 8.05, '_r'), (YM - 8.05, YM - 7.0, '_l')):
        ch = V.hull('house', [(13.6, y0, 7.6), (17.6, y0, 7.6), (13.6, y1, 7.6), (17.6, y1, 7.6),
                              (14.2, y0, 11.4), (17.0, y0, 11.4), (14.2, y1, 11.4), (17.0, y1, 11.4)], 'cheek' + s)
        add(ch)
        yo = y0 if s == '_r' else y1
        out_ = -1.0 if s == '_r' else 1.0
        add(hdv.cyl('steel', V.p(PIVOT[0], yo, PIVOT[2]), V.p(PIVOT[0], yo + out_ * 0.35, PIVOT[2]), 0.85 * sc, 'trunnion' + s, rnd=0.2))
    # the counterweight cap (house) and the mast
    add(deco(V, V.hull('house', [(2.0, 8.2, 8.4), (2.0, 12.8, 8.4), (6.2, 7.9, 8.2), (6.2, 13.1, 8.2),
                                 (2.0, 8.2, 13.6), (2.0, 12.8, 13.6), (6.2, 7.9, 14.0), (6.2, 13.1, 14.0)], 'cap'),
             joints_x=(4.2,), bolts=[(2.0, 9.0, 13.0), (2.0, 12.0, 13.0), (2.0, 9.0, 9.0), (2.0, 12.0, 9.0)]))
    add(V.rod('black', (6.4, 8.0, 13.6), (0.7, 8.0, 21.3), 0.75, 'mast'))
    add(hdv.cyl('steel', V.p(0.7, 8.0, 21.3), V.p(0.45, 8.0, 21.6), 0.45 * sc, 'mast_tip'))
    # recuperators below the barrel, the recoil sleeve, the barrel, the thermal sleeve, the muzzle brake
    a0, a1 = np.array([20.0, 10.5, 11.9]), np.array([47.0, 10.5, 13.7])     # the bore axis (TS's barrel rises ~4 deg)

    def ax(x):
        return a0 + (a1 - a0) * (x - a0[0]) / (a1[0] - a0[0])
    for y in (8.7, 12.3):
        p, q = ax(19.0), ax(28.0)
        add(hdv.cyl('steel', V.p(p[0], y, p[2] - 1.3), V.p(q[0], y, q[2] - 1.3), 0.5 * sc, 'recuperator%d' % int(y), rnd=0.2))
    p, q = ax(19.6), ax(28.5)
    add(deco(V, hdv.cyl('barrel', V.p(*p), V.p(*q), 1.75 * sc, 'recoil_sleeve', rnd=0.15)))
    add(hdv.cyl('dark', V.p(*ax(28.3)), V.p(*ax(29.0)), 1.9 * sc, 'sleeve_collar', rnd=0.1))
    add(hdv.cyl('barrel', V.p(*ax(28.5)), V.p(*ax(36.4)), 1.25 * sc, 'barrel', rnd=0.1))
    sl = hdv.cyl('sleeve', V.p(*ax(36.2)), V.p(*ax(42.2)), 1.55 * sc, 'thermal_sleeve', rnd=0.1)
    add(deco(V, sl, joints_x=(38.2, 40.2)))
    add(hdv.cyl('brake', V.p(*ax(42.0)), V.p(*ax(46.9)), 1.85 * sc, 'muzzle_brake', rnd=0.15))
    add(hdv.cyl('bore', V.p(*ax(46.85)), V.p(*ax(47.02)), 0.85 * sc, 'bore'))
    return out


def rot_about(R, c):
    c = np.asarray(c, float)
    return R, c - R @ c


BORE = np.array([27.0, 0.0, 1.8]) / np.linalg.norm([27.0, 0.0, 1.8])     # the bore's direction (index space)
CRADLE = ('cheek', 'trunnion')
MAST_FOOT = (6.4, 8.0, 13.6)       # what stays on the trunnions when the gun slides in its cradle


def slid(V, it, slide):
    """the gun's parts moved slide voxels along the bore (forward through the cradle), the cradle left in place."""
    if not slide or (it.name or '').startswith(CRADLE):
        return it
    d = V.p(*(np.array(PIVOT) + slide * BORE)) - V.p(*PIVOT)
    return hdv.moved_item(it, np.eye(3), d)


def gun_items(V, yaw=0.0, pitch=0.0, lift=0.0, slide=0.0):
    """the gun turned yaw degrees about the ring's centre (anticlockwise seen from above), pitched up pitch degrees about
    the trunnion and lifted lift voxels (the deploy); slide moves the gun forward through its cradle first (the
    deployed building's high-angle gun, so the breech clears the deck)."""
    items = [slid(V, it, slide) for it in gun_local(V)]
    pv = V.p(*PIVOT)
    a = np.deg2rad(pitch)
    Rp = np.array([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]])   # nose up
    if slide:
        # the deployed gun's mast is hinged at its foot: it stays at its driving lean as the gun comes up
        foot = V.p(*(np.array(MAST_FOOT) + slide * BORE))
        Rm, tm = rot_about(Rp.T, foot)
        items = [hdv.moved_item(it, Rm, tm) if (it.name or '').startswith('mast') else it for it in items]
    b = np.deg2rad(yaw)
    Ry = np.array([[np.cos(b), -np.sin(b), 0], [np.sin(b), np.cos(b), 0], [0, 0, 1]])
    rc_ = V.p(RING_C[0], RING_C[1], DECK)
    up = V.p(0, 0, lift) - V.p(0, 0, 0)
    out = []
    for it in items:
        R1, t1 = rot_about(Rp, pv)
        it = hdv.moved_item(it, R1, t1)
        R2, t2 = rot_about(Ry, rc_)
        it = hdv.moved_item(it, R2, t2 + up)
        out.append(it)
    return out


def gun_point(V, q, yaw=0.0, pitch=0.0, lift=0.0, slide=0.0):
    """an index-space point on the folded gun, moved as gun_items moves the gun (unit frame)."""
    q = np.asarray(q, float) + slide * BORE
    pv = V.p(*PIVOT)
    a = np.deg2rad(pitch)
    Rp = np.array([[np.cos(a), 0, -np.sin(a)], [0, 1, 0], [np.sin(a), 0, np.cos(a)]])
    b = np.deg2rad(yaw)
    Ry = np.array([[np.cos(b), -np.sin(b), 0], [np.sin(b), np.cos(b), 0], [0, 0, 1]])
    rc_ = V.p(RING_C[0], RING_C[1], DECK)
    p = Rp @ (V.p(*q) - pv) + pv
    return Ry @ (p - rc_) + rc_ + (V.p(0, 0, lift) - V.p(0, 0, 0))


# ------------------------------------------------------------------------------------------------ the deploy
# Four outriggers folded along the skirts (two a side) swing out and down onto spade feet (the brick model's legs);
# the turntable (TS's ART2TUR, house colour) rises out of the ring carrying the gun; the gun comes up to fire and the
# turntable turns it (TS's deployed gun).  t: 0 driving .. 1 deployed; LEGS, LIFT, RAISE the stages' ends.
LEGS, LIFT, RAISE = 0.4, 0.65, 1.0
LIFT_V, PITCH_DEG = 4.0, 15.0        # TS's ART2TUR: a pedestal 5 voxels tall lifting the gun clear
ARMS = [((8.6, -0.25, 4.6), (1.0, 0.0, 0.0), (-0.28, -0.66, -0.70), 6.4),
        ((33.4, -0.25, 4.6), (-1.0, 0.0, 0.0), (0.28, -0.66, -0.70), 6.4)]


def stage(t, a, b):
    return float(np.clip((t - a) / (b - a), 0, 1))


def ease(u):
    return u * u * (3 - 2 * u)


def slerp(d0, d1, u):
    d0 = np.asarray(d0, float) / np.linalg.norm(d0); d1 = np.asarray(d1, float) / np.linalg.norm(d1)
    om = np.arccos(np.clip(d0 @ d1, -1, 1))
    if om < 1e-6:
        return d0
    return (np.sin((1 - u) * om) * d0 + np.sin(u * om) * d1) / np.sin(om)


def outrigger_items(V, t):
    out = []
    u = ease(stage(t, 0.0, LEGS))
    for side in ('_r', '_l'):
        for k, (P, d0, d1, L) in enumerate(ARMS):
            if side == '_l':
                P = (P[0], YM - P[1], P[2]); d0 = (d0[0], -d0[1], d0[2]); d1 = (d1[0], -d1[1], d1[2])
            d = slerp(d0, d1, u)
            T = tuple(np.asarray(P) + L * d)
            nm = 'outrigger%d%s' % (k, side)
            out.append(hdv.cyl('dark', V.p(P[0], P[1] - (0.6 if side == '_l' else -0.6) * 0, P[2]),
                               V.p(P[0], P[1] + (-0.7 if side == '_r' else 0.7), P[2]), 1.0 * V.sc[0], nm + '_hinge', rnd=0.2))
            out.append(deco(V, V.seg('body', P, T, 1.4, 1.2, nm + '_arm', ch=0.2), joints_x=()))
            q = tuple(np.asarray(P) + 0.55 * L * d + np.array([0, 0, 0.75]))
            out.append(V.rod('steel', (P[0], P[1], P[2] + 0.9), q, 0.28, nm + '_ram'))
            # the spade: flat on the ground when down, along the arm when folded
            out.append(hdv.cyl('dark', V.p(T[0], T[1], T[2] - 0.35 * u), V.p(T[0], T[1], T[2] + 0.15 + 0.2 * (1 - u)), 1.4 * V.sc[0],
                               nm + '_foot', rnd=0.2))
    return out


def turntable_items(V, lift):
    """TS's ART2TUR: a house-colour pedestal rising out of the ring, a dark bearing ring at its top."""
    if lift <= 0.02:
        return []
    z0 = DECK + 0.4
    c, top = V.p(RING_C[0], RING_C[1], z0), V.p(RING_C[0], RING_C[1], z0 + lift)
    out = [deco(V, hdv.cyl('house', c, top, 2.9 * V.sc[0], 'turntable', rnd=0.15), joints_z=(z0 + lift * 0.5,))]
    if lift > 0.5:
        out.append(hdv.cyl('dark', V.p(RING_C[0], RING_C[1], z0 + lift - 0.45), V.p(RING_C[0], RING_C[1], z0 + lift + 0.05),
                           3.15 * V.sc[0], 'bearing', rnd=0.1))
    return out


def deployed_items(V, t, yaw=0.0):
    lift = LIFT_V * ease(stage(t, LEGS, LIFT))
    pitch = PITCH_DEG * ease(stage(t, LIFT, RAISE))
    return hull_items(V) + outrigger_items(V, t) + turntable_items(V, lift) + gun_items(V, yaw, pitch, lift)


def build(cfg, unit, t=0.0, yaw=0.0):
    V = hdv.VoxelFrame(cfg, unit, 0)
    M = hdv.Model(mats())
    for it in (hull_items(V) + outrigger_items(V, 0.0) + gun_items(V) if t <= 0 else deployed_items(V, t, yaw)):
        M.add(it)
    return M
