#!/usr/bin/env python3
"""Pack the HD TS buildings (resources/custom-art/ts-buildings-hd/<src>/) and units
(resources/custom-art/ts-units-hd/<src>/) into the mod tree.

Each source folder holds buildings drawn on RA's square grid, the plot centred in the canvas
(-trim.png masks sit beside every frame and are not packed). A building's tileset frames are
either finished frames taken as they are, or composed: the building (healthy, damaged) with
overlays drawn over it, per state the runs in order (the idle loop, then the active run when the
building has one), each frame carrying every overlay's frame i mod its length, so a one-frame
overlay holds still. The damaged block starts where the healthy one ends, which is where
Shape_Number looks for it (the largest end of the IDLE and ACTIVE ranges in bdata.cpp).

Written per building, to the asset pack scripts/asset_packs.py routes each name to (the
TS-HD-Graphics-Pack), its tileset XML patched in place:
  <INI>.ZIP       the tileset frames
  <INI>MAKE.ZIP   the build-up, when the building builds up on the map
Units go to UNITS/, and a building's concrete apron is cut from its layer into 128 px ground
tiles, one per cell of its smudge, the same in every theatre. A unit whose shells
leave a barrel drawn in its frames also writes redalert/<ini>_muzzle.h: the barrel tip per
turret facing, in leptons from the unit's position, read from the art's muzzle table.

The canvas is padded evenly to a height that is a multiple of 16, so the classic stub
(canvas x 3/16, scripts/ts_stub_dims.json) is a whole number and the plot stays centred.
Pixels at alpha 4 or less are cleared: they are invisible, and a veil of them over the
canvas would stop every frame cropping.

A vehicle marked contact_shadow trades its art's cast shadow (pure black, as long as a building's)
for EA's vehicle shadow (ts_reshadow.py's drop_shadow), on the frames that carry one. Walkers
keep their art's own shadows.

Usage: ts_pack_hd_buildings.py [INI ...]   (buildings, units and aprons by ini; none = all)
License: GPL v3.
"""
import functools, io, json, math, os, re, sys, zipfile
import numpy as np
from PIL import Image, ImageFilter

import asset_packs
from ts_reshadow import drop_shadow, EA_DX, EA_DY

SCRIPTS = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(SCRIPTS, "..", "resources", "custom-art", "ts-buildings-hd")
UNITS_SRC = os.path.join(SCRIPTS, "..", "resources", "custom-art", "ts-units-hd")
REDALERT = os.path.join(SCRIPTS, "..", "redalert")
THEATRES = ("TEMPERATE", "SNOW", "INTERIOR")
STUB_MANIFEST = f"{SCRIPTS}/ts_stub_dims.json"
HAZE_ALPHA = 4
BOX_RIM = 2
CELL = 128
OPAQUE_ALPHA = 250  # a copy drawn over its own opaque px leaves them unchanged
# The units' black outline antialiases this far out from the solid body; a cast shadow is what
# lies beyond, and a frame with fewer such pixels than CAST_SHADOW_MIN_PX has none.
OUTLINE_PX = 2
CAST_SHADOW_MIN_PX = 500

# The launcher recolours every green of a building to its owner's colour, so Tiberium seen in a building is
# drawn in the lime TD's silo shows in game (hue ~80): its fill's dark, middle and light tones.
TIBERIUM_RAMP = np.array([[93.0, 134.0, 28.0], [161.0, 213.0, 53.0], [190.0, 239.0, 91.0]])
ORE_RAMP = np.array([[70.0, 48.0, 14.0], [196.0, 146.0, 48.0], [250.0, 216.0, 120.0]])



# The war factory's hazard stripes, on the lane from its door (x 160-316, y 370-416 of its source canvas).
# The apron under them is ground art, which the launcher never recolours, so the stripes there and on the
# build-up that shows the same lane are all burnt to the gold the launcher makes of that green ramp,
# (v, 0.82v, 0), and the two meet without a seam. Hazard markings are yellow in TS whoever owns them.
WEAP_LANE = (160, 370, 316, 416)


@functools.lru_cache(None)
def body_shifts(src, count, cy):
    """Per unit frame, the (dx, dy) that centres its opaque body (alpha 200 and up) across the canvas and at height
    cy: a model whose origin sits off its body then turns, and lands, about its middle."""
    out = []
    for i in range(count):
        a = np.asarray(Image.open(os.path.join(UNITS_SRC, src, "frames", f"{src}-{i:04d}.png")))[..., 3]
        ys, xs = np.where(a >= 200)
        out.append((round(a.shape[1] / 2 - (xs.min() + xs.max() + 1) / 2), round(cy - (ys.min() + ys.max() + 1) / 2)))
    return out


def with_body(src, count, cy, per=1):
    """A per-frame recolour moving frame n as body_shifts moves body frame n // per: the body itself, or a layer
    drawn over it with per frames to each facing."""
    return lambda n, img: shift_by(*body_shifts(src, count, cy)[n // per])(img)


def shift_by(dx, dy):
    """A recolour that moves a frame's art dx px right and dy px down on the same canvas."""
    def shift(img):
        out = Image.new("RGBA", img.size, (0, 0, 0, 0))
        out.alpha_composite(img, (dx, dy))
        return out
    return shift


def shrink_about(scale, anchor):
    """A recolour that shrinks a frame by scale about anchor (canvas px), on the same canvas: art made wider than
    its plot fits it, the anchor (its foundation's front middle) staying put."""
    def shrink(img):
        w, h = round(img.width * scale), round(img.height * scale)
        small = img.convert("RGBa").resize((w, h), Image.LANCZOS).convert("RGBA")
        out = Image.new("RGBA", img.size, (0, 0, 0, 0))
        out.alpha_composite(small, (round(anchor[0] * (1 - scale)), round(anchor[1] * (1 - scale))))
        return out
    return shrink


def lane_gold(img):
    """The lane's house green, antialiased edges included, as gold: a pixel's green beyond its red
    and blue is the stripe's share of it, and that share turns from (0, e, 0) to (e, 0.82e, 0)."""
    a = np.asarray(img).copy()
    x0, y0, x1, y1 = WEAP_LANE
    box = a[y0:y1, x0:x1].astype(np.int32)
    r, g, b = box[..., 0].copy(), box[..., 1].copy(), box[..., 2].copy()
    e = g - np.maximum(r, b)
    hit = (box[..., 3] > 0) & (e > 4)
    box[hit, 0] = np.minimum(r[hit] + e[hit], 255)
    box[hit, 1] = np.maximum(r[hit], b[hit]) + np.round(e[hit] * 0.82)
    a[y0:y1, x0:x1] = box.astype(np.uint8)
    return Image.fromarray(a, "RGBA")


# The Mobile War Factory's lane in front of its door (x 177-305, y 384-415 of its source canvas), drawn as white
# squares on its apron, under-door floor and last build-up frame; it takes the War Factory's stripes, cut from
# inside their painted area (x 164-312, y 376-412).
MWF_LANE = (177, 384, 306, 416)
WEAP_STRIPES_ORIGIN = (165, 377)


def mwf_lane(img):
    """The white lane squares painted with the War Factory's gold-and-black lane, keeping the light and shadow on
    them; the thin seams between squares don't darken the stripes. Frames without the squares pass unchanged."""
    a = np.asarray(img).astype(np.float32)
    x0, y0, x1, y1 = MWF_LANE
    box = a[y0:y1, x0:x1]
    lum = box[..., :3].mean(-1)
    if not (lum > 240).any():
        return img
    light = np.max([np.roll(np.pad(lum, ((0, 0), (3, 3)), mode="edge"), d, axis=1)[:, 3:-3] for d in range(-3, 4)],
                   axis=0) / 255
    weap = np.asarray(lane_gold(Image.open(os.path.join(SRC, "tsweap", "bib", "war-factory-bib-00.png"))
                                .convert("RGBA")), np.float32)
    wx, wy = WEAP_STRIPES_ORIGIN
    box[..., :3] = weap[wy:wy + y1 - y0, wx:wx + x1 - x0, :3] * light[..., None]
    return Image.fromarray(np.clip(a, 0, 255).round().astype(np.uint8), "RGBA")


def glass_lines(path):
    """How much the dark panel lines on a building's glass darken what lies under them, per pixel (1 where
    there is no line): a stroke darker than its surroundings, the glass's fainter texture left out."""
    a = np.asarray(Image.open(path).convert("RGBA")).astype(np.float32)
    lum = np.clip(a[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32), 0, 255).astype(np.uint8)
    med = Image.fromarray(lum).filter(ImageFilter.MedianFilter(3))
    m = np.asarray(med).astype(np.float32)
    around = np.asarray(med.filter(ImageFilter.GaussianBlur(3))).astype(np.float32)
    depth = np.clip(around - m, 0, None) / np.maximum(around, 1) - 0.05
    return np.clip(1 - 4 * np.clip(depth, 0, None), 0.2, 1)


SILO_GLASS_LINES = glass_lines(os.path.join(SRC, "tssilo", "silo", "silo-00.png"))


def tiberium(img, ramp=TIBERIUM_RAMP):
    """Tiberium as TD's silo shows it: a smooth glow, darker towards its edge, on TD's ramp. A median
    filter takes out the render's grain; the silo glass's panel lines lie over it."""
    a = np.asarray(img).astype(np.float32)
    body = a[..., 3] > 0
    if not body.any():
        return img
    lum = np.clip(a[..., :3] @ np.array([0.299, 0.587, 0.114], np.float32), 0, 255).astype(np.uint8)
    lum = np.asarray(Image.fromarray(lum).filter(ImageFilter.MedianFilter(5))).astype(np.float32)
    lo, hi = np.percentile(lum[body], [5, 95])
    t = np.clip((lum - lo) / max(hi - lo, 1.0), 0, 1)
    soft = Image.fromarray((body * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(9))
    rim = np.clip((np.asarray(soft).astype(np.float32) / 255 - 0.5) * 2, 0, 1)
    t = np.clip(0.1 + 0.55 * t + 0.3 * rim, 0, 1)[..., None]
    lower = ramp[0] + (ramp[1] - ramp[0]) * (t / 0.5)
    upper = ramp[1] + (ramp[2] - ramp[1]) * ((t - 0.5) / 0.5)
    a[..., :3] = np.where(t < 0.5, lower, upper) * SILO_GLASS_LINES[..., None]
    return Image.fromarray(np.clip(a.round(), 0, 255).astype(np.uint8), "RGBA")


# ini: the source folder, the build-up as (path prefix, frames) or None, and the tileset
# frames, either frames=(path prefix, count) or base=path prefix with runs=[(frames,
# overlays)], overlays as (path prefix, healthy frames, damaged frames[, recolour]), recolour
# a function applied to the overlay before it is drawn. blocks=[overlays, ...]
# repeats the whole healthy + damaged set once per entry with those overlays drawn first.
# pad_bottom / pad_top add that many transparent px under / over every frame and crop_top cuts
# that many empty px off the top, for art drawn on a plot of another depth than the building's own (the canvas
# centres on the building's plot); crop=(x0, y0, x1, y1) cuts every frame to that box, which holds all the art. repeat=n plays the frames n times over (one set for both states), and
# recolour / make_recolour apply a function to every tileset / build-up frame as it loads.
# box=(x0, y0, x1, y1) is the building's whole BSIZE box on the source canvas: every frame becomes exactly that
# box, so the canvas is the box; it may run past the source's edges, and only cast shadow and the art's 2 px
# antialiased rim may fall outside it. cells=(w, h) ships every frame on w x h whole cells centred on the plot,
# under the same rule; east=px keeps art that sat half a classic px east on an odd-width stub where it was.
# strip=(x0, x1) keeps only the opaque px between those canvas columns, a copy of part of a layer to sort apart;
# strip=(x0, x1, y1) also drops the rows from y1 down.
# make_pick takes those build-up frames, in that order, instead of all of them.
# then=(path prefix, count) appends those frames after the tileset; then_over=(path prefix, frame) draws that
# one frame over each of them.
# Paths take -NN.png.
BUILDINGS = {
    "TSFACT": dict(src="tsfact", make=("build-up/construction-yard-build", 32),
                   base="yard/construction-yard", runs=[
        # idle: fans turning, the door lamp sweeping, the roof lamps pulsing
        (30, [("A-fans/construction-yard-fans", range(0, 10), range(10, 20)),
              ("B-door-lamp/construction-yard-door-lamp", range(0, 10), range(10, 20)),
              ("C-roof-lamps/construction-yard-roof-lamps", range(0, 15), range(15, 30))]),
        # active, while a placed building goes up: the hangar lights up and the claw builds a
        # crate; the roof lamps hold steady and the door lamp is off (the producing art covers it)
        (20, [("A-fans/construction-yard-fans", range(0, 10), range(10, 20)),
              ("C-roof-lamps/construction-yard-roof-lamps", [8], [23]),
              ("D-producing/construction-yard-producing", range(0, 20), range(0, 20))]),
    ], cells=(3, 3), east=2),
    # one block per turbine level (1, 2, 3 pods), each 12 healthy then 12 damaged frames of
    # the tower's lights and the pods turning: the block Shape_Number picks by UpgradeLevel
    "TSPOWR": dict(src="tspowr", make=("build-up/power-plant-build", 24),
                   frames=("loop/power-plant-loop", 72), cells=(2, 3)),
    # the turbine's placement ghost; it never stands on the map, it installs into a plant
    "TSTURB": dict(src="tspowr", make=None, frames=("pod-128/power-pod", 2)),
    # one block per fill level (empty, a third, two thirds, full: the Tiberium through the glass),
    # each the lamps' 16-frame loop healthy then damaged: the block Shape_Number picks by how
    # full the house's storage is
    # the bunkers on the 2x1 plot row: the art is drawn on a 2x2, its foundation's south edge on
    # the south edge, so 128 px under it centres the canvas on the 2x1 with the bib row in front.
    # Idle: the flag waving (7) under the entrance lamps and the mast's beacon (8): 56 frames
    "TSPILE": dict(src="tspile", make=("build-up/barracks-build", 24), base="building/barracks", runs=[
        (56, [("C-flag/barracks-flag", range(0, 7), range(7, 14)),
              ("A-lamps/barracks-lamps", range(0, 8), range(8, 16)),
              ("B-beacon/barracks-beacon", range(0, 8), range(8, 16))]),
    ], pad_bottom=128, cells=(3, 3)),
    # TS's wedge its own way round, drawn on a 3x1 row: 128 px over it centre the canvas on the 3x2
    # plot, the wedge on the south row, the fins and dome in the north row, the bib row in front.
    # Idle: the dome's panels pulse (8), healthy then damaged.
    "TSTECH": dict(src="tstech", make=("build-up/tech-center-build", 24),
                   frames=("loop/tech-center-loop", 16), pad_top=128, cells=(3, 3)),
    # The silo on its 2x1 plot row, the bib row in front: drawn on a 2x2 with the silo in the south row, so 128 px
    # under it centre the canvas on that row. Its four levels hold Tiberium, then ore (TF_Fill_Set).
    "TSSILO": dict(src="tssilo", make=("build-up/silo-build", 24), base="silo/silo",
                   blocks=[[("A-tiberium/silo-tiberium", [lv], [lv + 4], fill)]
                           for fill in (tiberium, functools.partial(tiberium, ramp=ORE_RAMP)) for lv in range(4)],
                   runs=[(16, [("B-lamps/silo-lamps", range(0, 16), range(16, 32))])], pad_bottom=128),
    # The refinery turned 22.5 degrees on its 4x3 plot. Idle: the dock lamps (16), healthy then
    # damaged; the flare stack's fire is its own layer (20 lit frames, then 20 empty).
    "TSPROC": dict(src="tsproc", make=("build-up/refinery-build", 24), frames=("loop/refinery-loop", 32),
                   cells=(4, 5)),
    "TSPROCFR": dict(src="tsproc", make=None, frames=("B-fire/refinery-fire", 40), cells=(4, 5)),
    # its front: the building in front of the dock lane, the idle loop's frames masked to it, drawn over a docked
    # truck so it backs in under the deck
    "TSPROCNF": dict(src="tsproc", make=None, frames=("front/refinery-front", 32), cells=(4, 5)),
    # The war factory on its 3x4 plot, door south: RA's 3x3 war factory slot with an empty row behind it, the art on
    # 4x4 whole cells centred on it (the build-up's raised poles reach into the empty row). Its body is
    # the door bay with the building's ground shadow, under units; the near face (the rest of the building,
    # with the door lamps (16, a four-lamp run), the roof lamps (8) and the fans (4) over 32 idle steps) and the roll-up door
    # draw over a vehicle in the bay. The under-door is the doorway seen with the door up, and its build-up the 26
    # frames of TS's GTWEAPMK order.
    "TSWEAP": dict(src="tsweap", make=("build-up/war-factory-build", 26), make_recolour=lane_gold,
                   base="building-bay/war-factory-bay", runs=[(32, [])], pad_bottom=128, cells=(4, 4)),
    "TSWEAPNF": dict(src="tsweap", make=None, base="2-over-units/war-factory-over", runs=[
        (32, [("A-lamps/war-factory-lamps", range(0, 16), range(16, 32)),
              ("B-lamps/war-factory-lamps-b", range(0, 8), range(8, 16)),
              ("C-fans/war-factory-fans", range(0, 4), range(4, 8))]),
    ], pad_bottom=128, cells=(4, 4)),
    "TSWEAPDR": dict(src="tsweap", make=None, frames=("D-door/war-factory-door", 9), repeat=2, pad_bottom=128,
                     cells=(4, 4)),
    "TSWEAPUD": dict(src="tsweap", make=None, frames=("1-under-door/war-factory-under", 2), repeat=2, pad_bottom=128,
                     cells=(4, 4)),
    # The deployed Mobile War Factory on the War Factory's 3x4 plot, the door south on the middle cell, in the
    # same layers. Idle on the near face: fans (5), the side lights steady and the roof lamps lighting in a line (8),
    # re-timed by ts_light_runs.py; 120 steps.
    "TSDWEAP": dict(src="tsdweap", make=("build-up/mobile-war-factory-build", 19), make_recolour=mwf_lane,
                    base="building-bay/mobile-war-factory-bay", runs=[(120, [])], pad_bottom=128, cells=(4, 3)),
    "TSDWEAPNF": dict(src="tsdweap", make=None, base="2-over-units/mobile-war-factory-over", runs=[
        (120, [("A-fans/mobile-war-factory-fans", range(0, 5), range(5, 10)),
               ("B-lights-run/mobile-war-factory-lights", range(0, 12), range(12, 24)),
               ("C-lamps-run/mobile-war-factory-lamps", range(0, 8), range(8, 16))]),
    ], pad_bottom=128, cells=(4, 3)),
    "TSDWEAPDR": dict(src="tsdweap", make=None, frames=("D-door/mobile-war-factory-door", 12), repeat=2, pad_bottom=128,
                      cells=(4, 3)),
    "TSDWEAPUD": dict(src="tsdweap", make=None, frames=("1-under-door/mobile-war-factory-under", 2), repeat=2,
                      pad_bottom=128, recolour=mwf_lane, cells=(4, 3)),
    # The radar on its 2x4 box: the pads on the south row, the tower, dish and antennas over the three rows behind.
    # Idle: the dish turning there and back (28), healthy then damaged.
    "TSRADR": dict(src="tsradr", make=("build-up/radar-build", 26), frames=("loop/radar-loop", 56),
                   box=(0, -88, 256, 424)),
    # The deployed Mobile Sensor Array on its 1x1 plot, broadside, the mast at its west end. Idle: the
    # head's flash (5), healthy then damaged. The build-up is the vehicle settling and raising the mast.
    "TSDPSA": dict(src="tsdpsa", make=("build-up/sensor-array-build", 36), frames=("loop/sensor-array-loop", 10),
                   cells=(2, 3)),
    # The service depot turned a quarter on its 3x3 plot: the gantry across the back two rows, the pad in
    # front of it. Idle: the guide lights (5) and the hood's glow (7) together over 35 steps, healthy then
    # damaged; while it repairs, the pad's flash (7 healthy, 7 damaged) is its own layer.
    "TSDEPT": dict(src="tsdept", make=("build-up/depot-build", 19), frames=("loop/depot-loop", 70)),
    "TSDEPTRP": dict(src="tsdept", make=None, frames=("D-flash/depot-flash", 14)),
    # The helipad on its 2x2 plot, the machinery down the west side, raised half a cell: 128 px under it put the
    # landing circle a quarter cell above the plot's centre. Idle: the pad's lights (8), healthy then damaged.
    "TSHPAD": dict(src="tshpad", make=("build-up/helipad-build", 24), frames=("loop/helipad-loop", 16),
                   pad_bottom=128),
    # The upgrade center on a 2x2 plot with a bib row in front (TS's 2x3), its sockets and plugs to the south: its
    # art, drawn on the 2x3, takes 128 px under it so the canvas centres on the 2x2. Idle without plugs: the dish,
    # lamps and slot over 40 steps, healthy then damaged; the plugs are their own layer, TSPLUGP.
    "TSPLUG": dict(src="tsplug", make=("build-up/upgrade-center-build", 24), base="base/none/upgrade-center-none",
                   runs=[(40, [("A-dish/upgrade-center-dish", range(0, 20), range(20, 40)),
                               ("B-lamps/upgrade-center-lamps", range(0, 10), range(10, 20)),
                               ("C-slot/upgrade-center-slot", range(0, 8), range(8, 16))])], pad_bottom=128,
                   cells=(3, 4)),
    # The plugs over it, each on the building's canvas with its shadow: the right socket's ion, pods and seeker, then
    # the left's, each 15 healthy frames and 1 damaged (building.cpp TF_Plug_Layer_Frame numbers them).
    "TSPLUGP": dict(src="tsplug", make=None, sequence=[
        (f"plug-layers/{socket}/{plug}/{plug}-{socket}", 16)
        for socket in ("right", "left") for plug in ("ion-cannon-uplink", "drop-pod-node", "seeker-control")],
        pad_bottom=128, cells=(3, 4)),
    # The plugs' placement ghosts (never on the map: a plug installs into an upgrade center), healthy
    # and damaged, standing in the right-hand socket's window.
    "TSPION": dict(src="tsplug", make=None, frames=("plugs/ion-cannon-uplink/ion-cannon-uplink", 16), pick=(0, 15)),
    "TSPODS": dict(src="tsplug", make=None, frames=("plugs/drop-pod-node/drop-pod-node", 16), pick=(0, 15)),
    "TSSEEK": dict(src="tsplug", make=None, frames=("plugs/seeker-control/seeker-control", 16), pick=(0, 15)),
    # The dropship bay on the deck's 3x2 plot (its art's 3x3 has antennas in the north row), the ramp to the
    # south; cut and padded so the canvas centres on the deck. Idle: the dish (20), the pad's lights (20).
    "TSDROP": dict(src="tsdrop", make=("build-up/dropbay-build", 19), base="building/dropbay", runs=[
        (20, [("A-dish/dropbay-dish", range(0, 20), range(20, 40)),
              ("B-lights/dropbay-lights", range(0, 20), range(20, 40))])], crop=(120, 64, 648, 512),
                   pad_bottom=64, cells=(4, 4), east=3),
    # The Tick Tank dug in, on its 1x1 plot where the tank stood: in the turret layout Shape_Number reads (32
    # facings x {idle, recoil, damaged idle, damaged recoil}), the body one frame per state; the turret its own
    # layer (TSTICKT), drawn in place over either state. The build-up is the deploy, played backwards to pack up.
    "TSTICK": dict(src="tstick", make=("build-up/tick-tank-dug-in-build", 25), frames=("building/tick-tank-dug-in", 2),
                   pick=[0] * 64 + [1] * 64),
    "TSTICKT": dict(src="tstick", make=None, frames=("turret/tick-tank-dug-in-turret", 32), pick=list(range(32)) * 4),
    # The Artillery deployed, broadside on its 1x1 plot: the base in the turret layout, the pedestal and raised gun
    # its own layer (TSART2DT) at 32 facings. The build-up is the outriggers dropping and the gun rising.
    "TSART2D": dict(src="tsart2d", make=("build-up/artillery-deployed-build", 16),
                    frames=("building/artillery-deployed", 2), pick=[0] * 64 + [1] * 64, cells=(4, 4)),
    "TSART2DT": dict(src="tsart2d", make=None, frames=("turret/artillery-deployed-turret", 32),
                     pick=list(range(32)) * 4, cells=(4, 4)),
    # The Mobile Stealth Generator deployed, broadside on its 1x1 plot. Idle: the ball's panels pulse (10), healthy
    # then damaged. The build-up is the legs dropping and the solar panels rising.
    "TSSGEND": dict(src="tssgend", make=("build-up/stealth-generator-deployed-build", 20),
                    frames=("idle/stealth-generator-deployed-idle", 20), cells=(3, 2)),
    # The EMP cannon's mound on its 2x2 plot, healthy and damaged, with the head as its own layer. The
    # build-up is every other frame of the 24 delivered, ending on the finished mound: 13 frames, the last
    # three of which carry the head (building.cpp seats it from build-up stage 10).
    "TSPULS": dict(src="tspuls", make=("build-up/pulse-cannon-build", 24), make_pick=[*range(0, 24, 2), 23],
                   frames=("building/pulse-cannon", 2), cells=(2, 2)),
    # The head in 32 facings, drawn in place over the mound on the mound's canvas. building.cpp draws it
    # TSPULS_TURRET_Y (10 classic px, 53 canvas px) lower than the mound, so it is packed 53 px higher.
    "TSPULST": dict(src="tspuls", make=None, frames=("head/pulse-cannon-head", 32), crop_top=53, pad_bottom=53,
                    cells=(2, 3)),
    # The Firestorm generator on its 3x2 plot: the dome raised, the pit's lightning and the fins' lamps
    # playing (48), healthy then damaged; then the building still with the dome closed, healthy and damaged, for
    # low power.
    "TSFGEN": dict(src="tsfgen", make=("build-up/firestorm-generator-build", 19),
                   frames=("loop/firestorm-generator-loop", 96), then=("building/firestorm-generator", 2),
                   then_over=("A-dome/firestorm-generator-dome", 0)),
    # A Firestorm wall section on its cell, in the wall view: the neighbour mask (N1 E2 S4 W8), +16
    # damaged, +32 with the field on. 2x2 cells centred on its cell keep the shadow and joining brackets.
    "TSFSDF": dict(src="tsfsdf", make=None, frames=("wall/firestorm-wall", 64), cells=(2, 2)),
    # The limpet mine dug in on its cell: its lens flashing (10), healthy then damaged. The build-up is
    # all 42 of TS's DLIMPMK frames, the drone landing and digging in.
    "TSDLIMP": dict(src="tsdlimp", make=("build-up/limpet-mine-build", 42), frames=("loop/limpet-mine-loop", 20)),
}

# The Temple, turned 25 degrees, spans 236 px either side of its foundation's front middle (288, 608) on the delivered
# canvas: 0.80 brings it inside its 3-wide plot (x 96-480).
TEMPLE_FIT = shrink_about(0.80, (288, 608))
# The turned Stealth Generator's damaged rubble reaches 6 px past its plot's west edge: 0.96 about its front middle
# (224, 320) fits it.
STEALTH_FIT = shrink_about(0.96, (224, 320))
# The Missile Silo stands on its south row and bib: 40 px down brings its top from the headroom row onto its plot.
SILO_FIT = shift_by(0, 40)
# The Tech Center's slab reaches 8 px past its plot's east edge: 0.93 about its front middle (160, 320) fits it.
TECH_FIT = shrink_about(0.93, (160, 320))

# TS Nod's buildings (TSN*), each on its delivered canvas grown to whole cells, the plot still centred. Each overlay
# runs its healthy frames then the same number damaged; under= is a ground layer drawn beneath the building.
def _nod(src, name, build, cells, runs, **extra):
    return dict(dict(src=src, make=(f"build-up/{name}-build", build), base=f"building/{name}", runs=runs, cells=cells),
                **extra)


def _halves(path, n):
    return (path, range(0, n), range(n, 2 * n))


BUILDINGS.update({
    "TSNPOWR": _nod("tsnpowr", "nod-power-plant", 19, (3, 3),
                    [(9, [_halves("A-lights/nod-power-plant-lights", 9)])]),
    "TSNAPWR": _nod("tsnapwr", "nod-advanced-power-plant", 19, (4, 3),
                    [(9, [_halves("A-lights/nod-advanced-power-plant-lights", 9)])]),
    "TSNHAND": _nod("tsnhand", "hand-of-nod", 20, (4, 3),
                    [(60, [_halves("A-sparkle/hand-of-nod-sparkle", 10), _halves("B-lamps/hand-of-nod-lamps", 12)])]),
    "TSNRADR": _nod("tsnradr", "nod-radar", 20, (4, 3), [(24, [_halves("A-dish/nod-radar-dish", 24)])]),
    "TSNHPAD": _nod("tsnhpad", "helipad", 20, (3, 3), [(46, [_halves("A-lights/helipad-lights", 46)])],
                    under="bib/helipad-bib"),
    "TSNTECH": _nod("tsntech", "tech-center", 18, (3, 3), [(10, [_halves("A-lights/tech-center-lights", 10)])],
                    recolour=TECH_FIT, make_recolour=TECH_FIT, pad_bottom=128),
    "TSNSTLH": _nod("tsnstlh", "stealth-generator", 20, (4, 3),
                    [(4, [_halves("A-traces/stealth-generator-A", 4)])], recolour=STEALTH_FIT, make_recolour=STEALTH_FIT),
    # The temple's 3x4 plot on a 3x3 box with a walk-behind row: 128 px under it raise the art half a cell.
    "TSNTMPL": _nod("tsntmpl", "temple", 18, (5, 7), [(16, [_halves("A-scanner/temple-A", 16)])], pad_bottom=128,
                    recolour=TEMPLE_FIT, make_recolour=TEMPLE_FIT),
    "TSNWAST": _nod("tsnwast", "waste", 20, (3, 4),
                    [(40, [_halves("A-waste/waste-A", 20), _halves("B-lamps/waste-B", 8)])], under="bib/waste-bib"),
    # Idle: the lamps (10); active: the launch (11), the flaps opening, the missile rising and the flaps closing.
    "TSNMISL": _nod("tsnmisl", "silo", 19, (3, 3), [(10, [_halves("B-lamps/silo-B", 10)]),
                                                    (11, [_halves("A-launch/silo-A", 11)])],
                    recolour=SILO_FIT, make_recolour=SILO_FIT, pad_bottom=128),
    "TSNOBEL": _nod("tsnobel", "obelisk", 20, (2, 3), [(12, [_halves("A-glow/obelisk-A", 12)])]),
    # A laser fence section, its frames in NTFNCE's order: east-west with end glows (none, west, east, both), then
    # north-south (none, south, north, both), then the beams-off and damaged strips.
    "TSNFNCE": dict(src="tsnpost", make=None, frames=("fence/laser-fence", 16), cells=(2, 3)),
    # The crystal's charge, drawn over the Obelisk as it charges: 12 stages healthy, then damaged.
    "TSNOBELB": dict(src="tsnobel", make=None, frames=("B-charge/obelisk-B", 24), cells=(2, 3)),
    "TSNPOST": _nod("tsnpost", "laser-post", 13, (2, 3), [(84, [_halves("A-crackle/laser-post-A", 12),
                                                               _halves("B-sparks/laser-post-B", 14)])]),
    # The laser turret and SAM site in the Tick Tank's turret layout: the body one frame per state, the gun or
    # launcher its own layer (TSNLASRT, TSNSAMT) at 32 facings x {idle, recoil, damaged idle, damaged recoil}.
    "TSNLASR": dict(src="tsnlasr", make=("build-up/laser-turret-build", 21), frames=("building/laser-turret", 2),
                    pick=[0] * 64 + [1] * 64, cells=(2, 3)),
    "TSNLASRT": dict(src="tsnlasr", make=None, frames=("gun/laser-turret-gun", 32), pick=list(range(32)) * 4,
                     cells=(2, 3)),
    "TSNSAM": dict(src="tsnsam", make=("build-up/sam-site-build", 16), frames=("building/sam-site", 2),
                   pick=[0] * 64 + [1] * 64, cells=(2, 3)),
    "TSNSAMT": dict(src="tsnsam", make=None, cells=(2, 3),
                    sequence=[("launcher/sam-site-launcher", 32)] * 2 + [("launcher/sam-site-launcher-damaged", 32)] * 2),
    # The war factory in TSWEAP's layers: the bay (pads on the floor, the apron beneath) under units, the near face and
    # the door over them; the door's 10 stages healthy then damaged.
    # Its 3x4 plot on TSWEAP's 3x3 box with the empty row behind: 128 px under it raise the art half a cell.
    "TSNWEAP": _nod("tsnweap", "nod-war-factory", 22, (4, 6), [(32, [_halves("A-pads/nod-war-factory-pads", 16)])],
                    base="building-bay/nod-war-factory-bay", under="bib/nod-war-factory-bib", pad_bottom=128),
    "TSNWEAPNF": dict(src="tsnweap", make=None, base="2-over-units/nod-war-factory-over", runs=[(32, [])],
                      pad_bottom=128, cells=(4, 6)),
    "TSNWEAPDR": dict(src="tsnweap", make=None, frames=("B-door/nod-war-factory-door", 20), pad_bottom=128,
                      cells=(4, 6)),
    "TSNWEAPUD": dict(src="tsnweap", make=None, frames=("1-under-door/nod-war-factory-under", 2), repeat=2,
                      pad_bottom=128, cells=(4, 6)),
})
BUILDINGS["TSNWEAPNU"] = BUILDINGS["TSNWEAPNF"]
# The Obelisk facing north, east and west: TSNOBEL's layers from its turned renders.
# Facing east or west its tower leans across the plot, so those renders are 64 px wider each side, on 3 cells, moved
# 28 px towards the plate so the whole tower, crystal included, is centred on its plot.
for _way, _cells, _dx in (("N", (2, 3), 0), ("E", (3, 3), 28), ("W", (3, 3), -28)):
    _move = dict(recolour=shift_by(_dx, 0), make_recolour=shift_by(_dx, 0)) if _dx else {}
    BUILDINGS[f"TSNOBEL{_way}"] = dict(BUILDINGS["TSNOBEL"], src=f"tsnobel{_way.lower()}", cells=_cells, **_move)
    BUILDINGS[f"TSNOBEL{_way}B"] = dict(BUILDINGS["TSNOBELB"], src=f"tsnobel{_way.lower()}", cells=_cells, **_move)
# The Nod door frame stops above the doorway's sill (rows 461-464), which would draw across a vehicle driving out.
BUILDINGS["TSNWEAPNP"] = dict(BUILDINGS["TSNWEAPNF"], strip=(144, 368, 461))
# The open-door near face is the same layer: the door is its own layer here.
BUILDINGS["TSWEAPNU"] = BUILDINGS["TSWEAPNF"]
BUILDINGS["TSDWEAPNU"] = BUILDINGS["TSDWEAPNF"]
# The near face's door frame (the pillars and the roof over the door), sorted over a vehicle in the bay while the
# rest of the face sorts as the building does; as wide as the widest vehicle the bay seats (the MCV).
BUILDINGS["TSWEAPNP"] = dict(BUILDINGS["TSWEAPNF"], strip=(144, 368))
BUILDINGS["TSDWEAPNP"] = dict(BUILDINGS["TSDWEAPNF"], strip=(144, 368))

# ini: the source folder and the frames (path prefix, count) on the unit's own canvas. root
# overrides the folder the source sits in, digits the frame number's width, and muzzle names the
# art's table of barrel tips (frame, facing, canvas x, canvas y) for the generated header. kind is
# the art folder (UNITS unless named); centred crops every frame about the canvas centre;
# contact_shadow swaps the art's cast shadow for EA's vehicle shadow; recolour_each(n, img) adjusts frame n.
def _voxel_unit(src, count, **extra):
    return dict(root=UNITS_SRC, src=src, frames=(f"frames/{src}", count), digits=4, centred=True, **extra)


UNITS = {
    "TSHARV": dict(src="tsproc", frames=("harvester/harvester", 64)),
    "TSTITN": dict(root=UNITS_SRC, src="tstitn", frames=("frames/tstitn", 128), digits=4,
                   muzzle="3d/muzzle.txt"),
    "TSTITNBAY": dict(root=UNITS_SRC, src="tstitn", frames=("bay/tstitn-bay", 1), digits=4),
    "TSMCV": dict(root=UNITS_SRC, src="tsmcv", frames=("frames/tsmcv", 32), digits=4, contact_shadow=True),
    "TSSMEC": dict(root=UNITS_SRC, src="tssmec", frames=("frames/tssmec", 128), digits=4),
    "TS4TNK": _voxel_unit("ts4tnk", 64, contact_shadow=True),
    "TSAPC": _voxel_unit("tsapc", 64, contact_shadow=True),
    "TSCARRY": _voxel_unit("tscarry", 32),
    "TSHMEC": _voxel_unit("tshmec", 256),
    "TSHVR": _voxel_unit("tshvr", 96),
    "TSLPST": _voxel_unit("tslpst", 32, contact_shadow=True),
    "TSMEMP": _voxel_unit("tsmemp", 32, contact_shadow=True),
    "TSMEMPFX": dict(root=UNITS_SRC, src="tsmemp", frames=("fx/tsmempfx", 12), digits=4, centred=True, kind="VFX"),
    "TSMWAR": _voxel_unit("tsmwar", 32, contact_shadow=True),
    "TSORCA": _voxel_unit("tsorca", 32),
    "TSORCAB": _voxel_unit("tsorcab", 32),
    "TSORCATRAN": _voxel_unit("tsorcatran", 32),
    "TSSAPC": _voxel_unit("tssapc", 177),
    "TSSONIC": _voxel_unit("tssonic", 64, contact_shadow=True),
    "TSSUBTANK": _voxel_unit("tssubtank", 177, contact_shadow=True,
                              barrel_muzzle=dict(table="muzzle.txt", sets=((0, 32),))),
    "TSTTNK": _voxel_unit("tsttnk", 64, contact_shadow=True),
    "TSDSHP": dict(root=UNITS_SRC, src="tsdshp", frames=("frames/tsdshp", 4), digits=4, kind="VFX"),
    "TSHUNT": _voxel_unit("tshunt", 8),
    "TSLIMP": _voxel_unit("tslimp", 20),
    "TSJUGG": _voxel_unit("tsjugg", 202, barrel_muzzle=dict(table="muzzle.txt", sets=((120, 32), (152, 32)))),
    "TSJUGGBAY": dict(root=UNITS_SRC, src="tsjugg", frames=("bay/tsjugg-bay", 15), digits=4, centred=True),
    "TSE1": _voxel_unit("tse1", 292),
    "TSE2": _voxel_unit("tse2", 292),
    "TSENGINEER": _voxel_unit("tsengineer", 292),
    "TSGHOST": _voxel_unit("tsghost", 292),
    "TSMEDIC": _voxel_unit("tsmedic", 307),
    "TSJUMPJET": _voxel_unit("tsjumpjet", 451),
    "TSE3": _voxel_unit("tse3", 292),
    "TSCYBORG": _voxel_unit("tscyborg", 292),
    "TSCYC2": _voxel_unit("tscyc2", 308),
    "TSMHIJACK": _voxel_unit("tsmhijack", 292),
    # The Cyborg Reaper walks on the walker ground line, as the Wolverine does: walk 0-95, standing 96-103, death 104-116.
    "TSREAPER": dict(root=UNITS_SRC, src="tsreaper", frames=("frames/tsreaper", 117), digits=4,
                     barrel_muzzle=dict(table="muzzle.txt", sets=((96, 8),), facing_first=True)),
    # TS Nod's vehicles and aircraft: 32 facings each.
    "TSBGGY": _voxel_unit("tsbggy", 32, contact_shadow=True),
    "TSBIKE": _voxel_unit("tsbike", 32, contact_shadow=True, barrel_muzzle=dict(table="muzzle.txt", sets=((0, 32),))),
    "TSART2": _voxel_unit("tsart2", 32, contact_shadow=True),
    "TSSTNK": _voxel_unit("tsstnk", 32, contact_shadow=True),
    "TSREPAIR": _voxel_unit("tsrepair", 32, contact_shadow=True),
    "TSWEED": _voxel_unit("tsweed", 32, contact_shadow=True),
    "TSSGEN": _voxel_unit("tssgen", 32, contact_shadow=True),
    "TSAPACHE": _voxel_unit("tsapache", 32, barrel_muzzle=dict(table="gun.txt", sets=((0, 32),))),
    # The Harpy's main rotor (facing x 8 + blade step), each blade frame placed on that facing's hub (rotor.txt).
    "TSAPACHER": dict(root=UNITS_SRC, src="tsapache", rotor=("rotor/tsapache-rotor", 8, "rotor.txt"), digits=4,
                      centred=True),
    # The Banshee's body centred at the Harpy's mean height on the canvas, so it sits on the Nod pad as the Harpy does;
    # its engine glow and lift jets (facing x 4 + flicker step) move with each facing's body.
    "TSSCRIN": _voxel_unit("tsscrin", 32, recolour_each=with_body("tsscrin", 32, 167)),
    "TSSCRINENG": dict(root=UNITS_SRC, src="tsscrin", frames=("engine/tsscrin-engine", 128), digits=4, centred=True,
                       recolour_each=with_body("tsscrin", 32, 167, per=4)),
    "TSSCRINLIFT": dict(root=UNITS_SRC, src="tsscrin", frames=("lift/tsscrin-lift", 128), digits=4, centred=True,
                        recolour_each=with_body("tsscrin", 32, 167, per=4)),
    "R2APOC": _voxel_unit("r2apoc", 64, contact_shadow=True),
    "R2PRIS": _voxel_unit("r2pris", 64, contact_shadow=True),
}

# smudge ini: the source folder, the apron's layer on its building's canvas, where the smudge's
# north-west cell starts on that canvas, and the smudge's size in cells (sdata.cpp).
APRONS = {
    "TSPROCBB": dict(src="tsproc", layer="bib/refinery-bib-00", origin=(112, 272), cells=(5, 3)),
    "TSWEAPBB": dict(src="tsweap", layer="bib/war-factory-bib-00", origin=(48, 128), cells=(3, 3),
                     recolour=lane_gold),
    "TSDWEAPBB": dict(src="tsdweap", layer="bib/mobile-war-factory-bib-00", origin=(48, 128), cells=(3, 3),
                      recolour=mwf_lane),
}


def near(mask, px):
    """mask grown by px in every direction (a square neighbourhood)."""
    m = np.pad(mask, px)
    out = np.zeros_like(mask)
    h, w = mask.shape
    for dy in range(2 * px + 1):
        for dx in range(2 * px + 1):
            out |= m[dy:dy + h, dx:dx + w]
    return out


def contact_shadow(img):
    """The frame with its cast shadow (pure black, translucent, clear of the body's outline)
    swapped for EA's vehicle shadow; a frame without one (a turret, a hull in water) is unchanged."""
    a = np.asarray(img).copy()
    black = (a[..., 3] > 0) & (a[..., 3] < 255) & (a[..., :3].max(axis=2) <= 2)
    cast = black & ~near(a[..., 3] >= 250, OUTLINE_PX)
    if cast.sum() < CAST_SHADOW_MIN_PX:
        return img
    a[cast] = 0
    return drop_shadow(Image.fromarray(a, "RGBA"), EA_DX, EA_DY)


def clean(img):
    a = np.asarray(img).copy()
    a[a[..., 3] <= HAZE_ALPHA] = 0
    return Image.fromarray(a, "RGBA")


def pad_to(img, w, h):
    if img.size == (w, h):
        return img
    if img.width > w or img.height > h or (w - img.width) % 2 or (h - img.height) % 2:
        raise SystemExit(f"cannot centre a {img.size} frame on {w}x{h}")
    out = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    out.paste(img, ((w - img.width) // 2, (h - img.height) // 2))
    return out


def crop_to(img, box):
    a = np.asarray(img)[..., 3].copy()
    x0, y0, x1, y1 = box
    a[y0:y1, x0:x1] = 0
    if a.max() > HAZE_ALPHA:
        raise SystemExit(f"cannot crop to {box}: art stands outside it")
    return img.crop(box)


def to_box(img, box):
    a = np.asarray(img).copy()
    x0, y0, x1, y1 = box
    a[max(0, y0 - BOX_RIM):max(0, y1 + BOX_RIM), max(0, x0 - BOX_RIM):max(0, x1 + BOX_RIM)] = 0
    if (a[..., :3][a[..., 3] > HAZE_ALPHA]).max(initial=0) > 0:
        raise SystemExit(f"cannot cut to {box}: more than shadow stands outside it")
    out = Image.new("RGBA", (x1 - x0, y1 - y0), (0, 0, 0, 0))
    out.paste(img, (-x0, -y0))
    return out


def to_cells(img, cells, east=0):
    """w x h whole cells centred on the frame, the art moved east px within them."""
    w, h = cells[0] * CELL, cells[1] * CELL
    if (img.width - w) % 2 or (img.height - h) % 2:
        raise SystemExit(f"cannot centre {w}x{h} on a {img.size} frame")
    x0, y0 = (img.width - w) // 2 - east, (img.height - h) // 2
    return to_box(img, (x0, y0, x0 + w, y0 + h))


def to_strip(img, strip):
    a = np.asarray(img).copy()
    keep = np.zeros(a.shape[:2], bool)
    keep[:, strip[0]:strip[1]] = a[:, strip[0]:strip[1], 3] >= OPAQUE_ALPHA
    if len(strip) > 2:
        keep[strip[2]:, :] = False
    a[~keep] = 0
    return Image.fromarray(a, "RGBA")


def crop_above(img, px):
    if np.asarray(img)[:px, :, 3].max() > HAZE_ALPHA:
        raise SystemExit(f"cannot cut {px} px off the top: art stands there")
    return img.crop((0, px, img.width, img.height))


def pad_over(img, px):
    out = Image.new("RGBA", (img.width, img.height + px), (0, 0, 0, 0))
    out.paste(img, (0, px))
    return out


def pad_under(img, px):
    out = Image.new("RGBA", (img.width, img.height + px), (0, 0, 0, 0))
    out.paste(img, (0, 0))
    return out



def frames(src, spec):
    def load(path, i):
        return Image.open(os.path.join(src, f"{path}-{i:02d}.png")).convert("RGBA")

    if "frames" in spec:
        path, count = spec["frames"]
        tiles = [load(path, i) for i in spec.get("pick", range(count))] * spec.get("repeat", 1)
    elif "sequence" in spec:
        tiles = [load(path, i) for path, count in spec["sequence"] for i in range(count)]
    else:
        tiles = []
        for block in spec.get("blocks", [[]]):
            for state in (0, 1):
                base = load(spec["base"], state)
                if spec.get("under"):
                    floor = load(spec["under"], state)
                    floor.alpha_composite(base)
                    base = floor
                for count, overlays in spec["runs"]:
                    for i in range(count):
                        img = base.copy()
                        for path, healthy, damaged, *recolour in block + overlays:
                            seq = (healthy, damaged)[state]
                            o = load(path, seq[i % len(seq)])
                            img.alpha_composite(recolour[0](o) if recolour else o)
                        tiles.append(img)
    if spec.get("then"):
        path, count = spec["then"]
        extra = [load(path, i) for i in range(count)]
        if spec.get("then_over"):
            over_path, over_frame = spec["then_over"]
            for img in extra:
                img.alpha_composite(load(over_path, over_frame))
        tiles += extra
    make = []
    if spec["make"]:
        path, count = spec["make"]
        make = [load(path, i) for i in spec.get("make_pick", range(count))]
    if spec.get("recolour"):
        tiles = [spec["recolour"](i) for i in tiles]
    if spec.get("make_recolour"):
        make = [spec["make_recolour"](i) for i in make]
    return tiles, make


def canvas_for(imgs):
    w = max(i.width for i in imgs)
    h = max(i.height for i in imgs)
    return w + (-w % 16), h + (-h % 16)


def centred_box(b, width, height):
    """The smallest box holding b whose centre is the canvas centre."""
    rx = max(width / 2 - b[0], b[2] - width / 2)
    ry = max(height / 2 - b[1], b[3] - height / 2)
    x0, y0 = max(0, math.floor(width / 2 - rx)), max(0, math.floor(height / 2 - ry))
    return x0, y0, width - x0, height - y0


def write_zip(path, name, frames, centred=False):
    """Each frame cropped to its content, with a .meta giving the canvas and the crop box.
    centred crops each frame to a box centred on the canvas, so the frame lands in the same
    place whether the launcher anchors the canvas centre or the crop's centre.
    Entries carry a fixed date, so the same frames always pack to the same bytes."""
    def put(z, member, data):
        z.writestr(zipfile.ZipInfo(member, date_time=(1980, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)

    with zipfile.ZipFile(path, "w") as z:
        for i, img in enumerate(frames):
            base = f"{name}-{i:04d}"
            b = img.getbbox() or (0, 0, img.width, img.height)
            if centred:
                b = centred_box(b, img.width, img.height)
            buf = io.BytesIO()
            img.crop(b).save(buf, format="TGA")
            put(z, base + ".tga", buf.getvalue())
            put(z, base + ".meta", json.dumps(
                {"size": [img.width, img.height], "crop": [b[0], b[1], b[2], b[3]]}))
    print(f"wrote {os.path.relpath(path)} ({len(frames)} frames)")


def tile_block(name, shape):
    return ("\t<Tile>\n\t\t<Key>\n\t\t\t<Name>%s</Name>\n\t\t\t<Shape>%d</Shape>\n\t\t</Key>\n"
            "\t\t<Value>\n\t\t\t<Frames>\n\t\t\t\t<Frame>%s\\%s-%04d.tga</Frame>\n\t\t\t</Frames>\n\t\t</Value>\n\t</Tile>\n"
            % (name, shape, name.lower(), name.lower(), shape))


def patch_in_place(name, count, xml_path):
    """Install exactly `count` tiles for `name` where its tiles already stand (appended when
    it has none), leaving every other tile of the file where it is."""
    with open(xml_path, encoding="utf-8", newline="") as f:
        xml = f.read()
    nl = "\r\n" if "\r\n" in xml else "\n"
    blocks = "".join(tile_block(name, s) for s in range(count)).replace("\n", nl)
    pat = re.compile(r"\t<Tile>" + nl + r"\t\t<Key>" + nl + r"\t\t\t<Name>" + re.escape(name)
                     + r"</Name>.*?</Tile>" + nl, re.S)
    runs = list(pat.finditer(xml))
    if runs:
        xml = xml[:runs[0].start()] + blocks + pat.sub("", xml[runs[0].start():])
    else:
        idx = xml.rindex("</Tiles>")
        xml = xml[:idx] + blocks + xml[idx:]
    with open(xml_path, "w", encoding="utf-8", newline="") as f:
        f.write(xml)
    print(f"patched {os.path.basename(xml_path)}: {name} -> {count} tiles (replaced {len(runs)})")


def pack(name, tiles, make, size):
    write_zip(asset_packs.art_zip(name, "STRUCTURES"), name.lower(), [clean(pad_to(i, *size)) for i in tiles])
    patch_in_place(name, len(tiles), asset_packs.tileset_xml(name, "STRUCTURES"))
    if make:
        write_zip(asset_packs.art_zip(f"{name}MAKE", "STRUCTURES"), f"{name.lower()}make",
                  [clean(pad_to(i, *size)) for i in make])
        patch_in_place(f"{name}MAKE", len(make), asset_packs.tileset_xml(f"{name}MAKE", "STRUCTURES"))


def rotor_tiles(src, path, steps, table, digits):
    """A rotor layer: for each body frame in the table (frame, hub x, hub y), every blade step drawn with its
    canvas centre on that frame's hub."""
    blades = [Image.open(os.path.join(src, f"{path}-{i:0{digits}d}.png")).convert("RGBA") for i in range(steps)]
    hubs = {}
    with open(os.path.join(src, table)) as f:
        for line in f:
            parts = line.split()
            if len(parts) == 3 and not line.startswith("#"):
                hubs[int(parts[0])] = (float(parts[1]), float(parts[2]))
    assert sorted(hubs) == list(range(len(hubs))), f"{table}: frames out of order"
    tiles = []
    for frame in range(len(hubs)):
        hx, hy = hubs[frame]
        for blade in blades:
            tile = Image.new("RGBA", blade.size, (0, 0, 0, 0))
            tile.alpha_composite(blade, (round(hx - blade.width / 2), round(hy - blade.height / 2)))
            tiles.append(tile)
    return tiles


def pack_unit(name, spec):
    src = os.path.join(spec.get("root", SRC), spec["src"])
    digits = spec.get("digits", 2)
    if spec.get("rotor"):
        path, steps, table = spec["rotor"]
        tiles = rotor_tiles(src, path, steps, table, digits)
    else:
        path, count = spec["frames"]
        tiles = [Image.open(os.path.join(src, f"{path}-{i:0{digits}d}.png")).convert("RGBA") for i in range(count)]
    count = len(tiles)
    if spec.get("contact_shadow"):
        tiles = [contact_shadow(i) for i in tiles]
    if spec.get("recolour"):
        tiles = [spec["recolour"](i) for i in tiles]
    if spec.get("recolour_each"):
        tiles = [spec["recolour_each"](n, i) for n, i in enumerate(tiles)]
    kind = spec.get("kind", "UNITS")
    write_zip(asset_packs.art_zip(name, kind), name.lower(), [clean(i) for i in tiles], spec.get("centred", False))
    patch_in_place(name, count, asset_packs.tileset_xml(name, kind))
    if spec.get("muzzle"):
        write_muzzle(name, os.path.join(src, spec["muzzle"]), tiles[0].size)
    if spec.get("barrel_muzzle"):
        barrel = spec["barrel_muzzle"]
        write_barrel_muzzle(name, os.path.join(src, barrel["table"]), tiles[0].size, barrel["sets"],
                            barrel.get("facing_first", False))


def write_muzzle(name, table, size):
    """The barrel tip per turret facing (counter-clockwise from north, the engine's frame order)
    as leptons east and south of the unit's position, which is the canvas centre. The canvas
    draws at 8 px per classic pixel, so one canvas px is 4/3 lepton."""
    rows = []
    with open(table) as f:
        for line in f:
            parts = line.split()
            if len(parts) == 4 and all(re.fullmatch(r"-?\d+(\.\d+)?", p) for p in parts):
                rows.append((int(parts[1]), float(parts[2]), float(parts[3])))
    rows.sort()
    assert [r[0] for r in rows] == list(range(len(rows))), f"{table}: facings out of order"
    cx, cy = size[0] / 2, size[1] / 2
    var = f"_{name.lower()}_muzzle"
    out = [f"// GENERATED by scripts/ts_pack_hd_buildings.py from {os.path.relpath(table, os.path.join(SCRIPTS, '..'))}; do not hand-edit.",
           "// Per-CCW-turret-facing muzzle offsets (leptons from unit center).",
           f"static const short {var}[{len(rows)}][2] = {{"]
    out += [f"    {{{round((x - cx) * 4 / 3)}, {round((y - cy) * 4 / 3)}}}," for _, x, y in rows]
    out.append("};")
    path = os.path.join(REDALERT, f"{name.lower()}_muzzle.h")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    print(f"wrote {os.path.relpath(path)} ({len(rows)} facings)")


def write_barrel_muzzle(name, table, size, sets, facing_first=False):
    """Each barrel's tip per facing for each set of frames (first frame, count), from the art's table of
    barrel tips (frame, an optional compass label, then x y for each barrel, then a last pair left out: their
    mean, or TS's FLH; facing_first: facing, compass, frame, then only the barrels). Leptons east and south of
    the unit's position, the canvas centre, at 4/3 lepton per canvas px."""
    tips = {}
    with open(table) as f:
        for line in f:
            parts = line.split()
            if len(parts) >= 5 and parts[0].isdigit():
                v = [float(p) for p in parts[1:] if re.fullmatch(r"-?\d+(\.\d+)?", p)]
                if facing_first:
                    tips[int(v[0])] = [(v[i], v[i + 1]) for i in range(1, len(v) - 1, 2)]
                else:
                    tips[int(parts[0])] = [(v[i], v[i + 1]) for i in range(0, len(v) - 2, 2)]
    cx, cy = size[0] / 2, size[1] / 2
    blocks = []
    for first, count in sets:
        barrels = len(tips[first])
        blocks.append([[(round((tips[first + facing][b][0] - cx) * 4 / 3), round((tips[first + facing][b][1] - cy) * 4 / 3))
                        for facing in range(count)] for b in range(barrels)])
    var = f"_{name.lower()}_muzzle"
    out = [f"// GENERATED by scripts/ts_pack_hd_buildings.py from {os.path.relpath(table, os.path.join(SCRIPTS, '..'))}; do not hand-edit.",
           "// Barrel tips (leptons from the unit centre): per frame set, per barrel (right to left as they face),",
           "// per CCW facing.",
           f"static const short {var}[{len(blocks)}][{len(blocks[0])}][{len(blocks[0][0])}][2] = {{"]
    for barrels in blocks:
        out.append("    {")
        for rows in barrels:
            out.append("        {")
            out += [f"            {{{x}, {y}}}," for x, y in rows]
            out.append("        },")
        out.append("    },")
    out.append("};")
    path = os.path.join(REDALERT, f"{name.lower()}_muzzle.h")
    with open(path, "w") as f:
        f.write("\n".join(out) + "\n")
    print(f"wrote {os.path.relpath(path)} ({len(blocks)} x {len(blocks[0])} barrels x {len(blocks[0][0])} facings)")


def pack_apron(name, spec):
    """One full 128 px tile per smudge cell, row by row from the north-west, in every theatre's
    archive and tileset."""
    layer = Image.open(os.path.join(SRC, spec["src"], spec["layer"] + ".png")).convert("RGBA")
    layer = clean(spec["recolour"](layer) if spec.get("recolour") else layer)
    (x0, y0), (cols, rows) = spec["origin"], spec["cells"]
    tiles = [layer.crop((x0 + 128 * c, y0 + 128 * r, x0 + 128 * (c + 1), y0 + 128 * (r + 1)))
             for r in range(rows) for c in range(cols)]
    for theatre in THEATRES:
        path = asset_packs.art_zip(name, f"TERRAIN_{theatre}")
        with zipfile.ZipFile(path, "w") as z:
            for i, img in enumerate(tiles):
                buf = io.BytesIO()
                img.save(buf, format="TGA")
                for member, data in ((f"{name.lower()}-{i:04d}.tga", buf.getvalue()),
                                     (f"{name.lower()}-{i:04d}.meta",
                                      json.dumps({"size": [128, 128], "crop": [0, 0, 128, 128]}))):
                    z.writestr(zipfile.ZipInfo(member, date_time=(1980, 1, 1, 0, 0, 0)), data, zipfile.ZIP_DEFLATED)
        print(f"wrote {os.path.relpath(path)} ({len(tiles)} tiles)")
        patch_in_place(name, len(tiles), asset_packs.tileset_xml(name, f"TERRAIN_{theatre}"))


def keep_centred(packed):
    """The vehicles scripts/unit_centring.py centres are centred again after a re-pack (their hull's
    offset measured and the drop recorded, as that script does), and art that rides with a vehicle
    (the deployed sensor) moves by its vehicle's recorded drop."""
    import unit_centring as uc
    drops = json.load(open(uc.DROPS_JSON))
    moved = False
    for name, (hull_frames, _, _, _, partners) in uc.UNITS.items():
        if name in packed:
            path = asset_packs.art_zip(name, "UNITS")
            _, data = uc.read_zip(path)
            offset = uc.hull_offset(data, uc.shape_names(name, data), hull_frames)
            if abs(offset) >= uc.TOLERANCE:
                dy = -round(offset * uc.UNIT_DENSITY)
                uc.shift_zip(path, dy)
                drops[name] = dy
                moved = True
                print(f"{name}: hull centred, moved {dy:+d} canvas px")
        for partner, kind, density in partners:
            if (partner in packed or partner.removesuffix("MAKE") in packed) and name in drops:
                uc.shift_zip(asset_packs.art_zip(partner, kind), round(drops[name] / uc.UNIT_DENSITY * density))
                print(f"{partner}: moved with {name}")
    if moved:
        with open(uc.DROPS_JSON, "w") as f:
            json.dump(dict(sorted(drops.items())), f, indent=2)
            f.write("\n")
        uc.write_header(drops)


def main(argv):
    every = list(BUILDINGS) + list(UNITS) + list(APRONS)
    unknown = [a for a in argv if a not in every]
    if unknown:
        sys.exit(f"ts_pack_hd_buildings.py: not a building, unit or apron: {' '.join(unknown)}")
    asked = argv or every
    for name in asked:
        if name in UNITS:
            pack_unit(name, UNITS[name])
        elif name in APRONS:
            pack_apron(name, APRONS[name])
    names = [a for a in asked if a in BUILDINGS]
    with open(STUB_MANIFEST) as f:
        stubs = json.load(f)
    for ini in names:
        spec = BUILDINGS[ini]
        tiles, make = frames(os.path.join(SRC, spec["src"]), spec)
        if spec.get("crop"):
            tiles = [crop_to(i, spec["crop"]) for i in tiles]
            make = [crop_to(i, spec["crop"]) for i in make]
        if spec.get("box"):
            tiles = [to_box(i, spec["box"]) for i in tiles]
            make = [to_box(i, spec["box"]) for i in make]
        if spec.get("crop_top"):
            tiles = [crop_above(i, spec["crop_top"]) for i in tiles]
            make = [crop_above(i, spec["crop_top"]) for i in make]
        if spec.get("pad_top"):
            tiles = [pad_over(i, spec["pad_top"]) for i in tiles]
            make = [pad_over(i, spec["pad_top"]) for i in make]
        if spec.get("pad_bottom"):
            tiles = [pad_under(i, spec["pad_bottom"]) for i in tiles]
            make = [pad_under(i, spec["pad_bottom"]) for i in make]
        if spec.get("cells"):
            tiles = [to_cells(i, spec["cells"], spec.get("east", 0)) for i in tiles]
            make = [to_cells(i, spec["cells"], spec.get("east", 0)) for i in make]
        if spec.get("strip"):
            tiles = [to_strip(i, spec["strip"]) for i in tiles]
        size = canvas_for(tiles + make)
        pack(ini, tiles, make, size)
        stubs[ini] = [size[0] * 3 // 16, size[1] * 3 // 16]
        print(f"{ini}: canvas {size[0]}x{size[1]}, stub {stubs[ini][0]}x{stubs[ini][1]}")
    with open(STUB_MANIFEST, "w") as f:
        json.dump(stubs, f, indent=1)
        f.write("\n")
    keep_centred(asked)


if __name__ == "__main__":
    main(sys.argv[1:])
