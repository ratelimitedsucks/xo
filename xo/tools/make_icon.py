"""Renders the XO app icon (res/app.ico): a carbon tile with a volt X and an off-white O.

Run:  python -I tools/make_icon.py
"""
import os
from PIL import Image, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "res", "app.ico")

BG = (15, 16, 19, 255)
EDGE = (46, 49, 56, 255)
VOLT = (200, 245, 90, 255)
INK = (237, 238, 240, 255)


def render(size: int) -> Image.Image:
    ss = 8  # supersampling
    S = size * ss
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    r = int(S * 0.22)
    d.rounded_rectangle([0, 0, S - 1, S - 1], radius=r, fill=BG, outline=EDGE, width=max(ss, int(S * 0.02)))
    # mark geometry: X and O of equal height, centred
    h = S * (0.30 if size >= 32 else 0.36)
    t = h * 0.24
    gap = h * 0.30
    total = h * 2 + gap
    x0 = (S - total) / 2
    y0 = (S - h) / 2
    inset = t * 0.45
    d.line([(x0 + inset, y0 + inset), (x0 + h - inset, y0 + h - inset)], fill=VOLT, width=int(t))
    d.line([(x0 + h - inset, y0 + inset), (x0 + inset, y0 + h - inset)], fill=VOLT, width=int(t))
    ox = x0 + h + gap
    d.ellipse([ox, y0, ox + h, y0 + h], outline=INK, width=int(t * 0.92))
    return im.resize((size, size), Image.LANCZOS)


def main():
    sizes = [256, 64, 48, 40, 32, 24, 20, 16]
    frames = [render(s) for s in sizes]
    frames[0].save(OUT, format="ICO", sizes=[(s, s) for s in sizes], append_images=frames[1:])
    frames[0].save(os.path.join(HERE, "..", "docs", "icon-256.png"))
    print("wrote", os.path.normpath(OUT))


if __name__ == "__main__":
    main()
