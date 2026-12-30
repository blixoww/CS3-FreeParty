#!/usr/bin/env python3
"""Drawings for the enemies whose full-body picture is in neither game (needs Pillow).

    python3 tools/make_images.py <folder of drawings> <output folder>

Each drawing (transparent background) becomes <output>/<Enemy>.png, square, face centre and head
height at the members' place; a font (nom.ttf in the first folder) writes <output>/Nom-<Enemy>.png,
the name of the menus. The mod takes them from bin/x64/CS3FreeParty-images. They are Falcom's
drawings, enlarged 4 times by Real-ESRGAN (x4plus-anime): never versioned (.gitignore)."""
import os, sys
from PIL import Image, ImageDraw, ImageFilter, ImageFont

X, Y, HEAD = 1024 / 2048, 490 / 2048, 285 / 2048   # measured on Rean's and Aurelia's menu portraits

# Enemy: name, side of the result (larger for the S-craft's drawing), and for a drawing that is not framed yet: face centre, head height, last column.
DRAWINGS = {
    "Rufus": ("Rufus Albarea", 2048), "Rutger": ("Rutger Claussell", 2048), "Shirley": ("Shirley Orlando", 2048),
    "McBurn": ("McBurn", 2048), "Arianrhod": ("Arianrhod", 2048), "Campanella": ("Campanella", 2048), "Osborne": ("Giliath Osborne", 2048),
    "Wallace": ("Wallace Bardias", 2816, 672, 228, 392),   # Trails into Reverie's
}


def frame(im, size, x, y, head):
    k = HEAD * size / head
    big = im.convert("RGBa").resize((round(im.width * k), round(im.height * k)), Image.LANCZOS).convert("RGBA")
    out = Image.new("RGBA", (size, size))
    left, top = round(x * k - X * size), round(y * k - Y * size)
    out.paste(big.crop((left, top, left + size, top + size)), (0, 0))
    return out


def written(text, font):
    """640 x 128, over the line of the menu: white to grey, light shadow, like the game's names."""
    k, size = 4, 330
    while (f := ImageFont.truetype(font, size)).getlength(text) > 560 * k: size -= 4
    mask = Image.new("L", (640 * k, 128 * k))
    ImageDraw.Draw(mask).text((320 * k, 88 * k), text, font=f, fill=255, anchor="ms", stroke_width=4, stroke_fill=255)
    mask = mask.resize((640, 128), Image.LANCZOS)
    top, bottom = mask.getbbox()[1], 92
    ink = Image.new("RGB", (1, 128)); ink.putdata([(round(185 + 70 * min(1, max(0, (y - top) / (bottom - top)))),) * 3 for y in range(128)])
    shadow = Image.new("L", mask.size); shadow.paste(mask, (2, 2)); shadow = shadow.filter(ImageFilter.GaussianBlur(1.2)).point(lambda v: v * 2 // 3)
    out = Image.new("RGBA", mask.size, (30, 30, 34, 0)); out.putalpha(shadow)
    ink = ink.resize(mask.size).convert("RGBA"); ink.putalpha(mask)
    return Image.alpha_composite(out, ink)


if __name__ == "__main__":
    src, dst = sys.argv[1:3]
    os.makedirs(dst, exist_ok=True)
    for name, (text, size, *face) in DRAWINGS.items():
        path, font = os.path.join(src, name + ".png"), os.path.join(src, "nom.ttf")
        if os.path.exists(font): written(text, font).save(os.path.join(dst, "Nom-%s.png" % name), optimize=True)
        if not os.path.exists(path): print(name, "missing"); continue
        im = Image.open(path).convert("RGBA")
        (frame(im, size, *face) if face else im.resize((size, size), Image.LANCZOS)).save(os.path.join(dst, name + ".png"))
        print(name, size)
