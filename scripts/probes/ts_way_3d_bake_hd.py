"""Bakes the Harvester as a TFM2 from its heightfield renderer's own model (docs/units-drawn-live.md).

Usage: ts_way_3d_bake_hd.py <tsproc src dir> <unit's TFM1> <px per cell> <out dir> [--density=<texels per art px>]
       [--step=<art px between mesh samples>]

The mesh is the art's heightfield and slabs at mod frame 24 (east, the TFM's heading 0), sampled every --step, and
each texel is evaluated by the renderer's own scene, sky occlusion and materials. The TFM2 is origined on the art's
pivot at <px per cell>, so its live centre is the art's. The TFM1 gives only the part names and crops. Part 0 is HARV
(frame 24), part 1 HORV (56).
"""
import os
import sys
import types

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scipy.sparse import coo_matrix  # noqa: E402
from scipy.sparse.csgraph import connected_components  # noqa: E402
from ts_way_3d_bake import PAD, D, atlas, pack, rasterise, read_tfm1, rgba, write_tfm2  # noqa: E402

INSIDE = 0.75  # world units: how far in from a texel its solid is probed for its component


def grid_tris(valid, Z, nx, pick):
    """Two triangles a grid cell, split on the diagonal `pick` chooses; those `valid` keeps, as vertex ids."""
    j, i = np.mgrid[0:valid.shape[0] - 1, 0:valid.shape[1] - 1]
    a, b = j * nx + i, j * nx + i + 1
    c, d = (j + 1) * nx + i + 1, (j + 1) * nx + i
    z = Z.ravel()
    main = np.abs(z[a] - z[c]) <= np.abs(z[b] - z[d])
    t1 = np.where(main[..., None], np.stack([a, b, c], -1), np.stack([a, b, d], -1)).reshape(-1, 3)
    t2 = np.where(main[..., None], np.stack([a, c, d], -1), np.stack([b, c, d], -1)).reshape(-1, 3)
    t = np.concatenate([t1, t2])
    return t[pick(valid.ravel()[t])]


def outward(tris, want):
    """Triangles re-wound so their normals point along `want` (per triangle)."""
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    flip = (n * want).sum(1) < 0
    tris[flip] = tris[flip][:, [0, 2, 1]]
    return tris


def art_mesh(scene, lo, hi, step):
    """The art's heightfield and slabs at `step` world units as outward-wound triangles, in world units."""
    xs = np.arange(lo[0] - step, hi[0] + 2 * step, step, dtype=np.float32)
    ys = np.arange(lo[1] - step, hi[1] + 2 * step, step, dtype=np.float32)
    X, Y = np.meshgrid(xs, ys)
    nx = len(xs)
    sc = scene(X, Y)
    xy = np.stack([X.ravel(), Y.ravel()], -1)
    out = []
    H = sc.H
    t = grid_tris(H > 0.5, H, nx, lambda v: v.any(1))
    P = np.concatenate([xy, H.ravel()[:, None]], 1)[t]
    out.append(outward(P, np.array([0, 0, 1.0])))
    for s in sc.slabs:
        ok = s.top >= 0
        if not ok.any():
            continue
        t = grid_tris(ok, s.top, nx, lambda v: v.all(1))
        top = np.concatenate([xy, s.top.ravel()[:, None]], 1)
        bot = np.concatenate([xy, s.bot.ravel()[:, None]], 1)
        out.append(outward(top[t], np.array([0, 0, 1.0])))
        out.append(outward(bot[t], np.array([0, 0, -1.0])))
        e = np.concatenate([t[:, [0, 1, 2]], t[:, [1, 2, 0]], t[:, [2, 0, 1]]])
        key = np.sort(e[:, :2], 1)
        _, inv, cnt = np.unique(key, axis=0, return_inverse=True, return_counts=True)
        rim = e[cnt[inv.ravel()] == 1]
        p, q, r = rim[:, 0], rim[:, 1], rim[:, 2]
        mid = (xy[p] + xy[q]) / 2
        away = np.concatenate([mid - xy[r], np.zeros((len(rim), 1))], 1)
        w1 = np.stack([top[p], top[q], bot[q]], 1)
        w2 = np.stack([top[p], bot[q], bot[p]], 1)
        out.append(outward(w1, away))
        out.append(outward(w2, away))
    tris = np.concatenate(out).astype(np.float32)
    n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    area = np.linalg.norm(n, axis=1)
    keep = area > 1e-6
    return tris[keep], (n[keep] / area[keep, None]).astype(np.float32)


def surface_charts(tris, normals, density):
    """Triangles grouped by the box face they look towards, then split into edge-connected surfaces laid out flat."""
    axis = np.argmax(np.abs(normals), 1)
    sign = np.sign(normals[np.arange(len(normals)), axis])
    out = []
    for a in range(3):
        for s in (-1, 1):
            m = np.nonzero((axis == a) & (sign == s))[0]
            if not len(m):
                continue
            T = tris[m]
            vid = np.unique(np.round(T.reshape(-1, 3), 4), axis=0, return_inverse=True)[1].reshape(-1, 3)
            edges = np.sort(np.concatenate([vid[:, [0, 1]], vid[:, [1, 2]], vid[:, [2, 0]]]), 1)
            eid = np.unique(edges, axis=0, return_inverse=True)[1].ravel()
            owner = np.tile(np.arange(len(T)), 3)
            g = coo_matrix((np.ones(len(owner)), (owner, eid)), (len(T), eid.max() + 1)).tocsr()
            label = connected_components(g @ g.T, directed=False)[1]
            u, v = [k for k in range(3) if k != a]
            for c in range(label.max() + 1):
                q = label == c
                uv = T[q][..., [u, v]] * density
                uv = uv - uv.reshape(-1, 2).min(0) + PAD
                out.append(dict(tris=T[q], normals=normals[m][q], uv=uv,
                                size=np.ceil(uv.reshape(-1, 2).max(0) + PAD).astype(int)))
    return out


def unwrap(tris, normals, density, width):
    """One part's triangles laid out in one atlas: per used texel its point and face normal; the triangles' UVs."""
    chs = surface_charts(tris, normals, density)
    corners, height = pack([c["size"] for c in chs], width)
    height = int(np.ceil(height / 4.0) * 4)
    P = np.zeros((height, width, 3), np.float32)
    N = np.zeros((height, width, 3), np.float32)
    used = np.zeros((height, width), bool)
    verts, uvs, nrm = [], [], []
    for ch, (cx, cy) in zip(chs, corners):
        p, n, at = rasterise(ch["uv"], ch["tris"], ch["normals"], ch["size"])
        h, w = at.shape
        m = at >= 0
        sub = (slice(cy, cy + h), slice(cx, cx + w))
        P[sub][m], N[sub][m] = p[m], n[m]
        used[sub] |= m
        verts.append(ch["tris"])
        nrm.append(ch["normals"])
        uvs.append((ch["uv"] + np.array([cx, cy])) / np.array([width, height]))
    return dict(width=width, height=height, mask=used, P=P[used], N=N[used],
                verts=np.concatenate(verts), normals=np.concatenate(nrm), uvs=np.concatenate(uvs))


def art_box(R, mk):
    """The art's model at `mk` as world-space bounds: (min xyz, max xyz)."""
    g = np.arange(-170, 170, 0.5, dtype=np.float32)
    X, Y = np.meshgrid(g, g)
    sc = R.HV.merge_slabs(R.HV.scene(X, Y, **mk))
    solid = sc.H > 0.5
    top = sc.H.copy()
    for s in sc.slabs:
        valid = s.top >= 0
        solid |= valid
        top = np.where(valid, np.maximum(top, s.top), top)
    return (np.array([X[solid].min(), Y[solid].min(), 0.0]),
            np.array([X[solid].max() + 0.5, Y[solid].max() + 0.5, top[solid].max()]))


def heights(R, mk, x, y):
    return R.HV.merge_slabs(R.HV.scene(x[None], y[None], **mk))


def texel_render(R, mk, p, n):
    """An hd.Render whose 'pixels' are the texels at world points p with outward normals n."""
    hd = R.hd
    r = object.__new__(hd.Render)
    r.view = R.view(hd.SS)
    r.model = lambda X, Y, **k: R.HV.merge_slabs(R.HV.scene(X, Y, **k))
    r.mk, r.bounds = mk, R.BOUNDS
    x, y, z = [p[:, i].astype(np.float32) for i in range(3)]
    count = len(x)
    r.x, r.y, r.z = x, y, z
    r.scene = heights(R, mk, x, y)
    r.rows, r.cols = np.zeros(count, int), np.arange(count)
    r.hitmask = np.ones(count, bool)
    q = p - INSIDE * n
    inner = heights(R, mk, q[:, 0].astype(np.float32), q[:, 1].astype(np.float32))
    comp = np.full(count, -1, np.int32)
    surface = np.zeros(count, np.int8)
    ground = q[:, 2] <= inner.H[0] + 0.5
    comp[ground] = inner.C[0][ground]
    for s in inner.slabs:
        inside = (comp < 0) & (s.top[0] >= 0) & (q[:, 2] >= s.bot[0] - 0.5) & (q[:, 2] <= s.top[0] + 0.5)
        comp[inside] = s.comp[0][inside]
        surface[inside] = np.where(n[inside, 2] > 0.5, 1, np.where(n[inside, 2] < -0.5, 2, 3))
    lost = comp < 0
    comp[lost] = r.scene.C[0][lost]
    e = 0.5
    hx = (heights(R, mk, x + e, y).H[0] - heights(R, mk, x - e, y).H[0]) / (2 * e)
    hy = (heights(R, mk, x, y + e).H[0] - heights(R, mk, x, y - e).H[0]) / (2 * e)
    g = np.stack([-hx, -hy, np.ones_like(hx)], -1)
    g /= np.linalg.norm(g, axis=1, keepdims=True)
    use = ground & (n[:, 2] > 0.3)
    nn = np.where(use[:, None], g, n).astype(np.float32)
    r.nx, r.ny, r.nz = nn[:, 0], nn[:, 1], nn[:, 2]
    r.comp, r.surface = comp, surface
    return r, lost.sum()


def bake_part(R, name, unloading, ppc, density, step):
    hd, HM = R.hd, R.HM
    mk = dict(frame=24, unloading=unloading, s=R.HV.S, pos=(0.0, 0.0))
    lo, hi = art_box(R, mk)
    tris, fn = art_mesh(lambda X, Y: R.HV.scene(X, Y, **mk), lo, hi, step)
    lay = unwrap(tris, fn, density, 1024)
    p_art, n_art = lay["P"], lay["N"]
    r, lost = texel_render(R, mk, p_art, n_art)
    occ = r.sky_occlusion()
    keep = HM.FILL
    HM.FILL = 0.0
    try:
        alb, (bx, by, bz), emit = HM.materials(r, occ=occ)
    finally:
        HM.FILL = keep
    N = np.stack([r.nx + bx, r.ny + by, r.nz + bz], -1)
    N = (N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9)) @ D.T
    # D mirrors y, so each triangle is re-wound to stay outward.
    verts = (lay["verts"] @ D.T / ppc)[:, [0, 2, 1]]
    uvs = lay["uvs"][:, [0, 2, 1]]
    s = 1.0 / ppc
    artz = 12.0 * (0.125 + 0.875 * np.clip(verts[..., 2] * ppc, 0, None) / 40.0)
    view = r.view
    W = hd.W
    look = [*(D @ view.L), W.AMBIENT, *(D @ view.Ls), W.SKY, W.DIFFUSE, keep, 0.0, 20.0,
            0.8 * s, 1.5 * s, int(0.9 * hd.SS), 0.8]
    flat = atlas(lay, np.zeros(lay["mask"].sum(), np.float32))
    textures = [rgba(atlas(lay, alb), flat + 127.5),
                rgba(atlas(lay, emit), flat),
                rgba((atlas(lay, N) + 1) * 127.5, atlas(lay, occ) * 255)]
    print(f"{name} ({'HORV' if unloading else 'HARV'}): {lay['width']}x{lay['height']} texels, {lay['mask'].sum()} used, "
          f"{len(verts)} triangles, {lost} texels found no solid; ring {look[14]}; live centre at {ppc:g} px a cell: "
          f"{view.ox:.3f}, {view.oy:.3f}")
    fn2 = np.cross(verts[:, 1] - verts[:, 0], verts[:, 2] - verts[:, 0])
    fn2 /= np.linalg.norm(fn2, axis=1, keepdims=True) + 1e-12
    return (name, np.zeros(3), verts, fn2, uvs, artz, textures, look)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    opt = dict(a[2:].split("=", 1) for a in sys.argv[1:] if a.startswith("--"))
    density, step = float(opt.get("density", 3.0)), float(opt.get("step", 1.0))
    src, tfm1, ppc, out = args[:4]
    sys.path.insert(0, src)
    import harvrender
    import harv
    import harvmat
    import hd
    R = types.SimpleNamespace(hd=hd, HV=harv, HM=harvmat, view=harvrender.view, BOUNDS=harvrender.BOUNDS)
    crop_bytes, crops, old = read_tfm1(tfm1)
    parts = [bake_part(R, name, i == 1, float(ppc), density, step) for i, (name, _, _) in enumerate(old)]
    os.makedirs(out, exist_ok=True)
    unit = os.path.splitext(os.path.basename(tfm1))[0]
    write_tfm2(os.path.join(out, unit + ".tfm2"), crop_bytes, crops, parts)
    print("wrote", os.path.join(out, unit + ".tfm2"))


if __name__ == "__main__":
    main()
