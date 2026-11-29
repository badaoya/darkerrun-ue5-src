"""Prepare transparent M4 inventory PNGs from the read-only 10817 icon library."""

from pathlib import Path

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageOps


ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT.parent / "MiaoquTraining10817" / "Data" / "Icons"
DESTINATION = ROOT / "Content" / "Items" / "Icons"
FILTER = Image.Resampling.LANCZOS

# Source icon, tilt in degrees and framed texture dimensions.
ICONS = {
    "t1_hand_axe": ("HorsemansAxe_4001", -24, (216, 216)),
    "t2_engraved_sword": ("Armingsword_6001", -10, (128, 256)),
    "t2_steel_spear": ("Spear_6001", -4, (112, 384)),
    "t2_steel_shield": ("HeaterShield_6001", 0, (192, 264)),
    "t2_chain_hauberk": ("GrandBrigandine", 0, (196, 264)),
    "t3_dwarf_sword": ("VikingSword_6001", -12, (128, 256)),
    "t3_runic_hammer": ("WarMaul_6001", -11, (200, 320)),
    "t3_plank_shield": ("Pavise_4001", 0, (208, 264)),
    "t3_lord_plate": ("DarkPlateArmor", 0, (196, 246)),
}


def frame(art, size):
    art = art.crop(art.getbbox())
    art = ImageOps.contain(art, (round(size[0] * .91), round(size[1] * .92)), FILTER)
    canvas = Image.new("RGBA", size)
    canvas.alpha_composite(art, ((size[0] - art.width) // 2, (size[1] - art.height) // 2))
    return canvas


def curved_edge(start, control_a, control_b, end):
    return [tuple(round((1 - t)**3 * a + 3 * (1 - t)**2 * t * b + 3 * (1 - t) * t**2 * c + t**3 * d)
                  for a, b, c, d in zip(start, control_a, control_b, end)) for t in (i / 30 for i in range(31))]


def troll_fang():
    """Paint a chipped ivory fang with a darker root and reflected light on the inner curve."""
    size = (320, 320)
    tooth = [(204, 36), (221, 51), (244, 39), (252, 63), (276, 70), (271, 94)]
    tooth += curved_edge((271, 94), (256, 195), (184, 271), (68, 289))
    tooth += curved_edge((68, 289), (133, 238), (157, 194), (164, 143))
    tooth += curved_edge((164, 143), (170, 101), (166, 70), (178, 44))
    tooth += [(191, 52)]
    mask = Image.new("L", size)
    ImageDraw.Draw(mask).polygon(tooth, fill=255)
    art = Image.new("RGB", size, (74, 48, 33))
    brush = ImageDraw.Draw(art)
    brush.polygon(curved_edge((177, 57), (198, 114), (142, 242), (68, 289))
                  + curved_edge((68, 289), (179, 248), (226, 146), (249, 66)), fill=(184, 153, 105))
    brush.polygon(curved_edge((181, 98), (189, 156), (140, 245), (68, 289))
                  + curved_edge((68, 289), (145, 265), (219, 134), (202, 79)), fill=(230, 209, 158))
    brush.polygon([(172, 38), (268, 40), (284, 91), (238, 112), (208, 96), (164, 108)], fill=(110, 74, 45))
    art = art.filter(ImageFilter.GaussianBlur(4)).convert("RGBA")
    brush = ImageDraw.Draw(art)
    brush.line([(245, 49), (229, 79), (230, 92), (210, 119), (194, 123)], fill=(66, 44, 29), width=4)
    brush.line([(230, 92), (240, 103), (235, 116)], fill=(89, 58, 35), width=2)
    for start, end in (((189, 147), (174, 174)), ((181, 177), (167, 199)), ((161, 210), (147, 231))):
        brush.line([start, end], fill=(151, 117, 78), width=2)
    art.putalpha(mask)
    return frame(art, (224, 224))


def main():
    for item, (name, tilt, size) in ICONS.items():
        with Image.open(SOURCE / f"Item_Icon_{name}.png") as png:
            art = ImageEnhance.Brightness(png.convert("RGBA")).enhance(1.16)
        if tilt:
            art = art.rotate(tilt, Image.Resampling.BICUBIC, expand=True)
        frame(art, size).save(DESTINATION / f"{item}.png")
    troll_fang().save(DESTINATION / "treasure_troll_trophy.png")


if __name__ == "__main__":
    main()
