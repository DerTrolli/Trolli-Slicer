#!/usr/bin/env python3
"""Draws the Trolli Slicer icon (a "T" built from stacked print layers, yellow at the top, magenta in the middle, cyan at the bottom)
and writes every icon / logo file the slicer uses into a source tree.

usage: python3 -I make_trolli_icons.py <path to resources/images>
The original Snapmaker files are in the git history (upstream commit 4e2cec3, version 2.4.3).
"""
import base64, io, os, sys
from PIL import Image, ImageDraw

BG = (21, 21, 28)
YELLOW = (255, 212, 0)
MAGENTA = (255, 46, 160)
CYAN = (0, 200, 255)
# Full-spectrum look: yellow at the top, magenta in the middle, cyan at the bottom (the three mixing colours)


def lerp(a, b, t):
    return tuple(round(a[i] + (b[i] - a[i]) * t) for i in range(3))


def ramp(t):
    if t < 0.5:
        return lerp(YELLOW, MAGENTA, t / 0.5)
    return lerp(MAGENTA, CYAN, (t - 0.5) / 0.5)


def glyph_shapes(n):
    """Rectangles (x0, y0, x1, y1, rgb) on a 512 canvas for a T with n stripes (top bar = n/3 stripes)."""
    y_top, y_bot = 84.0, 428.0
    pitch = (y_bot - y_top) / n
    h = pitch * 0.82
    bar_n = max(1, round(n / 3))
    out = []
    for i in range(n):
        y0 = y_top + i * pitch
        col = ramp(i / (n - 1))
        if i < bar_n:
            out.append((68, y0, 444, y0 + h, col))
        else:
            out.append((192, y0, 320, y0 + h, col))
    return out, h * 0.28  # corner radius


def stripes_for(size):
    return 6 if size <= 48 else (8 if size <= 128 else 12)


def render(size, tile=True, gray=False, ss=4):
    S = size * ss
    k = S / 512.0
    im = Image.new("RGBA", (S, S), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    if tile:
        d.rounded_rectangle((0, 0, S - 1, S - 1), radius=112 * k, fill=BG + (255,))
    shapes, r = glyph_shapes(stripes_for(size))
    for x0, y0, x1, y1, col in shapes:
        if gray:
            g = round(0.3 * col[0] + 0.59 * col[1] + 0.11 * col[2])
            col = (g, g, g)
        d.rounded_rectangle((x0 * k, y0 * k, x1 * k, y1 * k), radius=r * k, fill=col + (255,))
    return im.resize((size, size), Image.LANCZOS)


def svg_icon(width, height, tile=True, tile_rx=112, scale=1.0, bg="#15151c", gray=False):
    """SVG of the icon placed in the middle of a width x height canvas (glyph tile is square, height*scale).
    gray: from white at the top to grey at the bottom instead of the colours."""
    side = min(width, height) * scale
    k = side / 512.0
    ox, oy = (width - side) / 2.0, (height - side) / 2.0
    parts = ['<svg width="%d" height="%d" viewBox="0 0 %d %d" fill="none" xmlns="http://www.w3.org/2000/svg">' % (width, height, width, height)]
    if tile:
        parts.append('<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" rx="%.2f" fill="%s"/>' % (ox, oy, side, side, tile_rx * k, bg))
    shapes, r = glyph_shapes(12)
    for i, (x0, y0, x1, y1, col) in enumerate(shapes):
        if gray:
            col = lerp((255, 255, 255), (140, 140, 140), i / (len(shapes) - 1))
        parts.append('<rect x="%.2f" y="%.2f" width="%.2f" height="%.2f" rx="%.2f" fill="#%02x%02x%02x"/>' %
                     (ox + x0 * k, oy + y0 * k, (x1 - x0) * k, (y1 - y0) * k, r * k, *col))
    parts.append('</svg>')
    return "\n".join(parts) + "\n"


def main(dest):
    def put(name, im):
        im.save(os.path.join(dest, name))
        print("wrote", name, im.size)

    put("Snapmaker_Orca.png", render(256))
    put("Snapmaker_OrcaTitle.png", render(256))
    put("Snapmaker_Orca_32px.png", render(32))
    put("Snapmaker_Orca_64.png", render(64))
    put("Snapmaker_Orca_128px.png", render(128))
    put("Snapmaker_Orca-mac_128px.png", render(128))
    put("Snapmaker_Orca_154.png", render(154))
    put("Snapmaker_Orca_154_title.png", render(154))
    put("Snapmaker_Orca_192px.png", render(192))
    put("Snapmaker_Orca_192px_transparent.png", render(192, tile=False))
    put("Snapmaker_Orca_192px_grayscale.png", render(192, tile=False, gray=True))
    put("Snapmaker_Orca_gray.png", render(256, tile=False, gray=True))
    big = render(256)
    big.save(os.path.join(dest, "Snapmaker_Orca.ico"), sizes=[(16, 16), (32, 32), (48, 48), (64, 64), (128, 128), (256, 256)])
    render(154).save(os.path.join(dest, "Snapmaker_OrcaTitle.ico"), sizes=[(154, 154)])
    print("wrote .ico files")
    with open(os.path.join(dest, "splash_app_icon.svg"), "w") as f:
        f.write(svg_icon(140, 140, tile=True, tile_rx=112, bg="#171717"))
    with open(os.path.join(dest, "Snapmaker_Orca_about.svg"), "w") as f:
        # drawn at two thirds, so the version text of the About window does not overlap it
        head, shapes = svg_icon(562, 238, tile=True, scale=0.95).split("\n", 1)
        f.write(head + '\n<g transform="translate(281 0) scale(0.66) translate(-281 0)">\n' + shapes.replace("</svg>", "</g>\n</svg>"))
    print("wrote svg files")
    # The other places that showed Snapmaker's mark: the info / question icons of pop-up windows, unused gradient logos
    for name in ("info.png", "question.png"):
        put(name, render(128))
    for name in ("Snapmaker_Orca_gradient.png", "Snapmaker_Orca_gradient_circle.png", "Snapmaker_Orca_gradient_narrow.png"):
        path = os.path.join(dest, name)
        if os.path.exists(path):
            put(name, render(Image.open(path).size[0]))
    web = os.path.join(os.path.dirname(os.path.abspath(dest)), "web")
    for rel in ("image/logo.png", "image/logo2.png", "flutter_web/favicon.png", "flutter_web/assets/assets/images/logo.png"):
        path = os.path.join(web, rel)
        if not os.path.exists(path):
            continue
        w, h = Image.open(path).size
        canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))
        side = min(w, h)
        canvas.paste(render(side), ((w - side) // 2, (h - side) // 2))
        canvas.save(path)
        print("wrote web/" + rel, (w, h))
    # Printed on the build plate instead of the "snapmaker" wordmark (270 x 270 canvas, like the original artwork)
    with open(os.path.join(dest, "trolli_bed_texture.svg"), "w") as f:
        f.write(svg_icon(270, 270, tile=False, scale=0.3, gray=True))
    print("wrote trolli_bed_texture.svg")


if __name__ == "__main__":
    main(sys.argv[1])
