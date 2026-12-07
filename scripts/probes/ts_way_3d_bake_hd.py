"""Bakes the Harvester's sprite look onto its TFM1 as a TFM2, through its heightfield renderer (docs/units-drawn-live.md).

Usage: ts_way_3d_bake_hd.py <tsproc src dir> <unit's TFM1> <px per cell> <out dir> [--density=<texels per art px>]

The TFM1's surface is fitted box to box onto the art's model at mod frame 24 (east, the TFM's heading 0), and each
texel is evaluated there by the renderer's own scene, sky occlusion and materials. The TFM2 is re-origined on the
art's pivot at <px per cell>, so its live centre is the art's. Part 0 is HARV (frame 24), part 1 HORV (56).
"""
import os
import struct
import sys
import types

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from scipy.sparse import coo_matrix  # noqa: E402
from scipy.sparse.csgraph import connected_components  # noqa: E402
from ts_way_3d_bake import PAD, D, atlas, pack, rasterise, read_tfm1, rgba, write_tfm2  # noqa: E402

INSIDE = 0.75  # world units: how far in from a texel its solid is probed for its component


def read_normals(path):
    """Each TFM1 part's per-vertex normals, in file order."""
    data = open(path, "rb").read()
    parts, crops = struct.unpack_from("<II", data, 4)
    at = 12 + 8 * crops
    out = []
    for _ in range(parts):
        (count,) = struct.unpack_from("<I", data, at + 28)
        at += 32
        out.append(np.frombuffer(data, np.float32, count * 7, at).reshape(count, 7)[:, 3:6].copy())
        at += 28 * count
    return out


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


def bake_part(R, name, unloading, V, Nv, ppc, density):
    hd, HM = R.hd, R.HM
    mk = dict(frame=24, unloading=unloading, s=R.HV.S, pos=(0.0, 0.0))
    lo, hi = art_box(R, mk)
    k = (V.max(0) - V.min(0)) / (hi - lo)
    alo, ahi = D @ lo * k, D @ hi * k
    b = (V.min(0) + V.max(0)) / 2 - (np.minimum(alo, ahi) + np.maximum(alo, ahi)) / 2
    print(f"{name}: TFM1 per axis is {np.round(k * ppc, 4).tolist()} of the art at {ppc:g} px a cell")
    tris = V.reshape(-1, 3, 3)
    fn = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    fn /= np.linalg.norm(fn, axis=1, keepdims=True) + 1e-12
    lay = unwrap(tris, fn, density / k.mean(), 1024)
    p_art = ((lay["P"] - b) / k) @ D.T
    n_art = lay["N"] @ D.T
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
    verts = (lay["verts"] - b) / k / ppc
    vz = verts[..., 2] * ppc
    s = 1.0 / ppc
    artz = 12.0 * (0.125 + 0.875 * np.clip(vz, 0, None) / 40.0)
    view = r.view
    W = hd.W
    look = [*(D @ view.L), W.AMBIENT, *(D @ view.Ls), W.SKY, W.DIFFUSE, keep, 0.0, 20.0,
            0.8 * s, 1.5 * s, int(0.9 * hd.SS), 0.8]
    flat = atlas(lay, np.zeros(lay["mask"].sum(), np.float32))
    textures = [rgba(atlas(lay, alb), flat + 127.5),
                rgba(atlas(lay, emit), flat),
                rgba((atlas(lay, N) + 1) * 127.5, atlas(lay, occ) * 255)]
    print(f"{name} ({'HORV' if unloading else 'HARV'}): {lay['width']}x{lay['height']} texels, {lay['mask'].sum()} used, "
          f"{len(tris)} triangles, {lost} texels found no solid; ring {look[14]}; live centre at {ppc:g} px a cell: "
          f"{view.ox:.3f}, {view.oy:.3f}")
    fn2 = np.cross(verts[:, 1] - verts[:, 0], verts[:, 2] - verts[:, 0])
    fn2 /= np.linalg.norm(fn2, axis=1, keepdims=True) + 1e-12
    return (name, np.zeros(3), verts, fn2, lay["uvs"], artz, textures, look)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    density = next((float(a.split("=", 1)[1]) for a in sys.argv[1:] if a.startswith("--density=")), 3.0)
    src, tfm1, ppc, out = args[:4]
    sys.path.insert(0, src)
    import harvrender
    import harv
    import harvmat
    import hd
    R = types.SimpleNamespace(hd=hd, HV=harv, HM=harvmat, view=harvrender.view, BOUNDS=harvrender.BOUNDS)
    crop_bytes, crops, old = read_tfm1(tfm1)
    normals = read_normals(tfm1)
    parts = []
    for i, ((name, pivot, V), Nv) in enumerate(zip(old, normals)):
        parts.append(bake_part(R, name, i == 1, V, Nv, float(ppc), density))
    os.makedirs(out, exist_ok=True)
    unit = os.path.splitext(os.path.basename(tfm1))[0]
    write_tfm2(os.path.join(out, unit + ".tfm2"), crop_bytes, crops, parts)
    print("wrote", os.path.join(out, unit + ".tfm2"))


if __name__ == "__main__":
    main()
