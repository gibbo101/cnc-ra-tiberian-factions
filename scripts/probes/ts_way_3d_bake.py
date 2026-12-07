"""Bakes an HD unit's sprite look onto its 3D model as a TFM2, through the art's own renderer (docs/units-drawn-live.md).

Usage: ts_way_3d_bake.py <unit src dir> <handoff dir> <render module> <unit's TFM1> <px per cell> <out dir>
                         <part>=<mod frame> ... [--density=<texels per voxel>]

Each part is baked from the mod frame that faces east (the TFM's heading 0). The unit's own frame() runs with its ray
cast swapped for the unwrapped model's texels: its posing, bevels, sky occlusion and materials fill the atlases, and
its light, gloss, ambient occlusion and outline are read off its calls into the shader's constants for that part.
Writes <out dir>/<unit>.tfm2 and prints each part's fit against the TFM1 and the centre its live block draws at.
"""
import importlib
import json
import os
import struct
import sys
import types

import numpy as np
from scipy import ndimage

PAD = 2
D = np.diag([1.0, -1.0, 1.0])  # the art's world (y south) to the game's (y north)


class Captured(Exception):
    pass


def load(src, handoff, render):
    os.environ["TS_HANDOFF"] = handoff
    sys.path.insert(0, os.path.join(handoff, "renderer"))
    sys.path.insert(0, src)
    R = importlib.import_module(render)
    return R, importlib.import_module("rcexport")


def part_triangles(rx, part):
    """A part's surface as triangles with outward face normals."""
    if any(c.kind != "plane" for c in part.cons):
        V, F = rx.curved_mesh(part, n=24)
    else:
        mm = rx.part_mesh(part)
        if mm is None:
            return None
        V, F = mm
    T = V[F]
    n = np.cross(T[:, 1] - T[:, 0], T[:, 2] - T[:, 0])
    area = np.linalg.norm(n, axis=1)
    keep = area > 1e-9
    T, n = T[keep], n[keep] / area[keep, None]
    flip = ((T.mean(1) - V.mean(0)) * n).sum(1) < 0
    T[flip] = T[flip][:, ::-1]
    n[flip] = -n[flip]
    return T, n


def charts(tris, normals, density):
    """A part's triangles grouped by the box face they look towards, each group laid out flat in texels."""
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
            uv = uv - uv.reshape(-1, 2).min(0) + PAD
            out.append(dict(tris=tris[m], normals=normals[m], uv=uv,
                            size=np.ceil(uv.reshape(-1, 2).max(0) + PAD).astype(int)))
    return out


def pack(sizes, width):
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
    """Per texel of one chart: its 3D point, face normal and triangle (-1 outside every one)."""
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
    return P, normals[np.clip(tri_at, 0, None)], tri_at


def unwrap(rx, parts, density, width):
    """Every part's surface unwrapped into one atlas: per used texel its point, normal and part; the triangles' UVs."""
    chs = []
    for i, p in enumerate(parts):
        got = part_triangles(rx, p)
        if got is None:
            continue
        for ch in charts(*got, density):
            ch["part"] = i
            chs.append(ch)
    corners, height = pack([c["size"] for c in chs], width)
    height = int(np.ceil(height / 4.0) * 4)
    P = np.zeros((height, width, 3), np.float32)
    N = np.zeros((height, width, 3), np.float32)
    who = np.full((height, width), -1, np.int32)
    verts, uvs = [], []
    for ch, (cx, cy) in zip(chs, corners):
        p, n, at = rasterise(ch["uv"], ch["tris"], ch["normals"], ch["size"])
        h, w = at.shape
        m = at >= 0
        sub = (slice(cy, cy + h), slice(cx, cx + w))
        P[sub][m], N[sub][m] = p[m], n[m]
        who[sub][m] = ch["part"]
        verts.append(ch["tris"])
        uvs.append((ch["uv"] + np.array([cx, cy])) / np.array([width, height]))
    m = who >= 0
    return dict(width=width, height=height, mask=m, P=P[m], N=N[m], who=who[m],
                verts=np.concatenate(verts), uvs=np.concatenate(uvs))


def spy(R, rx, k, density, width):
    """Runs the unit's frame(k) over its unwrapped model instead of its pixels; returns what the frame computed."""
    RR, MM = R.RR, R.MM
    state = {}

    def init(self, parts, cam, size, window, bounds, ss=4, frames=None, light_step=None, occluders=None,
             shadow_len=1.0, px_scale=1.0):
        self.parts, self.cam, self.ss, self.px_scale, self.bounds = parts, cam, ss, px_scale, bounds
        self.occluders = parts if occluders is None else occluders
        self.W, self.H = size
        self.win = (0, 0, size[0], size[1])
        lay = unwrap(rx, parts, density, width)
        n = len(lay["P"])
        self.hitmask = np.ones(n, bool)
        self.who = lay["who"]
        self.x, self.y, self.z = [lay["P"][:, i].astype(np.float32) for i in range(3)]
        self.nx, self.ny, self.nz = [lay["N"][:, i].astype(np.float32) for i in range(3)]
        self.comp = np.array([p.comp for p in parts])[self.who].astype(np.int32)
        self.lu, self.lv, self.lw = [np.zeros(n, np.float32) for _ in range(3)]
        for i, (Mq, tq) in enumerate(frames or []):
            m = self.who == i
            if m.any():
                L = (lay["P"][m] - np.asarray(tq, float)) @ np.asarray(Mq, float)
                self.lu[m], self.lv[m], self.lw[m] = L[:, 0], L[:, 1], L[:, 2]
        step = light_step or 0.8 / cam.ppu
        self.L = cam.cam_to_world(RR.L_CAM)
        Ls = cam.cam_to_world(RR.LS_CAM)
        Ls = np.array([Ls[0] * shadow_len, Ls[1] * shadow_len, Ls[2]])
        self.Ls = Ls / np.linalg.norm(Ls)
        self.sm = types.SimpleNamespace(step=step)
        state.update(layout=lay, r=self, step=step)

    def shade(self, albedo, sky_occ=None, ao=None, shadow_extra=None, normals=None):
        N = np.stack(normals if normals is not None else (self.nx, self.ny, self.nz), -1).copy()
        state.update(albedo=np.array(albedo), occ=sky_occ, ao=ao, extra=shadow_extra, normals=N,
                     cast="shadow" not in self.__dict__)
        self.inshadow = np.zeros(len(N), np.float32)
        return np.zeros_like(albedo)

    def compose(self, col, ground=None, outline=True, only=None):
        state.update(col=np.array(col), outline=outline)
        raise Captured()

    def spec(r, comps, strength=0.2, power=20.0):
        state.update(gloss=(tuple(comps), strength, power))
        return 0.0

    materials = MM.materials

    def spy_materials(r, *a, **kw):
        fill = getattr(MM, "FILL", None)
        if fill is not None:
            MM.FILL = 0.0
        try:
            plain = materials(r, *a, **kw)
        finally:
            if fill is not None:
                MM.FILL = fill
        lit = materials(r, *a, **kw)
        state.update(plain=plain, lit=lit, fill=fill or 0.0)
        return lit

    saved = (RR.RCRender.__init__, RR.RCRender.shade, RR.RCRender.compose, RR.RCRender.ground_alpha_full,
             R.spec_hl, MM.materials)
    RR.RCRender.__init__, RR.RCRender.shade, RR.RCRender.compose = init, shade, compose
    RR.RCRender.ground_alpha_full = lambda self, *a, **kw: None
    R.spec_hl, MM.materials = spec, spy_materials
    try:
        R.frame(k)
    except Captured:
        pass
    finally:
        (RR.RCRender.__init__, RR.RCRender.shade, RR.RCRender.compose, RR.RCRender.ground_alpha_full,
         R.spec_hl, MM.materials) = saved
    return state


def ao_height(z, ao):
    """The height h per point with ao = 0.84 + 0.16 * clip(h / 12), fitted to the frame's own ao; and the worst miss."""
    z = np.asarray(z, np.float64)
    ao = np.broadcast_to(np.asarray(ao, np.float64), z.shape)
    mid = (ao > 0.845) & (ao < 0.995)
    if mid.sum() < 10:
        level = 99.0 if ao.mean() > 0.92 else 0.0
        return (lambda zz: np.full_like(zz, level)), np.abs(ao - (1.0 if level else 0.84)).max()
    a, c = np.polyfit(z[mid], (ao[mid] - 0.84) / 0.16, 1)
    err = np.abs(0.84 + 0.16 * np.clip(a * z + c, 0, 1) - ao).max()
    return (lambda zz: 12.0 * (a * zz + c)), err


def atlas(lay, values):
    m = lay["mask"]
    a = np.zeros(m.shape + values.shape[1:], np.float32)
    a[m] = values
    _, (iy, ix) = ndimage.distance_transform_edt(~m, return_indices=True)
    return a[iy, ix]


def rgba(*channels):
    return np.clip(np.rint(np.dstack(channels)), 0, 255).astype(np.uint8)


def read_tfm1(path):
    data = open(path, "rb").read()
    magic, parts, crops = struct.unpack_from("<4sII", data, 0)
    assert magic == b"TFM1", path
    at = 12 + 8 * crops
    out = []
    for _ in range(parts):
        name = data[at:at + 16].rstrip(b"\0").decode()
        pivot = np.array(struct.unpack_from("<3f", data, at + 16))
        (count,) = struct.unpack_from("<I", data, at + 28)
        at += 32
        out.append((name, pivot, np.frombuffer(data, np.float32, count * 7, at).reshape(count, 7)[:, :3]))
        at += 28 * count
    return data[12:12 + 8 * crops], crops, out


def bake_part(R, rx, name, k, pivot, old_V, ppc, drop, density):
    """One TFM part from mod frame k: its triangles placed over the TFM1's, its atlases and its shader constants."""
    st = spy(R, rx, k, density, 1024)
    r, lay = st["r"], st["layout"]
    cam = r.cam
    alb, (_, _, bz), emit = st["plain"]
    check = np.abs(st["col"] - st["lit"][2] * np.clip(1 + 0.3 * bz, 0.55, 1.35)[:, None]).max()
    s = cam.ppu / ppc
    tris = np.einsum("ij,tkj->tki", D, lay["verts"]) * s
    b = (old_V.min(0) + old_V.max(0)) / 2 - (tris.reshape(-1, 3).min(0) + tris.reshape(-1, 3).max(0)) / 2
    tris = tris + b
    lo, hi = tris.reshape(-1, 3).min(0), tris.reshape(-1, 3).max(0)
    fit = max(np.abs(lo - old_V.min(0)).max(), np.abs(hi - old_V.max(0)).max())
    nrm = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    nrm /= np.linalg.norm(nrm, axis=1, keepdims=True) + 1e-12
    height, ao_err = ao_height(r.z, st["ao"] if st["ao"] is not None else 1.0)
    occ = st["occ"] if st["occ"] is not None else np.zeros(len(r.z), np.float32)
    N = st["normals"] @ D.T
    N /= np.linalg.norm(N, axis=1, keepdims=True) + 1e-9
    comps, strength, power = st.get("gloss", ((), 0.0, 20.0))
    gloss = np.isin(r.comp, comps).astype(np.float32)
    W = R.RR.W
    L, Ls = D @ r.L, D @ r.Ls
    ring = int(round(0.9 * 4 * r.px_scale)) if st["outline"] else 0
    look = [*L, W.AMBIENT, *Ls, W.SKY, W.DIFFUSE, st["fill"], strength, power,
            st["step"] * s, 0.15 * s, ring, 0.8 if st["cast"] else 0.0]
    textures = [rgba(atlas(lay, alb), (atlas(lay, bz) + 1) * 127.5),
                rgba(atlas(lay, emit), atlas(lay, gloss) * 255),
                rgba((atlas(lay, N) + 1) * 127.5, atlas(lay, occ) * 255)]
    print(f"{name} (frame {k}): {lay['width']}x{lay['height']} texels, {lay['mask'].sum()} used, {len(tris)} "
          f"triangles; box off the TFM1's by {fit:.4f} cells; colour check {check:.2e}; ao fit {ao_err:.3f}; "
          f"fill {st['fill']}, gloss {strength}/{power} on {len(comps)} parts, ring {ring}, self-shadow {look[15]}")
    for carried in (True, False):
        p0 = D @ (-(b + (pivot if carried else 0))) / s
        cx, cy = cam.project(p0)
        print(f"  live centre, pivot {'carried' if carried else 'not carried'}: {float(cx):.3f}, {float(cy) + drop:.3f}")
    return (name, pivot, tris, nrm, lay["uvs"], height(lay["verts"][..., 2]), textures, look)


def write_tfm2(path, crop_bytes, crops, parts):
    with open(path, "wb") as f:
        f.write(b"TFM2" + struct.pack("<II", len(parts), crops) + crop_bytes)
        for name, pivot, tris, normals, uvs, z, tex, look in parts:
            h, w = tex[0].shape[:2]
            f.write(name.encode().ljust(16, b"\0") + struct.pack("<3fIII", *pivot, 3 * len(tris), w, h))
            f.write(np.asarray(look, "<f4").tobytes())
            n = np.repeat(normals[:, None], 3, 1)
            f.write(np.concatenate([tris, n, uvs, z[..., None]], 2).astype("<f4").tobytes())
            for t in tex:
                f.write(t.tobytes())


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    density = next((float(a.split("=", 1)[1]) for a in sys.argv[1:] if a.startswith("--density=")), 12.5)
    src, handoff, render, tfm1, ppc, out = args[:6]
    picks = dict(a.split("=") for a in args[6:])
    unit = os.path.splitext(os.path.basename(tfm1))[0]
    drops = json.load(open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "unit_art_drop.json")))
    R, rx = load(src, handoff, render)
    crop_bytes, crops, old = read_tfm1(tfm1)
    parts = []
    for name, pivot, V in old:
        if name not in picks:
            raise SystemExit(f"no frame given for part {name}")
        parts.append(bake_part(R, rx, name, int(picks[name]), pivot, V, float(ppc), drops.get(unit, 0), density))
    os.makedirs(out, exist_ok=True)
    write_tfm2(os.path.join(out, unit + ".tfm2"), crop_bytes, crops, parts)
    print("wrote", os.path.join(out, unit + ".tfm2"))


if __name__ == "__main__":
    main()
