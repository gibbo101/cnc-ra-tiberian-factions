"""Blender headless: a TS-HD unit model as a thinned runtime mesh for the live-render probe (docs/units-drawn-live.md).

Run:
  blender --background --python scripts/probes/ts_way_3d_mesh.py -- <model.glb>[#mesh][+<model2.glb>[#mesh]...] <frames.zip> <out.tfm> [hull_tris] [turret_tris] [yaw] [shift]

Writes TFM1 (colours as stored, one per triangle, the majority of its corners): the hull and the turret (the node named rack or turret) as unindexed triangles in Blender's world axes
(x east, y north, z up, 1.0 a cell, the unit facing east), the turret's about its pivot, plus every frame's padded crop.
Each further model adds its hull as one more part (the Amphibious APC's water hull).
#mesh keeps only the meshes under that name (the Harvester's harvester and harvester-unloading).
yaw turns every model that many degrees anticlockwise first, for a model that doesn't face east (the Disruptor's);
shift moves it that many cells forward first, for a model whose origin isn't where its sprite's is (the Harvester's).
"""
import bmesh
import bpy
import json
import math
import struct
import sys
import zipfile

from mathutils import Matrix

argv = sys.argv[sys.argv.index("--") + 1:]
MODEL, FRAMES, OUT = argv[0], argv[1], argv[2]
HULL_TRIS = int(argv[3]) if len(argv) > 3 else 8000
TURRET_TRIS = int(argv[4]) if len(argv) > 4 else 4000
YAW = math.radians(float(argv[5])) if len(argv) > 5 else 0.0
SHIFT = float(argv[6]) if len(argv) > 6 else 0.0
TURRET_NAMES = ("rack", "turret", "upper_body")


def padded_crop(meta):
    """The crop the compressed pack widens a frame to: a multiple of 4, on the side its canvas has room."""
    (cw, ch), (x0, y0, x1, y1) = meta["size"], meta["crop"]
    pw, ph = (-(x1 - x0)) % 4, (-(y1 - y0)) % 4
    left, top = x1 + pw > cw, y1 + ph > ch
    return (x0 - pw if left else x0, y0 - ph if top else y0, x1 if left else x1 + pw, y1 if top else y1 + ph)


def frame_crops(path):
    z = zipfile.ZipFile(path)
    metas = sorted(n for n in z.namelist() if n.endswith(".meta"))
    return [padded_crop(json.loads(z.read(n))) for n in metas]


def part_of(obj):
    o = obj
    while o is not None:
        if o.name.split(".")[0] in TURRET_NAMES:
            return "turret", o
        o = o.parent
    return "hull", None


def joined(objs, name):
    """One mesh object holding copies of `objs` with their world transforms applied."""
    bm = bmesh.new()
    for o in objs:
        m = o.data.copy()
        m.transform(o.matrix_world)
        bm.from_mesh(m)
        bpy.data.meshes.remove(m)
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    ob = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(ob)
    return ob


def split_by_house(ob):
    """The part as two objects, its house-colour faces and the rest, so thinning never merges across the border."""
    out = []
    for keep_house in (True, False):
        bm = bmesh.new()
        bm.from_mesh(ob.data)
        layer = bm.loops.layers.color.get("Col.001")
        doomed = []
        for f in bm.faces:
            house = layer is not None and 2 * sum(1 for l in f.loops if l[layer][0] > 0.5) > len(f.loops)
            if house != keep_house:
                doomed.append(f)
        bmesh.ops.delete(bm, geom=doomed, context="FACES")
        if bm.faces:
            me = bpy.data.meshes.new(ob.name + ("_house" if keep_house else "_rest"))
            bm.to_mesh(me)
            piece = bpy.data.objects.new(me.name, me)
            bpy.context.scene.collection.objects.link(piece)
            out.append(piece)
        bm.free()
    return out


def thinned(ob, target):
    tris = sum(len(p.vertices) - 2 for p in ob.data.polygons)
    if tris > target:
        mod = ob.modifiers.new("thin", "DECIMATE")
        mod.ratio = target / tris
        bpy.context.view_layer.objects.active = ob
        bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.context.view_layer.objects.active = ob
    bpy.ops.object.mode_set(mode="EDIT")
    bpy.ops.mesh.select_all(action="SELECT")
    bpy.ops.mesh.quads_convert_to_tris()
    bpy.ops.object.mode_set(mode="OBJECT")
    return ob


def corner_bytes(me, name):
    attr = me.color_attributes.get(name)
    if attr is None:
        return None
    out = []
    for c in attr.data:
        r, g, b, a = c.color
        out.append((round(r * 255), round(g * 255), round(b * 255)))
    return out


def vertices(ob, pivot):
    me = ob.data
    me.calc_normals_split()
    albedo = corner_bytes(me, "Col")
    mask = corner_bytes(me, "Col.001")
    data = bytearray()
    for poly in me.polygons:
        corners = list(poly.loop_indices)
        in_house = [li for li in corners if mask and mask[li][0] > 127]
        house = 255 if 2 * len(in_house) > len(corners) else 0
        pick = in_house if house else [li for li in corners if li not in in_house]
        rgb = tuple(round(sum(albedo[li][k] for li in pick) / len(pick)) for k in range(3)) if albedo else (180, 180, 180)
        for li in corners:
            loop = me.loops[li]
            p = me.vertices[loop.vertex_index].co
            n = loop.normal
            data += struct.pack("<6f4B", p.x - pivot[0], p.y - pivot[1], p.z - pivot[2], n.x, n.y, n.z, *rgb, house)
    return data, 3 * len(me.polygons)


def named(obj, name):
    """True when the object or one of its parents is called `name`."""
    while obj is not None:
        if obj.name.split(".")[0] == name:
            return True
        obj = obj.parent
    return False


def model_parts(spec, first):
    """The parts of one model: its hull and turret for the first model, its hull alone for the rest."""
    model, _, mesh = spec.partition("#")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=model)
    turn = Matrix.Rotation(YAW, 4, "Z") @ Matrix.Translation((SHIFT, 0.0, 0.0))
    for o in [x for x in bpy.data.objects if x.parent is None]:
        o.matrix_world = turn @ o.matrix_world
    bpy.context.view_layer.update()
    groups = {"hull": [], "turret": []}
    turret_node = None
    for o in [x for x in bpy.data.objects if x.type == "MESH" and (not mesh or named(x, mesh))]:
        part, node = part_of(o)
        groups[part].append(o)
        turret_node = node or turret_node
    out = []
    for part, target in (("hull", HULL_TRIS), ("turret", TURRET_TRIS)):
        if not groups[part] or (part == "turret" and not first):
            continue
        pivot = tuple(turret_node.matrix_world.translation) if part == "turret" else (0.0, 0.0, 0.0)
        whole = joined(groups[part], part)
        total = sum(len(p.vertices) - 2 for p in whole.data.polygons)
        data, count = bytearray(), 0
        for piece in split_by_house(whole):
            share = sum(len(p.vertices) - 2 for p in piece.data.polygons) / total
            d, c = vertices(thinned(piece, max(300, round(target * share))), pivot)
            data += d
            count += c
        out.append((part, pivot, count, data))
    return out


parts = []
for k, model in enumerate(MODEL.split("+")):
    for part, pivot, count, data in model_parts(model, k == 0):
        name = part if k == 0 else f"{part}{k + 1}"
        parts.append((name, pivot, count, data))
        print(f"TFM part {name}: {count // 3} tris, pivot {tuple(round(v, 4) for v in pivot)}")

crops = frame_crops(FRAMES)
with open(OUT, "wb") as f:
    f.write(b"TFM1" + struct.pack("<II", len(parts), len(crops)))
    for c in crops:
        f.write(struct.pack("<4h", *c))
    for part, pivot, count, data in parts:
        f.write(part.encode().ljust(16, b"\0") + struct.pack("<3fI", *pivot, count) + data)
print(f"TFM wrote {OUT}: {len(parts)} parts, {len(crops)} crops")
