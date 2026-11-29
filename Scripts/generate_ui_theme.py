"""Generate an original Dark-and-Darker-inspired medieval forged-iron & aged-bronze UI texture kit."""
from pathlib import Path
import math
import random
from PIL import Image, ImageDraw, ImageFilter

OUT_DIR = Path(r"E:\NEW Darker\DarkerRun\Saved\UIThemeSource")
OUT_DIR.mkdir(parents=True, exist_ok=True)


def make_noise_layer(w: int, h: int, seed: int, strength: int = 14) -> Image.Image:
    rng = random.Random(seed)
    img = Image.new("L", (w, h), 128)
    px = img.load()
    for y in range(h):
        for x in range(w):
            v = 128 + rng.randint(-strength, strength)
            px[x, y] = max(0, min(255, v))
    return img.filter(ImageFilter.GaussianBlur(0.6))


def apply_metal_grain(base: Image.Image, seed: int, amount: float = 0.08, streak: bool = True) -> Image.Image:
    w, h = base.size
    rng = random.Random(seed)
    overlay = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = overlay.load()
    for y in range(h):
        row_bias = rng.randint(-8, 8) if streak else 0
        for x in range(w):
            n = rng.randint(-18, 18) + row_bias
            if n > 0:
                px[x, y] = (235, 220, 195, int(n * amount * 6))
            else:
                px[x, y] = (0, 0, 0, int(-n * amount * 7))
    return Image.alpha_composite(base, overlay)


def draw_damask_pattern(img: Image.Image, alpha: int = 18):
    """Subtle Gothic quatrefoil / diamond lattice embossed in dark iron."""
    w, h = img.size
    pat = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(pat)
    step = 48
    for cy in range(0, h + step, step):
        for cx in range(0, w + step, step):
            # Subtle diamond lattice
            d.polygon([(cx, cy - 22), (cx + 22, cy), (cx, cy + 22), (cx - 22, cy)],
                      outline=(180, 155, 115, alpha))
            # Inner quatrefoil petals
            r = 8
            for dx, dy in ((0, -7), (7, 0), (0, 7), (-7, 0)):
                d.ellipse((cx + dx - r, cy + dy - r, cx + dx + r, cy + dy + r),
                          outline=(210, 180, 130, max(6, alpha // 2)))
    pat = pat.filter(ImageFilter.GaussianBlur(0.5))
    return Image.alpha_composite(img, pat)


def draw_corner_filigree(d: ImageDraw.ImageDraw, w: int, h: int, size: int,
                         outer_col, inner_col, rivet_col):
    """Draw forged corner chamfer brackets with warm amber/gold rivets on all 4 corners."""
    corners = [
        (0, 0, 1, 1),
        (w - 1, 0, -1, 1),
        (0, h - 1, 1, -1),
        (w - 1, h - 1, -1, -1),
    ]
    for cx, cy, sx, sy in corners:
        # Chamfer triangle plate
        p0 = (cx + sx * 3, cy + sy * 3)
        p1 = (cx + sx * size, cy + sy * 3)
        p2 = (cx + sx * 3, cy + sy * size)
        d.polygon([p0, p1, p2], fill=inner_col, outline=outer_col)
        # Inner diagonal bevel highlight
        d.line([(cx + sx * 6, cy + sy * (size - 3)), (cx + sx * (size - 3), cy + sy * 6)],
               fill=outer_col, width=2)
        # Corner amber rivet
        rx, ry = cx + sx * 10, cy + sy * 10
        d.ellipse((rx - 3, ry - 3, rx + 3, ry + 3), fill=rivet_col, outline=(30, 20, 10, 255))
        d.point((rx - 1, ry - 1), fill=(255, 240, 195, 255))


def make_panel_obsidian() -> Image.Image:
    w, h = 256, 256
    img = Image.new("RGBA", (w, h), (13, 12, 15, 244))
    # Subtle top-to-bottom warm-to-cool depth gradient
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        for x in range(w):
            dx = abs(x - w * 0.5) / (w * 0.5)
            dy = abs(y - h * 0.5) / (h * 0.5)
            vig = max(0.0, (dx * dx + dy * dy) * 0.45)
            r = int(max(6, (22 - 8 * t) * (1.0 - vig * 0.45)))
            g = int(max(6, (19 - 7 * t) * (1.0 - vig * 0.45)))
            b = int(max(8, (21 - 6 * t) * (1.0 - vig * 0.40)))
            px[x, y] = (r, g, b, 244)
    img = draw_damask_pattern(img, alpha=16)
    img = apply_metal_grain(img, seed=101, amount=0.07)

    d = ImageDraw.Draw(img)
    # Outer dark shadow border
    d.rectangle((0, 0, w - 1, h - 1), outline=(4, 3, 4, 255), width=2)
    # Forged iron outer bevel
    d.rectangle((2, 2, w - 3, h - 3), outline=(72, 66, 60, 255), width=2)
    # Top/left subtle specular highlight on iron frame
    d.line([(3, 3), (w - 4, 3)], fill=(125, 114, 98, 255), width=1)
    d.line([(3, 3), (3, h - 4)], fill=(112, 102, 88, 255), width=1)
    # Dark inner groove
    d.rectangle((5, 5, w - 6, h - 6), outline=(14, 12, 12, 255), width=2)
    # Aged bronze inner hairline
    d.rectangle((8, 8, w - 9, h - 9), outline=(176, 138, 74, 225), width=2)
    # Inner soft dark bevel
    d.rectangle((10, 10, w - 11, h - 11), outline=(0, 0, 0, 180), width=1)

    # Corner forged brackets & rivets
    draw_corner_filigree(d, w, h, 26, (212, 174, 102, 255), (34, 30, 28, 255), (225, 165, 68, 255))
    return img


def make_panel_inset() -> Image.Image:
    w, h = 128, 128
    img = Image.new("RGBA", (w, h), (9, 8, 10, 232))
    img = apply_metal_grain(img, seed=102, amount=0.05)
    d = ImageDraw.Draw(img)
    # Sunken shadow on top & left, faint catchlight on bottom & right
    for i in range(1, 7):
        a = int(175 * (1.0 - i / 7.0))
        d.line([(i, i), (w - 1 - i, i)], fill=(0, 0, 0, a))
        d.line([(i, i), (i, h - 1 - i)], fill=(0, 0, 0, a))
    d.rectangle((0, 0, w - 1, h - 1), outline=(58, 50, 42, 220), width=1)
    d.line([(1, h - 1), (w - 1, h - 1)], fill=(96, 82, 62, 180), width=1)
    d.line([(w - 1, 1), (w - 1, h - 1)], fill=(86, 74, 56, 170), width=1)
    d.rectangle((2, 2, w - 3, h - 3), outline=(22, 18, 16, 230), width=1)
    return img


def make_header_banner() -> Image.Image:
    w, h = 512, 64
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        for x in range(w):
            # Subtle horizontal fade at far left/right
            edge = min(x / 36.0, (w - 1 - x) / 36.0, 1.0)
            vy = 1.0 - abs(y - h * 0.5) / (h * 0.5)
            a = int(225 * edge * (0.65 + 0.35 * vy))
            r = int(26 + 16 * vy)
            g = int(20 + 11 * vy)
            b = int(15 + 6 * vy)
            px[x, y] = (r, g, b, a)
    img = draw_damask_pattern(img, alpha=14)
    img = apply_metal_grain(img, seed=103, amount=0.06)
    d = ImageDraw.Draw(img)
    # Top & bottom gilded tapered borders
    for x in range(8, w - 8):
        edge = min((x - 8) / 48.0, (w - 9 - x) / 48.0, 1.0)
        ga = int(225 * edge)
        d.point((x, 2), fill=(214, 176, 102, ga))
        d.point((x, 3), fill=(110, 82, 42, ga))
        d.point((x, h - 3), fill=(214, 176, 102, ga))
        d.point((x, h - 4), fill=(110, 82, 42, ga))
    # Subtle side diamond flourishes
    for cx in (22, w - 23):
        cy = h // 2
        d.polygon([(cx, cy - 6), (cx + 6, cy), (cx, cy + 6), (cx - 6, cy)],
                  fill=(196, 154, 82, 235), outline=(45, 32, 18, 255))
    return img


def make_divider_filigree() -> Image.Image:
    w, h = 512, 20
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    d = ImageDraw.Draw(img)
    cy = h // 2
    for x in range(w):
        dist = abs(x - w * 0.5) / (w * 0.5)
        falloff = max(0.0, 1.0 - dist ** 1.6)
        a = int(225 * falloff)
        if a > 2:
            d.point((x, cy), fill=(212, 173, 102, a))
            d.point((x, cy + 1), fill=(72, 52, 28, int(a * 0.7)))
            if dist < 0.35:
                a2 = int(125 * (1.0 - dist / 0.35))
                d.point((x, cy - 3), fill=(182, 145, 84, a2))
                d.point((x, cy + 3), fill=(182, 145, 84, a2))
    # Center carved diamond ornament
    cx = w // 2
    d.polygon([(cx, cy - 7), (cx + 10, cy), (cx, cy + 7), (cx - 10, cy)],
              fill=(228, 190, 114, 255), outline=(42, 28, 14, 255))
    d.polygon([(cx, cy - 3), (cx + 4, cy), (cx, cy + 3), (cx - 4, cy)],
              fill=(255, 240, 198, 255))
    for ox in (-24, 24):
        d.polygon([(cx + ox, cy - 3), (cx + ox + 4, cy), (cx + ox, cy + 3), (cx + ox - 4, cy)],
                  fill=(198, 158, 88, 235))
    return img


def make_button(style: str) -> Image.Image:
    """Create beveled iron, burnished gold, or blood-crimson buttons in normal/hover/pressed states."""
    w, h = 256, 64
    palettes = {
        "iron_normal":  ((26, 24, 25), (15, 14, 15), (96, 86, 74), (176, 142, 82), (206, 152, 64)),
        "iron_hover":   ((46, 38, 30), (26, 21, 17), (172, 140, 86), (235, 198, 122), (255, 215, 120)),
        "iron_pressed": ((16, 14, 14), (11, 10, 11), (86, 74, 58), (155, 120, 64), (170, 125, 52)),
        "gold_normal":  ((158, 116, 46), (104, 72, 26), (232, 198, 122), (245, 214, 140), (255, 235, 170)),
        "gold_hover":   ((194, 146, 62), (132, 92, 34), (255, 228, 158), (255, 240, 185), (255, 250, 215)),
        "gold_pressed": ((118, 84, 30), (82, 56, 18), (186, 150, 82), (195, 156, 86), (210, 168, 92)),
        "crimson_normal": ((112, 28, 26), (68, 16, 16), (182, 72, 58), (205, 122, 88), (240, 142, 82)),
        "crimson_hover":  ((148, 38, 34), (92, 22, 20), (225, 102, 78), (245, 168, 118), (255, 195, 130)),
    }
    top_c, bot_c, rim_c, inner_c, rivet_c = palettes[style]
    img = Image.new("RGBA", (w, h), (0, 0, 0, 255))
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        # Subtle sheen curve
        sheen = math.sin(t * math.pi) * 0.14
        for x in range(w):
            dx = abs(x - w * 0.5) / (w * 0.5)
            vig = 1.0 - dx * dx * 0.22
            r = int(min(255, ((top_c[0] * (1 - t) + bot_c[0] * t) * (1 + sheen)) * vig))
            g = int(min(255, ((top_c[1] * (1 - t) + bot_c[1] * t) * (1 + sheen)) * vig))
            b = int(min(255, ((top_c[2] * (1 - t) + bot_c[2] * t) * (1 + sheen)) * vig))
            px[x, y] = (r, g, b, 248)

    img = draw_damask_pattern(img, alpha=14 if "iron" in style else 20)
    img = apply_metal_grain(img, seed=200 + abs(hash(style)) % 97, amount=0.07)

    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, w - 1, h - 1), outline=(8, 6, 6, 255), width=2)
    d.rectangle((2, 2, w - 3, h - 3), outline=rim_c + (255,), width=2)
    d.line([(3, 3), (w - 4, 3)], fill=inner_c + (255,), width=1)
    d.rectangle((5, 5, w - 6, h - 6), outline=(14, 11, 10, 210), width=1)
    d.rectangle((6, 6, w - 7, h - 7), outline=inner_c + (145,), width=1)

    # Corner forged triangles with tiny glowing gold/amber pips (Dark and Darker signature!)
    draw_corner_filigree(d, w, h, 17, inner_c + (245,), (24, 20, 18, 255), rivet_c + (255,))
    return img


def make_slot(kind: str) -> Image.Image:
    w = 96 if kind != "equip" else 128
    h = w
    if kind == "safe":
        fill = (20, 16, 11, 238)
        border_outer = (158, 122, 62, 235)
        border_inner = (212, 174, 96, 140)
    elif kind == "equip":
        fill = (16, 14, 15, 242)
        border_outer = (128, 106, 72, 240)
        border_inner = (196, 162, 96, 165)
    else:
        fill = (12, 11, 13, 235)
        border_outer = (56, 50, 46, 235)
        border_inner = (88, 78, 66, 110)

    img = Image.new("RGBA", (w, h), fill)
    px = img.load()
    for y in range(h):
        for x in range(w):
            dx = (x - w * 0.5) / (w * 0.5)
            dy = (y - h * 0.5) / (h * 0.5)
            rad = min(1.0, math.sqrt(dx * dx + dy * dy))
            if kind == "safe":
                glow = (1.0 - rad) * 14
                px[x, y] = (int(fill[0] + glow), int(fill[1] + glow * 0.75), int(fill[2] + glow * 0.25), fill[3])
            elif kind == "equip":
                glow = (1.0 - rad) * 10
                px[x, y] = (int(fill[0] + glow), int(fill[1] + glow * 0.85), int(fill[2] + glow * 0.6), fill[3])
            else:
                shade = rad * 5
                px[x, y] = (max(4, int(fill[0] - shade)), max(4, int(fill[1] - shade)), max(5, int(fill[2] - shade)), fill[3])

    img = apply_metal_grain(img, seed=300 + len(kind), amount=0.05)
    d = ImageDraw.Draw(img)
    # Recessed inner shadow (top + left)
    for i in range(1, 8):
        a = int(160 * (1.0 - i / 8.0))
        d.line([(i, i), (w - 1 - i, i)], fill=(0, 0, 0, a))
        d.line([(i, i), (i, h - 1 - i)], fill=(0, 0, 0, a))
    # Outer bevel & corner notches
    d.rectangle((0, 0, w - 1, h - 1), outline=(4, 3, 4, 255), width=1)
    d.rectangle((1, 1, w - 2, h - 2), outline=border_outer, width=1)
    d.line([(2, h - 2), (w - 2, h - 2)], fill=border_inner, width=1)
    d.line([(w - 2, 2), (w - 2, h - 2)], fill=border_inner, width=1)

    notch = 9 if kind != "equip" else 14
    for cx, cy, sx, sy in ((2, 2, 1, 1), (w - 3, 2, -1, 1), (2, h - 3, 1, -1), (w - 3, h - 3, -1, -1)):
        d.line([(cx, cy), (cx + sx * notch, cy)], fill=border_inner, width=2)
        d.line([(cx, cy), (cx, cy + sy * notch)], fill=border_inner, width=2)
    return img


def make_tile_glow() -> Image.Image:
    """White/neutral luminosity card tinted at runtime by item rarity color."""
    w, h = 128, 128
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        ty = y / (h - 1)
        for x in range(w):
            dx = abs(x - w * 0.5) / (w * 0.5)
            # Dark upper body fading into soft luminous rarity glow at bottom & center
            radial = max(0.0, 1.0 - math.sqrt(dx * dx * 0.75 + (ty - 0.78) ** 2 * 1.35))
            lum = int(42 + 175 * (radial ** 1.35) + 32 * (1.0 - ty) * 0.35)
            lum = max(28, min(255, lum))
            px[x, y] = (lum, lum, lum, 232)
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, w - 1, h - 1), outline=(255, 255, 255, 240), width=2)
    d.rectangle((2, 2, w - 3, h - 3), outline=(40, 40, 40, 180), width=1)
    # Top specular edge highlight
    d.line([(2, 2), (w - 3, 2)], fill=(255, 255, 255, 210), width=1)
    return img


def make_bar_frame() -> Image.Image:
    w, h = 512, 32
    img = Image.new("RGBA", (w, h), (10, 9, 10, 240))
    d = ImageDraw.Draw(img)
    # Deep inner trough shadow
    for y in range(4, h - 4):
        t = (y - 4) / max(1, h - 9)
        v = int(8 + 10 * t)
        d.line([(4, y), (w - 5, y)], fill=(v, v - 1, v, 235))
    # Forged iron housing + antique bronze trim
    d.rectangle((0, 0, w - 1, h - 1), outline=(4, 3, 4, 255), width=2)
    d.rectangle((2, 2, w - 3, h - 3), outline=(146, 120, 74, 255), width=2)
    d.line([(3, 2), (w - 4, 2)], fill=(215, 182, 114, 235), width=1)
    d.rectangle((4, 4, w - 5, h - 5), outline=(18, 14, 12, 255), width=1)
    # Ornate endcaps
    for ex in (0, w - 12):
        d.rectangle((ex, 0, ex + 11, h - 1), fill=(46, 40, 34, 255), outline=(196, 158, 92, 255), width=1)
        d.ellipse((ex + 3, h // 2 - 3, ex + 8, h // 2 + 2), fill=(228, 186, 102, 255))
    return img


def make_bar_fill(top_c, mid_c, bot_c) -> Image.Image:
    w, h = 256, 24
    img = Image.new("RGBA", (w, h), (0, 0, 0, 255))
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        if t < 0.35:
            u = t / 0.35
            c = tuple(int(top_c[i] * (1 - u) + mid_c[i] * u) for i in range(3))
        else:
            u = (t - 0.35) / 0.65
            c = tuple(int(mid_c[i] * (1 - u) + bot_c[i] * u) for i in range(3))
        for x in range(w):
            # Subtle brushed shimmer
            shimmer = 1.0 + 0.04 * math.sin(x * 0.14 + y * 0.3)
            px[x, y] = (
                min(255, int(c[0] * shimmer)),
                min(255, int(c[1] * shimmer)),
                min(255, int(c[2] * shimmer)),
                255,
            )
    d = ImageDraw.Draw(img)
    d.line([(0, 1), (w - 1, 1)], fill=(255, 245, 225, 120), width=1)
    d.line([(0, h - 1), (w - 1, h - 1)], fill=(0, 0, 0, 150), width=1)
    return img


def make_ribbon_fade() -> Image.Image:
    w, h = 512, 56
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        for x in range(w):
            dist = abs(x - w * 0.5) / (w * 0.5)
            edge = max(0.0, 1.0 - dist ** 1.8)
            a = int(208 * edge)
            px[x, y] = (12, 10, 12, a)
    d = ImageDraw.Draw(img)
    for x in range(w):
        dist = abs(x - w * 0.5) / (w * 0.5)
        edge = max(0.0, 1.0 - dist ** 1.5)
        ga = int(195 * edge)
        if ga > 2:
            d.point((x, 1), fill=(208, 170, 98, ga))
            d.point((x, h - 2), fill=(208, 170, 98, ga))
    return img


def make_vignette_scrim() -> Image.Image:
    w, h = 512, 512
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        dy = (y - h * 0.5) / (h * 0.5)
        for x in range(w):
            dx = (x - w * 0.5) / (w * 0.5)
            r = min(1.0, math.sqrt(dx * dx + dy * dy))
            a = int(115 + 115 * (r ** 1.4))
            px[x, y] = (6, 5, 7, min(235, a))
    return img


def make_card_scrim() -> Image.Image:
    """Bottom-up dark cinematic scrim overlaid on Expedition Map thumbnails."""
    w, h = 64, 256
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    px = img.load()
    for y in range(h):
        t = y / (h - 1)
        # Clear top 40%, smooth dark smoky gradient over bottom 60%
        if t < 0.35:
            a = int(38 * (1.0 - t / 0.35))
        else:
            u = (t - 0.35) / 0.65
            a = int(238 * (u ** 1.45))
        for x in range(w):
            px[x, y] = (8, 7, 9, a)
    return img


def main():
    assets = {
        "T_UI_Panel_Obsidian": make_panel_obsidian(),
        "T_UI_Panel_Inset": make_panel_inset(),
        "T_UI_Header_Banner": make_header_banner(),
        "T_UI_Divider_Filigree": make_divider_filigree(),
        "T_UI_Btn_Iron_Normal": make_button("iron_normal"),
        "T_UI_Btn_Iron_Hover": make_button("iron_hover"),
        "T_UI_Btn_Iron_Pressed": make_button("iron_pressed"),
        "T_UI_Btn_Gold_Normal": make_button("gold_normal"),
        "T_UI_Btn_Gold_Hover": make_button("gold_hover"),
        "T_UI_Btn_Gold_Pressed": make_button("gold_pressed"),
        "T_UI_Btn_Crimson_Normal": make_button("crimson_normal"),
        "T_UI_Btn_Crimson_Hover": make_button("crimson_hover"),
        "T_UI_Slot_Empty": make_slot("empty"),
        "T_UI_Slot_Safe": make_slot("safe"),
        "T_UI_Slot_Equip": make_slot("equip"),
        "T_UI_Tile_Glow": make_tile_glow(),
        "T_UI_Bar_Frame": make_bar_frame(),
        "T_UI_Bar_Fill_Health": make_bar_fill((220, 74, 68), (156, 28, 32), (82, 12, 16)),
        "T_UI_Bar_Fill_Stamina": make_bar_fill((245, 198, 98), (194, 134, 42), (112, 72, 18)),
        "T_UI_Bar_Fill_Gold": make_bar_fill((255, 226, 145), (206, 158, 68), (124, 86, 30)),
        "T_UI_Ribbon_Fade": make_ribbon_fade(),
        "T_UI_Vignette_Scrim": make_vignette_scrim(),
        "T_UI_Card_Scrim": make_card_scrim(),
    }
    for name, img in assets.items():
        path = OUT_DIR / f"{name}.png"
        img.save(path)
        print(f"Wrote {name}.png ({img.size[0]}x{img.size[1]})")

    # Save a quick preview contact sheet to visually audit before importing into UE
    sheet = Image.new("RGBA", (1200, 760), (20, 18, 22, 255))
    d = ImageDraw.Draw(sheet)
    positions = [
        ("T_UI_Panel_Obsidian", 20, 20, 240, 200),
        ("T_UI_Panel_Inset", 280, 20, 160, 160),
        ("T_UI_Header_Banner", 460, 20, 380, 56),
        ("T_UI_Divider_Filigree", 460, 96, 380, 20),
        ("T_UI_Ribbon_Fade", 460, 132, 380, 50),
        ("T_UI_Btn_Iron_Normal", 20, 250, 220, 56),
        ("T_UI_Btn_Iron_Hover", 260, 250, 220, 56),
        ("T_UI_Btn_Gold_Normal", 500, 250, 220, 56),
        ("T_UI_Btn_Gold_Hover", 740, 250, 220, 56),
        ("T_UI_Btn_Crimson_Normal", 980, 250, 200, 56),
        ("T_UI_Slot_Empty", 20, 340, 96, 96),
        ("T_UI_Slot_Safe", 136, 340, 96, 96),
        ("T_UI_Slot_Equip", 252, 340, 112, 112),
        ("T_UI_Tile_Glow", 384, 340, 112, 112),
        ("T_UI_Bar_Frame", 20, 490, 440, 30),
        ("T_UI_Bar_Fill_Health", 20, 540, 360, 22),
        ("T_UI_Bar_Fill_Stamina", 20, 578, 360, 18),
        ("T_UI_Bar_Fill_Gold", 20, 612, 360, 20),
    ]
    for name, x, y, tw, th in positions:
        thumb = assets[name].resize((tw, th), Image.Resampling.LANCZOS)
        sheet.alpha_composite(thumb, (x, y))
        d.text((x, y + th + 4), name, fill=(210, 195, 165, 255))
    sheet.save(OUT_DIR / "_theme_preview.png")
    print("Saved _theme_preview.png")


if __name__ == "__main__":
    main()
