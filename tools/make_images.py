#!/usr/bin/env python3
"""Frames full-body drawings the way the game frames its members' (needs Pillow).

    python3 tools/make_images.py <folder of drawings> <output folder>

Each drawing (transparent background) becomes <output>/<Enemy>.png, 1536 x 1536, face centre and
head height at the members' place. The mod takes them from bin/x64/CS3FreeParty-images. They are
Falcom's drawings: never versioned (.gitignore)."""
import os, sys
from PIL import Image

SIZE = 1536
X, Y, HEAD = 1024 / 2048, 490 / 2048, 285 / 2048   # measured on Rean's and Aurelia's menu portraits

# Enemy: file, face centre, head height (pixels of the file)
DRAWINGS = {
    "Siegfried": ("siegfried.png", 375, 585, 115), "Victor": ("victor.png", 600, 580, 100),
    "Rufus": ("rufus.png", 393, 107, 98), "Rutger": ("rutger.png", 543, 292, 98),
    "Shirley": ("shirley.png", 193, 217, 105), "Duvalie": ("dubarry.png", 464, 57, 100),
    "McBurn": ("mcburn.png", 237, 118, 112), "Arianrhod": ("arianrhod.png", 710, 53, 103),
    "Ines": ("aines.png", 410, 587, 108), "Ennea": ("ennea.png", 453, 615, 110),
    "Campanella": ("campanella.png", 293, 187, 108),
    # Toval: Cold Steel II's site, cut out of its dark background and enlarged 3 times (tools/cut_toval.py).
    "Toval": ("toval.png", 578, 240, 255), "Vita": ("clotilde.png", 365, 124, 109),
    # Wallace: Trails into Reverie's drawing, 356 x 748, enlarged 4 times by Real-ESRGAN (x4plus-anime).
    "Wallace": ("wallace.png", 672, 228, 392),
}


def frame(im, x, y, head):
    k = HEAD * SIZE / head
    big = im.convert("RGBa").resize((round(im.width * k), round(im.height * k)), Image.LANCZOS).convert("RGBA")
    out = Image.new("RGBA", (SIZE, SIZE))
    left, top = round(x * k - X * SIZE), round(y * k - Y * SIZE)
    out.paste(big.crop((left, top, left + SIZE, top + SIZE)), (0, 0))
    return out


if __name__ == "__main__":
    src, dst = sys.argv[1:3]
    os.makedirs(dst, exist_ok=True)
    for name, (file, x, y, head) in DRAWINGS.items():
        path = os.path.join(src, file)
        if not os.path.exists(path):
            print(name, "missing:", file)
            continue
        frame(Image.open(path).convert("RGBA"), x, y, head).save(os.path.join(dst, name + ".png"), optimize=True)
        print(name)
