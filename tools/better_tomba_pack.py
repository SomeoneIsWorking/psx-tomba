#!/usr/bin/env python3
"""Make the "better Tomba" visual pack (psxport plan 0204) from the player's own running Tomba! 2.

Talks to a running tomba2_port's debug channel (PSXPORT_DEBUG_SERVER=<port>) while Tomba is drawn in a field:
exports his 17 parts (`model export`), his texture page as palette indices (`tex export ... indexed`) and VRAM
(`vramraw`), then writes into the player's user data (`<data>/tomba2/mods/better-tomba/`):

- each part's mesh as PN triangles, level 3: nine triangles a triangle, its curved patch from normals welded per part,
  edges past the crease angle, open edges and quad diagonals of a folded quad kept straight, so every part's rim is
  the game's own and no joint opens; texels and colours barycentric in each source face;
- his page at 4x as palette indices, each texel's index picked among the source texels around it (in its own UV
  island, by colour under that island's CLUT) by a smooth upscale, so no colour is invented and every CLUT keeps
  working.

Nothing game-derived is kept anywhere else. The Visual Packs setting (Mods tab) loads it.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import struct
import sys
import urllib.request
from pathlib import Path

import numpy as np
from PIL import Image

PACK = "better-tomba"
LEVEL = 3          # each edge cut in three: nine triangles a triangle
CREASE_DEG = 70.0  # faces meeting sharper than this keep their shared edge straight (an art parameter, not RE)
SCALE = 4          # art pixels a texel
PAGE = 256         # texels across his 4-bit page


def command(port: int, text: str) -> str:
    request = urllib.request.Request(f"http://127.0.0.1:{port}/command", data=text.encode())
    with urllib.request.urlopen(request, timeout=600) as reply:
        return reply.read().decode().strip()


# ---------------------------------------------------------------------------------------------- glTF binary

def read_glb(path: Path) -> tuple[list[dict], list[int], dict]:
    data = path.read_bytes()
    json_len = struct.unpack_from("<I", data, 12)[0]
    doc = json.loads(data[20:20 + json_len])
    bin_at = 20 + json_len + 8
    attributes = doc["meshes"][0]["primitives"][0]["attributes"]

    def accessor(index: int, fmt: str, width: int) -> list:
        acc = doc["accessors"][index]
        view = doc["bufferViews"][acc["bufferView"]]
        stride = view.get("byteStride", struct.calcsize("<" + fmt * width))
        at = bin_at + view.get("byteOffset", 0) + acc.get("byteOffset", 0)
        return [struct.unpack_from("<" + fmt * width, data, at + i * stride) for i in range(acc["count"])]

    positions = accessor(attributes["POSITION"], "f", 3)
    texels = accessor(attributes["TEXCOORD_0"], "f", 2)
    colours = accessor(attributes["COLOR_0"], "B", 4)
    records = accessor(attributes["_RECORD"], "H", 1)
    indices = [i[0] for i in accessor(doc["meshes"][0]["primitives"][0]["indices"], "I", 1)]
    vertices = [{"p": positions[i], "t": (texels[i][0] * PAGE, texels[i][1] * PAGE), "c": colours[i][:3],
                 "r": records[i][0]} for i in range(len(positions))]
    return vertices, indices, doc["meshes"][0].get("extras", {})


def write_glb(path: Path, vertices: list[dict], indices: list[int]) -> None:
    n = len(vertices)
    pos = b"".join(struct.pack("<3f", *v["p"]) for v in vertices)
    tex = b"".join(struct.pack("<2f", v["t"][0] / PAGE, v["t"][1] / PAGE) for v in vertices)
    col = b"".join(struct.pack("<4B", *v["c"], 255) for v in vertices)
    rec = b"".join(struct.pack("<H", v["r"]) for v in vertices)
    rec += b"\0" * (-len(rec) % 4)
    idx = b"".join(struct.pack("<I", i) for i in indices)
    blob = pos + tex + col + rec + idx
    offsets = [0, len(pos), len(pos) + len(tex), len(pos) + len(tex) + len(col), len(pos) + len(tex) + len(col) + len(rec)]
    lows = [min(v["p"][a] for v in vertices) for a in range(3)]
    highs = [max(v["p"][a] for v in vertices) for a in range(3)]
    doc = {
        "asset": {"version": "2.0", "generator": "better_tomba_pack.py"},
        "scene": 0, "scenes": [{"nodes": [0]}], "nodes": [{"mesh": 0}],
        "meshes": [{"primitives": [{"attributes": {"POSITION": 0, "TEXCOORD_0": 1, "COLOR_0": 2, "_RECORD": 3},
                                    "indices": 4, "mode": 4}]}],
        "buffers": [{"byteLength": len(blob)}],
        "bufferViews": [
            {"buffer": 0, "byteOffset": offsets[0], "byteLength": n * 12, "byteStride": 12, "target": 34962},
            {"buffer": 0, "byteOffset": offsets[1], "byteLength": n * 8, "byteStride": 8, "target": 34962},
            {"buffer": 0, "byteOffset": offsets[2], "byteLength": n * 4, "byteStride": 4, "target": 34962},
            {"buffer": 0, "byteOffset": offsets[3], "byteLength": n * 2, "target": 34962},
            {"buffer": 0, "byteOffset": offsets[4], "byteLength": len(idx), "target": 34963},
        ],
        "accessors": [
            {"bufferView": 0, "componentType": 5126, "count": n, "type": "VEC3", "min": lows, "max": highs},
            {"bufferView": 1, "componentType": 5126, "count": n, "type": "VEC2"},
            {"bufferView": 2, "componentType": 5121, "normalized": True, "count": n, "type": "VEC4"},
            {"bufferView": 3, "componentType": 5123, "count": n, "type": "SCALAR"},
            {"bufferView": 4, "componentType": 5125, "count": len(indices), "type": "SCALAR"},
        ],
    }
    text = json.dumps(doc, separators=(",", ":")).encode()
    text += b" " * (-len(text) % 4)
    out = struct.pack("<3I", 0x46546C67, 2, 12 + 8 + len(text) + 8 + len(blob))
    out += struct.pack("<2I", len(text), 0x4E4F534A) + text + struct.pack("<2I", len(blob), 0x004E4942) + blob
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(out)


# ---------------------------------------------------------------------------------------------- PN triangles

def sub(a, b):
    return (a[0] - b[0], a[1] - b[1], a[2] - b[2])


def add(a, b):
    return (a[0] + b[0], a[1] + b[1], a[2] + b[2])


def mul(a, s):
    return (a[0] * s, a[1] * s, a[2] * s)


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    length = math.sqrt(dot(a, a))
    return mul(a, 1.0 / length) if length > 0 else (0.0, 0.0, 0.0)


def pn_part(vertices: list[dict], indices: list[int]) -> tuple[list[dict], list[int]]:
    faces = [indices[i:i + 3] for i in range(0, len(indices), 3)]
    key = [tuple(vertices[i]["p"]) for i in range(len(vertices))]
    normal = []
    for f in faces:
        n = cross(sub(key[f[1]], key[f[0]]), sub(key[f[2]], key[f[0]]))
        normal.append(n)
    edges: dict[tuple, list[int]] = {}
    for fi, f in enumerate(faces):
        for k in range(3):
            a, b = key[f[k]], key[f[(k + 1) % 3]]
            edges.setdefault((min(a, b), max(a, b)), []).append(fi)
    cos_crease = math.cos(math.radians(CREASE_DEG))

    def smooth(edge) -> bool:
        around = edges[edge]
        if len(around) != 2:
            return False
        a, b = (unit(normal[around[0]]), unit(normal[around[1]]))
        return dot(a, b) >= cos_crease

    # A corner's normal: the faces around its point reachable through smooth edges, area-weighted.
    def corner_normal(fi: int, point) -> tuple:
        seen, todo, total = {fi}, [fi], (0.0, 0.0, 0.0)
        while todo:
            f = todo.pop()
            total = add(total, normal[f])
            for k in range(3):
                a, b = key[faces[f][k]], key[faces[f][(k + 1) % 3]]
                if point not in (a, b):
                    continue
                edge = (min(a, b), max(a, b))
                if not smooth(edge):
                    continue
                for g in edges[edge]:
                    if g not in seen:
                        seen.add(g)
                        todo.append(g)
        return unit(total)

    # Edge control points from (p, n) to q, straight on an edge that is not smooth.
    def control(p, n, q, straight):
        if straight:
            return mul(add(mul(p, 2.0), q), 1.0 / 3.0)
        w = dot(sub(q, p), n)
        return mul(sub(add(mul(p, 2.0), q), mul(n, w)), 1.0 / 3.0)

    edge_points: dict[tuple, list] = {}
    out_vertices: list[dict] = []
    out_indices: list[int] = []
    for fi, f in enumerate(faces):
        P = [key[i] for i in f]
        N = [corner_normal(fi, p) for p in P]
        straight = [not smooth((min(P[k], P[(k + 1) % 3]), max(P[k], P[(k + 1) % 3]))) for k in range(3)]
        b = {}
        b[(3, 0, 0)], b[(0, 3, 0)], b[(0, 0, 3)] = P
        b[(2, 1, 0)] = control(P[0], N[0], P[1], straight[0])
        b[(1, 2, 0)] = control(P[1], N[1], P[0], straight[0])
        b[(0, 2, 1)] = control(P[1], N[1], P[2], straight[1])
        b[(0, 1, 2)] = control(P[2], N[2], P[1], straight[1])
        b[(1, 0, 2)] = control(P[2], N[2], P[0], straight[2])
        b[(2, 0, 1)] = control(P[0], N[0], P[2], straight[2])
        e = mul(add(add(add(b[(2, 1, 0)], b[(1, 2, 0)]), add(b[(0, 2, 1)], b[(0, 1, 2)])),
                    add(b[(1, 0, 2)], b[(2, 0, 1)])), 1.0 / 6.0)
        v = mul(add(add(P[0], P[1]), P[2]), 1.0 / 3.0)
        b[(1, 1, 1)] = add(e, mul(sub(e, v), 0.5))

        def bezier(u, vv, w):
            total = (0.0, 0.0, 0.0)
            for (i, j, k), point in b.items():
                coeff = math.factorial(3) / (math.factorial(i) * math.factorial(j) * math.factorial(k))
                total = add(total, mul(point, coeff * (u ** i) * (vv ** j) * (w ** k)))
            return total

        # A point on an edge is computed once, from the edge's lower end, so both faces that share it place it alike.
        def point_at(i, j, k):
            weights = (i, j, k)
            if weights.count(0) == 1:
                a = (weights.index(0) + 1) % 3
                bb = (a + 1) % 3
                pa, pb, step = P[a], P[bb], weights[bb]
                if pa > pb:
                    pa, pb, step = pb, pa, LEVEL - step
                cached = edge_points.setdefault((pa, pb), {})
                if step not in cached:
                    cached[step] = tuple(float(round(c)) for c in bezier(*(w / LEVEL for w in weights)))
                return cached[step]
            return tuple(float(round(c)) for c in bezier(*(w / LEVEL for w in weights)))

        corner = [vertices[i] for i in f]
        grid = {}
        for j in range(LEVEL + 1):
            for k in range(LEVEL + 1 - j):
                i = LEVEL - j - k
                u, vv, w = i / LEVEL, j / LEVEL, k / LEVEL
                texel = tuple(u * corner[0]["t"][a] + vv * corner[1]["t"][a] + w * corner[2]["t"][a] for a in range(2))
                colour = tuple(int(round(u * corner[0]["c"][a] + vv * corner[1]["c"][a] + w * corner[2]["c"][a]))
                               for a in range(3))
                grid[(j, k)] = len(out_vertices)
                out_vertices.append({"p": point_at(i, j, k), "t": texel, "c": colour, "r": corner[0]["r"]})
        # Nine triangles wound as the face: j steps toward corner 1, k toward corner 2.
        for j in range(LEVEL):
            for k in range(LEVEL - j):
                out_indices += [grid[(j, k)], grid[(j + 1, k)], grid[(j, k + 1)]]
                if j + k <= LEVEL - 2:
                    out_indices += [grid[(j + 1, k)], grid[(j + 1, k + 1)], grid[(j, k + 1)]]
    return out_vertices, out_indices


# ---------------------------------------------------------------------------------------------- 4x indexed art

def clut_colours(vram: np.ndarray, clut: int) -> np.ndarray:
    x, y = (clut & 0x3F) * 16, (clut >> 6) & 0x1FF
    words = vram[y, x:x + 16].astype(np.uint32)
    rgb = np.stack([(words & 31), (words >> 5) & 31, (words >> 10) & 31], axis=1) * 255 // 31
    return rgb.astype(np.float32)


def islands(parts: list[tuple[list[dict], list[int], dict]]) -> np.ndarray:
    """Each texel's CLUT word from the faces covering it in UV, -1 where none does."""
    owner = np.full((PAGE, PAGE), -1, dtype=np.int64)
    for vertices, indices, extras in parts:
        records = extras["records"]
        for t in range(0, len(indices), 3):
            corners = [vertices[i] for i in indices[t:t + 3]]
            clut = records[corners[0]["r"]][2] >> 16
            xs = [c["t"][0] for c in corners]
            ys = [c["t"][1] for c in corners]
            x0, x1 = int(math.floor(min(xs))), int(math.ceil(max(xs)))
            y0, y1 = int(math.floor(min(ys))), int(math.ceil(max(ys)))
            (ax, ay), (bx, by), (cx, cy) = [c["t"] for c in corners]
            area = (bx - ax) * (cy - ay) - (cx - ax) * (by - ay)
            if area == 0:
                continue
            for y in range(max(y0, 0), min(y1 + 1, PAGE)):
                for x in range(max(x0, 0), min(x1 + 1, PAGE)):
                    px, py = x + 0.5, y + 0.5
                    w0 = ((bx - px) * (cy - py) - (cx - px) * (by - py)) / area
                    w1 = ((cx - px) * (ay - py) - (ax - px) * (cy - py)) / area
                    w2 = 1.0 - w0 - w1
                    if min(w0, w1, w2) >= -1e-6 and owner[y, x] < 0:
                        owner[y, x] = clut
    return owner


def upscale(index: np.ndarray, owner: np.ndarray, vram: np.ndarray) -> np.ndarray:
    covered = owner[owner >= 0]
    fallback = int(np.bincount(covered).argmax()) if covered.size else 0
    clut = np.where(owner >= 0, owner, fallback)
    palettes = {int(c): clut_colours(vram, int(c)) for c in np.unique(clut)}
    colour = np.zeros((PAGE, PAGE, 3), dtype=np.float32)
    for c, palette in palettes.items():
        mask = clut == c
        colour[mask] = palette[index[mask]]
    opaque = (index != 0).astype(np.float32) * 255.0
    big = PAGE * SCALE
    smooth = np.stack([np.asarray(Image.fromarray(colour[..., a]).resize((big, big), Image.BICUBIC)) for a in range(3)],
                      axis=-1)
    alpha = np.asarray(Image.fromarray(opaque).resize((big, big), Image.BICUBIC))
    out = np.zeros((big, big), dtype=np.uint8)
    ys, xs = np.mgrid[0:big, 0:big]
    sy, sx = ys // SCALE, xs // SCALE
    best = np.full((big, big), np.inf, dtype=np.float32)
    keep = alpha >= 127.5
    # Candidates: the source texel and its eight neighbours that share its island.
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            ny, nx = np.clip(sy + dy, 0, PAGE - 1), np.clip(sx + dx, 0, PAGE - 1)
            candidate = index[ny, nx]
            same = clut[ny, nx] == clut[sy, sx]
            usable = same & ((candidate != 0) == keep)
            if dy == 0 and dx == 0:
                usable = usable | ~np.isfinite(best)
            distance = np.sum((smooth - colour[ny, nx]) ** 2, axis=-1)
            if dy == 0 and dx == 0:
                distance = distance - 1e-3  # the texel's own index wins a tie
            better = usable & (distance < best)
            best = np.where(better, distance, best)
            out = np.where(better, candidate, out)
    return out.astype(np.uint8)


# ---------------------------------------------------------------------------------------------- main

def user_data() -> Path:
    """The title's user data as the port finds it (lucent::platform::user_data_directory)."""
    if sys.platform == "win32":
        return Path(os.environ["APPDATA"]) / "tomba2"
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "tomba2"
    return Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "tomba2"


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--port", type=int, required=True, help="the running port's PSXPORT_DEBUG_SERVER")
    parser.add_argument("--user-data", type=Path, default=None, help="the title's user data (default: the OS's)")
    args = parser.parse_args()
    pack = (args.user_data or user_data()) / "mods" / PACK
    raw = pack / "source"
    raw.mkdir(parents=True, exist_ok=True)

    slots = []
    for line in command(args.port, "model list").splitlines()[1:]:
        name, source, *_ = line.split()
        slots.append((name, source))
    if not slots:
        sys.exit("no model slots: is Tomba drawn in a field?")
    parts = []
    models = []
    for name, source in slots:
        exported = raw / (name.replace("/", "_") + ".glb")
        print(command(args.port, f"model export {name} {exported}"))
        vertices, indices, extras = read_glb(exported)
        parts.append((vertices, indices, extras))
        smooth_vertices, smooth_indices = pn_part(vertices, indices)
        file = f"models/{name}.glb"
        write_glb(pack / file, smooth_vertices, smooth_indices)
        models.append({"slot": name, "source": source, "file": file})
        print(f"{name}: {len(indices) // 3} -> {len(smooth_indices) // 3} triangles")

    tpage = parts[0][2]["records"][0][3] >> 16
    page_x, page_y = (tpage & 0xF) * 64, ((tpage >> 4) & 1) * 256
    upload = None
    for line in command(args.port, "tex list").splitlines()[1:]:
        fields = line.replace("(", " ").replace(",", " ").split()
        if int(fields[1]) == page_x and int(fields[2]) == page_y:
            upload = fields[0]
            break
    if upload is None:
        sys.exit(f"no live upload starts at his page ({page_x}, {page_y})")
    print(command(args.port, f"tex export {upload} 4 {raw / 'page.png'} indexed"))
    print(command(args.port, f"vramraw {raw / 'vram.bin'}"))
    index = np.asarray(Image.open(raw / "page.png").convert("RGBA"))[..., 0].astype(np.int64)
    vram = np.frombuffer((raw / "vram.bin").read_bytes(), dtype="<u2").reshape(512, 1024)
    art = upscale(index, islands(parts), vram)
    texture = f"textures/{upload}-4-indexed.png"
    (pack / "textures").mkdir(parents=True, exist_ok=True)
    rgba = np.stack([art, art, art, np.full_like(art, 255)], axis=-1)
    Image.fromarray(rgba, "RGBA").save(pack / texture)

    manifest = {"textures": [{"upload": upload, "bits": 4, "scale": SCALE, "indexed": True, "file": texture}],
                "models": models}
    (pack / "pack.json").write_text(json.dumps(manifest, indent=1) + "\n")
    for leftover in raw.iterdir():
        leftover.unlink()
    raw.rmdir()
    print(f"wrote {pack}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
