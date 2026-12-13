"""Vector HD sidebar pieces: gold dome rivets and gold or red-and-gold pillar clamps, drawn at 4x then reduced.

License: GPL v3.
"""
import numpy as np
from PIL import Image
SS = 4
GOLD = [(70, 42, 8), (165, 115, 30), (225, 180, 70), (255, 238, 160)]
RED = [(70, 6, 4), (165, 18, 12), (220, 40, 28), (255, 130, 100)]

def ramp(stops, v):
    """Colour at brightness v (0..1) along stops, per pixel."""
    v = np.clip(v, 0, 1) * (len(stops) - 1); i = np.minimum(v.astype(int), len(stops) - 2); f = (v - i)[..., None]
    s = np.array(stops, float); return s[i] * (1 - f) + s[i + 1] * f

def dome(r, socket=True, stops=None):
    """A dome rivet of radius r px (gold, or stops) in a dark bevelled socket; RGBA, (2r+6) square."""
    stops = stops or GOLD
    R = r + (3 if socket else 0); n = 2 * R * SS
    y, x = (np.mgrid[0:n, 0:n] + 0.5) / SS - R
    d = np.hypot(x, y); out = np.zeros((n, n, 4))
    if socket:
        sk = d <= r + 2.6
        lit = np.clip((x + y) / (r * 1.4), -1, 1)
        rimc = np.where((d > r + 1.2)[..., None], np.stack([40 + 60 * (lit > 0.2)] * 3, -1), [[14, 13, 13]])
        out[sk, :3] = rimc[sk]; out[sk, 3] = 255
    on = d <= r
    hx, hy = -0.35 * r, -0.4 * r
    h = np.hypot(x - hx, y - hy) / (1.6 * r)
    v = 1.0 - h * 0.95 + 0.12 * np.clip(-(x + y) / r, -1, 1)
    v = np.where(d > r - 0.9, v * 0.55, v)
    out[on, :3] = ramp(stops, v)[on]; out[on, 3] = 255
    spec = np.exp(-(((x - hx) / (0.28 * r)) ** 2 + ((y - hy) / (0.2 * r)) ** 2))
    out[..., :3] = out[..., :3] * (1 - spec[..., None] * on[..., None]) + 255 * spec[..., None] * on[..., None]
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), 'RGBA').resize((2 * R, 2 * R), Image.LANCZOS)

def band(w, h, stops):
    """A metal band w x h, shaded across as a strap round a pillar lit from the upper left, outlined dark."""
    W, H = w * SS, h * SS
    t = (np.arange(W) + 0.5) / W
    v = 0.42 + 0.5 * np.exp(-((t - 0.3) / 0.16) ** 2) + 0.18 * np.exp(-((t - 0.78) / 0.1) ** 2) - 0.3 * (np.abs(t - 0.5) > 0.44)
    a = np.tile(ramp(stops, v)[None], (H, 1, 1))
    yy = (np.arange(H) + 0.5) / H
    a *= (1 + 0.35 * np.exp(-(yy / 0.12) ** 2) - 0.4 * np.exp(-((1 - yy) / 0.12) ** 2))[:, None, None]
    out = np.zeros((H, W, 4)); out[..., :3] = a; out[..., 3] = 255
    e = SS
    out[:e, :, :3] = out[-e:, :, :3] = out[:, :e, :3] = out[:, -e:, :3] = (22, 15, 6)
    return Image.fromarray(out.clip(0, 255).astype(np.uint8), 'RGBA').resize((w, h), Image.LANCZOS)

def clamp(w, h, red=False):
    """A pillar clamp w x h: a gold band, or for red a gold plate held by a red band above and below."""
    if not red: return band(w, h, GOLD)
    img = Image.new('RGBA', (w + 2, h)); rb = max(4, h // 5)
    img.alpha_composite(band(w - 2, h - 2 * rb + 2, GOLD), (2, rb - 1))
    r = band(w + 2, rb, RED); img.alpha_composite(r, (0, 0)); img.alpha_composite(r, (0, h - rb))
    return img
