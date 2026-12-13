"""Vector drawing at 4x for the HD TS-style sidebar: masks, bevels, brushed metal, glow lines, button plates.

License: GPL v3.
"""
import numpy as np
from PIL import Image, ImageDraw, ImageFilter
SS = 4

def shift(m, dx, dy):
    """m moved by (dx, dy) supersampled px, zero filled."""
    o = np.zeros_like(m); h, w = m.shape
    o[max(dy, 0):h + min(dy, 0), max(dx, 0):w + min(dx, 0)] = m[max(-dy, 0):h - max(dy, 0), max(-dx, 0):w - max(dx, 0)]
    return o

class Canvas:
    """An RGB float canvas w x h px, drawn at SS times."""
    def __init__(self, w, h, rgb=(0, 0, 0)):
        self.w, self.h = w, h; self.a = np.zeros((h * SS, w * SS, 3)); self.a[:] = rgb
    def mask(self, fn):
        m = Image.new('L', (self.w * SS, self.h * SS)); fn(ImageDraw.Draw(m), SS); return np.asarray(m) / 255
    def rrect(self, x0, y0, x1, y1, r=0):
        return self.mask(lambda d, s: d.rounded_rectangle([x0 * s, y0 * s, x1 * s - 1, y1 * s - 1], radius=r * s, fill=255))
    def poly(self, pts):
        return self.mask(lambda d, s: d.polygon([(x * s, y * s) for x, y in pts], fill=255))
    def paint(self, m, col, alpha=1.0):
        c = np.asarray(col, float); m = (m * alpha)[..., None]
        self.a = self.a * (1 - m) + (c if c.ndim == 3 else c[None, None]) * m
    def bevel(self, m, b=1.0, hi=0.32, lo=0.6, soft=0.6):
        """Lights m's upper-left edge and shades its lower-right, b px wide."""
        k = max(1, round(b * SS)); e_hi = np.clip(m - shift(m, k, k), 0, 1); e_lo = np.clip(m - shift(m, -k, -k), 0, 1)
        if soft:
            e_hi = blur(e_hi, soft * SS); e_lo = blur(e_lo, soft * SS)
        self.paint(e_hi * m, (255, 250, 240), hi); self.paint(e_lo * m, (0, 0, 0), lo)
    def inset(self, m, b=1.5, lo=0.7, hi=0.22):
        """A recess: m's upper-left edge in shadow, its lower-right edge lit."""
        k = max(1, round(b * SS)); e_lo = np.clip(m - shift(m, k, k), 0, 1); e_hi = np.clip(m - shift(m, -k, -k), 0, 1)
        self.paint(blur(e_lo, SS * .6) * m, (0, 0, 0), lo); self.paint(blur(e_hi, SS * .5) * m, (220, 225, 235), hi)
    def vgrad(self, y0, y1, c0, c1):
        t = np.clip((np.arange(self.h * SS) / SS - y0) / max(y1 - y0, 1), 0, 1)[:, None, None]
        return np.broadcast_to(np.asarray(c0, float) * (1 - t) + np.asarray(c1, float) * t, self.a.shape)
    def hgrad_profile(self, x0, x1, stops):
        """Colours across x0..x1 from stops [(t, rgb)], as a full canvas array."""
        x = (np.arange(self.w * SS) / SS - x0) / max(x1 - x0, 1)
        ts = [t for t, _ in stops]; cs = np.array([c for _, c in stops], float)
        row = np.stack([np.interp(x, ts, cs[:, k]) for k in range(3)], -1)
        return np.broadcast_to(row[None], self.a.shape)
    def brushed(self, base, amp=5, horizontal=True, seed=1):
        """base (canvas array or rgb) with fine brushed-metal grain."""
        rng = np.random.default_rng(seed); n = rng.normal(0, 1, (self.h, self.w))
        im = Image.fromarray(((n * 40) + 128).clip(0, 255).astype(np.uint8))
        im = im.filter(ImageFilter.BoxBlur(0)).resize((self.w * 6, self.h) if horizontal else (self.w, self.h * 6))
        im = im.filter(ImageFilter.GaussianBlur((6, 0) if horizontal else (0, 6))).resize((self.w * SS, self.h * SS), Image.BILINEAR)
        g = (np.asarray(im, float) - 128) / 40 * amp
        return np.asarray(base, float) + g[..., None]
    def glow_line(self, x0, y0, x1, y1, w, rgb, glow=4, core_rgb=(255, 170, 150)):
        m = self.rrect(x0, y0, x1, y1, w / 2)
        self.paint(blur(m, glow * SS), rgb, 0.7); self.paint(m, rgb)
        core = self.rrect(x0 + 1, y0 + w * .3, x1 - 1, y0 + w * .55, 0); self.paint(blur(core, SS * .6), core_rgb, 0.7)
    def image(self, size=None):
        """The canvas downsampled to size, its own w x h by default."""
        out = Image.fromarray(self.a.clip(0, 255).astype(np.uint8))
        return out.resize(size or (self.w, self.h), Image.LANCZOS).convert('RGBA')

def blur(m, r):
    return np.asarray(Image.fromarray((m * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(r))) / 255

NOD_PLATE = {'body': ((52, 52, 58), (12, 12, 14)), 'lit': ((185, 28, 22), (70, 6, 5)),
             'edge': (200, 30, 24), 'lit_edge': (255, 120, 100)}


def plate(w, h, lit=False, rim_rgb=(165, 165, 176), scale=1, look=NOD_PLATE):
    """A button plate w x h units, drawn scale px a unit: a rounded body in look's colours, lit or not, with a
    gloss band, an accent line and a steel bevelled rim."""
    c = Canvas(w, h); r = look.get('radius', min(6, h * .18))
    outer = c.rrect(0, 0, w, h, r); c.paint(outer, (10, 9, 9))
    rimm = c.rrect(1, 1, w - 1, h - 1, r - 1); c.paint(rimm, c.vgrad(1, h - 1, tuple(min(255, v * 1.25) for v in rim_rgb), tuple(v * .55 for v in rim_rgb)))
    body = c.rrect(2.5, 2.5, w - 2.5, h - 2.5, max(1, r - 2))
    top, bot = look['lit'] if lit else look['body']
    c.paint(body, c.brushed(c.vgrad(2.5, h - 2.5, top, bot), amp=2.5, seed=w * 7 + h))
    gl = c.rrect(5, 3.5, w - 5, 3.5 + (h - 7) * .42, max(1, r - 3)); c.paint(blur(gl, SS) * body, (255, 255, 255), .10 if not lit else .16)
    c.inset(body, 1.0, lo=.55, hi=.18)
    edge = c.rrect(4, h - 4.5, w - 4, h - 3.2, 1); c.paint(edge * body, look['lit_edge'] if lit else look['edge'], .6)
    size = (round(w * scale), round(h * scale))
    img = c.image(size); a = Image.fromarray((outer * 255).astype(np.uint8)).resize(size, Image.LANCZOS)
    img.putalpha(a); return img
