#!/usr/bin/env python3
"""Builds Data/TFBC7.PAK, the compressed sprite pack (docs/sprite-memory.md), from the art ZIPs of the staged mod
and its asset packs. Usage: bc7_pack.py OUT_PAK MOD_DIR [MOD_DIR ...]; MOD_DIR=FOLDER takes only the art under
FOLDER (relative to SRGB, such as RED_ALERT/STRUCTURES). Encoded frames are cached in build/bc7_cache.
"""
import hashlib
import json
import multiprocessing
import os
import struct
import subprocess
import sys
import zipfile

import numpy as np

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENCODER = os.path.join(REPO, "build", "bc7_encode")
CACHE = os.path.join(REPO, "build", "bc7_cache")
SRGB = os.path.join("Data", "ART", "TEXTURES", "SRGB")
MAGIC = b"TFB7"
VERSION = 1


def launcher_rgba(tga):
    """The RGBA rows the launcher uploads for a TGA frame (types 2 and 10), or None for any other kind."""
    idl, kind = tga[0], tga[2]
    w, h = struct.unpack_from("<HH", tga, 12)
    bp, desc = tga[16] // 8, tga[17]
    if bp not in (3, 4) or kind not in (2, 10):
        return None
    pos = 18 + idl
    if kind == 2:
        raw = np.frombuffer(tga, dtype=np.uint8, count=w * h * bp, offset=pos)
    else:
        out = bytearray()
        while len(out) < w * h * bp:
            head = tga[pos]
            pos += 1
            n = (head & 0x7F) + 1
            if head & 0x80:
                out += tga[pos:pos + bp] * n
                pos += bp
            else:
                out += tga[pos:pos + n * bp]
                pos += n * bp
        raw = np.frombuffer(bytes(out[:w * h * bp]), dtype=np.uint8)
    img = raw.reshape(h, w, bp)
    if bp == 3:
        img = np.concatenate([img, np.full((h, w, 1), 255, np.uint8)], axis=2)
    if not desc & 0x20:
        img = img[::-1]
    return w, h, np.ascontiguousarray(img[..., [2, 1, 0, 3]])


def padded(px, w, h, meta, meta_size=0):
    """The frame padded to a multiple of 4 on the side its canvas has room for, and its widened crop; None when
    the canvas has no room, or the .meta doesn't match the frame or can't hold the crop the DLL writes in place."""
    if w % 4 == 0 and h % 4 == 0:
        return px, None
    if meta is None:
        return None
    (cw, ch), (x0, y0, x1, y1) = meta["size"], meta["crop"]
    pw, ph = (-w) % 4, (-h) % 4
    if (x1 - x0, y1 - y0) != (w, h) or not (x1 + pw <= cw or x0 - pw >= 0) or not (y1 + ph <= ch or y0 - ph >= 0):
        return None
    left, top = x1 + pw > cw, y1 + ph > ch
    crop = (x0 - pw if left else x0, y0 - ph if top else y0, x1 if left else x1 + pw, y1 if top else y1 + ph)
    if len(json.dumps({"size": [cw, ch], "crop": list(crop)}, separators=(",", ":"))) > meta_size:
        return None
    out = np.zeros((h + ph, w + pw, 4), np.uint8)
    out[(ph if top else 0):(ph if top else 0) + h, (pw if left else 0):(pw if left else 0) + w] = px
    return out, crop


def read_zip(job):
    """Every frame of one ZIP the pack can hold: (key, w, h, crc, tga size, crop, pixel hash), writing each new
    distinct frame's raw RGBA beside the cache for the encoder."""
    path, folder = job
    frames = []
    with zipfile.ZipFile(path) as z:
        infos = {i.filename.lower(): i for i in z.infolist()}
        for name, info in infos.items():
            if not name.endswith(".tga"):
                continue
            got = launcher_rgba(z.read(info))
            if got is None:
                continue
            w, h, px = got
            meta_info = infos.get(name[:-4] + ".meta")
            meta = json.loads(z.read(meta_info)) if meta_info is not None else None
            fit = padded(px, w, h, meta, meta_info.file_size if meta_info is not None else 0)
            if fit is None:
                continue
            px, crop = fit
            ph, pw = px.shape[:2]
            digest = hashlib.sha1(struct.pack("<II", pw, ph) + px.tobytes()).hexdigest()
            if not os.path.exists(os.path.join(CACHE, digest + ".bc7")):
                raw = os.path.join(CACHE, digest + ".raw")
                if not os.path.exists(raw):
                    tmp = f"{raw}.{os.getpid()}"
                    with open(tmp, "wb") as o:
                        o.write(struct.pack("<II", pw, ph) + px.tobytes())
                    os.replace(tmp, raw)
            key = folder + "\\" + info.filename.replace("/", "\\").upper()
            frames.append((key, pw, ph, info.CRC, info.file_size, crop, digest))
    return frames


def build_encoder():
    """Builds the encoder when it is missing or older than its sources."""
    sources = [os.path.join(REPO, "scripts", "bc7_encode.cpp"), os.path.join(REPO, "redalert", "tf_bc7.cpp"),
               os.path.join(REPO, "redalert", "tf_bc7.h")]
    if os.path.exists(ENCODER) and all(os.path.getmtime(ENCODER) > os.path.getmtime(s) for s in sources):
        return
    os.makedirs(os.path.dirname(ENCODER), exist_ok=True)
    subprocess.run(["g++", "-O2", "-o", ENCODER, sources[0], sources[1]], check=True)


def encode(digests):
    """Encodes every listed frame's raw RGBA into the cache, across all cores."""
    todo = [d for d in digests if not os.path.exists(os.path.join(CACHE, d + ".bc7"))]
    if not todo:
        return
    jobs = os.cpu_count() or 4
    procs = []
    for j in range(jobs):
        listing = os.path.join(CACHE, f"jobs.{j}")
        with open(listing, "w") as f:
            f.write("".join(f"{CACHE}/{d}.raw {CACHE}/{d}.bc7.tmp\n" for d in todo[j::jobs]))
        with open(listing) as f:
            procs.append(subprocess.Popen([ENCODER], stdin=f))
    failed = [p for p in procs if p.wait() != 0]
    for j in range(jobs):
        os.remove(os.path.join(CACHE, f"jobs.{j}"))
    if failed:
        sys.exit("bc7_pack: the encoder failed (its message names the frame)")
    for d in todo:
        os.replace(os.path.join(CACHE, d + ".bc7.tmp"), os.path.join(CACHE, d + ".bc7"))
        os.remove(os.path.join(CACHE, d + ".raw"))


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    out_pak, mods = sys.argv[1], sys.argv[2:]
    os.makedirs(CACHE, exist_ok=True)
    build_encoder()
    jobs = []
    for mod in mods:
        mod, _, folder = mod.partition("=")
        root = os.path.join(mod, SRGB)
        for dirpath, _, files in os.walk(os.path.join(root, folder)):
            for f in sorted(files):
                if f.upper().endswith(".ZIP"):
                    folder = os.path.relpath(os.path.join(dirpath, f[:-4]), root).replace("/", "\\").upper()
                    jobs.append((os.path.join(dirpath, f), folder))
    with multiprocessing.Pool() as pool:
        frames = [fr for zip_frames in pool.map(read_zip, jobs, chunksize=4) for fr in zip_frames]
    distinct = sorted({fr[6] for fr in frames})
    encode(distinct)

    lines, offsets, blobs, at = {}, {}, [], 0
    for d in distinct:
        with open(os.path.join(CACHE, d + ".bc7"), "rb") as f:
            data = f.read()
        offsets[d] = (at, len(data))
        blobs.append(data)
        at += len(data)
    for key, w, h, crc, size, crop, d in frames:
        tail = " %d %d %d %d" % crop if crop else ""
        lines[key] = f"{key} {w} {h} {offsets[d][0]} {offsets[d][1]} {crc:08x} {size}{tail}\n"
    index = "".join(lines[k] for k in sorted(lines)).encode("ascii")
    data_at = (16 + len(index) + 15) // 16 * 16
    tmp = out_pak + ".tmp"
    with open(tmp, "wb") as pak:
        pak.write(MAGIC + struct.pack("<III", VERSION, len(index), data_at))
        pak.write(index)
        pak.write(b"\0" * (data_at - 16 - len(index)))
        for blob in blobs:
            pak.write(blob)
    os.replace(tmp, out_pak)
    print(f"bc7_pack: {len(lines)} frames ({len(distinct)} distinct) in {os.path.getsize(out_pak) / 1048576:.0f} MB "
          f"from {len(jobs)} ZIPs", flush=True)


if __name__ == "__main__":
    main()
