#!/usr/bin/env python3
"""Draws Ember's five resource packs from scratch (no Mojang or third-party art) and zips them.

Usage: make_packs.py <output folder>
Every texture is generated here with noise and shapes, so the packs are entirely Ember's own.
Packs replace only the textures listed; everything else stays as the game draws it.
"""
import io
import json
import os
import sys
import zipfile

import numpy as np
from PIL import Image, ImageDraw

MIN_FORMAT = 75   # 1.21.11
MAX_FORMAT = 104  # 26.4

# ---------------------------------------------------------------- noise helpers (all tileable)

def value_noise(size, cells, rng):
    cells = max(1, min(cells, size))
    g = rng.random((cells, cells))
    t = np.arange(size) / size * cells
    i0 = np.floor(t).astype(int)
    f = t - i0
    u = f * f * (3 - 2 * f)
    a0 = i0 % cells
    a1 = (i0 + 1) % cells
    top = g[np.ix_(a0, a0)] * (1 - u)[None, :] + g[np.ix_(a0, a1)] * u[None, :]
    bot = g[np.ix_(a1, a0)] * (1 - u)[None, :] + g[np.ix_(a1, a1)] * u[None, :]
    return top * (1 - u)[:, None] + bot * u[:, None]


def fbm(size, base, octaves, rng, gain=0.5):
    out = np.zeros((size, size))
    amp, total, cells = 1.0, 0.0, base
    for _ in range(octaves):
        out += value_noise(size, cells, rng) * amp
        total += amp
        amp *= gain
        cells *= 2
    return out / total


def stretched(size, cx, cy, octaves, rng):
    """Noise with different frequency along x and y (wood grain, bark)."""
    out = np.zeros((size, size))
    amp, total = 1.0, 0.0
    for o in range(octaves):
        big = value_noise(size, max(cx, cy) * 2 ** o, rng)
        # squash one axis by sampling a band of rows/columns
        if cx < cy:
            col = big[:, :: max(1, size // (cx * 2 ** o))]
            img = np.array(Image.fromarray((col * 255).astype(np.uint8)).resize((size, size), Image.BILINEAR)) / 255
        else:
            row = big[:: max(1, size // (cy * 2 ** o)), :]
            img = np.array(Image.fromarray((row * 255).astype(np.uint8)).resize((size, size), Image.BILINEAR)) / 255
        out += img * amp
        total += amp
        amp *= 0.5
    return out / total


def voronoi(size, count, rng):
    pts = rng.random((count, 2)) * size
    yy, xx = np.mgrid[0:size, 0:size]
    d = np.empty((count, size, size))
    for k, (px, py) in enumerate(pts):
        dx = np.abs(xx - px)
        dy = np.abs(yy - py)
        dx = np.minimum(dx, size - dx)
        dy = np.minimum(dy, size - dy)
        d[k] = np.sqrt(dx * dx + dy * dy)
    order = np.argsort(d, axis=0)
    nearest = order[0]
    d1 = np.take_along_axis(d, order[0:1], 0)[0]
    d2 = np.take_along_axis(d, order[1:2], 0)[0]
    return nearest, d1, d2


def norm(a):
    lo, hi = a.min(), a.max()
    return (a - lo) / (hi - lo + 1e-9)


def colorize(v, c0, c1):
    """Blend from colour c0 (v=0) to c1 (v=1). Returns HxWx3 floats 0..255."""
    c0 = np.array(c0, float)
    c1 = np.array(c1, float)
    return c0 + (c1 - c0) * v[..., None]


def rgba(rgb, alpha=None):
    rgb = np.clip(rgb, 0, 255)
    if alpha is None:
        alpha = np.full(rgb.shape[:2], 255.0)
    a = np.clip(alpha, 0, 255)
    return Image.fromarray(np.dstack([rgb, a]).astype(np.uint8), "RGBA")


def gray(v, lo, hi, alpha=None):
    g = lo + (hi - lo) * v
    return rgba(np.dstack([g, g, g]), alpha)


def png(img):
    buf = io.BytesIO()
    img.save(buf, "PNG", optimize=True)
    return buf.getvalue()


def strip(frames):
    w, h = frames[0].size
    out = Image.new("RGBA", (w, h * len(frames)))
    for i, f in enumerate(frames):
        out.paste(f, (0, i * h))
    return out


def anim_meta(frametime):
    return json.dumps({"animation": {"frametime": frametime, "interpolate": True}}).encode()


# ---------------------------------------------------------------- natural materials, any size

def stone(size, rng, base=(124, 124, 126), spread=34, speck=None):
    n = norm(fbm(size, max(2, size // 16), 5, rng, 0.55))
    ridge = 1 - np.abs(fbm(size, max(2, size // 12), 3, rng) * 2 - 1)
    v = n * 0.75 + (ridge > 0.93) * -0.35
    rgb = np.array(base, float) + (v[..., None] - 0.5) * spread * 2
    if speck is not None:
        s = value_noise(size, size, rng) > 0.93
        rgb[s] = np.array(speck, float) + rng.normal(0, 8, (s.sum(), 1))
    return rgba(rgb)


def cobble(size, rng):
    count = 9 if size <= 16 else 14
    nearest, d1, d2 = voronoi(size, count, rng)
    shade = rng.uniform(0.75, 1.15, count)[nearest]
    grain = fbm(size, max(2, size // 8), 4, rng)
    edge = np.clip((d2 - d1) / (size / 16 * 1.6), 0, 1)
    v = (0.42 + grain * 0.35) * shade * (0.35 + 0.65 * edge)
    # light from the top-left on each stone
    return rgba(colorize(np.clip(v, 0, 1), (30, 30, 32), (190, 190, 194)))


def dirt(size, rng):
    n = norm(fbm(size, max(2, size // 8), 5, rng))
    rgb = colorize(n, (88, 58, 38), (150, 108, 74))
    pebbles = value_noise(size, size // 2, rng) > 0.86
    rgb[pebbles] = rgb[pebbles] * 0.72 + 40
    return rgba(rgb)


def grass_top(size, rng):
    blades = norm(fbm(size, size // 2, 3, rng, 0.6))
    soft = norm(fbm(size, max(2, size // 8), 3, rng))
    return gray(np.clip(blades * 0.7 + soft * 0.3, 0, 1), 120, 210)


def grass_side_and_overlay(size, rng):
    base = np.array(dirt(size, rng))[..., :3].astype(float)
    yy = np.arange(size)[:, None] / size
    fringe = 0.18 + 0.10 * value_noise(size, max(4, size // 4), rng)[0][None, :]
    mask = yy < fringe
    base[np.broadcast_to(mask, base.shape[:2])] = 150  # neutral under the tinted overlay
    side = rgba(base)
    blades = norm(fbm(size, size // 2, 2, rng))
    over_alpha = np.where(np.broadcast_to(mask, (size, size)), 255, 0)
    overlay = gray(blades, 125, 205, over_alpha)
    return side, overlay


def sand(size, rng, c0=(196, 178, 128), c1=(232, 216, 170)):
    n = norm(fbm(size, size // 2, 3, rng, 0.7) * 0.6 + fbm(size, max(2, size // 16), 3, rng) * 0.4)
    return rgba(colorize(n, c0, c1))


def gravel(size, rng):
    nearest, d1, d2 = voronoi(size, 30 if size > 16 else 14, rng)
    tint = rng.choice([0.0, 1.0], len(np.unique(nearest)) + 64)[nearest]
    shade = rng.uniform(0.6, 1.1, nearest.max() + 1)[nearest]
    edge = np.clip((d2 - d1) / (size / 32 + 0.6), 0, 1)
    grey = colorize(shade * (0.4 + 0.6 * edge), (40, 38, 38), (175, 168, 164))
    brown = colorize(shade * (0.4 + 0.6 * edge), (45, 35, 28), (160, 130, 105))
    rgb = np.where(tint[..., None] > 0.5, brown, grey)
    return rgba(rgb)


def planks(size, rng):
    boards = 4
    h = size // boards
    grain = stretched(size, 2, max(4, size // 4), 4, rng)
    rgb = colorize(norm(grain), (126, 92, 52), (184, 142, 88))
    for b in range(boards):
        rgb[b * h: b * h + 1] *= 0.55
        rgb[b * h: (b + 1) * h] *= rng.uniform(0.9, 1.06)
        x = int(rng.integers(size // 4, size - size // 4))
        rgb[b * h + 1:(b + 1) * h, x: x + max(1, size // 64)] *= 0.6
    return rgba(rgb)


def bark(size, rng):
    ridges = stretched(size, max(4, size // 4), 2, 4, rng)
    v = norm(ridges)
    v = np.where(v < 0.35, v * 0.5, v)
    return rgba(colorize(v, (52, 38, 24), (118, 90, 58)))


def log_top(size, rng):
    yy, xx = np.mgrid[0:size, 0:size] + 0.5
    c = size / 2
    r = np.sqrt((xx - c) ** 2 + (yy - c) ** 2) / (size / 2)
    wobble = fbm(size, 4, 3, rng) * 0.12
    rings = (np.sin((r + wobble) * 22) + 1) / 2
    rgb = colorize(rings * 0.6 + fbm(size, size // 4, 2, rng) * 0.4, (150, 112, 66), (196, 156, 102))
    edge = np.maximum(np.abs(xx - c), np.abs(yy - c)) > size / 2 - max(1, size / 10)
    rgb[edge] = np.array(bark(size, rng))[..., :3][edge]
    return rgba(rgb)


def leaves(size, rng):
    blobs = norm(fbm(size, max(4, size // 4), 4, rng, 0.6))
    alpha = np.where(blobs > 0.32, 255, 0)
    v = norm(fbm(size, size // 2, 2, rng))
    return gray(v, 70, 190, alpha)


def water_frames(size, rng, frames=32, alpha=175, lo=150, hi=215):
    a = fbm(size, max(2, size // 8), 3, rng)
    b = fbm(size, max(2, size // 8), 3, rng)
    out = []
    step = size // frames if size >= frames else 1
    for f in range(frames):
        k = (f * size) // frames
        v = norm(np.roll(a, k, axis=0) * 0.6 + np.roll(b, k, axis=1) * 0.4)
        out.append(gray(v, lo, hi, np.full((size, size), alpha)))
    return strip(out)


def fire_frames(size, rng, low_rows, frames=32):
    tall = fbm(size, 4, 4, rng)
    out = []
    yy = np.arange(size)[:, None] / size
    height = np.clip((yy - low_rows / size) / (1 - low_rows / size + 1e-9), 0, 1)
    for f in range(frames):
        v = np.roll(tall, -(f * size) // frames, axis=0)
        heat = v * 0.9 + height * 0.55
        alpha = np.where((heat > 0.62) & (yy >= low_rows / size), 255, 0)
        rgb = colorize(np.clip((heat - 0.5) * 1.8, 0, 1), (200, 40, 10), (255, 230, 120))
        out.append(rgba(rgb, alpha))
    return strip(out)


# ---------------------------------------------------------------- flat 16x look

def flat(base, tones, rng, size=16, pattern="speck"):
    rgb = np.zeros((size, size, 3)) + np.array(base, float)
    if pattern == "speck":
        n = value_noise(size, 8, rng)
        rgb += (np.digitize(n, [0.33, 0.66])[..., None] - 1) * tones
    elif pattern == "boards":
        for r in range(0, size, 4):
            rgb[r] -= tones * 2
    elif pattern == "rings":
        yy, xx = np.mgrid[0:size, 0:size] + 0.5
        r = np.maximum(np.abs(xx - 8), np.abs(yy - 8))
        rgb += ((r.astype(int) % 3 == 0)[..., None]) * tones
    elif pattern == "bark":
        for c in range(0, size, 3):
            rgb[:, c] -= tones * 1.5
    return rgba(rgb)


# ---------------------------------------------------------------- GUI pieces

def nine_slice_meta(w, h, border):
    return json.dumps({"gui": {"scaling": {"type": "nine_slice", "width": w, "height": h, "border": border}}}).encode()


def panel(w, h, fill, border, top_light=None, radius=0):
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    d.rectangle([0, 0, w - 1, h - 1], fill=fill, outline=border)
    if top_light:
        d.line([1, 1, w - 2, 1], fill=top_light)
    return img


def crosshair():
    img = Image.new("RGBA", (15, 15), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    white = (255, 255, 255, 255)
    d.line([7, 2, 7, 5], fill=white)
    d.line([7, 9, 7, 12], fill=white)
    d.line([2, 7, 5, 7], fill=white)
    d.line([9, 7, 12, 7], fill=white)
    d.point([7, 7], fill=white)
    return img


def icon(kind):
    size = 64
    img = Image.new("RGBA", (size, size), (20, 20, 24, 255))
    d = ImageDraw.Draw(img)
    orange = (255, 138, 61, 255)
    light = (236, 236, 241, 255)
    d.rectangle([2, 2, size - 3, size - 3], outline=orange, width=2)
    if kind == "pvp":
        d.line([16, 48, 46, 18], fill=light, width=4)
        d.line([18, 18, 48, 48], fill=orange, width=4)
    elif kind == "realism":
        d.polygon([(8, 52), (26, 20), (36, 36), (44, 26), (58, 52)], fill=(120, 140, 110, 255))
        d.polygon([(22, 27), (26, 20), (30, 27)], fill=light)
        d.ellipse([42, 8, 54, 20], fill=orange)
    elif kind == "darkui":
        for i, y in enumerate([14, 28, 42]):
            d.rounded_rectangle([12, y, 52, y + 9], radius=2, fill=(36, 36, 44, 255),
                                outline=orange if i == 1 else (58, 58, 70, 255))
    elif kind == "clear":
        d.rectangle([14, 14, 50, 50], outline=(200, 230, 255, 255), width=2)
        d.line([20, 40, 30, 24], fill=(200, 230, 255, 160), width=2)
    elif kind == "flat":
        cols = [(110, 170, 80), (130, 130, 134), (150, 108, 74), (190, 150, 95)]
        for i, c in enumerate(cols):
            x, y = 12 + (i % 2) * 21, 12 + (i // 2) * 21
            d.rectangle([x, y, x + 18, y + 18], fill=c + (255,))
    return img


# ---------------------------------------------------------------- packs

def write_pack(out_dir, name, desc, icon_kind, files):
    path = os.path.join(out_dir, name + ".zip")
    meta = {"pack": {"description": desc, "min_format": MIN_FORMAT, "max_format": MAX_FORMAT}}
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("pack.mcmeta", json.dumps(meta, indent=2))
        z.writestr("pack.png", png(icon(icon_kind)))
        for rel, data in sorted(files.items()):
            z.writestr("assets/minecraft/" + rel, data)
    return path


def blocks(size, rng):
    """The natural blocks shared by Realism (64x)."""
    f = {}
    T = "textures/block/"
    f[T + "stone.png"] = png(stone(size, rng))
    f[T + "andesite.png"] = png(stone(size, rng, (134, 136, 136), 26, speck=(96, 98, 98)))
    f[T + "diorite.png"] = png(stone(size, rng, (196, 194, 194), 30, speck=(110, 110, 112)))
    f[T + "granite.png"] = png(stone(size, rng, (150, 104, 86), 30, speck=(190, 140, 120)))
    f[T + "cobblestone.png"] = png(cobble(size, rng))
    f[T + "dirt.png"] = png(dirt(size, rng))
    f[T + "grass_block_top.png"] = png(grass_top(size, rng))
    side, overlay = grass_side_and_overlay(size, rng)
    f[T + "grass_block_side.png"] = png(side)
    f[T + "grass_block_side_overlay.png"] = png(overlay)
    f[T + "sand.png"] = png(sand(size, rng))
    f[T + "gravel.png"] = png(gravel(size, rng))
    f[T + "oak_planks.png"] = png(planks(size, rng))
    f[T + "oak_log.png"] = png(bark(size, rng))
    f[T + "oak_log_top.png"] = png(log_top(size, rng))
    f[T + "oak_leaves.png"] = png(leaves(size, rng))
    f[T + "water_still.png"] = png(water_frames(size, rng))
    f[T + "water_still.png.mcmeta"] = anim_meta(2)
    return f


def pack_realism(out, rng):
    write_pack(out, "Ember Realism", "Ember Realism: detailed natural blocks (64x)", "realism", blocks(64, rng))


def pack_flat(out, rng):
    T = "textures/block/"
    side = flat((150, 108, 74), 10, rng)
    side_px = np.array(side)
    side_px[:4, :, :3] = 150
    over = np.zeros((16, 16, 4), np.uint8)
    over[:4] = (170, 170, 170, 255)
    over[4, ::3] = (170, 170, 170, 255)
    f = {
        T + "stone.png": png(flat((128, 128, 130), 8, rng)),
        T + "andesite.png": png(flat((136, 138, 138), 7, rng)),
        T + "diorite.png": png(flat((200, 198, 198), 8, rng)),
        T + "granite.png": png(flat((152, 106, 88), 8, rng)),
        T + "cobblestone.png": png(flat((112, 112, 114), 14, rng)),
        T + "dirt.png": png(flat((140, 100, 68), 8, rng)),
        T + "grass_block_top.png": png(flat((170, 170, 170), 10, rng)),
        T + "grass_block_side.png": png(Image.fromarray(side_px, "RGBA")),
        T + "grass_block_side_overlay.png": png(Image.fromarray(over, "RGBA")),
        T + "sand.png": png(flat((222, 206, 160), 6, rng)),
        T + "gravel.png": png(flat((136, 128, 124), 14, rng)),
        T + "oak_planks.png": png(flat((176, 136, 84), 8, rng, pattern="boards")),
        T + "oak_log.png": png(flat((104, 80, 50), 8, rng, pattern="bark")),
        T + "oak_log_top.png": png(flat((170, 132, 80), 12, rng, pattern="rings")),
        T + "oak_leaves.png": png(flat((150, 150, 150), 14, rng)),
        T + "water_still.png": png(water_frames(16, rng, frames=16, alpha=190, lo=165, hi=200)),
        T + "water_still.png.mcmeta": anim_meta(3),
    }
    write_pack(out, "Ember Flat", "Ember Flat: clean, simple block colours", "flat", f)


HANDHELD_SMALL = {
    "thirdperson_righthand": {"rotation": [0, -90, 55], "translation": [0, 3.0, 0.8], "scale": [0.72, 0.72, 0.72]},
    "thirdperson_lefthand": {"rotation": [0, 90, -55], "translation": [0, 3.0, 0.8], "scale": [0.72, 0.72, 0.72]},
    "firstperson_righthand": {"rotation": [0, -90, 25], "translation": [1.4, 1.4, 1.0], "scale": [0.48, 0.48, 0.48]},
    "firstperson_lefthand": {"rotation": [0, 90, -25], "translation": [1.4, 1.4, 1.0], "scale": [0.48, 0.48, 0.48]},
}


def pack_pvp(out, rng):
    f = {}
    for mat in ["wooden", "stone", "copper", "iron", "golden", "diamond", "netherite"]:
        for tool in ["sword", "axe"]:
            item = f"{mat}_{tool}"
            model = {"parent": "minecraft:item/handheld",
                     "textures": {"layer0": f"minecraft:item/{item}"},
                     "display": HANDHELD_SMALL}
            f[f"models/item/{item}.json"] = json.dumps(model, indent=2).encode()
    f["textures/gui/sprites/hud/crosshair.png"] = png(crosshair())
    f["textures/block/fire_0.png"] = png(fire_frames(16, rng, low_rows=7))
    f["textures/block/fire_0.png.mcmeta"] = anim_meta(1)
    f["textures/block/fire_1.png"] = png(fire_frames(16, rng, low_rows=7))
    f["textures/block/fire_1.png.mcmeta"] = anim_meta(1)
    write_pack(out, "Ember PvP", "Ember PvP: small swords and axes, clean crosshair, low fire", "pvp", f)


def pack_darkui(out, rng):
    S = "textures/gui/sprites/"
    dark, mid, edge, orange = (28, 28, 34, 255), (40, 40, 48, 255), (58, 58, 70, 255), (255, 138, 61, 255)
    f = {}

    def add(name, img, border):
        f[S + name + ".png"] = png(img)
        f[S + name + ".png.mcmeta"] = nine_slice_meta(img.size[0], img.size[1], border)

    add("widget/button", panel(200, 20, mid, edge, top_light=(56, 56, 66, 255)), 3)
    add("widget/button_highlighted", panel(200, 20, (48, 48, 58, 255), orange, top_light=(70, 70, 82, 255)), 3)
    add("widget/button_disabled", panel(200, 20, (24, 24, 28, 255), (36, 36, 42, 255)), 3)
    add("widget/slider", panel(200, 20, dark, edge), 3)
    add("widget/slider_highlighted", panel(200, 20, dark, orange), 3)
    add("widget/slider_handle", panel(8, 20, (70, 70, 82, 255), edge), 2)
    add("widget/slider_handle_highlighted", panel(8, 20, orange, (255, 174, 115, 255)), 2)
    add("widget/text_field", panel(200, 20, (18, 18, 22, 255), edge), 1)
    add("widget/text_field_highlighted", panel(200, 20, (18, 18, 22, 255), orange), 1)

    hotbar = Image.new("RGBA", (182, 22), (0, 0, 0, 0))
    d = ImageDraw.Draw(hotbar)
    d.rectangle([0, 0, 181, 21], fill=(20, 20, 24, 200), outline=edge)
    for i in range(1, 9):
        d.line([1 + i * 20, 2, 1 + i * 20, 19], fill=(46, 46, 56, 255))
    f[S + "hud/hotbar.png"] = png(hotbar)
    sel = Image.new("RGBA", (24, 23), (0, 0, 0, 0))
    ImageDraw.Draw(sel).rectangle([0, 0, 23, 22], outline=orange, width=2)
    f[S + "hud/hotbar_selection.png"] = png(sel)

    bg = Image.new("RGBA", (16, 16), (18, 18, 22, 255))
    f["textures/gui/menu_background.png"] = png(bg)
    f["textures/gui/menu_list_background.png"] = png(Image.new("RGBA", (16, 16), (24, 24, 30, 255)))
    sep = Image.new("RGBA", (32, 2), (0, 0, 0, 0))
    ImageDraw.Draw(sep).line([0, 0, 31, 0], fill=(255, 138, 61, 160))
    f["textures/gui/header_separator.png"] = png(sep)
    f["textures/gui/footer_separator.png"] = png(sep)
    write_pack(out, "Ember Dark UI", "Ember Dark UI: dark buttons, sliders, text boxes and hotbar", "darkui", f)


def pack_clear(out, rng):
    T = "textures/block/"
    glass = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    ImageDraw.Draw(glass).rectangle([0, 0, 15, 15], outline=(220, 238, 255, 110))
    pane_top = Image.new("RGBA", (16, 16), (0, 0, 0, 0))
    ImageDraw.Draw(pane_top).rectangle([0, 7, 15, 8], fill=(220, 238, 255, 110))
    f = {
        T + "glass.png": png(glass),
        T + "glass_pane_top.png": png(pane_top),
        T + "water_still.png": png(water_frames(16, rng, frames=16, alpha=90, lo=170, hi=215)),
        T + "water_still.png.mcmeta": anim_meta(3),
        "textures/misc/pumpkinblur.png": png(Image.new("RGBA", (16, 16), (0, 0, 0, 0))),
        "textures/misc/vignette.png": png(Image.new("RGBA", (16, 16), (0, 0, 0, 0))),
    }
    write_pack(out, "Ember Clear View", "Ember Clear View: clear glass and water, no pumpkin blur or vignette", "clear", f)


def main():
    out = sys.argv[1]
    os.makedirs(out, exist_ok=True)
    pack_pvp(out, np.random.default_rng(101))
    pack_realism(out, np.random.default_rng(202))
    pack_darkui(out, np.random.default_rng(303))
    pack_clear(out, np.random.default_rng(404))
    pack_flat(out, np.random.default_rng(505))
    for name in sorted(os.listdir(out)):
        print(name, os.path.getsize(os.path.join(out, name)))


if __name__ == "__main__":
    main()
