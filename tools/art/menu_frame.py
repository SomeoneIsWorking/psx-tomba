"""Draws the overlay menu's pictures into assets/menu/: the curled frame, the feather cursor and the value arrows.

They are our own drawings after the pause panel's look: a double silver line, notched at the corners, with a curl on two of
them. Run: uv run --with pillow python tools/art/menu_frame.py
"""
import math
from pathlib import Path

from PIL import Image, ImageDraw, ImageFilter

OUT = Path(__file__).resolve().parents[2] / "assets/menu"
SS = 4  # supersampling
SILVER = (238, 243, 250, 255)
SHADE = (150, 164, 190, 255)
EDGE = (10, 14, 40, 255)
NIGHT_TOP = (22, 34, 128, 216)
NIGHT_LOW = (6, 8, 58, 226)


def shrink(image: Image.Image) -> Image.Image:
    return image.resize((image.width // SS, image.height // SS), Image.LANCZOS)


def stroke(draw: ImageDraw.ImageDraw, points, width: float, color) -> None:
    points = [(x * SS, y * SS) for x, y in points]
    draw.line(points, fill=color, width=round(width * SS), joint="curve")
    r = width * SS / 2
    for x, y in (points[0], points[-1]):
        draw.ellipse((x - r, y - r, x + r, y + r), fill=color)


def curl(cx: float, cy: float, start: float, turns: float, outer: float, sign: int):
    """A spiral that enters at `outer` from the centre and winds in, narrowing."""
    steps = 90
    for i in range(steps + 1):
        t = i / steps
        a = start + sign * turns * 2 * math.pi * t
        r = outer * (1 - t) ** 0.8 + 2.0 * t
        yield cx + r * math.cos(a), cy + r * math.sin(a), t


def draw_curl(draws, cx, cy, start, turns, outer, sign) -> None:
    points = list(curl(cx, cy, start, turns, outer, sign))
    for draw, grow, color in draws:
        for x, y, t in points:
            r = ((7.0 - 3.2 * t) / 2 + grow) * SS
            draw.ellipse((x * SS - r, y * SS - r, x * SS + r, y * SS + r), fill=color)


def frame(size: int = 384) -> Image.Image:
    lo, hi = 30, size - 30
    notch, cut = 26, 13
    # The outline runs clockwise. Two corners carry a curl, the other two a thorn cut into the panel.
    outline = [(lo, lo), (hi - 34, lo), (hi, lo + 34), (hi, hi), (lo + 34, hi), (lo, hi - 34), (lo, lo)]
    image = Image.new("RGBA", (size * SS, size * SS))
    fill = Image.new("RGBA", (1, size * SS))
    for y in range(size * SS):
        t = min(1.0, max(0.0, (y / SS - lo) / (hi - lo)))
        fill.putpixel((0, y), tuple(round(a + (b - a) * t) for a, b in zip(NIGHT_TOP, NIGHT_LOW)))
    fill = fill.resize(image.size)
    mask = Image.new("L", image.size)
    ImageDraw.Draw(mask).polygon([(x * SS, y * SS) for x, y in outline], fill=255)
    image.paste(fill, (0, 0), mask)

    lines = [
        # each side overshoots its corner a little, as brushed strokes do
        [(lo - 5, lo), (hi - 30, lo)],
        [(hi, lo + 30), (hi, hi + 5)],
        [(hi + 5, hi), (lo + 30, hi)],
        [(lo, hi - 30), (lo, lo - 5)],
    ]
    thorns = [
        [(lo, lo + notch + cut), (lo + 12, lo + notch + cut + 2), (lo + 3, lo + notch - 2)],
        [(lo + notch + cut, lo), (lo + notch + cut + 2, lo + 12), (lo + notch - 2, lo + 3)],
        [(hi, hi - notch - cut), (hi - 12, hi - notch - cut - 2), (hi - 3, hi - notch + 2)],
        [(hi - notch - cut, hi), (hi - notch - cut - 2, hi - 12), (hi - notch + 2, hi - 3)],
    ]
    under = Image.new("RGBA", image.size)
    shade = Image.new("RGBA", image.size)
    top = Image.new("RGBA", image.size)
    layers = [(ImageDraw.Draw(under), 2.2, EDGE), (ImageDraw.Draw(shade), 0.0, SHADE), (ImageDraw.Draw(top), -1.3, SILVER)]
    for draw, grow, color in layers:
        for line in lines:
            stroke(draw, line, 6.4 + 2 * grow, color)
        for thorn in thorns:
            stroke(draw, thorn + [thorn[0]], 3.4 + 2 * grow if grow >= 0 else 2.0, color)
    r = 19.0
    draw_curl(layers, hi - 11, lo + 11, math.radians(180 + 33), 1.55, r + 3, 1)
    draw_curl(layers, lo + 11, hi - 11, math.radians(33), 1.55, r + 3, 1)
    # the light falls from the upper left: the bright line sits half a line up from its shade
    image.alpha_composite(under)
    image.alpha_composite(shade)
    image.alpha_composite(top, (0, 0), (0, 0))
    return shrink(image)


def feather() -> Image.Image:
    """A pale plume, its quill down to the right, as the pause panel's cursor lies."""
    size = 128
    image = Image.new("RGBA", (size * SS, size * SS))
    draw = ImageDraw.Draw(image)
    spine = [(x, 22 + 0.72 * (x - 14) + 7 * math.sin((x - 14) / 100 * math.pi)) for x in range(14, 116, 2)]

    def blade(grow: float):
        up, down = [], []
        for i, (x, y) in enumerate(spine):
            t = i / (len(spine) - 1)
            w = (19 * math.sin(min(1.0, t * 1.22) * math.pi) ** 0.62 if t * 1.22 < 1 else 0) + 1.6
            fringe = 2.6 * (i % 4 == 0) * (t < 0.76)
            up.append((x + (w + grow - fringe) * 0.62, y - (w + grow - fringe) * 0.85))
            down.append((x - (w * 0.86 + grow - fringe) * 0.62, y + (w * 0.86 + grow - fringe) * 0.85))
        return up, down

    up, down = blade(3.2)
    draw.polygon([(x * SS, y * SS) for x, y in up + down[::-1]], fill=EDGE)
    up, down = blade(0)
    draw.polygon([(x * SS, y * SS) for x, y in up + spine[::-1]], fill=(226, 250, 250, 255))
    draw.polygon([(x * SS, y * SS) for x, y in down + spine[::-1]], fill=(126, 206, 214, 255))
    for i in range(4, 36, 3):
        x, y = spine[i]
        ux, uy = up[max(0, i - 3)]
        dx, dy = down[max(0, i - 3)]
        stroke(draw, [(x, y), ((x + ux) / 2, (y + uy) / 2)], 1.0, (150, 214, 222, 255))
        stroke(draw, [(x, y), ((x + dx) / 2, (y + dy) / 2)], 1.0, (72, 150, 172, 255))
    stroke(draw, spine, 4.4, EDGE)
    stroke(draw, spine, 2.4, (250, 240, 205, 255))
    return shrink(image)


def arrow(left: bool) -> Image.Image:
    size = 64
    image = Image.new("RGBA", (size * SS, size * SS))
    draw = ImageDraw.Draw(image)
    points = [(20, 32), (42, 15), (38, 32), (42, 49)]
    if not left:
        points = [(size - x, y) for x, y in points]
    closed = points + [points[0]]
    stroke(draw, closed, 9, EDGE)
    draw.polygon([(x * SS, y * SS) for x, y in points], fill=(110, 224, 246, 255))
    stroke(draw, closed, 2.5, (206, 248, 255, 255))
    return shrink(image)


def main() -> None:
    OUT.mkdir(parents=True, exist_ok=True)
    for name, picture in {"frame": frame(), "feather": feather(), "arrow_left": arrow(True), "arrow_right": arrow(False)}.items():
        picture.save(OUT / f"{name}.png", optimize=True)


if __name__ == "__main__":
    main()
