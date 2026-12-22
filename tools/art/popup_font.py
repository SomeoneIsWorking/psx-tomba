"""Draws the score popup's hand as a font.

    uv run --no-project --with numpy,fonttools,contourpy python tools/art/popup_font.py <out.ttf>

Each glyph is pen strokes (x, y, pen width) in texels of the text page, y down from v 191, following the disc's popup
art (tomba2-decomp docs/notes/text-fonts.md). The strokes are drawn by hand here; no pixel of the art is in the font.
The outline is the union of the pen's nibs along a smooth curve through each stroke's points.
"""

import sys

import numpy as np

# Glyph: (codepoint, strokes). A stroke that ends where it began is closed.
GLYPHS = {
    "plus": ("+", [
        [(3.2, 9.3, 1.9), (8, 9.0, 1.9), (12.8, 9.0, 1.7)],
        [(8.2, 4.2, 1.9), (8.1, 9, 1.9), (7.9, 13.8, 1.8)],
    ]),
    "one": ("1", [
        [(17.4, 5.5, 1.0), (19.3, 5.2, 1.4), (21.0, 3.7, 1.6)],
        [(21.1, 3.7, 1.7), (20.6, 8, 1.7), (20.0, 14.2, 1.7)],
    ]),
    "two": ("2", [
        [(28.6, 6.3, 1.6), (29.6, 4.7, 1.6), (31.6, 3.8, 1.5), (33.7, 4.4, 1.7), (33.9, 6.6, 1.8), (32.4, 9.4, 1.6),
         (30.2, 11.8, 1.5), (28.0, 14.0, 1.4)],
        [(27.9, 14.1, 1.6), (31, 13.8, 1.5), (34.4, 13.6, 1.8)],
    ]),
    "three": ("3", [
        [(45.5, 5.3, 1.3), (47.2, 4.0, 1.5), (49.6, 3.8, 1.6), (50.3, 5.4, 1.6), (48.8, 7.2, 1.5), (47.0, 7.8, 1.3)],
        [(47.2, 7.8, 1.3), (49.8, 8.3, 1.6), (50.5, 10.4, 1.7), (49.9, 13.0, 1.7), (47.4, 14.2, 1.7), (44.9, 13.4, 1.6),
         (45.0, 11.8, 1.3)],
    ]),
    "four": ("4", [
        [(63.9, 3.8, 1.5), (62.0, 6.4, 1.5), (59.8, 9.3, 1.5), (60.6, 10.9, 1.6), (63.4, 11.0, 1.7), (66.3, 10.8, 1.5)],
        [(66.3, 6.6, 1.5), (64.5, 9.2, 1.6), (63.0, 11.8, 1.6), (62.0, 14.3, 1.6)],
    ]),
    "five": ("5", [
        [(82.5, 4.9, 1.6), (80.6, 4.6, 1.5), (78.8, 3.8, 1.5)],
        [(78.8, 3.9, 1.5), (77.7, 6.3, 1.5), (76.8, 8.5, 1.4)],
        [(76.9, 8.5, 1.4), (79.4, 8.0, 1.5), (81.8, 8.8, 1.7), (82.2, 11.2, 1.7), (81.2, 13.4, 1.7), (78.9, 14.2, 1.7),
         (76.9, 13.2, 1.5), (77.0, 12.0, 1.2)],
    ]),
    "six": ("6", [
        [(97.2, 3.7, 1.4), (95.1, 5.4, 1.5), (93.3, 8.0, 1.6), (92.7, 11.0, 1.6), (93.5, 13.6, 1.6), (95.5, 14.1, 1.6),
         (97.2, 12.3, 1.6), (97.0, 9.8, 1.5), (95.2, 8.9, 1.4), (93.4, 9.8, 1.3)],
    ]),
    "seven": ("7", [
        [(108.3, 4.4, 1.7), (111.2, 4.4, 1.6), (114.3, 4.9, 1.7)],
        [(114.3, 5.0, 1.7), (112.9, 7.8, 1.6), (111.3, 11.0, 1.7), (110.0, 14.2, 1.8)],
    ]),
    "eight": ("8", [
        [(130.2, 4.4, 1.5), (128.6, 3.8, 1.5), (126.9, 5.6, 1.5), (127.0, 7.6, 1.4), (129.0, 7.7, 1.4), (130.3, 6.2, 1.5),
         (130.2, 4.4, 1.5)],
        [(128.9, 8.4, 1.5), (126.5, 8.7, 1.5), (124.8, 10.8, 1.6), (124.9, 13.2, 1.6), (127.0, 14.2, 1.6),
         (129.1, 12.8, 1.6), (129.6, 10.2, 1.5), (128.9, 8.4, 1.5)],
    ]),
    "nine": ("9", [
        [(146.2, 4.8, 1.6), (143.9, 3.8, 1.5), (141.5, 4.9, 1.5), (140.9, 7.0, 1.5), (142.6, 8.4, 1.5), (145.0, 7.7, 1.5),
         (146.2, 4.8, 1.6)],
        [(146.2, 5.0, 1.6), (145.3, 8.4, 1.6), (144.3, 11.4, 1.7), (143.7, 14.2, 1.8)],
    ]),
    "zero": ("0", [
        [(160.1, 4.8, 1.5), (161.9, 5.5, 1.6), (162.2, 7.9, 1.6), (161.4, 10.7, 1.7), (159.4, 12.1, 1.8),
         (157.3, 11.6, 1.7), (156.7, 9.3, 1.6), (157.7, 6.3, 1.5), (160.1, 4.8, 1.5)],
    ]),
    "full": ("\ue000", [
        [(170.1, 5.2, 1.5), (173.6, 4.6, 1.6), (176.5, 3.8, 1.5)],
        [(172.2, 5.0, 1.8), (171.9, 9.0, 1.8), (170.9, 14.2, 1.9)],
        [(172.0, 9.8, 1.6), (174.4, 9.2, 1.5)],
        [(176.6, 9.0, 1.5), (176.2, 11.8, 1.6), (177.4, 13.9, 1.7), (179.6, 13.2, 1.6), (180.5, 9.0, 1.7)],
        [(180.5, 9.0, 1.7), (180.4, 14.0, 1.6)],
        [(184.1, 3.9, 1.9), (183.6, 9, 1.9), (182.9, 14.1, 1.9)],
        [(188.1, 3.9, 1.8), (187.1, 9, 1.8), (185.9, 14.1, 1.9)],
    ]),
    "marks": ("\ue001", [
        [(191.6, 4.3, 2.4), (190.4, 7.4, 2.2), (189.4, 10.4, 1.1)],
        [(189.0, 13.6, 1.9), (188.9, 13.8, 1.9)],
        [(197.1, 4.7, 2.1), (195.3, 7.6, 1.9), (193.6, 10.4, 1.0)],
        [(193.0, 13.7, 1.6), (192.9, 13.9, 1.6)],
    ]),
}

UNITS = 64  # font units a texel
BASELINE = 15.0
# The pen: a square nib with rounded corners (the power of its norm), turned this way, and its weight on every stroke.
SQUARE = 4.0
NIB = (np.cos(np.radians(-12)), np.sin(np.radians(-12)))
WEIGHT = 1.04


def curve(points, steps=48):
    """A centripetal Catmull-Rom curve through a stroke's points, closed where its ends meet."""
    p = np.array(points, float)
    if len(p) == 2:
        t = np.linspace(0, 1, steps)[:, None]
        return p[0] * (1 - t) + p[1] * t
    closed = np.allclose(p[0], p[-1])
    p = np.vstack([p[-2], p, p[1]]) if closed else np.vstack([2 * p[0] - p[1], p, 2 * p[-1] - p[-2]])
    out = []
    for i in range(len(p) - 3):
        q = p[i : i + 4]
        at = np.concatenate([[0.0], np.cumsum([max(np.hypot(*d[:2]), 1e-6) ** 0.5 for d in np.diff(q, axis=0)])])
        t = np.linspace(at[1], at[2], steps)[:, None]
        # Neville's scheme: straight segments blended pairwise.
        one = [(q[k] * (at[k + 1] - t) + q[k + 1] * (t - at[k])) / (at[k + 1] - at[k]) for k in range(3)]
        two = [(one[k] * (at[k + 2] - t) + one[k + 1] * (t - at[k])) / (at[k + 2] - at[k]) for k in range(2)]
        out.append((two[0] * (at[2] - t) + two[1] * (t - at[1])) / (at[2] - at[1]))
    return np.vstack(out)


def inside(strokes, xs, ys):
    """Texels each grid point lies inside the glyph's edge, negative outside."""
    gx, gy = np.meshgrid(xs, ys)
    best = np.full(gx.shape, -1e9)
    for stroke in strokes:
        for x, y, width in curve(stroke):
            along, across = (gx - x) * NIB[0] + (gy - y) * NIB[1], (gy - y) * NIB[0] - (gx - x) * NIB[1]
            away = (np.abs(along) ** SQUARE + np.abs(across) ** SQUARE) ** (1 / SQUARE)
            best = np.maximum(best, width * WEIGHT / 2 - away)
    return best


def simplified(line, tolerance):
    """Douglas-Peucker on a closed line."""

    def keep(a, b):
        if b <= a + 1:
            return []
        chord = line[b % len(line)] - line[a]
        q = line[a + 1 : b] - line[a]
        away = np.abs(chord[0] * q[:, 1] - chord[1] * q[:, 0]) / max(np.hypot(*chord), 1e-9)
        k = int(away.argmax())
        if away[k] < tolerance:
            return []
        k += a + 1
        return [*keep(a, k), k, *keep(k, b)]

    half = len(line) // 2
    return line[[0, *keep(0, half), half, *keep(half, len(line))]]


def contours(strokes):
    import contourpy

    points = np.vstack([np.array(stroke)[:, :2] for stroke in strokes])
    grid = 1 / 24
    xs = np.arange(points[:, 0].min() - 2, points[:, 0].max() + 2, grid)
    ys = np.arange(points[:, 1].min() - 2, points[:, 1].max() + 2, grid)
    lines = contourpy.contour_generator(xs, ys, inside(strokes, xs, ys)).lines(0.0)
    return [simplified(line[:-1], 0.012) for line in lines if len(line) > 8]


def main(out):
    from fontTools.fontBuilder import FontBuilder
    from fontTools.pens.ttGlyphPen import TTGlyphPen

    build = FontBuilder(1024, isTTF=True)
    build.setupGlyphOrder([".notdef", *GLYPHS])
    build.setupCharacterMap({ord(char): name for name, (char, _) in GLYPHS.items()})
    glyphs, metrics = {".notdef": TTGlyphPen(None).glyph()}, {".notdef": (512, 0)}
    for name, (_, strokes) in GLYPHS.items():
        lines = contours(strokes)
        left = min(line[:, 0].min() for line in lines)
        right = max(line[:, 0].max() for line in lines)
        pen = TTGlyphPen(None)
        for line in lines:
            points = [(round((x - left) * UNITS), round((BASELINE - y) * UNITS)) for x, y in line]
            pen.moveTo(points[0])
            for point in points[1:]:
                pen.lineTo(point)
            pen.closePath()
        glyphs[name] = pen.glyph()
        metrics[name] = (round((right - left + 1) * UNITS), 0)
    build.setupGlyf(glyphs)
    build.setupHorizontalMetrics(metrics)
    build.setupHorizontalHeader(ascent=832, descent=-64)
    build.setupNameTable({"familyName": "Popup Hand", "styleName": "Regular"})
    build.setupOS2(sTypoAscender=832, usWinAscent=832, usWinDescent=64)
    build.setupPost()
    build.save(out)


if __name__ == "__main__":
    main(sys.argv[1])
