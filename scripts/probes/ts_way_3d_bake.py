"""Bakes an HD unit's sprite look onto its 3D model as textures, from the art's own renderer (docs/units-drawn-live.md).

Usage: ts_way_3d_bake.py <unit src dir> <handoff dir> <unit's TFM1> <out dir> [texels per voxel]

Writes <out dir>/<unit>.tfm2, the TFM1's crops and pivots with the full model, and the raw bake as hull.npz, turret.npz.

Each convex part is meshed in the unit's frame and unwrapped onto the faces of a box round it (a part's faces that
look one way never overlap), and every texel gets what the art's renderer gives a pixel there: paint and grime, the
bevelled normal, sky occlusion and the seam and bolt bump. Light, self-shadow, gloss and outline are left to the shader.
"""
import importlib
import json
import os
import struct
import sys

import numpy as np

PAD = 2


def load(src, handoff):
    """The unit's own modules: its model, materials, render helpers and camera."""
    os.environ["TS_HANDOFF"] = handoff
    sys.path.insert(0, src)
    sys.path.insert(0, os.path.join(handoff, "renderer"))
    prefix = next(n[:-6] for n in sorted(os.listdir(src)) if n.endswith("mat.py") and n != "rcmat.py")
    pick = lambda part: importlib.import_module(prefix + part)
    return dict(model=pick("model"), mat=pick("mat"), render=pick("render"), cam=pick("cam"),
                rc=importlib.import_module("rc"), rr=importlib.import_module("rcrender"),
                rx=importlib.import_module("rcexport"))


def part_triangles(M, part):
    """A part's surface as triangles (unit frame) with face normals."""
    curved = any(c.kind != "plane" for c in part.cons)
    if curved:
        V, F = M["rx"].curved_mesh(part, n=24)
    else:
        mm = M["rx"].part_mesh(part)
        if mm is None:
            return None
        V, F = mm
    T = V[F]
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    area = np.linalg.norm(n, axis=1)
    keep = area > 1e-9
    T, n = T[keep], n[keep] / area[keep, None]
    centre = V.mean(0)
    flip = ((T.mean(1) - centre) * n).sum(1) < 0
    T[flip] = T[flip][:, ::-1]
    n[flip] = -n[flip]
    return T, n


def charts(tris, normals, density):
    """Groups a part's triangles by the box face they look towards; each group's 2D layout in texels."""
    axis = np.argmax(np.abs(normals), 1)
    sign = np.sign(normals[np.arange(len(normals)), axis])
    out = []
    for a in range(3):
        for s in (-1, 1):
            m = (axis == a) & (sign == s)
            if not m.any():
                continue
            u, v = [k for k in range(3) if k != a]
            uv = tris[m][..., [u, v]] * density
            lo = uv.reshape(-1, 2).min(0)
            uv = uv - lo + PAD
            size = np.ceil(uv.reshape(-1, 2).max(0) + PAD).astype(int)
            out.append(dict(index=np.nonzero(m)[0], uv=uv, size=size))
    return out


def pack(sizes, width):
    """Shelf-packs rectangles into a strip `width` texels wide: their corners and the strip's height."""
    order = np.argsort([-s[1] for s in sizes])
    corners = [None] * len(sizes)
    x = y = shelf = 0
    for i in order:
        w, h = sizes[i]
        if x + w > width:
            x, y, shelf = 0, y + shelf, 0
        corners[i] = (x, y)
        x += w
        shelf = max(shelf, h)
    return corners, y + shelf


def rasterise(uv, tris3, normals, size):
    """Per texel of one chart: the 3D point, the face normal and the triangle it lies in (-1 outside every one)."""
    w, h = size
    tri_at = np.full((h, w), -1, np.int32)
    bary = np.zeros((h, w, 3), np.float32)
    for t in range(len(uv)):
        a, b, c = uv[t]
        x0, y0 = np.floor(np.minimum(np.minimum(a, b), c)).astype(int)
        x1, y1 = np.ceil(np.maximum(np.maximum(a, b), c)).astype(int)
        xs, ys = np.meshgrid(np.arange(x0, x1 + 1) + 0.5, np.arange(y0, y1 + 1) + 0.5)
        d = (b[1] - c[1]) * (a[0] - c[0]) + (c[0] - b[0]) * (a[1] - c[1])
        if abs(d) < 1e-12:
            continue
        l1 = ((b[1] - c[1]) * (xs - c[0]) + (c[0] - b[0]) * (ys - c[1])) / d
        l2 = ((c[1] - a[1]) * (xs - c[0]) + (a[0] - c[0]) * (ys - c[1])) / d
        l3 = 1 - l1 - l2
        inside = (l1 >= -0.02) & (l2 >= -0.02) & (l3 >= -0.02)
        iy, ix = np.nonzero(inside)
        gy, gx = iy + y0, ix + x0
        ok = (gx >= 0) & (gx < w) & (gy >= 0) & (gy < h)
        tri_at[gy[ok], gx[ok]] = t
        bary[gy[ok], gx[ok]] = np.stack([l1[inside][ok], l2[inside][ok], l3[inside][ok]], -1)
    P = np.einsum("hwk,hwkc->hwc", bary, tris3[np.clip(tri_at, 0, None)])
    N = normals[np.clip(tri_at, 0, None)]
    return P, N, tri_at


class Texels:
    """What the art's materials and shading read from a ray hit, for a flat list of texels instead of pixels."""

    def __init__(self, M, parts, frames, owner, who, P, N, cam, bounds, Ls, step):
        self.parts, self.cam, self.bounds = parts, cam, bounds
        self.occluders = parts
        self.hitmask = np.ones(len(P), bool)
        self.who = who
        self.x, self.y, self.z = [P[:, i].astype(np.float32) for i in range(3)]
        self.nx, self.ny, self.nz = [N[:, i].astype(np.float32) for i in range(3)]
        self.comp = np.array([p.comp for p in parts])[who].astype(np.int32)
        self.sec = owner[who]
        self.lu = np.zeros(len(P), np.float32)
        self.lv = np.zeros(len(P), np.float32)
        self.lw = np.zeros(len(P), np.float32)
        for i, (Mq, tq) in enumerate(frames):
            m = who == i
            if m.any():
                L = (P[m] - np.asarray(tq, float)) @ np.asarray(Mq, float)
                self.lu[m], self.lv[m], self.lw[m] = L[:, 0], L[:, 1], L[:, 2]
        self.sm = M["rr"].LightMap(parts, Ls, bounds, step)
        self.L = cam.cam_to_world(M["rr"].L_CAM)

    sky_occlusion = None


def fill_term(cam, N, occ):
    """The art's camera fill per point, which the shader adds per pose: faces turned to the camera, less the upward."""
    tc = np.array([cam.T[0] * cam.cE, cam.T[1] * cam.cE, cam.sE])
    tc = tc / np.linalg.norm(tc)
    nf = np.clip(N @ tc, 0, 1) * (1 - np.clip(N[..., 2], 0, 1))
    return nf * (1 - 0.85 * np.clip(occ, 0, 1))


def bake(M, which, turret, density, width):
    T, R, C = M["model"], M["render"], M["cam"]
    Mx = np.eye(3)
    parts, frames, owner = T.posed(R.model(), which, Mx)
    cam = C.camera(turret)
    bounds = R.BOUNDS
    Ls = cam.cam_to_world(M["rr"].LS_CAM)
    step = 0.8 / cam.ppu
    tri_list, chart_list = [], []
    for i, p in enumerate(parts):
        got = part_triangles(M, p)
        if got is None:
            continue
        tris, normals = got
        for ch in charts(tris, normals, density):
            ch["part"] = i
            ch["tris"] = tris[ch["index"]]
            ch["normals"] = normals[ch["index"]]
            chart_list.append(ch)
    corners, height = pack([c["size"] for c in chart_list], width)
    height = int(np.ceil(height / 4.0) * 4)
    Pall = np.zeros((height, width, 3), np.float32)
    Nall = np.zeros((height, width, 3), np.float32)
    who = np.full((height, width), -1, np.int32)
    verts, uvs = [], []
    for ch, (cx, cy) in zip(chart_list, corners):
        P, N, at = rasterise(ch["uv"], ch["tris"], ch["normals"], ch["size"])
        h, w = at.shape
        m = at >= 0
        sub = (slice(cy, cy + h), slice(cx, cx + w))
        Pall[sub][m], Nall[sub][m] = P[m], N[m]
        who[sub][m] = ch["part"]
        verts.append(ch["tris"])
        uvs.append((ch["uv"] + np.array([cx, cy])) / np.array([width, height]))
    m = who >= 0
    r = Texels(M, parts, frames, owner, who[m], Pall[m], Nall[m], cam, bounds, Ls, step)
    r.pose_R = Mx
    R.round_edges(r)
    if hasattr(R, "smooth_rim"):
        R.smooth_rim(r, Mx)
    occ = M["rr"].RCRender.sky_occlusion(r)
    alb, (bx, by, bz), emit = M["mat"].materials(r, occ=occ)
    emit = emit - alb * (M["mat"].FILL * fill_term(cam, np.stack([r.nx, r.ny, r.nz], -1), occ))[:, None]
    return dict(width=width, height=height, mask=m, alb=alb, emit=emit, bz=bz, occ=occ,
                normal=np.stack([r.nx, r.ny, r.nz], -1), comp=r.comp, z=r.z,
                verts=np.concatenate(verts), uvs=np.concatenate(uvs), parts=parts, cam=cam)


def atlas(b, key):
    """One baked channel as an image, its empty texels filled from the nearest baked one so filtering never reads them."""
    from scipy import ndimage
    m = b["mask"]
    v = b[key]
    a = np.zeros(m.shape + v.shape[1:], np.float32)
    a[m] = v
    _, (iy, ix) = ndimage.distance_transform_edt(~m, return_indices=True)
    return a[iy, ix]


def rgba(*channels):
    return np.clip(np.rint(np.dstack(channels)), 0, 255).astype(np.uint8)


def textures(b, glossy):
    """The three RGBA8 atlases: paint and bump, glow and gloss, bevelled normal and sky occlusion."""
    gloss = np.isin(b["comp"], glossy).astype(np.float32)
    b = dict(b, gloss=gloss)
    n = atlas(b, "normal")
    n = n / (np.linalg.norm(n, axis=2, keepdims=True) + 1e-9)
    return [rgba(atlas(b, "alb"), (atlas(b, "bz") + 1) * 127.5),
            rgba(atlas(b, "emit"), atlas(b, "gloss") * 255),
            rgba((n + 1) * 127.5, atlas(b, "occ") * 255)]


def read_tfm1(path):
    data = open(path, "rb").read()
    magic, parts, crops = struct.unpack_from("<4sII", data, 0)
    assert magic == b"TFM1", path
    at = 12 + 8 * crops
    out = []
    for _ in range(parts):
        name = data[at:at + 16].rstrip(b"\0").decode()
        pivot = struct.unpack_from("<3f", data, at + 16)
        (count,) = struct.unpack_from("<I", data, at + 28)
        at += 32
        V = np.frombuffer(data, np.float32, count * 7, at).reshape(count, 7)[:, :3]
        out.append((name, pivot, V))
        at += 28 * count
    return data[12:12 + 8 * crops], crops, out


def write_tfm2(path, tfm1, parts):
    """parts: (name, pivot, triangles (n, 3, 3) about the pivot, normals (n, 3), uvs (n, 3, 2), art z (n, 3), textures)."""
    crop_bytes, crops, _ = read_tfm1(tfm1)
    with open(path, "wb") as f:
        f.write(b"TFM2" + struct.pack("<II", len(parts), crops) + crop_bytes)
        for name, pivot, tris, normals, uvs, z, tex in parts:
            h, w = tex[0].shape[:2]
            f.write(name.encode().ljust(16, b"\0") + struct.pack("<3fIII", *pivot, 3 * len(tris), w, h))
            n = np.repeat(normals[:, None], 3, 1)
            f.write(np.concatenate([tris, n, uvs, z[..., None]], 2).astype("<f4").tobytes())
            for t in tex:
                f.write(t.tobytes())


def main():
    src, handoff, tfm1, out = sys.argv[1:5]
    density = float(sys.argv[5]) if len(sys.argv) > 5 else 12.5
    M = load(src, handoff)
    C = M["cam"]
    per_cell = 192.0 / C.PPU
    old = {name: (pivot, V) for name, pivot, V in read_tfm1(tfm1)[2]}
    os.makedirs(out, exist_ok=True)
    parts = []
    for name, which, turret in (("hull", ["hull"], False), ("turret", ["ring", "tur"], True)):
        b = bake(M, which, turret, density, 1024)
        np.savez_compressed(os.path.join(out, f"{name}.npz"), **{k: v for k, v in b.items() if k not in ("parts", "cam")})
        scale = (C.K_TUR if turret else 1.0) / per_cell
        tris = b["verts"] * scale
        nrm = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
        nrm = nrm / (np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12)
        pivot, V = old[name]
        lo, hi = tris.reshape(-1, 3).min(0), tris.reshape(-1, 3).max(0)
        print(name, f"{b['width']}x{b['height']} texels, {b['mask'].sum()} used, {len(tris)} triangles; "
              f"box {np.round(lo, 3)} {np.round(hi, 3)} against the TFM1's {np.round(V.min(0), 3)} {np.round(V.max(0), 3)}")
        parts.append((name, pivot, tris, nrm, b["uvs"], b["verts"][..., 2], textures(b, M["mat"].GLOSSY)))
    stem = os.path.splitext(os.path.basename(tfm1))[0]
    write_tfm2(os.path.join(out, stem + ".tfm2"), tfm1, parts)
    json.dump(dict(density=density), open(os.path.join(out, "bake.json"), "w"))


if __name__ == "__main__":
    main()
