# art_textures.py
# Procedural textures for the grey-box art pass, written as PNG files with pure Python (no PIL),
# so it runs inside Unreal's Python. Used by build_art.py. All tiling textures wrap seamlessly.

import math
import random
import struct
import zlib


# ---------------------------------------------------------------- PNG

def write_png(path, width, height, pixels, channels):
    """pixels: bytearray, row-major, `channels` bytes per pixel (3 = RGB, 4 = RGBA)."""
    color_type = 2 if channels == 3 else 6
    stride = width * channels
    raw = bytearray()
    for y in range(height):
        raw.append(0)
        raw.extend(pixels[y * stride:(y + 1) * stride])

    def chunk(tag, data):
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)

    with open(path, "wb") as f:
        f.write(b"\x89PNG\r\n\x1a\n")
        f.write(chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, color_type, 0, 0, 0)))
        f.write(chunk(b"IDAT", zlib.compress(bytes(raw), 6)))
        f.write(chunk(b"IEND", b""))


# ---------------------------------------------------------------- noise

class TileNoise:
    """Tileable fractal value noise over a size x size image."""

    def __init__(self, size, seed, base_period=4, octaves=4, stretch_x=1, stretch_y=1):
        rng = random.Random(seed)
        self.size = size
        self.layers = []
        for octave in range(octaves):
            px = max(1, base_period * (2 ** octave) // stretch_x)
            py = max(1, base_period * (2 ** octave) // stretch_y)
            grid = [rng.random() for _ in range(px * py)]
            self.layers.append((px, py, grid, 0.5 ** octave))
        self.norm = sum(layer[3] for layer in self.layers)

    def __call__(self, x, y):
        total = 0.0
        for px, py, grid, amp in self.layers:
            gx = x * px / self.size
            gy = y * py / self.size
            ix, iy = int(gx), int(gy)
            fx, fy = gx - ix, gy - iy
            fx = fx * fx * (3 - 2 * fx)
            fy = fy * fy * (3 - 2 * fy)
            x0, x1 = ix % px, (ix + 1) % px
            y0, y1 = (iy % py) * px, ((iy + 1) % py) * px
            a = grid[y0 + x0] + (grid[y0 + x1] - grid[y0 + x0]) * fx
            b = grid[y1 + x0] + (grid[y1 + x1] - grid[y1 + x0]) * fx
            total += (a + (b - a) * fy) * amp
        return total / self.norm


def mix(a, b, t):
    t = min(max(t, 0.0), 1.0)
    return (a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t)


def scale(c, k):
    return (c[0] * k, c[1] * k, c[2] * k)


def hash01(*values):
    h = 2166136261
    for v in values:
        h = ((h ^ (v & 0xFFFFFFFF)) * 16777619) & 0xFFFFFFFF
    return (h % 10007) / 10007.0


def render_rgb(path, size, shader):
    pixels = bytearray(size * size * 3)
    i = 0
    for y in range(size):
        for x in range(size):
            r, g, b = shader(x, y)
            pixels[i] = max(0, min(255, int(r * 255)))
            pixels[i + 1] = max(0, min(255, int(g * 255)))
            pixels[i + 2] = max(0, min(255, int(b * 255)))
            i += 3
    write_png(path, size, size, pixels, 3)


# ---------------------------------------------------------------- surfaces

def stone_tiles(path, size=512):
    tile = size // 4
    n = TileNoise(size, 11, 4, 5)
    cracks = TileNoise(size, 12, 8, 3)
    light, dark, grout = (0.55, 0.52, 0.47), (0.36, 0.34, 0.31), (0.12, 0.11, 0.10)

    def shade(x, y):
        row = y // tile
        lx = (x + (tile // 2 if row % 2 else 0)) % size
        tx, ly, lxx = lx // tile, y % tile, lx % tile
        edge = min(lxx, ly, tile - 1 - lxx, tile - 1 - ly)
        if edge < 3:
            return grout
        base = mix(dark, light, hash01(tx, row) * 0.8 + 0.1)
        v = 0.7 + 0.5 * n(x, y)
        if edge < 9:
            v *= 0.75 + 0.25 * edge / 9.0
        if abs(cracks(x, y) - 0.5) < 0.008:
            v *= 0.55
        return scale(base, v)
    render_rgb(path, size, shade)


def bricks(path, size=512):
    bh, bw = size // 8, size // 4
    n = TileNoise(size, 21, 8, 4)
    a, b, mortar = (0.42, 0.33, 0.27), (0.30, 0.24, 0.20), (0.16, 0.15, 0.14)

    def shade(x, y):
        row = y // bh
        lx = (x + (bw // 2 if row % 2 else 0)) % size
        col, ly, lxx = lx // bw, y % bh, lx % bw
        edge = min(lxx, ly, bw - 1 - lxx, bh - 1 - ly)
        if edge < 4:
            return scale(mortar, 0.8 + 0.4 * n(x, y))
        base = mix(b, a, hash01(col, row))
        v = 0.72 + 0.45 * n(x, y)
        if edge < 8:
            v *= 0.8 + 0.2 * edge / 8.0
        return scale(base, v)
    render_rgb(path, size, shade)


def rock(path, size=512, tint=(1.0, 1.0, 1.0)):
    n = TileNoise(size, 31, 4, 6)
    ridges = TileNoise(size, 32, 6, 3)
    dark, light = (0.22, 0.21, 0.20), (0.56, 0.54, 0.50)

    def shade(x, y):
        v = n(x, y)
        c = mix(dark, light, v * 1.3 - 0.15)
        if abs(ridges(x, y) - 0.5) < 0.012:
            c = scale(c, 0.5)
        return (c[0] * tint[0], c[1] * tint[1], c[2] * tint[2])
    render_rgb(path, size, shade)


def carved_stone(path, size=512):
    n = TileNoise(size, 41, 4, 4)
    fine = TileNoise(size, 42, 32, 2)
    band = size // 4
    base, light = (0.46, 0.43, 0.38), (0.62, 0.58, 0.52)

    def shade(x, y):
        c = mix(base, light, n(x, y) * 1.2 - 0.1)
        v = 0.85 + 0.3 * fine(x, y)
        ly = y % band
        if ly < 5:
            v *= 0.45 + 0.1 * ly
        elif ly < 9:
            v *= 1.12
        return scale(c, v)
    render_rgb(path, size, shade)


def wood(path, size=512, light=(0.55, 0.38, 0.22), dark=(0.30, 0.19, 0.10)):
    plank = size // 4
    grain = TileNoise(size, 51, 2, 4, stretch_x=1, stretch_y=2)
    fine = TileNoise(size, 52, 16, 2, stretch_y=8)

    def shade(x, y):
        col, lx = x // plank, x % plank
        if lx < 3:
            return scale(dark, 0.35)
        rings = 0.5 + 0.5 * math.sin(lx * 0.18 + grain(x, y) * 18 + col * 2.1)
        c = mix(dark, light, rings * 0.7 + fine(x, y) * 0.3)
        c = scale(c, 0.85 + 0.3 * hash01(col, 7))
        # nail heads near the plank ends
        ny = (y + col * 37) % size
        if (ny < 14 or ny > size - 14) and abs(lx - plank // 2) < 5:
            return (0.12, 0.12, 0.13)
        return c
    render_rgb(path, size, shade)


def metal(path, size=256):
    brushed = TileNoise(size, 61, 32, 2, stretch_x=8)
    n = TileNoise(size, 62, 4, 4)
    base = (0.26, 0.27, 0.30)

    def shade(x, y):
        v = 0.75 + 0.25 * brushed(x, y) + 0.3 * (n(x, y) - 0.5)
        c = scale(base, v)
        rx, ry = x % 64 - 32, y % 64 - 32
        if rx * rx + ry * ry < 16:
            c = scale(c, 1.6 if rx + ry < 0 else 1.25)
        elif abs(x % 128 - 0) < 2 or abs(y % 128 - 0) < 2:
            c = scale(c, 0.5)
        return c
    render_rgb(path, size, shade)


def crystal(path, size=256):
    n = TileNoise(size, 71, 4, 4)
    veins = TileNoise(size, 72, 4, 4)

    def shade(x, y):
        c = mix((0.05, 0.25, 0.35), (0.25, 0.75, 0.9), n(x, y))
        d = abs(veins(x, y) - 0.5)
        if d < 0.03:
            c = mix((0.9, 1.0, 1.0), c, d / 0.03)
        return c
    render_rgb(path, size, shade)


def fire(path, size=256):
    n = TileNoise(size, 81, 4, 5, stretch_y=1, stretch_x=1)
    streaks = TileNoise(size, 82, 8, 3, stretch_y=4)

    def shade(x, y):
        v = n(x, y) * 0.6 + streaks(x, y) * 0.6 - 0.1
        if v < 0.35:
            return mix((0.0, 0.0, 0.0), (0.5, 0.05, 0.0), v / 0.35)
        if v < 0.6:
            return mix((0.5, 0.05, 0.0), (1.0, 0.45, 0.05), (v - 0.35) / 0.25)
        return mix((1.0, 0.45, 0.05), (1.0, 0.9, 0.5), (v - 0.6) / 0.3)
    render_rgb(path, size, shade)


def glow_dot(path, size=64):
    """Soft round glow, bright core, on black (additive: black is invisible)."""
    def shade(x, y):
        d = math.hypot((x + 0.5) / size - 0.5, (y + 0.5) / size - 0.5) * 2.0
        k = max(0.0, 1.0 - d) ** 2 + (0.6 if d < 0.25 else 0.0) * (1.0 - d / 0.25)
        return (min(1.0, k), min(1.0, k), min(1.0, k))
    render_rgb(path, size, shade)


def flame_shape(path, size=128):
    """Grey teardrop on black (additive: black is invisible), flame pointing up (v = 0 is the top)."""
    def shade(x, y):
        u, v = (x + 0.5) / size, (y + 0.5) / size
        half_width = 0.36 * (v ** 0.8)                     # narrow tip at the top, wide at the bottom
        across = 1.0 - min(1.0, abs(u - 0.5) / max(half_width, 1e-3))
        bottom_fade = 1.0 - max(0.0, (v - 0.8) / 0.2)       # round off the base
        k = max(0.0, across) ** 0.8 * bottom_fade * (0.35 + 0.65 * v)
        return (k, k, k)
    render_rgb(path, size, shade)

def neutral_noise(path, size=128):
    """Grey flickering noise (no color of its own), for effects whose color comes only from the
    material's Color: lightning, mana sparkles, electrocuted markers. T_Fire would tint them orange."""
    n = TileNoise(size, 31, base_period=4, octaves=3)
    def shade(x, y):
        k = 0.45 + 0.55 * n(x, y)
        return (k, k, k)
    render_rgb(path, size, shade)


def electric_shape(path, size=128, seed=7):
    """Crackling sparks on black (additive): a few bright zigzag arcs around the center, fading
    toward the edge. Used as the Shape of MI_FX_Electric (electrocuted enemies)."""
    rng = random.Random(seed)
    segments = []
    for _ in range(7):
        angle = rng.uniform(0, 2 * math.pi)
        x, y = 0.5 + math.cos(angle) * 0.1, 0.5 + math.sin(angle) * 0.1
        heading = angle + rng.uniform(-0.6, 0.6)
        for _ in range(6):
            heading += rng.uniform(-1.2, 1.2)
            step = rng.uniform(0.04, 0.08)
            nx, ny = x + math.cos(heading) * step, y + math.sin(heading) * step
            segments.append((x, y, nx, ny))
            x, y = nx, ny

    def shade(px, py):
        u, v = (px + 0.5) / size, (py + 0.5) / size
        best = 1.0
        for x1, y1, x2, y2 in segments:
            dx, dy = x2 - x1, y2 - y1
            t = max(0.0, min(1.0, ((u - x1) * dx + (v - y1) * dy) / (dx * dx + dy * dy or 1)))
            best = min(best, math.hypot(u - (x1 + dx * t), v - (y1 + dy * t)))
        core = math.exp(-(best / 0.008) ** 2)
        halo = math.exp(-(best / 0.03) ** 2) * 0.35
        edge = max(0.0, 1.0 - math.hypot(u - 0.5, v - 0.5) / 0.5)
        k = min(1.0, (core + halo) * edge)
        return (k, k, k)
    render_rgb(path, size, shade)


# ---------------------------------------------------------------- enemy sprites

class Shape:
    def __init__(self, kind, color, params, shaded=True):
        self.kind, self.color, self.p, self.shaded = kind, color, params, shaded

    def hit(self, x, y):
        """Returns None if outside, else a 0..1 'distance to center' for shading."""
        p = self.p
        if self.kind == "ellipse":
            cx, cy, rx, ry = p
            d = ((x - cx) / rx) ** 2 + ((y - cy) / ry) ** 2
            return math.sqrt(d) if d <= 1 else None
        if self.kind == "capsule":
            x1, y1, x2, y2, r = p
            dx, dy = x2 - x1, y2 - y1
            t = max(0.0, min(1.0, ((x - x1) * dx + (y - y1) * dy) / (dx * dx + dy * dy or 1)))
            d = math.hypot(x - (x1 + dx * t), y - (y1 + dy * t))
            return d / r if d <= r else None
        if self.kind == "poly":
            inside = False
            pts = p
            j = len(pts) - 1
            for i in range(len(pts)):
                xi, yi = pts[i]
                xj, yj = pts[j]
                if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
                    inside = not inside
                j = i
            if not inside:
                return None
            ys = [q[1] for q in pts]
            return (y - min(ys)) / ((max(ys) - min(ys)) or 1) * 0.8
        if self.kind == "arc":
            cx, cy, r, w, a0, a1 = p
            d = math.hypot(x - cx, y - cy)
            a = math.degrees(math.atan2(y - cy, x - cx))
            return abs(d - r) / w if abs(d - r) <= w and a0 <= a <= a1 else None
        return None


def render_sprite(path, shapes, size=256, aspect=0.75):
    """Shapes use x in [0, aspect], y in [0, 1] (y down); the texture is squeezed onto a
    sprite `aspect` times as wide as it is tall."""
    alpha = bytearray(size * size)
    pixels = bytearray(size * size * 4)
    for py in range(size):
        y = (py + 0.5) / size
        for px in range(size):
            x = (px + 0.5) / size * aspect
            color = None
            for s in shapes:
                d = s.hit(x, y)
                if d is not None:
                    k = (1.12 - 0.4 * d) if s.shaded else 1.0
                    color = scale(s.color, k)
            if color is not None:
                i = (py * size + px) * 4
                pixels[i:i + 4] = bytes([max(0, min(255, int(c * 255))) for c in color] + [255])
                alpha[py * size + px] = 1
    # dark outline, 2 px
    outline = []
    for py in range(size):
        for px in range(size):
            if alpha[py * size + px]:
                continue
            for dx in (-2, -1, 0, 1, 2):
                for dy in (-2, -1, 0, 1, 2):
                    qx, qy = px + dx, py + dy
                    if 0 <= qx < size and 0 <= qy < size and alpha[qy * size + qx]:
                        outline.append(py * size + px)
                        break
                else:
                    continue
                break
    for idx in outline:
        pixels[idx * 4:idx * 4 + 4] = bytes([18, 14, 12, 255])
    write_png(path, size, size, pixels, 4)


def legs(color, cx, top, bottom, spread, r):
    return [Shape("capsule", color, (cx - spread, top, cx - spread * 1.3, bottom, r)),
            Shape("capsule", color, (cx + spread, top, cx + spread * 1.3, bottom, r))]


def sprite_melee(path):
    skin, tunic, club = (0.35, 0.62, 0.25), (0.45, 0.30, 0.18), (0.40, 0.26, 0.14)
    cx = 0.375
    shapes = legs((0.25, 0.18, 0.12), cx, 0.70, 0.95, 0.07, 0.035)
    shapes += [
        Shape("capsule", club, (0.62, 0.62, 0.66, 0.22, 0.03)),
        Shape("ellipse", (0.32, 0.20, 0.10), (0.66, 0.22, 0.06, 0.09)),
        Shape("ellipse", tunic, (cx, 0.58, 0.17, 0.18)),
        Shape("capsule", skin, (cx + 0.14, 0.48, 0.60, 0.60, 0.035)),
        Shape("capsule", skin, (cx - 0.14, 0.48, cx - 0.20, 0.68, 0.035)),
        Shape("poly", skin, [(cx - 0.12, 0.27), (cx - 0.28, 0.20), (cx - 0.10, 0.33)]),
        Shape("poly", skin, [(cx + 0.12, 0.27), (cx + 0.28, 0.20), (cx + 0.10, 0.33)]),
        Shape("ellipse", skin, (cx, 0.30, 0.13, 0.12)),
        Shape("ellipse", (1.0, 0.85, 0.1), (cx - 0.05, 0.29, 0.022, 0.018), False),
        Shape("ellipse", (1.0, 0.85, 0.1), (cx + 0.05, 0.29, 0.022, 0.018), False),
        Shape("poly", (0.95, 0.95, 0.85), [(cx - 0.04, 0.36), (cx + 0.04, 0.36), (cx, 0.39)], False),
    ]
    render_sprite(path, shapes)


def sprite_ranged(path):
    cloak, face, bow = (0.30, 0.36, 0.42), (0.55, 0.50, 0.42), (0.45, 0.30, 0.15)
    cx = 0.36
    shapes = legs((0.2, 0.22, 0.25), cx, 0.70, 0.95, 0.06, 0.032)
    shapes += [
        Shape("poly", cloak, [(cx - 0.16, 0.80), (cx + 0.16, 0.80), (cx + 0.10, 0.36), (cx - 0.10, 0.36)]),
        Shape("ellipse", cloak, (cx, 0.27, 0.12, 0.13)),
        Shape("ellipse", (0.08, 0.08, 0.10), (cx, 0.29, 0.08, 0.08), False),
        Shape("ellipse", (0.9, 0.3, 0.2), (cx - 0.03, 0.29, 0.015, 0.012), False),
        Shape("ellipse", (0.9, 0.3, 0.2), (cx + 0.03, 0.29, 0.015, 0.012), False),
        Shape("capsule", cloak, (cx + 0.12, 0.45, 0.58, 0.50, 0.035)),
        Shape("arc", bow, (0.50, 0.50, 0.20, 0.014, -80, 80)),
        Shape("capsule", (0.85, 0.85, 0.8), (0.535, 0.30, 0.535, 0.70, 0.004), False),
    ]
    render_sprite(path, shapes)


def sprite_magic(path):
    robe, trim, staff = (0.38, 0.18, 0.50), (0.85, 0.7, 0.25), (0.35, 0.22, 0.12)
    cx = 0.34
    shapes = [
        Shape("capsule", staff, (0.60, 0.95, 0.60, 0.18, 0.018)),
        Shape("ellipse", (0.5, 0.9, 1.0), (0.60, 0.15, 0.06, 0.06), False),
        Shape("ellipse", (0.85, 1.0, 1.0), (0.59, 0.14, 0.025, 0.025), False),
        Shape("poly", robe, [(cx - 0.20, 0.96), (cx + 0.20, 0.96), (cx + 0.09, 0.38), (cx - 0.09, 0.38)]),
        Shape("poly", trim, [(cx - 0.20, 0.96), (cx + 0.20, 0.96), (cx + 0.19, 0.92), (cx - 0.19, 0.92)], False),
        Shape("capsule", robe, (cx + 0.09, 0.45, 0.58, 0.40, 0.035)),
        Shape("poly", robe, [(cx - 0.13, 0.36), (cx + 0.13, 0.36), (cx, 0.10)]),
        Shape("ellipse", (0.08, 0.05, 0.10), (cx, 0.30, 0.07, 0.06), False),
        Shape("ellipse", (0.5, 1.0, 0.9), (cx - 0.03, 0.30, 0.013, 0.011), False),
        Shape("ellipse", (0.5, 1.0, 0.9), (cx + 0.03, 0.30, 0.013, 0.011), False),
    ]
    render_sprite(path, shapes)


def sprite_boss(path):
    skin, armor, hammer = (0.55, 0.22, 0.18), (0.25, 0.24, 0.26), (0.35, 0.35, 0.38)
    cx = 0.375
    shapes = legs((0.3, 0.15, 0.12), cx, 0.72, 0.96, 0.10, 0.06)
    shapes += [
        Shape("capsule", (0.35, 0.22, 0.12), (0.66, 0.85, 0.66, 0.20, 0.025)),
        Shape("poly", hammer, [(0.56, 0.12), (0.74, 0.12), (0.74, 0.30), (0.56, 0.30)]),
        Shape("ellipse", skin, (cx, 0.56, 0.27, 0.22)),
        Shape("poly", armor, [(cx - 0.22, 0.50), (cx + 0.22, 0.50), (cx + 0.18, 0.74), (cx - 0.18, 0.74)]),
        Shape("capsule", skin, (cx + 0.24, 0.45, 0.64, 0.62, 0.06)),
        Shape("capsule", skin, (cx - 0.24, 0.45, cx - 0.30, 0.72, 0.06)),
        Shape("poly", (0.9, 0.85, 0.7), [(cx - 0.12, 0.22), (cx - 0.22, 0.08), (cx - 0.08, 0.20)]),
        Shape("poly", (0.9, 0.85, 0.7), [(cx + 0.12, 0.22), (cx + 0.22, 0.08), (cx + 0.08, 0.20)]),
        Shape("ellipse", skin, (cx, 0.27, 0.13, 0.11)),
        Shape("ellipse", (1.0, 0.6, 0.1), (cx - 0.05, 0.26, 0.022, 0.015), False),
        Shape("ellipse", (1.0, 0.6, 0.1), (cx + 0.05, 0.26, 0.022, 0.015), False),
    ]
    render_sprite(path, shapes)


ALL = {
    "T_StoneTiles": stone_tiles,
    "T_Brick": bricks,
    "T_Rock": rock,
    "T_CarvedStone": carved_stone,
    "T_Wood": wood,
    "T_WoodDark": lambda p: wood(p, light=(0.36, 0.24, 0.14), dark=(0.16, 0.10, 0.06)),
    "T_Metal": metal,
    "T_Crystal": crystal,
    "T_Fire": fire,
    "T_FlameShape": flame_shape,
    "T_GlowDot": lambda p: glow_dot(p),
    "T_Electric": electric_shape,
    "T_NeutralNoise": neutral_noise,
    "T_Enemy_Melee": sprite_melee,
    "T_Enemy_Ranged": sprite_ranged,
    "T_Enemy_Magic": sprite_magic,
    "T_Enemy_Boss": sprite_boss,
}
