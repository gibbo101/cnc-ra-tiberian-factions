"""gapack.py - the deployed Artillery's package (after gaarty2.py has rendered ra-grid/ and muzzle.txt into PKG):
previews, README, src/, the .glb and its check, the zips.
    PKG=... python3 gapack.py"""
import os, sys, shutil, json, subprocess, zipfile
HERE = os.path.dirname(os.path.abspath(__file__))
sys.path[:0] = ['/home/claude/units/work/vox3', HERE]
import numpy as np
from PIL import Image, ImageDraw
import hdv, glbcheck, npackage as NP
import gaarty2 as G2, gaarty as G, art3spec as S
import handover as HO

PKG = os.environ.get('PKG', '/home/claude/units/work/art2/v3/pkgga2/ts-nod-artillery-deployed-hd')
PKG3D = PKG + '-3d'
TSO = '/home/claude/units/handovers/deploy/18-GAARTY/ts-original'
VOX = '/home/claude/units/work/vox3'
BG = (96, 104, 80, 255)
W, H = G2.W, G2.H
NAME = G2.NAME
TSK = 3.77                      # TS px -> the buildings' canvas px in the previews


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
    c = Image.new('RGBA', (W, H), (0, 0, 0, 0)); c.paste(im, ((W - im.width) // 2, (H - im.height) // 2 + 30), im)
    return c


def scene(level, f):
    return G2.scene(PKG, level, f)[0]


CROP = (60, 0, 480, 380)


def previews():
    pv = os.path.join(PKG, 'previews'); os.makedirs(pv, exist_ok=True)
    c = lambda im: im.crop(CROP)
    # the states beside TS's GTARTY (TS's gun drawn on as TS draws it: deployed-gun-32-facings, facing north)
    tsgun = Image.open(os.path.join(TSO, 'ts-deploy', 'deployed-gun-32-facings', 'gun-00.png')).convert('RGBA')
    tg = tsgun.resize((round(tsgun.width * TSK), round(tsgun.height * TSK)), Image.NEAREST)
    tgc = Image.new('RGBA', (W, H), (0, 0, 0, 0)); tgc.paste(tg, ((W - tg.width) // 2, (H - tg.height) // 2 + 30), tg)
    tiles = [label(c(tgc), "TS's GTARTY 0 + its gun (x3.77)"), label(c(scene(0, 24)), 'HD building 00 + turret 24'),
             label(c(ts('raw-shp/GTARTY', 1, 'frames-all')), "TS's GTARTY 1 (damaged: TS draws none)"),
             label(c(scene(1, 24)), 'HD building 01 (damaged) + turret 24'),
             label(c(L('building', NAME + '-00')), 'HD building 00 (no turret)'),
             label(c(L('building', NAME + '-01')), 'HD building 01 (no turret)')]
    grid(tiles, 2).save(os.path.join(pv, 'states-vs-ts.png'))
    # the build-up beside GTARTYMK
    tiles = []
    for k in range(16):
        tiles.append(label(c(ts('GTARTYMK', k)), 'TS GTARTYMK %d' % k).resize((360 // 2, 302 // 2), Image.LANCZOS))
        tiles.append(label(c(L('build-up', '%s-build-%02d' % (NAME, k))), 'HD build %02d' % k).resize((360 // 2, 302 // 2), Image.LANCZOS))
    grid(tiles, 8, 4).save(os.path.join(pv, 'build-up-vs-ts.png'))
    # the 32 turret facings, every 4th
    tiles = [label(c(scene(0, f)), 'turret %02d' % f) for f in range(0, 32, 4)]
    grid(tiles, 4).save(os.path.join(pv, 'turret-8-facings.png'))
    # build 00 against the unit's own frame
    uc = HO.two_thirds(Image.open(G2.UNIT_FRAME % 24), S.CFG.origin, (W, H), G2.cfg().origin)
    b0 = L('build-up', NAME + '-build-00')
    a = np.asarray(uc)[..., 3] > 250; b = np.asarray(b0)[..., 3] > 250
    iou = (a & b).sum() / max((a | b).sum(), 1)
    grid([label(c(uc), "the unit's frame 24 at 2/3 (ts-art2-hd)"), label(c(b0), 'build 00 (overlap %.3f)' % iou)], 2).save(
        os.path.join(pv, 'deploy-vs-unit.png'))
    # the deploy GIF: deploy, the gun turning a full circle, pack up
    seq = [(L('build-up', '%s-build-%02d' % (NAME, k)), 225) for k in range(16)]
    seq += [(scene(0, (24 + j) % 32), 110) for j in range(33)]
    seq += [(L('build-up', '%s-build-%02d' % (NAME, k)), 225) for k in range(15, -1, -1)]
    fr = [on(im).crop(CROP).convert('RGB') for im, _ in seq]
    strip = Image.new('RGB', (fr[0].width, fr[0].height * len(fr)))
    for i, f in enumerate(fr):
        strip.paste(f, (0, i * f.height))
    pal = strip.quantize(colors=255, method=Image.MEDIANCUT)
    q = [f.quantize(palette=pal, dither=Image.NONE) for f in fr]
    q[0].save(os.path.join(pv, 'deploy.gif'), save_all=True, append_images=q[1:], duration=[d for _, d in seq], loop=0)
    # independent: build 00 against the folded model rendered at the building's scale, and against build 01
    m0, _, _ = G.render(G2.model(0.0), G2.cfg(), 2)
    a0 = np.asarray(m0)[..., 3] > 250
    iou_m = (a0 & b).sum() / max((a0 | b).sum(), 1)
    b1 = np.asarray(L('build-up', NAME + '-build-01'))[..., 3] > 250
    iou_1 = (b1 & b).sum() / max((b1 | b).sum(), 1)
    print('previews done; build 00 vs unit %.3f, vs the model folded %.3f, vs build 01 %.3f' % (iou, iou_m, iou_1))
    return iou


def turret_pivot():
    M = G.model(1.0, 0.0)
    cs = [np.asarray(it.c) for it in M.items if (it.name or '').startswith(('turntable', 'bearing'))]
    return np.mean(cs, axis=0)


def glb():
    os.makedirs(PKG3D, exist_ok=True)
    path = os.path.join(PKG3D, 'artillery-deployed.glb')
    c = G2.cfg()
    M = G2.model(1.0, 0.0)
    piv = turret_pivot()
    tip = np.asarray(G.tip(0.0), float)
    hdv.export(M, c, path, 'ArtilleryDeployed', markers=[('turret_pivot', piv), ('muzzle', tip, 'turret'),
                                                          ('cell_centre', np.zeros(3))],
               cells_px=128.0, east=24, groups={'turret': (piv, G.GUN_PREFIX)})
    js, binb = glbcheck.load_glb(path)
    img, m = glbcheck.raster(glbcheck.world_meshes(js, binb), glbcheck.camera(js), W, H)
    ref = np.asarray(scene(0, 24))[..., 3] > 250
    iou = (m & ref).sum() / max((m | ref).sum(), 1)
    rep = json.loads(subprocess.run(['node', os.path.join(VOX, '..', 'tools', 'validate.js'), path], capture_output=True,
                                    text=True).stdout)
    print('glb overlap %.3f; validator' % iou, rep['errors'], rep['warnings'], rep['infos'])
    return iou, rep, piv


SRC_OWN = ['gaarty2.py', 'gaarty.py', 'gapack.py', 'art3hd.py', 'art3spec.py', 'paths.py']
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


README = """Tiberian Sun Artillery, deployed (GAARTY; art GTARTY, GTARTYMK) for Tiberian Factions, in HD on RA's grid: v3
==================================================================================================================

The deployed Artillery, built from the same model as the unit (ts-art2-hd v3, src/art3hd.py), so the unit, the deploy
and the deployed building always match.  Made from the 18-GAARTY hand-off (11 Oct); the 9 Oct concept is replaced.

ra-grid/     the frames, RA's square grid only (the .glb keeps the camera)
  building/  artillery-deployed-00, -01            the deployed base, no turret: healthy, damaged
  turret/    artillery-deployed-turret-00 .. 31   the pedestal and the gun at the mod's 32 facings (00 north,
                                         anticlockwise: 08 west, 16 south, 24 east), drawn in place, cut against the
                                         healthy base: its own pixels solid, the shadow it casts as black at the
                                         darkening's alpha, so one set lies over either state
  build-up/  artillery-deployed-build-00 .. 15    the deploy, one frame per GTARTYMK frame (TS's 16: 3 ticks a frame at
                                         .06 min): 00 is the unit's frame 24 exactly as its package draws it (at two
                                         thirds, in place; overlap {iou_unit:.3f}); 15 is building-00 with turret-24.
                                         Played backwards it packs up.
  every frame has a -trim.png (white = house colour)
muzzle.txt   the barrel's tip per turret facing: canvas px, and leptons from the cell's centre
previews/    states-vs-ts.png (both states beside TS's GTARTY with its gun), build-up-vs-ts.png (each frame beside
             GTARTYMK's), turret-8-facings.png, deploy-vs-unit.png (build 00 against the unit's own frame), deploy.gif
             (deploy, the gun turning a full circle, pack up)
src/         everything that renders it (below)
3D           ts-nod-artillery-deployed-hd-3d/ (zipped on its own): artillery-deployed.glb

DEPLOY FACING: EAST (the mod's facing 24)
  The game turns the vehicle to face east, broadside to the camera, before it deploys (TS deploys it facing its own
  north, up-right on TS's screen; the mod turns it to whatever the art is drawn for, one constant in unit.cpp and
  building.cpp).  East shows the outriggers and the gun's whole length; north or south would put the gun end-on.
  The turret starts at facing 24 (along the hull) when the build-up ends.

THE DEPLOY (as TS's GTARTYMK, on the HD unit)
  The four outriggers swing down out of the skirts onto their spade feet; TS's deployed turret block (ART2TUR) rises
  out of the turret ring as a house-colour pedestal, lifting the gun (ART2BARL, the same gun as the vehicle's) clear of
  the deck; a yoke carries the gun 4 voxels higher, the gun slides forward 8 voxels through its cradle and comes up
  to 65 degrees, so the breech and its counterweight clear the pedestal at every facing (Luke: the deployed gun fires
  almost vertically; TS's ART2BARL itself stays level, as TS can't pitch a voxel barrel).  The mast is hinged at its
  foot and keeps its lean.  TS hides the gun during its build-up and draws it again afterwards; here
  it stays on the model through the build-up (the mod's turret layer is off then, so the build-up frames carry it),
  so nothing pops at either end.

PLACE AND CANVAS
  480 x 480: 256 grown evenly to hold the raised gun at every facing with its shadow (112 px a side, in steps of 16).
  The 1x1 plot is at x 176-304, y 176-304, the canvas centre on the plot's centre.  The unit's position (the cell's
  centre, on the ground) is at canvas (240.0, 239.33), where the unit's own frames put it at two
  thirds, so nothing jumps at the hand-over (on a 256 canvas it would be (128.0, 127.33)).

LOOK
  The units' renderer (src/hdv.py, src/rcrender.py) at the buildings' scale (128 px a cell, 4.17 px a voxel): the
  RA-grid camera (orthographic, 32 degrees above the ground, looking north), the buildings' light, ~75% shadow baked
  in, house colour exactly (0, 214, 0) x (1 + 1.1 grain), damage in greys and browns.

DAMAGED (01)
  TS's GTARTY draws no damage (its frames 0 and 1 are the same picture), so it is mine, kept light: five shell holes
  (two in the south skirt, two in the deck, one in the rear plate) with charred cores, bright ragged rims and
  scorched rings; soot blotches on the deck, the south skirt and the rear plate; a few steel fragments on the ground
  south of the hull.  The house colour is untouched.

RECOIL
  No recoil frames: the game reuses the 32 idle frames while the gun recoils.  32 recoil frames (the barrel run back
  in its sleeve) can be added as turret 32-63.

3D MODEL (artillery-deployed.glb)
  ArtilleryDeployed > unit_facing_east > the deployed base's parts and turret (a node at the turret's pivot, the gun
  along the hull: turn it about up to aim; the mod's facing = 24 + angle / 11.25 degrees anticlockwise from above);
  markers turret_pivot, muzzle (a child of turret: the barrel's tip), cell_centre; camera camera_mod (orthographic,
  32 degrees, framing the 480 x 480 canvas exactly: drawn through it the mesh covers building 00 + turret 24 with an
  overlap of {iou_glb:.3f}).  Axes glTF's: x east, y up, z south; 1.0 = one cell; origin the cell's centre on the ground.
  Vertex colours: COLOR_0 albedo, COLOR_1 house colour; the damage is in the frames only.
  The file passes Khronos's glTF validator with no errors or warnings{glb_infos}.

JUDGEMENT CALLS
  - Deploy facing east (above), the turret starting along the hull.
  - The gun kept on through the build-up (above).
  - The damaged state is mine (TS draws none), kept light.
  - The gun at a fixed 65 degrees on a yoke, slid forward in its cradle (Luke's call over TS's level barrel).
  - Canvas 480 x 480 (grown from 256 for the raised gun's reach and its shadow).

REBUILDING (src/)
  Python 3 with numpy, scipy, Pillow.  Needs the units hand-off (ts-nod-units-hd-handoff, 04-ART2: TS's ART2.VXL) and
  the unit package's frame 24 (ts-art2-hd/frames/tsart2-0024.png, path in gaarty2.UNIT_FRAME) for build 00.
    PKG=out python3 gaarty2.py states 4 ; python3 gaarty2.py turret 0 31 4 ; python3 gaarty2.py build 0 15 4
    PKG=out python3 gaarty2.py muzzle ; PKG=out python3 gapack.py
  The deploy's stages, the outriggers, the pedestal's height are in art3hd.py; the gun's elevation, slide and yoke in gaarty.py (PITCH, SLIDE, YOKE); the damage
  decals in gaarty2.py.
"""


def main():
    iou_unit = previews()
    iou_glb, rep, piv = glb()
    infos = '' if not rep['infos'] else ' (its %d notes are the empty marker nodes)' % rep['infos']
    open(os.path.join(PKG, 'README.txt'), 'w').write(README.format(iou_unit=iou_unit, iou_glb=iou_glb, glb_infos=infos))
    open(os.path.join(PKG3D, 'README.txt'), 'w').write(
        "artillery-deployed.glb: the deployed Artillery's 3D model; see the main package's README (3D MODEL).\n"
        "Overlap with building 00 + turret 24 through camera_mod: %.3f.  Khronos validator: %d errors, %d warnings.\n"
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
