"""mspack.py - the deployed Mobile Stealth Generator's package (after mstl.py has rendered ra-grid/ into PKG): previews,
README, src/, the .glb and its check, the zips.
    PKG=... python3 mspack.py"""
import os, sys, shutil, json, subprocess, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = ['/home/claude/units/work/vox3', HERE]
import numpy as np
from PIL import Image, ImageDraw
import hdv, glbcheck, npackage as NP
import mstl as MS, mstlhd as MH, sgen3spec as S
import handover as HO

PKG = os.environ.get('PKG', '/home/claude/units/work/mstl/pkg5/ts-nod-stealth-generator-deployed-hd')
PKG3D = PKG + '-3d'
TSO = '/home/claude/units/handovers/deploy/16-MSTL/ts-original'
VOX = '/home/claude/units/work/vox3'
BG = (96, 104, 80, 255)
W, H = MS.W, MS.H
NAME = MS.NAME
TSK = 3.6                       # TS px -> the buildings' canvas px in the previews
CROP = (0, 20, 288, 236)


def L(sub, name):
    return Image.open(os.path.join(PKG, 'ra-grid', sub, name + '.png')).convert('RGBA')


def on(im):
    b = Image.new('RGBA', im.size, BG); b.alpha_composite(im); return b


def label(im, txt):
    out = Image.new('RGB', (im.width, im.height + 22), (28, 30, 26)); out.paste(on(im).convert('RGB'), (0, 22))
    ImageDraw.Draw(out).text((5, 5), txt, fill=(232, 226, 210)); return out


def grid(tiles, cols, gap=8):
    w = max(t.width for t in tiles); h = max(t.height for t in tiles)
    rows = (len(tiles) + cols - 1) // cols
    s = Image.new('RGB', (cols * (w + gap) - gap, rows * (h + gap) - gap), (40, 42, 46))
    for i, t in enumerate(tiles):
        s.paste(t, ((i % cols) * (w + gap), (i // cols) * (h + gap)))
    return s


def ts(sub, i, frames='frames'):
    d = os.path.join(TSO, sub, frames)
    fs = sorted(x for x in os.listdir(d) if x.endswith('.png'))
    im = Image.open(os.path.join(d, fs[i])).convert('RGBA')
    im = im.resize((round(im.width * TSK), round(im.height * TSK)), Image.NEAREST)
    c = Image.new('RGBA', (W, H), (0, 0, 0, 0)); c.paste(im, ((W - im.width) // 2, (H - im.height) // 2 + 10), im)
    return c


def ts_idle(i):
    """TS's MSTL 0 with MSTL_A frame i drawn over it (MSTL_A is drawn centred on the building's frame)."""
    b = ts('MSTL', 0)
    b.alpha_composite(ts('MSTL_A', i))
    return b


def gif(path, seq, crop=CROP, scale=1.0):
    fr = [on(im).crop(crop).convert('RGB') for im, _ in seq]
    if scale != 1.0:
        fr = [f.resize((round(f.width * scale), round(f.height * scale)), Image.LANCZOS) for f in fr]
    strip = Image.new('RGB', (fr[0].width, fr[0].height * len(fr)))
    for i, f in enumerate(fr):
        strip.paste(f, (0, i * f.height))
    pal = strip.quantize(colors=255, method=Image.MEDIANCUT)
    q = [f.quantize(palette=pal, dither=Image.NONE) for f in fr]
    q[0].save(path, save_all=True, append_images=q[1:], duration=[d for _, d in seq], loop=0)


def side(a, b):
    w = Image.new('RGBA', (a.width + b.width + 8, max(a.height, b.height)), (40, 42, 46, 255))
    w.alpha_composite(on(a), (0, 0)); w.alpha_composite(on(b), (a.width + 8, 0))
    return w


def previews():
    pv = os.path.join(PKG, 'previews'); os.makedirs(pv, exist_ok=True)
    c = lambda im: im.crop(CROP)
    tiles = [label(c(ts_idle(0)), "TS's MSTL 0 + MSTL_A 0 (x3.6)"), label(c(L('building', NAME + '-00')), 'HD building 00'),
             label(c(ts('raw-shp/MSTL', 1, 'frames-all')), "TS's MSTL 1 (damaged: TS draws none)"),
             label(c(L('building', NAME + '-01')), 'HD building 01 (damaged)')]
    grid(tiles, 2).save(os.path.join(pv, 'states-vs-ts.png'))
    tiles = []
    for k in range(20):
        tiles.append(label(c(ts('MSTLMK', k)), 'TS MSTLMK %d' % k).resize((144, 130), Image.LANCZOS))
        tiles.append(label(c(L('build-up', '%s-build-%02d' % (NAME, k))), 'HD build %02d' % k).resize((144, 130), Image.LANCZOS))
    grid(tiles, 8, 4).save(os.path.join(pv, 'build-up-vs-ts.png'))
    tiles = [label(c(L('idle', '%s-idle-%02d' % (NAME, k))), 'idle %02d' % k).resize((216, 184), Image.LANCZOS) for k in range(20)]
    grid(tiles, 5, 4).save(os.path.join(pv, 'idle-20-frames.png'))
    # the idle loops beside TS's (4 ticks a frame = 267 ms)
    for lv, nm in ((0, 'idle-healthy-vs-ts.gif'), (1, 'idle-damaged-vs-ts.gif')):
        seq = [(side(c(ts_idle(k)), c(L('idle', '%s-idle-%02d' % (NAME, k + 10 * lv)))), 267) for k in range(10)] * 2
        gif(os.path.join(pv, nm), seq, crop=(0, 0, 2 * 288 + 8, 216))
    # build 00 against the unit's own frame, and the independent checks
    uc = HO.two_thirds(Image.open(MS.UNIT_FRAME % MS.FACING), S.CFG.origin, (W, H), MS.cfg().origin)
    b0 = L('build-up', NAME + '-build-00')
    a = np.asarray(uc)[..., 3] > 250; b = np.asarray(b0)[..., 3] > 250
    iou = (a & b).sum() / max((a | b).sum(), 1)
    m0, _, _ = MS.render(MS.model(0.0), MS.cfg(), 2)
    a0 = np.asarray(m0)[..., 3] > 250
    iou_m = (a0 & b).sum() / max((a0 | b).sum(), 1)
    b1 = np.asarray(L('build-up', NAME + '-build-01'))[..., 3] > 250
    iou_1 = (b1 & b).sum() / max((b1 | b).sum(), 1)
    last = np.abs(np.asarray(L('build-up', NAME + '-build-19'), int) - np.asarray(L('building', NAME + '-00'), int)).max()
    grid([label(c(uc), "the unit's frame %d at 2/3 (ts-sgen-hd v3.2)" % MS.FACING), label(c(b0), 'build 00 (overlap %.3f)' % iou)], 2).save(
        os.path.join(pv, 'deploy-vs-unit.png'))
    # the deploy GIF: deploy (2 ticks a frame), idle twice round, pack up
    seq = [(L('build-up', '%s-build-%02d' % (NAME, k)), 160) for k in range(20)]
    seq += [(L('idle', '%s-idle-%02d' % (NAME, k % 10)), 267) for k in range(20)]
    seq += [(L('build-up', '%s-build-%02d' % (NAME, k)), 160) for k in range(19, -1, -1)]
    gif(os.path.join(pv, 'deploy.gif'), seq)
    print('previews done; build 00 vs unit %.3f, vs the model folded %.3f, vs build 01 %.3f; build 19 vs building 00 max diff %d'
          % (iou, iou_m, iou_1, last))
    return iou


def ball_centre():
    V = hdv.VoxelFrame(S.CFG, S.vunit(), 0)
    return V.p(14.5, 12.0, 11.5)


def glb():
    os.makedirs(PKG3D, exist_ok=True)
    path = os.path.join(PKG3D, 'stealth-generator-deployed.glb')
    c = MS.cfg()
    M = MS.model(1.0, 0)
    hdv.export(M, c, path, 'StealthGeneratorDeployed', markers=[('ball_centre', ball_centre()), ('cell_centre', np.zeros(3))],
               cells_px=128.0, east=MS.FACING)
    js, binb = glbcheck.load_glb(path)
    img, m = glbcheck.raster(glbcheck.world_meshes(js, binb), glbcheck.camera(js), W, H)
    ref = np.asarray(L('building', NAME + '-00'))[..., 3] > 250
    iou = (m & ref).sum() / max((m | ref).sum(), 1)
    rep = json.loads(subprocess.run(['node', os.path.join(VOX, '..', 'tools', 'validate.js'), path], capture_output=True,
                                    text=True).stdout)
    print('glb overlap %.3f; validator' % iou, rep['errors'], rep['warnings'], rep['infos'])
    return iou, rep


SRC_OWN = ['mstl.py', 'mstl5hd.py', 'mstlhd.py', 'mspack.py', 'sgen3hd.py', 'sgen3spec.py', 'paths.py', 'all.sh']
SRC_SHARED = ['hdv.py', 'hdlook.py', 'rc.py', 'rcrender.py', 'hd.py', 'walls2.py', 'wnoise.py', 'voxrender.py', 'nvox.py',
              'vxl.py', 'vxlunit.py', 'tsnormals.py', 'frameio.py', 'export3d.py', 'rcexport.py', 'vexport.py',
              'glbcheck.py', 'ndeliver.py', 'npackage.py', 'tsvox.py', 'vplace.py', 'handover.py']


def src():
    d = os.path.join(PKG, 'src')
    if os.path.exists(d):
        shutil.rmtree(d)
    os.makedirs(d)
    for f in SRC_OWN:
        shutil.copy(os.path.join(HERE, f), d)
    for f in SRC_SHARED:
        shutil.copy(os.path.join(VOX, f), d)


README = """Tiberian Sun Mobile Stealth Generator, deployed (MSTL; art MSTL, MSTLMK, MSTL_A) for Tiberian Factions, in HD on RA's grid
=========================================================================================================================

The deployed Mobile Stealth Generator: the HD vehicle (ts-sgen-hd v3.3) with a minimal deploy, in the Artillery's
manner (Luke, 11-12 Oct).  The deploy is src/mstl5hd.py on the vehicle's own model (src/sgen3hd.py); at t = 0 it draws
the unit exactly, so the unit, the deploy and the building always match.  From the 16-MSTL hand-off.

ra-grid/     the frames, RA's square grid only (the .glb keeps the camera); canvas {W} x {H}
  building/  {name}-00, -01               healthy, damaged (= idle 00 and idle 10)
  idle/      {name}-idle-00 .. 19         the idle loop as full frames (building + loop): 00-09 healthy, 10-19
                                          damaged, MSTL_A's 10 frames each (4 ticks a frame): {{.., BSTATE_IDLE, 0, 10, 4}}
  build-up/  {name}-build-00 .. 19        the deploy, one frame per MSTLMK frame (TS's 20: 2 ticks a frame at .06 min):
                                          00 is the unit's frame {facing} exactly as its package draws it (at two
                                          thirds, in place; overlap {iou_unit:.3f}); 19 is building 00 (= idle 00).
                                          Played backwards it packs up.
  every frame has a -trim.png (white = house colour)
previews/    states-vs-ts.png (beside TS's MSTL with MSTL_A), build-up-vs-ts.png (each frame beside MSTLMK's),
             idle-20-frames.png, idle-healthy-vs-ts.gif and idle-damaged-vs-ts.gif (beside TS's MSTL_A at its rate),
             deploy-vs-unit.png (build 00 against the unit's own frame), deploy.gif (deploy, idle, pack up)
src/         everything that renders it (below)
3D           ts-nod-stealth-generator-deployed-hd-3d/ (zipped on its own): stealth-generator-deployed.glb

DEPLOY FACING: EAST (the mod's facing {facing})
  Broadside to the camera, as the Artillery and the Sensor Array deploy (TS deploys it facing its own south; the mod
  turns the vehicle to whatever the art is drawn for, one constant in unit.cpp and building.cpp).

THE DEPLOY
  - Four stability legs (two a side, the Artillery's outriggers) telescope out of the body between the wheels and
    swing down onto spade feet beyond the tyres.
  - TS's 2 x 2 solar panels, which the vehicle carries flat on its middle segments' roofs, rise on posts and tilt up
    to face the vehicle's right side (the camera): its power source on show.
  - The ball is the unit's, unchanged (its house panels, seams, grey band and bolts); its house panels light up from
    within.
  Every part moves in place, so it reads backwards as the pack-up.

THE IDLE LOOP (as MSTL_A)
  The ball's house panels pulse: brightest at idle 00, the unit's own look at idle 05, once round in the 10 frames.
  The light is green only (R and B stay 0 on the house pixels), so the house remap still holds; the -trim masks cover
  the ball as on the unit.  The damaged run is the same loop on the damaged building.  TS gives the stealth field no
  art of its own (a red range circle only); the .glb's ball_centre marker is there for an effect if one is wanted.

PLACE AND CANVAS
  {W} x {H}: 256 grown evenly ({gx} px a side across, {gy} a side down, in steps of 16) to hold the vehicle broadside with
  its shadow.  The 1x1 plot is at x {px0}-{px1}, y {py0}-{py1}, the canvas centre on the plot's centre.  The unit's
  position (the cell's centre, on the ground) is at canvas ({ox:.2f}, {oy:.2f}), where the unit's own frames put it at
  two thirds, so nothing jumps at the hand-over.

LOOK
  The units' renderer (src/hdv.py, src/rcrender.py) at the buildings' scale (128 px a cell, 4.17 px a voxel): the
  RA-grid camera (orthographic, 32 degrees above the ground, looking north), the buildings' light, ~75% shadow baked
  in, house colour (0, 214, 0) x (1 + 1.1 grain), damage in greys and browns.

DAMAGED (01, idle 10-19)
  TS's MSTL draws no damage (its frames 0 and 1 are the same picture), so it is mine: shell holes with charred cores,
  bright ragged rims and scorched rings (rear body, segments, nose), soot, a few fragments on the ground on the
  camera's side.  The house colour is untouched.

3D MODEL (stealth-generator-deployed.glb)
  StealthGeneratorDeployed > unit_facing_east > the deployed building's parts; markers ball_centre, cell_centre;
  camera camera_mod (orthographic, 32 degrees, framing the {W} x {H} canvas exactly: drawn through it the mesh covers
  building 00 with an overlap of {iou_glb:.3f}).  Axes glTF's: x east, y up, z south; 1.0 = one cell; origin the
  cell's centre on the ground.  Vertex colours: COLOR_0 albedo, COLOR_1 house colour; the glow and the damage are in
  the frames only.  The file passes Khronos's glTF validator with no errors or warnings{glb_infos}.

JUDGEMENT CALLS
  - A minimal deploy from the vehicle (Luke): legs, panels, the ball's light; no new body shapes.
  - The panels face the vehicle's right (the camera when deployed east).
  - The ball's light is green only, so it recolours with the house (above).
  - The damaged state is mine (TS draws none).

REBUILDING (src/)
  Python 3 with numpy, scipy, Pillow.  Needs the units hand-off (ts-nod-units-hd-handoff, 08-SGEN: TS's SGEN.VXL) and
  the unit package's frame {facing} (ts-sgen-hd v3.3, frames/tssgen-00{facing}.png, path in mstl.UNIT_FRAME) for build 00.
    PKG=out python3 mstl.py loop 0 19 4 ; PKG=out python3 mstl.py build 0 19 4 ; PKG=out python3 mspack.py
  The deploy's stages, legs, panels and glow are in mstl5hd.py (pose(), leg_items(), panel_items(), pulse());
  the damage decals in mstl.py.
"""


def main():
    iou_unit = previews()
    iou_glb, rep = glb()
    infos = '' if not rep['infos'] else ' (its %d notes are the empty marker nodes)' % rep['infos']
    ox, oy = MS.cfg().origin
    open(os.path.join(PKG, 'README.txt'), 'w').write(README.format(
        W=W, H=H, name=NAME, facing=MS.FACING, iou_unit=iou_unit, iou_glb=iou_glb, glb_infos=infos,
        gx=(W - 256) // 2, gy=(H - 256) // 2, px0=W // 2 - 64, px1=W // 2 + 64, py0=H // 2 - 64, py1=H // 2 + 64, ox=ox, oy=oy))
    open(os.path.join(PKG3D, 'README.txt'), 'w').write(
        "stealth-generator-deployed.glb: the deployed Mobile Stealth Generator's 3D model; see the main package's README "
        "(3D MODEL).\nOverlap with building 00 through camera_mod: %.3f.  Khronos validator: %d errors, %d warnings.\n"
        % (iou_glb, rep['errors'], rep['warnings']))
    src()
    b, a = NP.oxipng_all(PKG)
    print('pngs %.1f MB -> %.1f MB' % (b / 1e6, a / 1e6))
    NP.zipdir(PKG, PKG + '.zip'); NP.zipdir(PKG3D, PKG3D + '.zip')
    for z in (PKG + '.zip', PKG3D + '.zip'):
        zz = zipfile.ZipFile(z)
        print(z, '%.1f MB' % (os.path.getsize(z) / 1e6), len(zz.namelist()), 'files', 'ok' if zz.testzip() is None else 'BAD')


if __name__ == '__main__':
    main()
