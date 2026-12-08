"""Tomba's detailed parts for the better Tomba pack (psxport plan 0204), built in Blender.

    blender -b --factory-startup --python tools/better_tomba_detail.py -- <export dir> <models dir>

Reads the blocks `better_tomba_pack.py export` gathered (their glTF and records, and his indexed page) and writes each
block's new mesh to <models dir>/tomba/partNN-<hash>.glb, in the part's own frame and about its own pivot, so the game's
skeleton moves it as it moved the original. Parts are recognised by render command (tomba2-decomp
docs/notes/tomba-model.md): torso 0, head 1, arms 2-3-4 and 5-6-7 (upper arm, forearm, hand), pelvis 8, legs 9-10-11
and 12-13-14 (thigh, shin, foot), hair tail 15-16.

Every part keeps the game's own triangles, silhouette, proportions, art and corner colours; only small details go on
top. The head keeps its faces and each hair spike's tip is drawn out a little, so it ends sharper; rounding the hair
opened a crack along the crest where it turns edge-on. A shin is rounded (each face cut at its edges' middles, bowed a
little along the surface, so the art stays on the face it was painted for) and carries a knee ball about its pivot, so
the joint stays closed through its swing. The other parts are the game's: rounding them sorted their pieces apart in
his ordering table and opened cracks along them, knuckle bumps on the fist read as torn, and toes stood off the feet
as lumps and frayed tips.

The knee balls are flat, the colour of the nearest face's most used palette entry. Their
corner colours carry a soft key light and ambient occlusion baked by Cycles over the whole part, so they read in an
unlit emitter; the rounded faces keep the game's own corner colours.
"""

from __future__ import annotations

import json
import math
import sys
from collections import Counter
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
from better_tomba_pack import PAGE, read_glb, write_glb

FORWARD, DOWN, ACROSS = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))  # his frame: he faces +x, y is down
LIGHT = Vector((0.5, -1.0, 0.35)).normalized()  # above, in front and to one side
BOW = 0.5  # how far an edge bows toward its smooth curve: half, so the rounding stays inside his silhouette
CREASE = 0.5  # the cosine between two faces past which their shared edge is a crease
SPIKE_TIP = 1.25  # a head point this far out against the head's median radius is a hair spike's tip
SHARPER = 1.06  # how far a spike's tip is drawn out along itself
OCCLUSION_SAMPLES = 64
OCCLUDED = 0.25  # brightness left where the occlusion bake finds a point shut in


def barycentric(p: Vector, a: Vector, b: Vector, c: Vector) -> tuple[float, float, float]:
    """`p`'s weights over the triangle, `p` taken onto its plane."""
    v0, v1, v2 = b - a, c - a, p - a
    d00, d01, d11 = v0.dot(v0), v0.dot(v1), v1.dot(v1)
    d20, d21 = v2.dot(v0), v2.dot(v1)
    den = d00 * d11 - d01 * d01
    if abs(den) < 1e-9:
        return (1.0, 0.0, 0.0)
    v = (d11 * d20 - d01 * d21) / den
    w = (d00 * d21 - d01 * d20) / den
    return (1.0 - v - w, v, w)


class Source:
    """An original block: its faces, records and texels, and a BVH over them."""

    def __init__(self, path: Path, page: np.ndarray):
        self.vertices, self.indices, self.extras = read_glb(path)
        self.page = page
        self.points = [Vector(v["p"]) for v in self.vertices]
        self.faces = [tuple(self.indices[i:i + 3]) for i in range(0, len(self.indices), 3)]
        self.tree = BVHTree.FromPolygons(self.points, self.faces, all_triangles=True, epsilon=0.0)
        self.unique = [Vector(p) for p in {tuple(v["p"]) for v in self.vertices}]
        self.centre = sum(self.unique, Vector()) / len(self.unique)
        self._texel: dict[int, tuple[float, float]] = {}

    def span(self, axis: Vector) -> tuple[float, float]:
        d = [p.dot(axis) for p in self.unique]
        return min(d), max(d)

    def nearest(self, p: Vector) -> int:
        return self.tree.find_nearest(p)[2]

    def corner(self, face: int, k: int) -> dict:
        return self.vertices[self.faces[face][k]]

    def uv(self, face: int, weights) -> tuple[float, float]:
        return tuple(sum(weights[k] * self.corner(face, k)["t"][axis] for k in range(3)) for axis in range(2))

    def clut(self, face: int) -> int:
        return self.extras["records"][self.corner(face, 0)["r"]][2] >> 16

    def index(self, uv: tuple[float, float]) -> int:
        return int(self.page[min(max(int(uv[1]), 0), PAGE - 1), min(max(int(uv[0]), 0), PAGE - 1)])

    def texel(self, face: int) -> tuple[float, float]:
        """The middle of a texel of the face's most used palette entry: its flat colour."""
        if face not in self._texel:
            t = [self.corner(face, k)["t"] for k in range(3)]
            seen: dict[int, list[tuple[float, float]]] = {}
            for y in range(math.floor(min(c[1] for c in t)), math.ceil(max(c[1] for c in t)) + 1):
                for x in range(math.floor(min(c[0] for c in t)), math.ceil(max(c[0] for c in t)) + 1):
                    w = barycentric(Vector((x + 0.5, y + 0.5, 0)), *(Vector((*c, 0)) for c in t))
                    if min(w) >= -1e-6 and (i := self.index((x + 0.5, y + 0.5))) != 0:
                        seen.setdefault(i, []).append((x + 0.5, y + 0.5))
            if seen:
                self._texel[face] = seen[Counter({i: len(v) for i, v in seen.items()}).most_common(1)[0][0]][0]
            else:
                self._texel[face] = self.uv(face, (1 / 3, 1 / 3, 1 / 3))
        return self._texel[face]




class Mesh:
    """Triangles under construction, each with how it takes its texture: ("flat", a point on the original) or
    ("retail", the original's corner records, texels and colours)."""

    def __init__(self):
        self.points: list[Vector] = []
        self.faces: list[tuple[int, int, int]] = []
        self.modes: list[tuple] = []
        self.inside: list[Vector | None] = []  # a point inside each face's piece, where its piece is not convex
        self.mode: tuple = ("flat", Vector())

    def add(self, p: Vector) -> int:
        self.points.append(Vector(p))
        return len(self.points) - 1

    def tri(self, a: int, b: int, c: int, inside: Vector | None = None) -> None:
        self.faces.append((a, b, c))
        self.modes.append(self.mode)
        self.inside.append(inside)

    def quad(self, a: int, b: int, c: int, d: int, inside: Vector | None = None) -> None:
        self.tri(a, b, c, inside)
        self.tri(a, c, d, inside)


def frame(axis: Vector, hint: Vector | None = None) -> tuple[Vector, Vector]:
    """Two unit vectors across `axis`, the first as near `hint` as it can be."""
    hint = hint or (ACROSS if abs(axis.z) < 0.9 else FORWARD)
    u = (hint - axis * hint.dot(axis)).normalized()
    return u, axis.cross(u).normalized()


def ellipsoid(mesh: Mesh, centre: Vector, axes: tuple[Vector, Vector, Vector], radii: tuple[float, float, float],
              rings: int, ring: int) -> list[int]:
    """A closed ellipsoid: `axes` unit vectors, `radii` along each; returns its points."""
    a0, a1, a2 = axes
    first = len(mesh.points)
    top = mesh.add(centre + a0 * radii[0])
    bands = []
    for s in range(1, rings):
        t = math.pi * s / rings
        bands.append([mesh.add(centre + a0 * (radii[0] * math.cos(t)) +
                               a1 * (radii[1] * math.sin(t) * math.cos(2 * math.pi * k / ring)) +
                               a2 * (radii[2] * math.sin(t) * math.sin(2 * math.pi * k / ring)))
                      for k in range(ring)])
    bottom = mesh.add(centre - a0 * radii[0])
    for k in range(ring):
        mesh.tri(top, bands[0][k], bands[0][(k + 1) % ring], centre)
        mesh.tri(bottom, bands[-1][(k + 1) % ring], bands[-1][k], centre)
    for s in range(len(bands) - 1):
        for k in range(ring):
            mesh.quad(bands[s][k], bands[s + 1][k], bands[s + 1][(k + 1) % ring], bands[s][(k + 1) % ring], centre)
    return list(range(first, len(mesh.points)))


def orient(mesh: Mesh) -> None:
    """Winds every new face so its edge cross points into the piece it belongs to (the original's convention): toward
    the point inside it the face was made with, else its piece's centroid (a piece is a connected run of faces)."""
    parent = list(range(len(mesh.points)))

    def find(x):
        while parent[x] != x:
            parent[x] = parent[parent[x]]
            x = parent[x]
        return x

    for f in mesh.faces:
        for k in (1, 2):
            ra, rb = find(f[0]), find(f[k])
            if ra != rb:
                parent[ra] = rb
    members: dict[int, list[int]] = {}
    for i in range(len(mesh.points)):
        members.setdefault(find(i), []).append(i)
    centre = {g: sum((mesh.points[i] for i in m), Vector()) / len(m) for g, m in members.items()}
    for n, ((a, b, c), mode, inside) in enumerate(zip(mesh.faces, mesh.modes, mesh.inside)):
        if mode[0] == "retail":
            continue
        pa, pb, pc = mesh.points[a], mesh.points[b], mesh.points[c]
        inward = (pb - pa).cross(pc - pa).dot((pa + pb + pc) / 3.0 - (inside if inside is not None else centre[find(a)])) < 0.0
        if not inward:
            mesh.faces[n] = (a, c, b)


def occlusion(mesh: Mesh, reach: float) -> list[float]:
    """Each point's ambient occlusion (1 open, 0 shut in), baked by Cycles over the whole part, so where a knee ball
    meets the shin falls into shadow."""
    scene = bpy.context.scene
    data = bpy.data.meshes.new("occlusion")
    data.from_pydata([tuple(p) for p in mesh.points], [], [(a, c, b) for a, b, c in mesh.faces])  # normals out
    data.update()
    data.materials.append(bpy.data.materials.new("occlusion"))
    baked = data.color_attributes.new("occlusion", "FLOAT_COLOR", "POINT")
    data.color_attributes.active_color = baked
    piece = bpy.data.objects.new("occlusion", data)
    scene.collection.objects.link(piece)
    scene.world = scene.world or bpy.data.worlds.new("world")
    scene.world.light_settings.distance = reach
    scene.render.engine = "CYCLES"
    scene.cycles.device = "CPU"
    scene.cycles.samples = OCCLUSION_SAMPLES
    for other in scene.objects:
        other.select_set(other is piece)
    bpy.context.view_layer.objects.active = piece
    bpy.ops.object.bake(type="AO", target="VERTEX_COLORS")
    values = [d.color[0] for d in baked.data]
    bpy.data.objects.remove(piece)
    bpy.data.meshes.remove(data)
    return values


def brightness(mesh: Mesh, source: Source) -> list[float]:
    """Each point's brightness, 128 = the art as drawn: a soft key light on its smoothed normal, darkened by its baked
    occlusion, scaled to the original's mean."""
    normals = [Vector() for _ in mesh.points]
    for a, b, c in mesh.faces:
        n = -(mesh.points[b] - mesh.points[a]).cross(mesh.points[c] - mesh.points[a])
        for i in (a, b, c):
            normals[i] += n
    reach = max(max(abs(x) for p in source.unique for x in (p - source.centre)) * 0.35, 4.0)
    shut = occlusion(mesh, reach)
    light = []
    for n, open_ in zip(normals, shut):
        n = n.normalized() if n.length > 0 else -DOWN
        light.append((0.7 + 0.4 * max(n.dot(-LIGHT), 0.0)) * (OCCLUDED + (1.0 - OCCLUDED) * open_))
    original = sum(sum(v["c"]) / 3.0 for v in source.vertices) / len(source.vertices)
    seen = [x for x, open_ in zip(light, shut) if open_ > 0.3] or light  # points buried in the part don't count
    scale = original / (sum(seen) / len(seen))
    return [min(x * scale, 255.0) for x in light]


def textured(mesh: Mesh, source: Source) -> tuple[list[dict], list[int]]:
    """Every triangle's record, texels and colours (see the module note)."""
    bright = brightness(mesh, source)
    vertices, indices = [], []
    for (a, b, c), mode in zip(mesh.faces, mesh.modes):
        if mode[0] == "retail":
            for i, v in zip((a, b, c), mode[1]):
                indices.append(len(vertices))
                vertices.append({**v, "p": tuple(float(round(x)) for x in mesh.points[i])})
            continue
        corners = [mesh.points[a], mesh.points[b], mesh.points[c]]
        face = source.nearest(mode[1])  # flat: the colour of the original nearest it
        uvs = [source.texel(face)] * 3
        record = source.corner(face, 0)["r"]
        for p, i, t in zip(corners, (a, b, c), uvs):
            grey = round(bright[i])
            indices.append(len(vertices))
            vertices.append({"p": tuple(float(round(x)) for x in p), "t": t, "c": (grey, grey, grey), "r": record})
    return vertices, indices


# ---------------------------------------------------------------------------------------------- body parts

def joint(mesh: Mesh, source: Source, axis: Vector) -> None:
    """A knee: a ball about the shin's pivot (its frame's origin), a little narrower than the part's near
    end, so the joint stays closed however far it bends."""
    lo, hi = source.span(axis)
    near = lo if abs(lo) < abs(hi) else hi
    end = [p for p in source.unique if abs(p.dot(axis) - near) < (hi - lo) * 0.3]
    r = sum((p - axis * p.dot(axis) - (source.centre - axis * source.centre.dot(axis))).length for p in end) / len(end)
    mesh.mode = ("flat", source.tree.find_nearest(Vector())[0])
    ellipsoid(mesh, Vector(), (axis, *frame(axis)), (r * 0.85,) * 3, rings=4, ring=6)


def rounded(mesh: Mesh, source: Source, points: list[Vector] | None = None, bend: bool = True) -> None:
    """The original's own faces, each cut at its edges' middles, bowed out along the surface (a PN triangle's edge
    curve from the corners' smoothed normals), so the shape rounds while every texel stays on the face it was painted
    for; `points` moves its corners first, and without `bend` the faces stay whole. Only an edge two faces share is
    cut: an open edge or one with a corner of another face on it stays whole, as a middle there (on the console's
    whole-unit grid) would part from it."""
    points = points or source.points
    key = [tuple(round(x, 3) for x in p) for p in source.points]
    normal: dict[tuple, Vector] = {}
    for a, b, c in source.faces:
        n = -(points[b] - points[a]).cross(points[c] - points[a])
        for i in (a, b, c):
            normal[key[i]] = normal.get(key[i], Vector()) + n
    normal = {k: n.normalized() if n.length > 0 else -DOWN for k, n in normal.items()}
    bent = [bend] * len(source.faces)
    shared = Counter(frozenset((key[i], key[j])) for n, f in enumerate(source.faces) if bent[n]
                     for i, j in zip(f, f[1:] + f[:1]))
    # a crease sharper than CREASE stays straight: a bowed ridge opens where it turns edge-on
    sides: dict[frozenset, list[Vector]] = {}
    for n, (a, b, c) in enumerate(source.faces):
        if bent[n]:
            facing = (points[b] - points[a]).cross(points[c] - points[a])
            for i, j in ((a, b), (b, c), (c, a)):
                sides.setdefault(frozenset((key[i], key[j])), []).append(facing.normalized() if facing.length else facing)
    creased = {e for e, f in sides.items() if len(f) == 2 and f[0].dot(f[1]) < CREASE}

    corners = {k: points[i] for i, k in enumerate(key)}

    def crossed(a: tuple, b: tuple) -> bool:
        """A corner of some face lies on the edge between a and b."""
        pa, pb = corners[a], corners[b]
        run = pb - pa
        for k, p in corners.items():
            if k not in (a, b):
                t = (p - pa).dot(run) / run.length_squared
                if 0.0 < t < 1.0 and (pa + run * t - p).length < 0.5:
                    return True
        return False

    whole = creased | {e for e, n in shared.items() if n == 2 and crossed(*e)}

    def split(i: int, j: int) -> bool:
        edge = frozenset((key[i], key[j]))
        return shared[edge] == 2 and edge not in whole

    def emit(*corners: tuple[int, dict, bool]) -> None:
        mesh.mode = ("retail", tuple(c[1] for c in corners))
        mesh.tri(*(c[0] for c in corners))

    def bowed(i: int, j: int) -> Vector:
        a, b = points[i], points[j]
        na, nb = normal[key[i]], normal[key[j]]
        b1 = (2 * a + b - na * (b - a).dot(na)) / 3.0
        b2 = (2 * b + a - nb * (a - b).dot(nb)) / 3.0
        return (a + b) / 2.0 + ((a + 3 * b1 + 3 * b2 + b) / 8.0 - (a + b) / 2.0) * BOW

    def blend(x: dict, y: dict) -> dict:
        return {"t": tuple((u + v) / 2.0 for u, v in zip(x["t"], y["t"])),
                "c": tuple(round((u + v) / 2.0) for u, v in zip(x["c"], y["c"])), "r": x["r"]}

    for f, face in enumerate(source.faces):
        corner = [source.corner(f, k) for k in range(3)]
        # the face's outline in its own winding: each corner, then its edge's middle where that edge is split
        loop: list[tuple[int, dict, bool]] = []
        for k in range(3):
            i, j = face[k], face[(k + 1) % 3]
            loop.append((mesh.add(points[i]), corner[k], False))
            if bent[f] and split(i, j):
                loop.append((mesh.add(bowed(i, j)), blend(corner[k], corner[(k + 1) % 3]), True))
        # a corner between two split edges is cut off; what is left is fanned from a middle
        n = 0
        while n < len(loop) and len(loop) > 3:
            before, here, after = loop[n - 1], loop[n], loop[(n + 1) % len(loop)]
            if not here[2] and before[2] and after[2]:
                emit(before, here, after)
                loop.pop(n)
            else:
                n += 1
        start = next((k for k, v in enumerate(loop) if v[2]), 0)
        loop = loop[start:] + loop[:start]
        for k in range(1, len(loop) - 1):
            emit(loop[0], loop[k], loop[k + 1])


def head(source: Source) -> Mesh:
    """The head as the game shapes it, each hair spike's tip drawn out a little so it ends sharper."""
    mesh = Mesh()
    centre = source.centre
    radius = sorted((p - centre).length for p in source.unique)[len(source.unique) // 2]
    tips = [centre + (p - centre) * SHARPER if (p - centre).length > radius * SPIKE_TIP else p for p in source.points]
    rounded(mesh, source, tips, bend=False)
    return mesh


def build(part: int, source: Source) -> Mesh | None:
    if part == 1:
        return head(source)
    if part in (10, 13):  # a shin closes the knee above it
        mesh = Mesh()
        rounded(mesh, source)
        joint(mesh, source, DOWN)
        return mesh
    return None


def page_indices(path: Path) -> np.ndarray:
    image = bpy.data.images.load(str(path))
    image.colorspace_settings.name = "Non-Color"
    w, h = image.size
    pixels = np.array(image.pixels[:], dtype=np.float32).reshape(h, w, 4)[::-1]
    return np.rint(pixels[..., 0] * 255).astype(np.int64)


def main() -> int:
    argv = sys.argv[sys.argv.index("--") + 1:]
    source_dir, out_dir = Path(argv[0]), Path(argv[1])
    exported = json.loads((source_dir / "slots.json").read_text())
    page = page_indices(source_dir / "page.png")
    for slot in exported["slots"]:
        part = int(slot["slot"].rsplit("part", 1)[1])
        source = Source(source_dir / slot["file"], page)
        mesh = build(part, source)
        if mesh is None:
            continue
        orient(mesh)
        vertices, indices = textured(mesh, source)
        write_glb(out_dir / f"{slot['slot']}-{slot['source']}.glb", vertices, indices)
        print(f"{slot['slot']}: {len(source.faces)} -> {len(indices) // 3} triangles")
    return 0


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    raise SystemExit(main())
