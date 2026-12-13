#!/usr/bin/env python3
"""Draw the Ember icon: a glowing piece of charcoal, made from noise only.

Usage: make_icon.py <outdir>
Writes ember_1024.png plus the sizes the launcher and HUD mod need.
"""
import sys, os, base64, io
import numpy as np
from PIL import Image, ImageFilter

N = 1024
rng = np.random.default_rng(7)


def value_noise(n, cells, seed):
    r = np.random.default_rng(seed)
    g = r.random((cells + 1, cells + 1))
    x = np.linspace(0, cells, n, endpoint=False)
    xi = x.astype(int); xf = x - xi
    xf = xf * xf * (3 - 2 * xf)
    a = g[xi][:, xi]; b = g[xi][:, xi + 1]
    c = g[xi + 1][:, xi]; d = g[xi + 1][:, xi + 1]
    fx = xf[None, :]; fy = xf[:, None]
    return (a * (1 - fx) + b * fx) * (1 - fy) + (c * (1 - fx) + d * fx) * fy


def fbm(n, base, octaves, seed):
    out = np.zeros((n, n)); amp = 1; tot = 0
    for o in range(octaves):
        out += amp * value_noise(n, base * 2 ** o, seed + o)
        tot += amp; amp *= 0.5
    return out / tot


def voronoi(xx, yy, n, pts_count, seed, scale_y=1.0):
    """Returns (distance to nearest cell border, cell id) on warped coords."""
    r = np.random.default_rng(seed)
    pts = r.random((pts_count, 2)) * n
    d1 = np.full(xx.shape, 1e9, np.float32); d2 = d1.copy(); ids = np.zeros(xx.shape, np.int32)
    for i, (px, py) in enumerate(pts):
        d = np.sqrt((xx - px) ** 2 + ((yy - py) * scale_y) ** 2)
        m = d < d1
        d2 = np.where(m, d1, np.minimum(d2, d))
        ids = np.where(m, i, ids)
        d1 = np.where(m, d, d1)
    return d2 - d1, ids


yy, xx = np.mgrid[0:N, 0:N].astype(np.float64)
cx, cy = N * 0.5, N * 0.60
dx = (xx - cx) / (N * 0.36)
dy = (yy - cy) / (N * 0.27)
ang = np.arctan2(dy, dx)
rad = np.sqrt(dx ** 2 + dy ** 2)

# Irregular lump outline: radius wobbles with angle, flatter underneath.
wob = np.zeros_like(ang)
for k, a, ph in [(2, 0.06, 0.3), (3, 0.07, 1.1), (4, 0.04, 2.6), (5, 0.04, 2.0), (7, 0.03, 0.4), (11, 0.02, 1.7), (17, 0.012, 0.9)]:
    wob += a * np.sin(k * ang + ph)
edge = 1.0 + wob + 0.10 * (fbm(N, 7, 5, 11) - 0.5)
flat_bottom = np.where(dy > 0, 1 - 0.22 * np.clip(dy, 0, 1), 1.0)
inside = rad / (edge * flat_bottom)
mask = np.clip((1.0 - inside) * 60, 0, 1)

# Domain-warped plates: the charcoal splits into lumpy scales.
wx = (fbm(N, 6, 4, 101) - 0.5) * N * 0.06
wy = (fbm(N, 6, 4, 102) - 0.5) * N * 0.06
v1, id1 = voronoi(xx + wx, yy + wy, N, 60, 31, 1.35)
wx2 = (fbm(N, 14, 3, 103) - 0.5) * N * 0.02
v2, _ = voronoi(xx + wx + wx2, yy + wy + wx2, N, 220, 32, 1.1)
crack_w = 10 + 10 * fbm(N, 9, 3, 104)              # cracks vary in width
crack = np.exp(-(v1 / crack_w) ** 2)
fine = np.exp(-(v2 / 3.0) ** 2) * 0.45
groove = np.clip(crack + fine, 0, 1)

# Height field: a dome, plates bulge, cracks sink, plus a rough grain.
dome = np.sqrt(np.clip(1 - inside ** 2, 0, 1))
plate_bulge = np.clip(v1 / 40.0, 0, 1) ** 0.5
grain = fbm(N, 64, 3, 51)
height = dome * 0.9 + plate_bulge * 0.10 - groove * 0.10 + 0.02 * grain
gy, gx = np.gradient(height * N * 0.25)
nx, ny, nz = -gx, -gy, np.ones_like(gx)
nl = np.sqrt(nx * nx + ny * ny + nz * nz)
nx, ny, nz = nx / nl, ny / nl, nz / nl
# Light from top-left (cool, dim daylight) and from below (the fire's own heat).
lx, ly, lz = -0.45, -0.6, 0.66
diff = np.clip(nx * lx + ny * ly + nz * lz, 0, 1)
fire_l = np.clip(nx * 0.0 + ny * 0.8 + nz * 0.6, 0, 1)

# Heat: hottest low and in the middle; each plate gets its own heat.
plate_heat = np.random.default_rng(5).random(61)[id1]
heat = np.clip(0.35 + 0.65 * dy - 0.10 * rad + 0.35 * (plate_heat - 0.5) + 0.25 * (fbm(N, 5, 5, 21) - 0.5), 0, 1)

coal = np.stack([0.07 + 0.06 * grain, 0.06 + 0.05 * grain, 0.06 + 0.045 * grain], -1)
ash_amt = np.clip((-dy * 1.0 + 0.05) * 1.5 + 1.2 * (fbm(N, 20, 4, 61) - 0.5) + 0.4 * (0.5 - plate_heat), 0, 1)
ash_amt *= np.clip(1 - groove * 2.2, 0, 1)
ash = np.stack([0.55 + 0.2 * grain, 0.52 + 0.18 * grain, 0.50 + 0.17 * grain], -1)
surface = coal * (1 - ash_amt[..., None] * 0.8) + ash * (ash_amt[..., None] * 0.8)
surface *= (0.25 + 0.95 * diff)[..., None]


def fire(t):
    """Black-body-like ramp: deep red, orange, yellow, near white."""
    t = np.clip(t, 0, 1)
    stops = np.array([[0.20, 0.01, 0.0], [0.72, 0.09, 0.01], [1.0, 0.36, 0.04],
                      [1.0, 0.66, 0.18], [1.0, 0.93, 0.66]])
    pos = np.linspace(0, 1, len(stops))
    out = np.zeros(t.shape + (3,))
    for i in range(len(stops) - 1):
        w = np.clip((t - pos[i]) / (pos[i + 1] - pos[i]), 0, 1)[..., None]
        sel = ((t >= pos[i]) & (t <= pos[i + 1] + 1e-9))[..., None]
        out = np.where(sel, stops[i] * (1 - w) + stops[i + 1] * w, out)
    return out


# Smoulder under thin ash, glow bleeding out of the cracks onto plate edges.
bleed = np.exp(-(v1 / (crack_w * 3.2)) ** 2)
smoulder = np.clip(heat * 0.9 - ash_amt * 0.55, 0, 1) * (0.55 + 0.45 * fbm(N, 28, 3, 71))
smoulder = np.clip(smoulder + bleed * heat * 0.45, 0, 1)
body_glow = fire(smoulder * 0.62) * (smoulder[..., None] * 0.95)
crack_t = np.clip(groove * (0.35 + 0.85 * heat), 0, 1)
crack_glow = fire(crack_t) * np.clip(crack_t * 1.5, 0, 1)[..., None]

col = surface + body_glow + crack_glow + fire(heat * 0.5) * (fire_l * heat * 0.25)[..., None]
# Bright underside where it sits on the heat.
under = np.clip((dy - 0.30) * 2.0, 0, 1) * mask * heat
col = col * (1 - under[..., None] * 0.55) + fire(0.55 + 0.35 * under) * (under[..., None] * 0.55)
col = np.clip(col, 0, 1)

rgba = np.zeros((N, N, 4))
rgba[..., :3] = col
rgba[..., 3] = mask

# Outer heat glow around the lump.
glow_src = Image.fromarray((mask * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(N * 0.06))
g = np.asarray(glow_src, dtype=np.float64) / 255.0
g = np.clip(g * 1.15, 0, 1) * np.clip(0.55 + 0.6 * ((yy - cy) / N + 0.2), 0.2, 1.0)
glow_rgb = np.array([1.0, 0.36, 0.06])

# Sparks drifting up.
spark_a = np.zeros((N, N)); spark_c = np.zeros((N, N))
for sx, sy, sr in [(0.40, 0.26, 8), (0.57, 0.21, 7), (0.66, 0.29, 5), (0.49, 0.17, 4), (0.33, 0.31, 4)]:
    d = np.sqrt((xx - sx * N) ** 2 + (yy - sy * N) ** 2)
    spark_c = np.maximum(spark_c, np.exp(-(d / sr) ** 2))
    spark_a = np.maximum(spark_a, np.exp(-(d / (sr * 4.5)) ** 2) * 0.55)

# Faint flame lick rising from the top.
fl_noise = fbm(N, 6, 4, 81)
fx = (xx - (cx + 30 * (fl_noise - 0.5) * 4)) / (N * 0.11)
fy = (cy - N * 0.18 - yy) / (N * 0.30)
flame = np.clip(1 - (fx ** 2) / np.clip(1 - fy, 0.05, 1) ** 1.6, 0, 1) * np.clip(fy * 4, 0, 1) * np.clip(1 - fy, 0, 1)
flame = flame * (0.6 + 0.6 * fbm(N, 14, 3, 91)) * 0.42

# Compose: glow behind, flame and lump, sparks over everything.
out = np.zeros((N, N, 4))
out[..., :3] = glow_rgb
out[..., 3] = g * 0.75


def over(dst, rgb, a):
    a = np.clip(a, 0, 1)[..., None]
    da = dst[..., 3:4]
    oa = a + da * (1 - a)
    orgb = (rgb * a + dst[..., :3] * da * (1 - a)) / np.maximum(oa, 1e-6)
    return np.concatenate([orgb, oa], -1)


out = over(out, fire(0.45 + 0.4 * flame / 0.42), flame)
out = over(out, rgba[..., :3], rgba[..., 3])
out = over(out, np.broadcast_to(np.array([1.0, 0.55, 0.15]), (N, N, 3)), spark_a)
out = over(out, np.broadcast_to(np.array([1.0, 0.93, 0.65]), (N, N, 3)), spark_c)

img = Image.fromarray((np.clip(out, 0, 1) * 255 + 0.5).astype(np.uint8), "RGBA")
# Square crop around the lump itself, so it fills the icon at small sizes.
ys, xs = np.nonzero(mask > 0.5)
x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
side = int((x1 - x0) * 1.10)
mx = (x0 + x1) // 2
top = max(0, y1 + int(side * 0.07) - side)
canvas = img.crop((mx - side // 2, top, mx - side // 2 + side, top + side))
big = canvas.resize((1024, 1024), Image.LANCZOS)

outdir = sys.argv[1]
os.makedirs(outdir, exist_ok=True)
big.save(os.path.join(outdir, "ember_1024.png"))


def sized(s):
    im = big.resize((s, s), Image.LANCZOS)
    if s <= 48:  # small sizes: a touch more contrast so it still reads
        from PIL import ImageEnhance
        a = im.getchannel("A")
        im = ImageEnhance.Contrast(im.convert("RGB")).enhance(1.15).convert("RGBA")
        im.putalpha(a)
    return im


for s in (16, 24, 32, 48, 64, 128, 256, 512):
    sized(s).save(os.path.join(outdir, f"ember_{s}.png"))

ico_sizes = [(s, s) for s in (16, 24, 32, 48, 64, 128, 256)]
sized(256).save(os.path.join(outdir, "emberlauncher.ico"), sizes=ico_sizes)
big.save(os.path.join(outdir, "emberlauncher.icns"))

buf = io.BytesIO(); sized(256).save(buf, "PNG", optimize=True)
b64 = base64.b64encode(buf.getvalue()).decode()
svg = ('<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" '
       'width="256" height="256" viewBox="0 0 256 256">\n'
       f'  <image width="256" height="256" xlink:href="data:image/png;base64,{b64}"/>\n</svg>\n')
open(os.path.join(outdir, "ember.svg"), "w").write(svg)
print("ok")
