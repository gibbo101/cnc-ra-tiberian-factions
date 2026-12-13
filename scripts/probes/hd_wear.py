#!/usr/bin/env python3
"""Battle wear for the vector sidebar art: grit, mottling, scratches, chipped edges, dents and grime, one look for
every piece. A fixed seed gives the same wear every run, so a control's states share their scratches.

License: GPL v3.
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter

BARE = np.array([178, 178, 188], float)  # metal under chipped paint
OXIDE = np.array([58, 20, 14], float)  # Nod's grime: oil and red oxide


def smooth_noise(size, cell, rng):
    """Noise in 0..1 varying over about cell px, size (w, h)."""
    w, h = size
    g = rng.random((max(2, h // cell + 2), max(2, w // cell + 2)))
    img = Image.fromarray((g * 255).astype(np.uint8)).resize((w + 2 * cell, h + 2 * cell), Image.BICUBIC)
    return np.asarray(img.crop((cell, cell, cell + w, cell + h))).astype(float) / 255


def fractal(size, cells, rng):
    out = sum(smooth_noise(size, c, rng) / (i + 1) for i, c in enumerate(cells))
    out -= out.min()
    return out / max(out.max(), 1e-6)


def edge_band(mask, width):
    """The part of mask within width px of its edge, 0..1."""
    m = Image.fromarray((mask * 255).astype(np.uint8))
    inner = m.filter(ImageFilter.MinFilter(2 * width + 1))
    return np.clip(np.asarray(m).astype(float) - np.asarray(inner).astype(float), 0, 255) / 255


def scratch_layers(size, count, rng, angles):
    """Light and dark scratch layers (0..1): thin strokes in clusters along a few directions, a few deep ones."""
    w, h = size
    light, dark = Image.new('L', size, 0), Image.new('L', size, 0)
    dl, dd = ImageDraw.Draw(light), ImageDraw.Draw(dark)
    for _ in range(count):
        a = rng.choice(angles) + rng.normal(0, 0.18)
        x, y = rng.random() * w, rng.random() * h
        length = rng.uniform(8, 60) if rng.random() < 0.75 else rng.uniform(60, 220)
        pts, steps = [(x, y)], max(2, int(length / 12))
        for _ in range(steps):
            a += rng.normal(0, 0.05)
            x, y = x + np.cos(a) * length / steps, y + np.sin(a) * length / steps
            pts.append((x, y))
        if rng.random() < 0.06:
            dd.line(pts, fill=int(rng.uniform(150, 220)), width=2)
            dl.line([(px + 1, py + 1) for px, py in pts], fill=int(rng.uniform(120, 200)), width=1)
        else:
            dl.line(pts, fill=int(rng.uniform(40, 150)), width=1)
    blur = ImageFilter.GaussianBlur(0.45)
    return (np.asarray(light.filter(blur)).astype(float) / 255, np.asarray(dark.filter(blur)).astype(float) / 255)


def weathered(img, mask=None, seed=1, grit=1.0, scratches=1.0, chips=1.0, dents=1.0, grime=1.0, edges=None):
    """img with wear inside mask (0..1, default its alpha); edges (0..1) marks raised rims that chip, default
    mask's own edge. Each strength scales one kind of wear; 0 leaves it out."""
    rng = np.random.default_rng(seed)
    a = np.asarray(img.convert('RGBA')).astype(float)
    rgb, alpha = a[..., :3], a[..., 3:]
    size = img.size
    m = (alpha[..., 0] / 255 if mask is None else mask)[..., None]
    lum = rgb.mean(axis=2, keepdims=True)
    if grit:
        mottle = fractal(size, (160, 70, 30), rng)[..., None]
        fine = (smooth_noise(size, 3, rng) - 0.5)[..., None]
        speck = rng.normal(0, 1, size[::-1])[..., None]
        rgb *= 1 + m * grit * (0.30 * (mottle - 0.5) + 0.16 * fine + 0.05 * speck)
    if dents:
        w, h = size
        for _ in range(int(dents * w * h / 90000)):
            cx, cy, r = rng.random() * w, rng.random() * h, rng.uniform(14, 46)
            yy, xx = np.ogrid[:h, :w]
            dx, dy = (xx - cx) / r, (yy - cy) / r
            fall = np.clip(1 - (dx * dx + dy * dy), 0, 1) ** 2
            rgb *= 1 + (m[..., 0] * fall * (dx + dy) * 0.16)[..., None]
    if scratches:
        w, h = size
        light, dark = scratch_layers(size, int(scratches * w * h / 2200), rng, angles=(rng.random() * 3.14, 0.6, 2.3))
        rgb += m * light[..., None] * (225 - lum) * 0.7
        rgb *= 1 - m * dark[..., None] * 0.6
    if chips:
        band = edge_band(m[..., 0], 4) if edges is None else edges
        spots = smooth_noise(size, 7, rng) * smooth_noise(size, 40, rng)
        flake = np.clip((spots - 0.42) * 5, 0, 1) * band * chips
        rgb += flake[..., None] * (BARE - rgb) * 0.8
    if grime:
        w, h = size
        yy, xx = np.mgrid[:h, :w]
        corner = np.maximum(np.abs(xx / w - 0.5), np.abs(yy / h - 0.5)) * 2
        dirt = np.clip(fractal(size, (90, 25), rng) * corner ** 2 * 1.4 - 0.2, 0, 1)[..., None]
        rgb += m * dirt * grime * (OXIDE - rgb) * 0.55
    a[..., :3] = np.clip(rgb, 0, 255)
    return Image.fromarray(a.astype(np.uint8), 'RGBA')
