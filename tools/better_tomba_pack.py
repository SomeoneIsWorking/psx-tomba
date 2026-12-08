#!/usr/bin/env python3
"""Make the "better Tomba" visual pack (psxport plan 0204) from the player's own Tomba! 2, in two steps.

    PSXPORT_DEBUG_SERVER=<port> build/player/bin/tomba2_port      # Tomba in a field, any moment
    uv run --frozen python tools/better_tomba_pack.py export --port <port>
    BLENDER=<blender 5.1> REALESRGAN=<realesrgan-ncnn-vulkan> uv run --frozen python tools/better_tomba_pack.py build

`export` talks to the running port's debug channel while Tomba is drawn: his 17 parts (`model export`), his texture
page as palette indices (`tex export ... indexed`) and VRAM (`vramraw`) go to `<data>/tomba2/mods/better-tomba/source/`,
with the slots that name them; a later export adds any block an earlier one did not see. His open hands and his
mouth-open head are blocks of their own, drawn only at moments: export again while they are drawn (`model list` on the
debug channel shows the blocks drawn now).

`build` makes the pack beside it from that export:

- the detailed parts, built in Blender by tools/better_tomba_detail.py in each part's own frame (parts it leaves alone
  draw as the game's);
- his page at 4x as palette indices: the page in each UV island's CLUT colours, upscaled by Real-ESRGAN
  (realesrgan-ncnn-vulkan, anime model, its models beside it), each pixel then the index of its island's CLUT nearest
  its colour among those its texel and neighbours use, so every CLUT keeps working.

`<data>` is the OS's user data (`~/.config` on Linux) unless `--user-data` names another. Nothing game-derived is kept
anywhere but there. The Visual Packs setting (Mods tab) loads it.
"""

from __future__ import annotations

import argparse
import json
import math
import os
import struct
import subprocess
import sys
import urllib.request
from pathlib import Path

import numpy as np

PACK = "better-tomba"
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
            x0, x1 = math.floor(min(xs)), math.ceil(max(xs))
            y0, y1 = math.floor(min(ys)), math.ceil(max(ys))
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


def upscale(index: np.ndarray, owner: np.ndarray, vram: np.ndarray, upscaler: str, work: Path) -> np.ndarray:
    """His page at SCALE x as palette indices: the page in its islands' colours, upscaled by Real-ESRGAN, each pixel
    then the index of its island's CLUT nearest its colour among those its texel and their neighbours use (so the upscale
    sharpens edges but brings in no colour the art did not have there), transparent where the texel under it is."""
    from PIL import Image

    covered = owner[owner >= 0]
    fallback = int(np.bincount(covered).argmax()) if covered.size else 0
    clut = np.where(owner >= 0, owner, fallback)
    palettes = {int(c): clut_colours(vram, int(c)) for c in np.unique(clut)}
    colour = np.zeros((PAGE, PAGE, 3), dtype=np.float32)
    for c, palette in palettes.items():
        mask = clut == c
        colour[mask] = palette[index[mask]]
    work.mkdir(parents=True, exist_ok=True)
    Image.fromarray(colour.astype(np.uint8), "RGB").save(work / "page-rgb.png")
    models = Path(upscaler).resolve().parent / "models"
    subprocess.run([upscaler, "-i", str(work / "page-rgb.png"), "-o", str(work / "page-big.png"), "-s", str(SCALE),
                    "-n", "realesrgan-x4plus-anime", "-m", str(models)], check=True, capture_output=True)
    big = np.asarray(Image.open(work / "page-big.png").convert("RGB")).astype(np.float32)
    size = PAGE * SCALE
    ys, xs = np.mgrid[0:size, 0:size]
    under = (ys // SCALE, xs // SCALE)
    island = clut[under]
    keep = index[under] != 0
    nearby = np.zeros((PAGE, PAGE, 16), dtype=bool)
    padded = np.pad(index, 1, mode="edge")
    rows, cols = np.mgrid[0:PAGE, 0:PAGE]
    for dy in (0, 1, 2):
        for dx in (0, 1, 2):
            nearby[rows, cols, padded[dy:dy + PAGE, dx:dx + PAGE]] = True
    allowed = nearby[under][..., 1:]
    out = np.zeros((size, size), dtype=np.uint8)
    for c, palette in palettes.items():
        mask = (island == c) & keep
        if not mask.any():
            continue
        distance = ((big[mask][:, None, :] - palette[None, 1:, :]) ** 2).sum(-1)  # index 0 is transparent
        distance[~allowed[mask]] = np.inf
        out[mask] = (distance.argmin(1) + 1).astype(np.uint8)
    return out


# ---------------------------------------------------------------------------------------------- main

def user_data() -> Path:
    """The title's user data as the port finds it (lucent::platform::user_data_directory)."""
    if sys.platform == "win32":
        return Path(os.environ["APPDATA"]) / "tomba2"
    if sys.platform == "darwin":
        return Path.home() / "Library" / "Application Support" / "tomba2"
    return Path(os.environ.get("XDG_CONFIG_HOME") or Path.home() / ".config") / "tomba2"


def export(port: int, source: Path) -> None:
    """His parts as drawn now, page (indexed) and VRAM from the running port into `source`. Each block joins the slots
    earlier exports found, so exports at several moments gather every block he draws."""
    source.mkdir(parents=True, exist_ok=True)
    listed = source / "slots.json"
    slots = json.loads(listed.read_text())["slots"] if listed.exists() else []
    known = {(slot["slot"], slot["source"]) for slot in slots}
    for line in command(port, "model list").splitlines()[1:]:
        name, hash_, *_ = line.split()
        if (name, hash_) in known:
            continue
        exported = source / f"{name.replace('/', '_')}-{hash_}.glb"
        print(command(port, f"model export {name} {exported}"))
        slots.append({"slot": name, "source": hash_, "file": exported.name})
    if not slots:
        sys.exit("no model slots: is Tomba drawn in a field?")
    tpage = read_glb(source / slots[0]["file"])[2]["records"][0][3] >> 16
    page_x, page_y = (tpage & 0xF) * 64, ((tpage >> 4) & 1) * 256
    upload = None
    for line in command(port, "tex list").splitlines()[1:]:
        fields = line.replace("(", " ").replace(",", " ").split()
        if int(fields[1]) == page_x and int(fields[2]) == page_y:
            upload = fields[0]
            break
    if upload is None:
        sys.exit(f"no live upload starts at his page ({page_x}, {page_y})")
    print(command(port, f"tex export {upload} 4 {source / 'page.png'} indexed"))
    print(command(port, f"vramraw {source / 'vram.bin'}"))
    (source / "slots.json").write_text(json.dumps({"upload": upload, "slots": slots}, indent=1) + "\n")


def build(source: Path, pack: Path, blender: str, upscaler: str) -> None:
    """The pack from an export: Blender's detailed parts (tools/better_tomba_detail.py) and the 4x indexed page."""
    from PIL import Image

    exported = json.loads((source / "slots.json").read_text())
    (pack / "models").mkdir(parents=True, exist_ok=True)
    for old in (pack / "models").rglob("*.glb"):  # a part this build leaves alone must not keep an earlier mesh
        old.unlink()
    detail = Path(__file__).with_name("better_tomba_detail.py")
    subprocess.run([blender, "-b", "--factory-startup", "--python", str(detail), "--", str(source), str(pack / "models")],
                   check=True)
    parts, models = [], []
    for slot in exported["slots"]:
        parts.append(read_glb(source / slot["file"]))
        file = f"models/{slot['slot']}-{slot['source']}.glb"
        if (pack / file).exists():  # parts the detail script leaves alone draw as the game's
            models.append({"slot": slot["slot"], "source": slot["source"], "file": file})
    index = np.asarray(Image.open(source / "page.png").convert("RGBA"))[..., 0].astype(np.int64)
    vram = np.frombuffer((source / "vram.bin").read_bytes(), dtype="<u2").reshape(512, 1024)
    art = upscale(index, islands(parts), vram, upscaler, source)
    upload = exported["upload"]
    texture = f"textures/{upload}-4-indexed.png"
    (pack / "textures").mkdir(parents=True, exist_ok=True)
    rgba = np.stack([art, art, art, np.full_like(art, 255)], axis=-1)
    Image.fromarray(rgba, "RGBA").save(pack / texture)
    manifest = {"textures": [{"upload": upload, "bits": 4, "scale": SCALE, "indexed": True, "file": texture}],
                "models": models}
    (pack / "pack.json").write_text(json.dumps(manifest, indent=1) + "\n")
    print(f"wrote {pack}")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--user-data", type=Path, default=None, help="the title's user data (default: the OS's)")
    steps = parser.add_subparsers(dest="step", required=True)
    step = steps.add_parser("export", help="read his parts, page and VRAM from a running port")
    step.add_argument("--port", type=int, required=True, help="the running port's PSXPORT_DEBUG_SERVER")
    step = steps.add_parser("build", help="make the pack from an export")
    step.add_argument("--blender", default=os.environ.get("BLENDER", "blender"), help="Blender 5.1 (default: $BLENDER)")
    step.add_argument("--upscaler", default=os.environ.get("REALESRGAN", "realesrgan-ncnn-vulkan"),
                      help="realesrgan-ncnn-vulkan, its models beside it (default: $REALESRGAN)")
    args = parser.parse_args()
    pack = (args.user_data or user_data()) / "mods" / PACK
    source = pack / "source"
    if args.step == "export":
        export(args.port, source)
    else:
        build(source, pack, args.blender, args.upscaler)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
