"""Draws Tomba! 1's overlay menu pictures into titles/tomba1/assets/menu/: the box, the title's plank and the value arrows.

They are our own drawings after the game's menus: the pause menu's pale box with a cream line around a brown one, and the
wooden plank over the item screen. Run: uv run --with pillow python tools/art/tomba1_menu.py
"""
import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

OUT = Path(__file__).resolve().parents[2] / "titles/tomba1/assets/menu"
SS = 4  # supersampling
CREAM = (255, 249, 186, 255)
BROWN = (150, 98, 8, 255)
PALE = (206, 204, 226, 245)
INK = (26, 14, 6, 255)


def shrink(image: Image.Image) -> Image.Image:
    return image.resize((image.width // SS, image.height // SS), Image.LANCZOS)


def box(size: int = 192) -> Image.Image:
    image = Image.new("RGBA", (size, size))
    draw = ImageDraw.Draw(image)
    for inset, color in ((0, CREAM), (9, BROWN), (18, PALE)):
        draw.rectangle((inset, inset, size - 1 - inset, size - 1 - inset), fill=color)
    return image


def edge(rng: random.Random, start: tuple[float, float], end: tuple[float, float], wave: float, steps: int):
    phase = rng.uniform(0, 6)
    for i in range(steps):
        t = i / steps
        push = wave * (math.sin(phase + t * 23) + 0.6 * math.sin(phase * 2 + t * 57)) + rng.uniform(-0.6, 0.6)
        x, y = (a + (b - a) * t for a, b in zip(start, end))
        horizontal = abs(end[0] - start[0]) > abs(end[1] - start[1])
        yield (x, y + push) if horizontal else (x + push * 1.6, y)


def plank(width: int = 1200, height: int = 150) -> Image.Image:
    rng = random.Random(1997)
    lo, right, low = 10, width - 10, height - 12
    outline = [
        *edge(rng, (lo, 10), (right, 10), 1.6, 90),
        *edge(rng, (right, 10), (right, low), 3.0, 14),
        *edge(rng, (right, low), (lo, low), 2.4, 90),
        *edge(rng, (lo, low), (lo, 10), 3.0, 14),
    ]
    outline = [(x * SS, y * SS) for x, y in outline]
    size = (width * SS, height * SS)
    wood = Image.new("RGBA", size, (178, 108, 44, 255))
    draw = ImageDraw.Draw(wood)
    for _ in range(150):  # the grain
        y, x = rng.uniform(6, height - 6), rng.uniform(-200, width)
        length, bend = rng.uniform(120, 620), rng.uniform(-3, 3)
        tone = rng.choice([(206, 138, 62), (196, 126, 54), (150, 84, 30), (128, 68, 22), (222, 158, 84)])
        points = [
            ((x + length * i / 24) * SS, (y + bend * math.sin(i / 24 * math.pi)) * SS) for i in range(25)
        ]
        draw.line(points, fill=(*tone, 255), width=round(rng.uniform(1.0, 4.5) * SS), joint="curve")
    draw.line([(0, 16 * SS), (size[0], 16 * SS)], fill=(232, 176, 104, 255), width=3 * SS)
    draw.line([(0, (low - 5) * SS), (size[0], (low - 5) * SS)], fill=(96, 48, 14, 255), width=7 * SS)
    for x, reach in ((0, 70), (width, -90), (0, 44), (width, -50)):  # splits from the ends
        y = rng.uniform(40, height - 44)
        draw.polygon([(x * SS, (y - 4) * SS), ((x + reach) * SS, y * SS), (x * SS, (y + 5) * SS)], fill=INK)
    mask = Image.new("L", size)
    ImageDraw.Draw(mask).polygon(outline, fill=255)
    image = Image.new("RGBA", size)
    image.paste(wood, (0, 0), mask)
    ImageDraw.Draw(image).line([*outline, outline[0]], fill=INK, width=5 * SS, joint="curve")
    return shrink(image)


def arrow(left: bool) -> Image.Image:
    """The title menu's small arrow."""
    points = [(8, 32), (32, 10), (32, 23), (56, 23), (56, 41), (32, 41), (32, 54)]
    if not left:
        points = [(64 - x, y) for x, y in points]
    image = Image.new("RGBA", (64 * SS, 64 * SS))
    draw = ImageDraw.Draw(image)
    closed = [(x * SS, y * SS) for x, y in [*points, points[0], points[1]]]
    draw.polygon(closed, fill=(255, 255, 255, 255))
    draw.line(closed, fill=INK, width=5 * SS, joint="curve")
    return shrink(image)


if __name__ == "__main__":
    box().save(OUT / "box.png")
    plank().save(OUT / "plank.png")
    arrow(True).save(OUT / "arrow_left.png")
    arrow(False).save(OUT / "arrow_right.png")
