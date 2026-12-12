#!/usr/bin/env python3
"""Draw a visual pack of smooth letters for Tomba! 2's fan Arabic translation (docs/arabic.md).

Reads only the translation's glyph table (MAIN.EXE 0x80014158: u, v, advance, width per index) for where each letter
sits; every pixel is drawn from a font (Baloo Bhaijaan 2 ExtraBold, SIL OFL 1.1). See docs/arabic.md.

  uv run --with numpy --with opencv-python-headless --with freetype-py --with uharfbuzz --with pillow \
    python tools/arabic_font_pack.py <arabic MAIN.EXE> <BalooBhaijaan2 TTF> <out dir> [NotoSansJP-Symbols.ttf]
"""

import json
import sys
import unicodedata
from pathlib import Path

import cv2
import freetype
import numpy as np
import uharfbuzz as hb
from PIL import Image

S = 8  # art texels per page texel
UPLOAD = "433699CE0A10D0F7"  # the translation's font page upload (4bpp, 960,256, 64x224)
TABLE = 0x80014158
EXE_BASE = 0x80010000 - 0x800
BASE_ROW = 12  # a letter cell's baseline row (the bottom of its alef)
ALEF_ROWS = 6  # the alef's ink height in texels
GROW = 1.25  # letters drawn this much taller than the alef bitmap
ZWJ = "‍"
PUNCT = {0x01: "!", 0x02: "(", 0x03: ")", 0x04: "+", 0x05: "×", 0x06: ".", 0x07: "«", 0x08: "»", 0x09: "؟", 0x0D: "-",
         0x0E: "،", 0x0F: "/", 0x1A: ":", 0x1B: "؛", 0x1C: "ً", 0x1D: "ٌ", 0x1E: "َ", 0x1F: "ُ", 0x20: "َ", 0x21: "ّ",
         0x22: "ـ"}
PUNCT.update({0x10 + i: str(i) for i in range(10)})

# The drawn words: (name, text, piece rect u v w h in page texels -- as far as the page around the word is blank, so
# any sprite or quad the game samples the word through lies inside it -- word cell u v w h, inner box x y w h in the cell,
# style, fill index by cell row). Blue words: rim 10 over a fill run 11-15 top to bottom; the full-vitality word: rim 1
# over 7-11; the gold words: the letters' own style.
WORDS = [
    ("mumtali", "ممتلئ", (164, 188, 55, 36), (168, 192, 32, 16), (2, 1, 28, 14), ("rim", 1, 13),
     {2: 7, 3: 7, 4: 7, 5: 8, 6: 8, 7: 9, 8: 9, 9: 9, 10: 10, 11: 10, 12: 11, 13: 11}),
    ("tahmil", "تحميل", (0, 207, 62, 17), (6, 208, 33, 15), (2, 2, 29, 11), ("rim", 10, 15),
     {2: 11, 3: 11, 4: 11, 5: 12, 6: 12, 7: 13, 8: 13, 9: 14, 10: 14, 11: 15, 12: 15}),
    ("adawat", "الأدوات", (0, 175, 72, 18), (10, 175, 33, 17), None, ("rim", 10, 15),
     {4: 11, 5: 11, 6: 11, 7: 12, 8: 12, 9: 12, 10: 13, 11: 13, 12: 14, 13: 14, 14: 14, 15: 15, 16: 15}),
    ("ahdath", "الأحداث", (42, 175, 98, 18), (71, 177, 35, 14), None, ("rim", 10, 15),
     {6: 11, 7: 11, 8: 12, 9: 12, 10: 13, 11: 13, 12: 14, 13: 14, 14: 15, 15: 15}),
    ("hala", "الحالة", (105, 175, 87, 18), (139, 178, 26, 12), None, ("rim", 10, 15),
     {7: 11, 8: 11, 9: 12, 10: 12, 11: 13, 12: 14, 13: 14, 14: 15}),
    ("musaada", "مساعدة", (182, 175, 74, 21), (191, 177, 34, 13), None, ("rim", 10, 15),
     {6: 11, 7: 11, 8: 12, 9: 12, 10: 13, 11: 13, 12: 14, 13: 14, 14: 15}),
    ("hifz", "حفظ", (38, 207, 218, 17), (61, 210, 23, 12), None, ("rim", 10, 15),
     {7: 11, 8: 11, 9: 12, 10: 12, 11: 13, 12: 14, 13: 14, 14: 15}),
    ("waqt", "الوقت", (191, 101, 39, 19), (199, 110, 19, 10), None, ("letters",), None),
    ("afdal", "أفضل", (217, 99, 39, 21), (230, 108, 21, 12), None, ("letters",), None),
]


class Face:
    def __init__(self, path):
        self.hb = hb.Font(hb.Face(hb.Blob.from_file_path(path)))
        self.upem = hb.Face(hb.Blob.from_file_path(path)).upem
        self.ft = freetype.Face(path)
        try:  # a variable Baloo Bhaijaan 2: its ExtraBold instance
            self.hb.set_variations({"wght": 800})
            self.ft.set_var_design_coords([800] + list(self.ft.get_var_design_coords()[1:]))
        except Exception:  # a static instance
            pass

    def shape(self, text):
        buf = hb.Buffer()
        buf.add_str(text)
        buf.guess_segment_properties()
        hb.shape(self.hb, buf)
        return buf.glyph_infos, buf.glyph_positions

    def coverage(self, text):
        """The word at a large size, cropped to its ink."""
        infos, positions = self.shape(text)
        size = 400
        self.ft.set_char_size(size * 64)
        scale = size / self.upem
        big = np.zeros((1200, 4000), np.float32)
        x = 200
        for info, pos in zip(infos, positions):
            self.ft.load_glyph(info.codepoint, freetype.FT_LOAD_DEFAULT | freetype.FT_LOAD_NO_HINTING)
            self.ft.glyph.render(freetype.FT_RENDER_MODE_NORMAL)
            bm = self.ft.glyph.bitmap
            if bm.rows:
                g = np.array(bm.buffer, np.float32).reshape(bm.rows, bm.pitch)[:, :bm.width] / 255
                gx = int(x + pos.x_offset * scale + self.ft.glyph.bitmap_left)
                gy = int(800 - pos.y_offset * scale - self.ft.glyph.bitmap_top)
                big[gy:gy + bm.rows, gx:gx + bm.width] = np.maximum(big[gy:gy + bm.rows, gx:gx + bm.width], g)
            x += pos.x_advance * scale
        ys, xs = np.where(big > 0.5)
        return big[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


def letter_text(code):
    if 0x23 <= code <= 0x5F:
        cp = 0xFE80 + (code - 0x23)
    elif 0x81 <= code <= 0xB9:
        cp = 0xFE80 + (code - 0x44)
    elif 0xBA <= code <= 0xBF:
        cp = 0xFE80 + (code - 0x43)  # the atlas has no final lam-alef-madda (U+FEF6): 0xBA..0xBF are U+FEF7..U+FEFC
    else:
        return PUNCT.get(code)
    form, *chars = unicodedata.decomposition(chr(cp)).split()
    chars = "".join(chr(int(c, 16)) for c in chars)
    return {"<isolated>": chars, "<final>": ZWJ + chars, "<initial>": chars + ZWJ, "<medial>": ZWJ + chars + ZWJ}[form]


def letter_indices(cov):
    """Index 1 with 3-5 at the edges over a shadow in 6, one texel right and below."""
    idx = np.zeros(cov.shape, np.uint8)
    idx[cov > 0.15] = 5
    idx[cov > 0.35] = 4
    idx[cov > 0.55] = 3
    idx[cov > 0.75] = 1
    shadow = np.zeros_like(cov)
    shadow[S:, S:] = cov[:-S, :-S]
    idx[(idx == 0) & (shadow > 0.4)] = 6
    return idx


def draw_letter(face, text, adv, width):
    infos, positions = face.shape(text)
    zwj = face.hb.get_nominal_glyph(0x200D)
    glyphs, x = [], 0
    for info, pos in zip(infos, positions):
        if zwj is not None and info.codepoint == zwj and pos.x_advance == 0:
            continue
        glyphs.append((info.codepoint, x + pos.x_offset, pos.y_offset))
        x += pos.x_advance
    face.ft.set_char_size(face.upem * 64)
    alef = face.shape("ا")[0][0].codepoint
    face.ft.load_glyph(alef, freetype.FT_LOAD_NO_SCALE | freetype.FT_LOAD_NO_BITMAP)
    box = face.ft.glyph.outline.get_bbox()
    px = (ALEF_ROWS * S * GROW) / (box.yMax - box.yMin)
    h, w = 16 * S, max(width, 1) * S
    img = np.zeros((h, w), np.float32)
    face.ft.set_char_size(int(px * face.upem * 64))
    mark = adv == 0
    sx = 1.0 if (x <= 0 or mark) else max(0.55, min(1.8, adv * S / (x * px)))
    for gid, gx, gy in glyphs:
        face.ft.load_glyph(gid, freetype.FT_LOAD_DEFAULT | freetype.FT_LOAD_NO_HINTING)
        face.ft.glyph.render(freetype.FT_RENDER_MODE_NORMAL)
        bm = face.ft.glyph.bitmap
        if bm.rows == 0:
            continue
        a = np.array(bm.buffer, np.float32).reshape(bm.rows, bm.pitch)[:, :bm.width] / 255.0
        nw = max(1, int(round(bm.width * sx)))
        a = cv2.resize(a, (nw, bm.rows), interpolation=cv2.INTER_AREA if sx < 1 else cv2.INTER_LINEAR)
        ox = (w - nw) / 2 if mark else (gx * px + face.ft.glyph.bitmap_left) * sx
        oy = BASE_ROW * S - face.ft.glyph.bitmap_top - gy * px
        X, Y = int(round(ox)), int(round(oy))
        x0, y0, x1, y1 = max(0, X), max(0, Y), min(w, X + nw), min(h, Y + bm.rows)
        if x1 > x0 and y1 > y0:
            img[y0:y1, x0:x1] = np.maximum(img[y0:y1, x0:x1], a[y0 - Y:y1 - Y, x0 - X:x1 - X])
    return letter_indices(img)


ICON_ROW = 120  # the 16x16 icon cells: index 0x60 + n at (16 * (n % 16), 120 + 16 * (n // 16))
SYMBOLS = {0x6C: "♦", 0x6D: "♣", 0x6E: "♥", 0x6F: "♠", 0x70: "⁉", 0x71: "‼", 0x72: "©"}
ARROWS = {0x64: -90, 0x65: 90, 0x66: 0, 0x67: 180, 0x68: 45, 0x69: -45, 0x6A: 135, 0x6B: -135}  # degrees from up


def icon_cell(code):
    n = code - 0x60
    return 16 * (n % 16), ICON_ROW + 16 * (n // 16)


def draw_arrow(degrees):
    """A hollow-look arrow as the icons draw it: index 4 inside a rim of 1 over a shadow of 6, one texel off."""
    size = 16 * S
    up = np.array([(7.5, 0.3), (14.6, 6.6), (9.6, 6.6), (9.6, 13.6), (5.4, 13.6), (5.4, 6.6), (0.4, 6.6)])
    pts = (up - 7.5) * S
    if degrees % 90:
        pts *= 0.9  # a diagonal arrow fits its cell the same way
    t = -np.radians(degrees)  # image y runs down
    rot = np.array([[np.cos(t), -np.sin(t)], [np.sin(t), np.cos(t)]])
    pts = pts @ rot.T + 7.0 * S
    mask = np.zeros((size, size), np.uint8)
    cv2.fillPoly(mask, [np.round(pts * 16).astype(np.int32)], 255, cv2.LINE_AA, shift=4)
    shape = mask > 127
    inner = cv2.erode(shape.astype(np.uint8), np.ones((2 * S + 1, 2 * S + 1), np.uint8)) > 0
    shadow = np.zeros_like(shape)
    shadow[S:, S:] = shape[:-S, :-S]
    out = np.zeros((size, size), np.uint8)
    out[shadow & ~shape] = 6
    out[shape] = 1
    out[inner] = 4
    return out


def draw_symbol(face, text):
    big = face.coverage(text)
    h, w = big.shape
    k = min(14 * S / w, 14 * S / h)
    g = cv2.resize(big, (max(1, int(w * k)), max(1, int(h * k))), interpolation=cv2.INTER_AREA)
    cov = np.zeros((16 * S, 16 * S), np.float32)
    ox, oy = (15 * S - g.shape[1]) // 2, (15 * S - g.shape[0]) // 2
    cov[oy:oy + g.shape[0], ox:ox + g.shape[1]] = g
    return letter_indices(cov)


def draw_word(face, text, cell, inner, style, bands):
    _, _, cw, ch = cell
    if style[0] == "letters":
        bw, bh, bx, by = cw - 2, ch - 2, 0, 0
    else:
        bx, by, bw, bh = inner if inner else (2, 2, cw - 4, ch - 4)
    big = face.coverage(text)
    h, w = big.shape
    k = min(bw * S / w, bh * S / h)
    g = cv2.resize(big, (int(w * k), int(h * k)), interpolation=cv2.INTER_AREA)
    cov = np.zeros((ch * S, cw * S), np.float32)
    ox, oy = bx * S + (bw * S - g.shape[1]) // 2, by * S + (bh * S - g.shape[0]) // 2
    cov[oy:oy + g.shape[0], ox:ox + g.shape[1]] = g
    if style[0] == "letters":
        return letter_indices(cov)
    _, rim, kernel = style
    fill = cov > 0.5
    ring = cv2.dilate(fill.astype(np.uint8), cv2.getStructuringElement(cv2.MORPH_ELLIPSE, (kernel, kernel))) > 0
    out = np.zeros(cov.shape, np.uint8)
    out[ring] = rim
    rows = sorted(bands)
    for y in range(ch * S):
        band = bands[min(rows, key=lambda r: abs(r - y // S))]
        out[y][fill[y]] = band
    return out


def main():
    exe, font, out = Path(sys.argv[1]), sys.argv[2], Path(sys.argv[3])
    symbols = Face(sys.argv[4]) if len(sys.argv) > 4 else None  # NotoSansJP-Symbols.ttf: the icons' suits and marks
    data = exe.read_bytes()
    table = data[TABLE - EXE_BASE:TABLE - EXE_BASE + 0xC0 * 4]
    face = Face(font)
    page = np.zeros((224 * S, 256 * S), np.uint8)
    cells = []
    for code in range(1, 0xC0):
        if 0x60 <= code <= 0x80:
            continue  # the patch's icons
        text = letter_text(code)
        u, v, adv, w = table[code * 4:code * 4 + 4]
        if text is None or w == 0:
            continue
        page[v * S:(v + 16) * S, u * S:(u + w) * S] = draw_letter(face, text, adv, w)
        cells.append((v, u, u + w))
    runs = []
    for v, u0, u1 in sorted(set(cells)):
        if runs and runs[-1][0] == v and u0 <= runs[-1][2]:
            runs[-1][2] = max(runs[-1][2], u1)
        else:
            runs.append([v, u0, u1])
    # One texel more right and down: a 3D label's quad (0x80039E80) spans u..u+width and v..v+16 inclusive.
    pieces = [(f"letters_{v}_{u0}", (u0, v, u1 - u0 + 1, 17)) for v, u0, u1 in runs]
    for name, text, rect, cell, inner, style, bands in WORDS:
        u, v, w, h = cell
        page[v * S:(v + h) * S, u * S:(u + w) * S] = draw_word(face, text, cell, inner, style, bands)
        pieces.append((f"word_{name}", rect))
    for code, degrees in ARROWS.items():
        u, v = icon_cell(code)
        page[v * S:(v + 16) * S, u * S:(u + 16) * S] = draw_arrow(degrees)
    if symbols is not None:
        for code, text in SYMBOLS.items():
            u, v = icon_cell(code)
            page[v * S:(v + 16) * S, u * S:(u + 16) * S] = draw_symbol(symbols, text)
        pieces += [("icons_arrows_suits", (64, ICON_ROW, 192, 16)), ("icons_marks", (0, ICON_ROW + 16, 48, 16))]
    else:
        pieces.append(("icons_arrows", (64, ICON_ROW, 128, 16)))
    out.mkdir(parents=True, exist_ok=True)
    entries = []
    for name, (u, v, w, h) in pieces:
        piece = page[v * S:(v + h) * S, u * S:(u + w) * S]
        Image.fromarray(np.dstack([piece, piece, piece, np.full_like(piece, 255)])).save(out / f"{name}.png")
        entries.append({"upload": UPLOAD, "bits": 4, "scale": S, "indexed": True, "x": u, "y": v, "file": f"{name}.png"})
    (out / "pack.json").write_text(json.dumps({"textures": entries}, indent=1) + "\n")
    print(f"{len(cells)} letters in {len(runs)} runs, {len(WORDS)} words -> {out}")


if __name__ == "__main__":
    main()
