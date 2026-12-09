"""mstl5hd.py - the deployed Mobile Stealth Generator v5 (TS [MSTL]): the HD vehicle (sgen3hd.py) as it is, with a
minimal deploy in the Artillery's manner (Luke, 11 Oct: "a minimal change from the vehicle"; "go more for the artillery
look, deploy some stability legs, keep the circular ball the same as the unit but now it lights up and pulses (like og).
Solar panels come out to show its power source"):

  legs     four stability legs (two a side, the Artillery's outriggers) telescoping out of the body between the wheels
           and swinging down onto spade feet beyond the tyres

  panels   TS's 2 x 2 solar panels (Luke): the vehicle carries them flat on its middle segments' roofs (over the 2 x 2
           house stripes); the deploy lifts them on posts and tilts them up to face the vehicle's right (the camera)
  ball     the unit's ball unchanged (its house panels, seams, grey band, bolts); its house panels light up from within
           and pulse over the idle loop (MSTL_A's 10 frames)
  t        0 the vehicle (the unit v3.3: sgen3hd.py with the panels flat on the roof) .. 1 deployed; idle 0-9 the
           glow's pulse
"""
import numpy as np
import hdv
import sgen3hd
import mstlhd as MH

YC = 12.0
SEGS = [((23.2, 28.8), 'a'), ((31.2, 37.0), 'b')]        # the stripes' x spans (seg_a, seg_b)
PANEL_Y = [(6.9, 11.5, 'r'), (12.5, 17.1, 'l')]          # each panel's span across
PANEL_TH = 0.45
TILT = 50.0
LIFT = 2.4                                                 # the panels rise this far before they tilt
ENERGY = (150, 255, 210)                                  # the light in the ball's joints
LEGS = [(20.0, 6.0), (38.5, 5.3)]                         # (x, hinge z) of each pair, inside the body
LEG_IN = 4.5                                               # the hinges' distance either side of the centre line
LEG_L = 12.6                   # the fairing: centre x y z, radii


def stage(t, a, b):
    return float(np.clip((t - a) / (b - a), 0.0, 1.0))


def ease(u):
    return u * u * (3 - 2 * u)


def pose(t):
    return dict(legs=ease(stage(t, 0.0, 0.4)), rise=ease(stage(t, 0.3, 0.55)), tilt=ease(stage(t, 0.5, 0.75)),
                glow=ease(stage(t, 0.7, 1.0)))


def pulse(idle):
    """the glow's strength over the idle loop: a smooth pulse, once round in N_IDLE frames."""
    return 0.6 + 0.4 * np.cos(2 * np.pi * idle / MH.N_IDLE)


def mats(glow):
    mt = sgen3hd.mats()

    # the ball as the unit's (its house panels, seams, grey band and bolts unchanged), its house panels lit from
    # within: green light added over them (R = B = 0, so the house remap still holds), pulsing with glow
    mt['ball_lit'] = dict(house=True, spec=0.3, power=22, pattern=sgen3hd.segs,
                          emit_rgb=(0.0, 105.0 * glow, 0.0) if glow > 0.005 else None, emit_pattern_pow=4.0)
    mt['cell'] = dict(house=True, spec=0.45, power=34,
                      pattern=lambda r, m, it: np.where((hdv.phase(r.lu[m], 1.25) < 0.09) | (hdv.phase(r.lv[m], 1.25) < 0.09), 0.62, 1.0).astype(np.float32))
    return mt


def leg_items(V, u):
    """the stability legs: each telescopes out of the body from a hinge inside it, swinging from level to its
    working angle, a ram under it, a spade foot on the ground beyond the tyres."""
    if u < 0.01:
        return []
    out = []
    for k, (x, zh) in enumerate(LEGS):
        for s, sg in (('_r', -1.0), ('_l', 1.0)):
            P = np.array([x, YC + sg * LEG_IN, zh])
            down = zh / LEG_L                                    # lands its foot on the ground
            d1 = np.array([0.0, sg * np.sqrt(1 - down ** 2), -down])
            d0 = np.array([0.0, sg, 0.0])
            d = MH.ease(u) * d1 + (1 - MH.ease(u)) * d0
            d = d / np.linalg.norm(d)
            L = 2.0 + (LEG_L - 2.0) * u
            T = P + L * d
            nm = 'leg%d%s' % (k, s)
            out.append(V.seg('mid', tuple(P), tuple(T), 1.6, 1.3, nm + '_arm', ch=0.25))
            out.append(V.seg('dark', tuple(P), tuple(P + 0.55 * L * d), 1.95, 1.65, nm + '_sleeve', ch=0.25))
            if u > 0.3:
                q = P + 0.62 * L * d + np.array([0, 0, 0.7])
                out.append(V.rod('steel', (P[0], P[1] + sg * 0.6, P[2] + 1.4), tuple(q), 0.32, nm + '_ram'))
            out.append(hdv.cyl('dark', V.p(T[0], T[1], max(T[2] - 0.35, -0.02)), V.p(T[0], T[1], T[2] + 0.45), 1.6 * V.sc[0], nm + '_foot', rnd=0.2))
            out.append(V.slab('house', T[0] - 0.9, T[0] + 0.9, T[1] - 0.25, T[1] + 0.25, T[2] + 0.45, T[2] + 0.75, ch=0.05, name=nm + '_foot_cap'))
    return out


def panel_items(V, rise, tilt):
    """the four panels: stowed flat on the segments' roofs (the vehicle carries them there), risen LIFT on posts,
    tilted TILT degrees about their right-hand edges, so all four face the vehicle's right (the camera's side when it
    deploys facing east)."""
    out = []
    a = np.deg2rad(TILT * tilt)
    z0 = 10.35 + LIFT * rise
    for (xa, xb), s in SEGS:
        for y0, y1, side in PANEL_Y:
            nm = 'panel_%s_%s' % (s, side)
            W = y1 - y0

            def P(u, w, n):          # u across the panel from its right edge, w along it (x), n out of its face
                return (w, y0 + u * np.cos(a) - n * np.sin(a), z0 + u * np.sin(a) + n * np.cos(a))
            cell = [P(u, w, n) for u in (0.0, W) for w in (xa, xb) for n in (0.0, PANEL_TH)]
            out.append(V.hull('cell', cell, nm, rnd=0.05))
            frame = [P(u, w, n) for u in (-0.2, W + 0.2) for w in (xa - 0.15, xb + 0.15) for n in (-0.35, 0.02)]
            out.append(V.hull('dark', frame, nm + '_frame', rnd=0.1))
            if rise > 0.02:
                c = P(W * 0.5, (xa + xb) / 2, -0.3)
                out.append(V.rod('dark', ((xa + xb) / 2, (y0 + y1) / 2, 8.6), c, 0.42, nm + '_post'))
    return out


def build(cfg, unit, t=0.0, idle=0):
    M0 = sgen3hd.build(cfg, unit)
    V = hdv.VoxelFrame(cfg, unit, 0)
    if t <= 1e-6:
        # the vehicle: the unit with its solar panels lying flat on the middle segments' roofs (Luke, 12 Oct)
        M = hdv.Model(mats(0.0))
        for it in M0.items + panel_items(V, 0.0, 0.0):
            M.add(it)
        return M
    P = pose(t)
    glow = P['glow'] * pulse(idle)
    M = hdv.Model(mats(glow))
    for it in M0.items:
        if it.name == 'ball':
            it = hdv.Item(it.part, 'ball_lit', it.R, it.c, it.h, it.kind, it.name, it.rnd, dict(it.extra))
        M.add(it)
    for it in leg_items(V, P['legs']) + panel_items(V, P['rise'], P['tilt']):
        M.add(it)
    return M
