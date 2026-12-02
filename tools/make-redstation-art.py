#!/usr/bin/env python3
"""RedStation's own logo and background sources, drawn here (no Nintendo marks), for tools/make-station-art.py vb:

  systems/vb/art/redstation-logo-source.png         "RED" over "STATION" in the Virtual Boy theme's font, LED red, with
                                                    a second copy behind it a little to the side, as the other eye sees
                                                    it (the Virtual Boy's parallax), on transparency (square)
  systems/vb/art/redstation-background-source.png   a red wireframe floor running away to the horizon on black, the
                                                    Virtual Boy's way of drawing depth (3840x2160)

  python3 tools/make-redstation-art.py && python3 tools/make-station-art.py vb

SPDX-License-Identifier: GPL-3.0-or-later
"""
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter, ImageFont

ROOT = Path(__file__).resolve().parent.parent
ART = ROOT / "systems" / "vb" / "art"
FONT = ROOT / "systems" / "vb" / "assets" / "fonts" / "VirtualBoySans-700.ttf"  # tools/make-station-fonts.py --system vb
RED = (238, 28, 22)
DEEP = (120, 8, 10)


def wordmark(size=2048):
    """The logo: two lines, the second eye's copy behind and to the left in a deeper red, a glow round the front"""
    img = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    lines = [("RED", 0.36), ("STATION", 0.205)]
    layers = []
    y = size * 0.17
    for text, share in lines:
        font = ImageFont.truetype(str(FONT), round(size * share))
        box = font.getbbox(text)
        w, h = box[2] - box[0], box[3] - box[1]
        layers.append((text, font, (size - w) / 2 - box[0], y - box[1]))
        y += h + size * 0.06
    shift = size * 0.028  # the other eye's picture: to the side, as near objects are
    back = Image.new("RGBA", img.size, (0, 0, 0, 0))
    front = Image.new("RGBA", img.size, (0, 0, 0, 0))
    db, df = ImageDraw.Draw(back), ImageDraw.Draw(front)
    for text, font, x, ty in layers:
        db.text((x - shift, ty), text, font=font, fill=DEEP + (255,))
        df.text((x + shift * 0.25, ty), text, font=font, fill=RED + (255,))
    # an italic lean, as fast things are drawn
    lean = lambda im: im.transform(im.size, Image.AFFINE, (1, 0.14, -size * 0.07, 0, 1, 0), Image.BICUBIC)
    back, front = lean(back), lean(front)
    glow = front.filter(ImageFilter.GaussianBlur(size * 0.012))
    glow.putalpha(glow.getchannel("A").point(lambda v: v * 0.55))
    # scan lines across the front copy, as the Virtual Boy's display drew the picture line by line
    lines_mask = Image.new("L", img.size, 255)
    dl = ImageDraw.Draw(lines_mask)
    step = max(6, size // 160)
    for yy in range(0, size, step):
        dl.line((0, yy, size, yy), fill=205, width=max(1, step // 3))
    front.putalpha(Image.composite(front.getchannel("A"), Image.new("L", img.size, 0), lines_mask).point(lambda v: v))
    front_alpha = front.getchannel("A")
    front.putalpha(Image.eval(Image.merge("L", (front_alpha,)), lambda v: v))
    img.alpha_composite(back)
    img.alpha_composite(glow)
    img.alpha_composite(front)
    return img


def floor(w=3840, h=2160):
    """The background: black, a horizon a third of the way down, a red grid on the floor running to it"""
    img = Image.new("RGB", (w, h), (4, 1, 2))
    d = ImageDraw.Draw(img)
    horizon = h * 0.42
    cx = w / 2
    # the glow at the horizon
    glow = Image.new("L", (w, h), 0)
    ImageDraw.Draw(glow).ellipse((cx - w * 0.55, horizon - h * 0.10, cx + w * 0.55, horizon + h * 0.10), fill=120)
    glow = glow.filter(ImageFilter.GaussianBlur(h * 0.06))
    img = Image.composite(Image.new("RGB", (w, h), (90, 6, 8)), img, glow)
    d = ImageDraw.Draw(img)
    # lines running to the vanishing point
    for i in range(-24, 25):
        x_far = cx + i * w * 0.012
        x_near = cx + i * w * 0.11
        d.line((x_far, horizon, x_near, h), fill=(150, 12, 12), width=4)
    # lines across, closer together towards the horizon
    z = 1.0
    while z < 60:
        y = horizon + (h - horizon) / z
        shade = max(40, int(200 / z ** 0.35))
        d.line((0, y, w, y), fill=(shade, 10, 10), width=max(2, int(6 / z ** 0.5)))
        z *= 1.22
    # far mountains' outline on the horizon, low, as in the console's own pictures
    pts, x = [], 0.0
    import math
    while x <= w:
        pts.append((x, horizon - h * (0.02 + 0.035 * abs(math.sin(x / w * 9.0)) * abs(math.cos(x / w * 3.7)))))
        x += w / 160
    d.line(pts, fill=(200, 20, 16), width=5)
    # darker towards the edges
    vignette = Image.new("L", (w, h), 0)
    ImageDraw.Draw(vignette).ellipse((-w * 0.2, -h * 0.3, w * 1.2, h * 1.3), fill=255)
    vignette = vignette.filter(ImageFilter.GaussianBlur(h * 0.12))
    return Image.composite(img, Image.new("RGB", (w, h), (0, 0, 0)), vignette)


def main():
    ART.mkdir(parents=True, exist_ok=True)
    wordmark().save(ART / "redstation-logo-source.png", optimize=True)
    floor().save(ART / "redstation-background-source.png", optimize=True)
    print("wrote", ART / "redstation-logo-source.png", ART / "redstation-background-source.png")


if __name__ == "__main__":
    main()
