"""Prepare transparent M2 icons. Reads four approved PNGs and draws the remaining seven."""

from pathlib import Path
from random import Random

from PIL import Image, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parents[1]
OUTPUT = ROOT / "Content" / "Items" / "Icons"
SOURCE = ROOT.parent / "MiaoquTraining10817" / "Data" / "Icons"
SIZE = 256
RNG = Random(518)


def copy_icon(source, name, size):
    image = Image.open(SOURCE / source).convert("RGBA")
    image = image.crop(image.getbbox())
    image.thumbnail(size, Image.Resampling.LANCZOS)
    result = Image.new("RGBA", size)
    result.alpha_composite(image, ((size[0] - image.width) // 2, (size[1] - image.height) // 2))
    result.save(OUTPUT / f"{name}.png")


def canvas():
    image = Image.new("RGBA", (SIZE, SIZE))
    return image, ImageDraw.Draw(image, "RGBA")


def polygon(draw, points, fill, edge="#302a26"):
    draw.polygon(points, fill)
    draw.line(points + [points[0]], edge, width=3, joint="curve")


def finish(image, name):
    alpha = image.getchannel("A")
    speckle = Image.new("RGBA", image.size)
    grit = ImageDraw.Draw(speckle, "RGBA")
    for _ in range(2400):
        x, y = RNG.randrange(SIZE), RNG.randrange(SIZE)
        if alpha.getpixel((x, y)):
            grit.point((x, y), RNG.choice(((20, 12, 8, 78), (244, 212, 153, 51))))
    image = Image.alpha_composite(image, speckle)
    shadow = Image.new("RGBA", image.size, (12, 7, 5, 0))
    shifted = Image.new("L", image.size)
    shifted.paste(alpha.point(lambda v: v * 2 // 3), (3, 5))
    shadow.putalpha(shifted.filter(ImageFilter.GaussianBlur(5)))
    Image.alpha_composite(shadow, image).resize((128, 128), Image.Resampling.LANCZOS).save(OUTPUT / f"{name}.png")


def chest(name, bright, top, front, side, y):
    image, draw = canvas()
    polygon(draw, [(27,y+32),(81,y),(218,y+14),(231,y+42),(179,y+71),(29,y+63)], top, "#342c26")
    polygon(draw, [(29,y+63),(179,y+71),(175,225),(28,207)], front)
    polygon(draw, [(179,y+71),(231,y+42),(226,192),(175,225)], side)
    for x in (44, 151):
        polygon(draw, [(x,y+47),(x+50,y+14),(x+69,y+15),(x+20,y+50),(x+20,211),(x,208)], bright)
        draw.line([(x+2,207),(x+2,y+49),(x+51,y+17)], "#e1c49b", 2)
        for z in (y+72, 190):
            draw.ellipse((x+6,z,x+13,z+7), fill="#302921", outline="#e2cd9d")
    draw.line([(31,y+75),(178,y+87),(226,y+56)], "#261d1a", width=5)
    draw.rounded_rectangle((94,y+72,123,y+107), 4, fill=bright, outline="#382d22", width=3)
    draw.ellipse((105,y+81,113,y+89), fill="#201910")
    draw.rectangle((107,y+87,111,y+97), fill="#201910")
    finish(image, name)


def sigil(name, metal, glow, rune):
    image, draw = canvas()
    stone = [(58,55),(111,26),(190,46),(215,101),(195,177),(150,231),(75,210),(41,148)]
    polygon(draw, stone, metal)
    inner = [(66,66),(112,42),(179,58),(198,102),(179,166),(146,211),(85,195),(57,146)]
    draw.line(inner + [inner[0]], "#2e241c", 8, joint="curve")
    draw.line(inner + [inner[0]], "#c8a579", 3, joint="curve")
    for points in rune:
        draw.line(points, "#211b22", 14, joint="curve")
        draw.line(points, glow, 6, joint="curve")
    finish(image, name)


def ore():
    image, draw = canvas()
    polygon(draw, [(28,148),(56,96),(112,61),(162,73),(218,119),(228,182),(171,210),(90,204)], "#5c514a")
    for points, color in (
        ([(28,148),(81,125),(112,61),(56,96)], "#817567"),
        ([(81,125),(138,131),(162,73),(112,61)], "#a08b78"),
        ([(138,131),(218,119),(162,73)], "#746457"),
        ([(28,148),(81,125),(117,177),(90,204)], "#51433e"),
        ([(117,177),(138,131),(218,119),(228,182),(171,210)], "#433a38"),
    ):
        polygon(draw, points, color, "#504641")
    draw.line([(52,147),(86,146),(119,124),(147,121),(165,98)], "#c38d66", 8, joint="curve")
    draw.line([(59,145),(85,144),(116,123),(147,119),(157,107)], "#e1b38a", 2, joint="curve")
    finish(image, "mat_iron_ore")


def gold():
    image, draw = canvas()
    for x, y, width, height in ((91,84,132,83),(23,120,134,87),(92,141,137,79),(50,65,141,91)):
        draw.ellipse((x,y+8,x+width,y+height+12), fill="#81521f", outline="#382410", width=4)
        draw.ellipse((x,y,x+width,y+height), fill="#ba822e", outline="#4c2d0f", width=4)
        draw.ellipse((x+8,y+7,x+width-8,y+height-7), outline="#f1c669", width=3)
        draw.ellipse((x+15,y+12,x+width-15,y+height-12), outline="#9a5921", width=2)
        cx, cy = x + width // 2, y + height // 2
        draw.line([(cx-20,cy+9),(cx-13,cy-11),(cx,cy+2),(cx+13,cy-11),(cx+20,cy+9),(cx-20,cy+9)], "#f5ca69", 4)
    finish(image, "currency_gold")


def chalice():
    image, draw = canvas()
    draw.ellipse((77,195,182,230), fill="#7d7362", outline="#342d2a", width=4)
    draw.ellipse((81,194,178,220), fill="#b3aa92", outline="#ded3b5", width=3)
    polygon(draw, [(112,138),(139,138),(137,181),(160,207),(91,207),(114,183)], "#b7ad98")
    draw.line([(122,143),(121,183),(105,201)], "#f0e5c9", 5)
    polygon(draw, [(60,57),(196,57),(180,105),(153,135),(136,151),(118,152),(96,138),(72,102)], "#a7a198")
    polygon(draw, [(128,63),(180,66),(172,105),(146,132),(129,145),(146,106)], "#7c7770", "#7c7770")
    draw.arc((69,35,186,131), 35, 143, fill="#eee3c9", width=4)
    draw.ellipse((57,36,198,78), fill="#dad1bc", outline="#635849", width=3)
    draw.ellipse((65,42,190,69), fill="#575047", outline="#f4e9cf", width=3)
    draw.arc((73,47,183,67), 180, 345, fill="#a89d89", width=4)
    finish(image, "treasure_silver_chalice")


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    copy_icon("Item_Icon_Armingsword_0001.png", "t1_iron_sword", (72, 180))
    copy_icon("Item_Icon_RoundShield_0001.png", "t1_round_shield", (128, 128))
    copy_icon("Item_Icon_AdventurerTunic_0001.png", "t1_cloth_tunic", (128, 128))
    copy_icon("Item_Icon_Bandage.png", "cons_bandage", (128, 128))
    chest("reliquary_iron", "#aa8d65", "#827067", "#504740", "#63554a", 75)
    chest("reliquary_silver", "#c9bec0", "#9996a3", "#655768", "#494451", 51)
    sigil("sigil_hearth", "#a2633f", "#ffcb7e",
          [[(90,156),(110,131),(112,102),(132,118),(147,85),(166,126),(161,155),(145,170),(116,171),(90,156)]])
    sigil("sigil_ward", "#6b586c", "#e5bee9",
          [[(88,97),(127,81),(166,97),(160,139),(127,170),(94,139),(88,97)], [(127,104),(127,145)], [(108,122),(146,122)]])
    ore()
    gold()
    chalice()


if __name__ == "__main__":
    main()
