"""Turns a TFM1 mesh about its vertical axis by quarter turns, crops untouched (docs/units-drawn-live.md).

Usage: ts_way_3d_turn.py <in.tfm> <out.tfm> <quarters>

A positive count turns it anticlockwise as the camera sees it, so shape n then draws what shape n + 8 drew.
"""
import struct
import sys

VERTEX = struct.Struct("<3f3f4B")


def turn(x, y, quarters):
    for _ in range(quarters % 4):
        x, y = -y, x
    return x, y


def main():
    src, dst, quarters = sys.argv[1], sys.argv[2], int(sys.argv[3])
    data = open(src, "rb").read()
    magic, parts, crops = struct.unpack_from("<4sII", data, 0)
    assert magic == b"TFM1", src
    at = 12 + 8 * crops
    out = bytearray(data[:at])
    for _ in range(parts):
        name = data[at:at + 16]
        px, py, pz = struct.unpack_from("<3f", data, at + 16)
        (count,) = struct.unpack_from("<I", data, at + 28)
        out += name + struct.pack("<3f", *turn(px, py, quarters), pz) + struct.pack("<I", count)
        at += 32
        for _ in range(count):
            x, y, z, nx, ny, nz, r, g, b, a = VERTEX.unpack_from(data, at)
            out += VERTEX.pack(*turn(x, y, quarters), z, *turn(nx, ny, quarters), nz, r, g, b, a)
            at += VERTEX.size
    assert at == len(data), src
    open(dst, "wb").write(out)


main()
