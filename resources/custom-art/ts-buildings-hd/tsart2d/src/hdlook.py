"""hdlook.py - the reference look's surface detail for the HD unit models (the GDI units' and the Tick Tank's
standard): panel joints, bolts, louvres and perforations as patterns fixed on a part, off-road tyres, dished rims,
dark tinted glass; deco() places them from index-space positions.  First written for the Attack Buggy v3.2."""
import numpy as np
import hdv


# ------------------------------------------------------------------------------------------------ patterns
def detail(r, m, it):
    """panel joints (dark lines with a lit edge beside them), bolts (a light head in a dark ring) and louvres (dark
    slats), all fixed on the part (its own frame).  it.extra: joints [(axis, at)], bolts [(u, v, w)], bolt_r,
    louvres [(axis, period, duty, (u0, u1, v0, v1, w0, w1))]."""
    u, v, w = r.lu[m], r.lv[m], r.lw[m]
    q = (u, v, w)
    k = np.ones(m.sum(), np.float32)
    jw = it.extra.get('jw', 0.07)
    for ax, a in it.extra.get('joints', ()):
        d = q[ax] - a
        k[np.abs(d) < jw] *= 0.5
        k[(d >= jw) & (d < 2.6 * jw)] *= 1.12
    br = it.extra.get('bolt_r', 0.2)
    for b in it.extra.get('bolts', ()):
        dd = np.sqrt((u - b[0]) ** 2 + (v - b[1]) ** 2 + (w - b[2]) ** 2)
        k[dd < br] *= 1.3
        k[(dd >= br) & (dd < br * 1.7)] *= 0.62
    for ax, per, duty, bx in it.extra.get('louvres', ()):
        inside = (u > bx[0]) & (u < bx[1]) & (v > bx[2]) & (v < bx[3]) & (w > bx[4]) & (w < bx[5])
        ph = hdv.phase(q[ax], per)
        k[inside & (ph < per * duty * 0.5)] *= 0.38
        k[inside & (ph >= per * duty * 0.5) & (ph < per * duty * 0.5 + 0.08)] *= 1.15
    for ax, per, rad, bx in it.extra.get('holes', ()):          # perforations: rows of dark dots
        inside = (u > bx[0]) & (u < bx[1])
        a = np.arctan2(w, v) * (it.h[1] if it.kind == 'cyl' else 1.0)
        du = hdv.phase(u, per); da = hdv.phase(a, per)
        k[inside & (du * du + da * da < rad * rad)] *= 0.3
    return k


def tyre(r, m, it):
    """chunky off-road blocks: grooves across the tread in two staggered rows, a channel down the middle, and the
    sidewalls a little lighter near the rim."""
    rad = np.hypot(r.lv[m], r.lw[m]); R0 = it.h[1]; half = it.h[0]
    ang = np.arctan2(r.lw[m], r.lv[m]); along = r.lu[m]
    run = rad > 0.86 * R0
    f = np.ones(m.sum(), np.float32)
    row = (along > 0).astype(float) * 0.5
    blk = hdv.phase(ang * 22 / (2 * np.pi) + row, 1.0) < 0.2
    f[run & blk & (np.abs(along) < half * 0.92)] = 0.55
    f[run & (np.abs(along) < half * 0.07)] = 0.6
    f[~run & (np.abs(rad - 0.72 * R0) < 0.1)] *= 0.78
    f[~run & (rad < 0.68 * R0)] *= 1.15
    return f


def rim(r, m, it):
    rad = np.hypot(r.lv[m], r.lw[m]) / max(it.h[1], 1e-6)
    f = np.ones(m.sum(), np.float32)
    f[np.abs(rad - 0.86) < 0.07] = 0.6
    f[rad > 0.94] = 0.75
    f[rad < 0.3] = 0.85
    return f


def glass(r, m, it):
    """dark tinted glass with the sky in it: lighter on the faces turned up, a soft diagonal streak."""
    nz = np.clip(r.nz[m], 0, 1)
    base = np.array([18, 24, 34], np.float32)
    sky = np.array([58, 68, 82], np.float32)
    t = (0.12 + 0.38 * nz ** 2)[:, None]
    c = base[None, :] * (1 - t) + sky[None, :] * t
    s = hdv.phase(r.lu[m] * 0.55 + r.lw[m] * 1.2 + r.lv[m] * 0.25, 4.2)
    c = c * (1 + 0.15 * (s < 0.5)[:, None])
    return c


# ------------------------------------------------------------------------------------------------ helpers
def loc(V, it, i, j, k):
    """an index-space point in the part's own frame (for its joints, bolts and louvres)."""
    return (V.p(i, j, k) - it.c) @ it.R


def deco(V, it, joints_x=(), joints_y=(), joints_z=(), bolts=(), louvres=(), holes=(), bolt_r=0.2, jw=0.07):
    """joints at index-space planes, bolts at index points, louvres [(axis, period, duty, (i0, i1, j0, j1, k0, k1))]
    in index space."""
    J = []
    for ax, vals in ((0, joints_x), (1, joints_y), (2, joints_z)):
        for a in vals:
            p = loc(V, it, *(a if ax == 0 else 0, a if ax == 1 else 0, a if ax == 2 else 0))
            J.append((ax, float(p[ax])))
    B = [tuple(loc(V, it, *b)) for b in bolts]
    L = []
    for ax, per, duty, (i0, i1, j0, j1, k0, k1) in louvres:
        a, b = loc(V, it, i0, j0, k0), loc(V, it, i1, j1, k1)
        lo, hi = np.minimum(a, b), np.maximum(a, b)
        L.append((ax, per, duty, (lo[0], hi[0], lo[1], hi[1], lo[2], hi[2])))
    H = []
    for ax, per, rad, (i0, i1) in holes:
        a, b = loc(V, it, i0, 0, 0)[0], loc(V, it, i1, 0, 0)[0]
        H.append((ax, per, rad, (min(a, b), max(a, b))))
    it.extra.update(joints=J, bolts=B, louvres=L, holes=H, bolt_r=bolt_r, jw=jw)
    return it


