#!/usr/bin/env python3
"""
Compose meta/banner.png (256x128) for the HOME Menu, copying the visual
identity of pitfall3ds' banner:
- Voxel diorama with transparent background filling the bottom of the frame
  (docs/lemonade-src/diorama-source.png, dark background keyed out).
- Chunky pixel-letter title on the top-left, yellow with black outline and
  dark offset shadow, overlapping the diorama.
- "3DS" in the same pixel style overlapping below the title, right-aligned
  to the title's right edge.
Requires Python + Pillow.
"""
from pathlib import Path

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "docs" / "lemonade-src" / "diorama-source.png"
OUT = ROOT / "meta" / "banner.png"

CANVAS_W, CANVAS_H = 256, 128

# Tiny 5x7 bitmap font (letters shared with pitfall3ds' banner identity)
FONT = {
    'M': ["10001", "11011", "10101", "10101", "10001", "10001", "10001"],
    'S': ["01111", "10000", "10000", "01110", "00001", "00001", "11110"],
    '.': ["00000", "00000", "00000", "00000", "00000", "01100", "01100"],
    ' ': ["00000", "00000", "00000", "00000", "00000", "00000", "00000"],
    'P': ["11110", "10001", "10001", "11110", "10000", "10000", "10000"],
    'A': ["01110", "10001", "10001", "11111", "10001", "10001", "10001"],
    'C': ["01110", "10001", "10000", "10000", "10000", "10001", "01110"],
    '-': ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    'N': ["10001", "11001", "10101", "10011", "10001", "10001", "10001"],
    '3': ["11110", "00001", "00001", "01110", "00001", "00001", "11110"],
    'D': ["11110", "10001", "10001", "10001", "10001", "10001", "11110"],
}


def pixel_text_size(text, scale):
    return len(text) * 6 * scale - scale, 7 * scale


def draw_pixel_text(draw, text, x, y, scale, color):
    cx = x
    for ch in text:
        glyph = FONT.get(ch.upper(), FONT[' '])
        for r, row in enumerate(glyph):
            for c, bit in enumerate(row):
                if bit == '1':
                    draw.rectangle(
                        [cx + c * scale, y + r * scale,
                         cx + (c + 1) * scale - 1, y + (r + 1) * scale - 1],
                        fill=color)
        cx += 6 * scale


def draw_outlined_pixel_text(draw, text, x, y, scale, fill, outline, shadow):
    # Offset shadow first, then a thick black outline, then the face colour.
    draw_pixel_text(draw, text, x + 3, y + 3, scale, shadow)
    for dx, dy in [(2, 0), (-2, 0), (0, 2), (0, -2), (2, 2), (-2, -2)]:
        draw_pixel_text(draw, text, x + dx, y + dy, scale, outline)
    draw_pixel_text(draw, text, x, y, scale, fill)


def key_out_background(im: Image.Image) -> Image.Image:
    """Turn the diorama's dark navy background transparent (luminance key)."""
    im = im.convert("RGBA")
    px = im.load()
    w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, _ = px[x, y]
            mx = max(r, g, b)
            if mx <= 45:
                a = 0
            elif mx >= 110:
                a = 255
            else:
                a = (mx - 45) * 255 // 65
            px[x, y] = (r, g, b, a)
    return im


def main():
    diorama = key_out_background(Image.open(SOURCE))
    bbox = diorama.getchannel("A").getbbox()
    if bbox:
        diorama = diorama.crop(bbox)

    canvas = Image.new("RGBA", (CANVAS_W, CANVAS_H), (0, 0, 0, 0))
    draw = ImageDraw.Draw(canvas)

    # Diorama: large, anchored to the bottom, filling most of the width
    # (pitfall banner composition: scene along the bottom, title over it).
    target_w = 218
    target_h = int(diorama.height * target_w / diorama.width)
    if target_h > 112:
        target_h = 112
        target_w = int(diorama.width * target_h / diorama.height)
    resized = diorama.resize((target_w, target_h), Image.LANCZOS)
    dx = CANVAS_W - 6 - target_w
    dy = CANVAS_H - 6 - target_h
    canvas.paste(resized, (dx, dy), resized)
    print(f"diorama: {diorama.size} -> {resized.size} at ({dx}, {dy})")

    # Title, top-left, overlapping the diorama
    title = "MS. PAC-MAN"
    scale = 3
    tw, th = pixel_text_size(title, scale)
    tx, ty = 8, 8
    draw_outlined_pixel_text(
        draw, title, tx, ty, scale,
        fill=(255, 210, 20, 255), outline=(0, 0, 0, 255), shadow=(60, 30, 0, 255))
    print(f"title '{title}' {tw}x{th} at ({tx}, {ty})")

    # "3DS" overlapping below the title, right-aligned to its right edge
    sub = "3DS"
    sw, sh = pixel_text_size(sub, scale)
    sx = tx + tw - sw
    sy = ty + th - 5
    draw_outlined_pixel_text(
        draw, sub, sx, sy, scale,
        fill=(255, 240, 170, 255), outline=(0, 0, 0, 255), shadow=(60, 30, 0, 255))
    print(f"subtitle '{sub}' {sw}x{sh} at ({sx}, {sy})")

    canvas.save(OUT)
    print(f"Wrote {OUT} ({canvas.size})")


if __name__ == "__main__":
    main()
