"""Draws a baked unit the way the game's shader is to, in the art's camera, beside the art's own frame (docs/units-drawn-live.md).

Usage: ts_way_3d_bake_view.py <unit src dir> <handoff dir> <bake dir> <out dir> <mod frames, e.g. 0,8,24,40>

Both sides leave out the ground shadow. Each frame writes art | baked | difference x4, and prints the mean and 95th
percentile colour difference over the pixels both cover, and how well their silhouettes overlap.
"""
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ts_way_3d_bake import fill_term, load  # noqa: E402

SS = 4


def atlas(b, key):
    """One baked channel as an image, its empty texels filled from the nearest baked one so filtering never reads them."""
    m = b["mask"]
    v = b[key]
    a = np.zeros(m.shape + v.shape[1:], np.float32)
    a[m] = v
    _, (iy, ix) = ndimage.distance_transform_edt(~m, return_indices=True)
    return a[iy, ix]


def bilinear(a, u, v):
    H, W = a.shape[:2]
    x = np.clip(u * W - 0.5, 0, W - 1)
    y = np.clip(v * H - 0.5, 0, H - 1)
    x0, y0 = np.floor(x).astype(int), np.floor(y).astype(int)
    x1, y1 = np.minimum(x0 + 1, W - 1), np.minimum(y0 + 1, H - 1)
    fx, fy = x - x0, y - y0
    if a.ndim == 3:
        fx, fy = fx[:, None], fy[:, None]
    return (a[y0, x0] * (1 - fx) * (1 - fy) + a[y0, x1] * fx * (1 - fy) +
            a[y1, x0] * (1 - fx) * fy + a[y1, x1] * fx * fy)


def nearest(a, u, v):
    H, W = a.shape[:2]
    return a[np.clip((v * H).astype(int), 0, H - 1), np.clip((u * W).astype(int), 0, W - 1)]


def raster(cam, verts, uvs, Mx, size):
    """Per supersample of the canvas: the nearest triangle's UV and world point (NaN where nothing is drawn)."""
    W, H = size[0] * SS, size[1] * SS
    V = verts @ Mx.T
    sx, sy = cam.project(V)
    sx, sy = sx * SS, sy * SS
    depth = V @ cam.D
    zbuf = np.full((H, W), np.inf)
    out_uv = np.zeros((H, W, 2))
    out_p = np.zeros((H, W, 3))
    for t in range(len(V)):
        ax, bx, cx = sx[t]
        ay, by, cy = sy[t]
        d = (by - cy) * (ax - cx) + (cx - bx) * (ay - cy)
        if abs(d) < 1e-9:
            continue
        x0, x1 = max(int(np.floor(min(ax, bx, cx))), 0), min(int(np.ceil(max(ax, bx, cx))), W - 1)
        y0, y1 = max(int(np.floor(min(ay, by, cy))), 0), min(int(np.ceil(max(ay, by, cy))), H - 1)
        if x1 < x0 or y1 < y0:
            continue
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        l1 = ((by - cy) * (xs - cx) + (cx - bx) * (ys - cy)) / d
        l2 = ((cy - ay) * (xs - cx) + (ax - cx) * (ys - cy)) / d
        l3 = 1 - l1 - l2
        inside = (l1 >= 0) & (l2 >= 0) & (l3 >= 0)
        if not inside.any():
            continue
        z = l1 * depth[t, 0] + l2 * depth[t, 1] + l3 * depth[t, 2]
        sub = (slice(y0, y1 + 1), slice(x0, x1 + 1))
        win = inside & (z < zbuf[sub])
        if not win.any():
            continue
        L = np.stack([l1, l2, l3], -1)[win]
        zbuf[sub][win] = z[win]
        out_uv[sub][win] = L @ uvs[t]
        out_p[sub][win] = L @ V[t]
    return np.isfinite(zbuf), out_uv, out_p


def draw(M, b, k):
    """The baked unit's mod frame k, lit and finished as the art's renderer does, without the ground shadow."""
    C, T, R, RR = M["cam"], M["model"], M["render"], M["rr"]
    Wl, mat = RR.W, M["mat"]
    which, facing, tur = C.frame_of(k)
    Mx = C.unit_to_world(facing)
    cam = C.camera(tur)
    hit, uv, P = raster(cam, b["verts"], b["uvs"], Mx, C.CANVAS)
    u, v = uv[hit, 0], uv[hit, 1]
    alb = bilinear(b["A_alb"], u, v)
    emit = bilinear(b["A_emit"], u, v)
    bz = bilinear(b["A_bz"], u, v)
    occ = bilinear(b["A_occ"], u, v)
    N = bilinear(b["A_normal"], u, v) @ Mx.T
    N = N / (np.linalg.norm(N, axis=1, keepdims=True) + 1e-9)
    comp = nearest(b["A_comp"], u, v)
    Pw = P[hit]
    parts, _, _ = T.posed(R.model(), which, Mx)
    Ls = cam.cam_to_world(RR.LS_CAM)
    sm = RR.LightMap(parts, Ls / np.linalg.norm(Ls), R.BOUNDS, 0.8 / cam.ppu)
    sh = sm.test(Pw, bias=0.15, pcf=1)
    L = cam.cam_to_world(RR.L_CAM)
    ndl = np.clip(N @ L, 0, None)
    sky = Wl.SKY * (0.5 + 0.5 * N[:, 2]) * (1 - occ)
    amb = Wl.AMBIENT * (1 - 0.55 * occ)
    ao = 0.84 + 0.16 * np.clip(Pw[:, 2] / 12.0, 0, 1)
    shade = (amb + sky + Wl.DIFFUSE * ndl * (1 - 0.8 * sh)) * ao
    col = alb * shade[:, None] + emit + alb * (mat.FILL * fill_term(cam, N, occ))[:, None]
    col = col * np.clip(1 + 0.3 * bz, 0.55, 1.35)[:, None]
    V = -cam.D
    Hh = (L + V) / np.linalg.norm(L + V)
    nh = np.clip(N @ Hh, 0, 1)
    gloss = np.isin(np.rint(comp).astype(int), mat.GLOSSY)
    col = col + (0.2 * nh ** 20.0 * (1 - 0.9 * sh) * gloss * 255.0)[:, None] * np.array([1.0, 0.92, 0.78])
    grid = np.zeros(hit.shape + (3,), np.float32)
    grid[hit] = col
    r = object.__new__(RR.RCRender)
    r.ss, r.px_scale = SS, R.PX_SCALE
    r.W, r.H = C.CANVAS
    r.win = (0, 0, r.W, r.H)
    r.hitmask = hit
    return r.compose(grid, ground=None)


def art(M, k):
    """The art's own frame k without its ground shadow."""
    RR = M["rr"]
    keep = RR.RCRender.ground_alpha_full
    RR.RCRender.ground_alpha_full = lambda self, **kw: None
    try:
        img, _ = M["render"].frame(k)
    finally:
        RR.RCRender.ground_alpha_full = keep
    return img


def as_array(img):
    a = np.asarray(img, np.float32)
    return a if a.ndim == 3 and a.shape[2] == 4 else None


def main():
    src, handoff, bake_dir, out, ks = sys.argv[1:6]
    M = load(src, handoff)
    bakes = {}
    for name in ("hull", "turret"):
        b = dict(np.load(os.path.join(bake_dir, f"{name}.npz")))
        for key in ("alb", "emit", "bz", "occ", "normal", "comp"):
            b["A_" + key] = atlas(b, key)
        bakes[name] = b
    os.makedirs(out, exist_ok=True)
    for k in [int(s) for s in ks.split(",")]:
        b = bakes["turret" if k >= 32 else "hull"]
        a = as_array(art(M, k))
        if a is None:
            a = np.asarray(art(M, k).convert("RGBA"), np.float32)
        d = draw(M, b, k)
        d = np.asarray(d, np.float32) if not isinstance(d, np.ndarray) else d.astype(np.float32)
        if d.max() <= 1.0:
            d = d * 255.0
        both = (a[..., 3] > 250) & (d[..., 3] > 250)
        diff = np.abs(a[..., :3] - d[..., :3]).mean(-1)
        sa, sd = a[..., 3] > 127, d[..., 3] > 127
        iou = (sa & sd).sum() / max((sa | sd).sum(), 1)
        print(f"frame {k}: colour diff mean {diff[both].mean():.1f} p95 {np.percentile(diff[both], 95):.1f} "
              f"(0-255), silhouette IoU {iou:.3f}", flush=True)
        bg = np.full(a.shape[:2] + (3,), 96.0)

        def over(x):
            al = x[..., 3:4] / 255.0
            return x[..., :3] * al + bg * (1 - al)
        heat = np.clip(diff * 4, 0, 255)[..., None] * np.array([1.0, 0.3, 0.3]) * (sa | sd)[..., None]
        ys, xs = np.nonzero(sa | sd)
        y0, y1, x0, x1 = max(ys.min() - 8, 0), ys.max() + 9, max(xs.min() - 8, 0), xs.max() + 9
        row = np.concatenate([over(a), over(d), heat], 1)[y0:y1]
        cols = np.concatenate([np.arange(x0, x1) + i * a.shape[1] for i in range(3)])
        Image.fromarray(np.clip(row[:, cols], 0, 255).astype(np.uint8)).save(os.path.join(out, f"view-{k:04d}.png"))


if __name__ == "__main__":
    main()
