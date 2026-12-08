"""Tomba's detailed parts for the better Tomba pack (psxport plan 0204), built in Blender.

    blender -b --factory-startup --python tools/better_tomba_detail.py -- <export dir> <models dir>

Reads the blocks `better_tomba_pack.py export` gathered (their glTF and records, and his indexed page) and writes each
block's new mesh to <models dir>/tomba/partNN-<hash>.glb, in the part's own frame and about its own pivot, so the game's
skeleton moves it as it moved the original. Parts are recognised by render command (tomba2-decomp
docs/notes/tomba-model.md): torso 0, head 1, arms 2-3-4 and 5-6-7 (upper arm, forearm, hand), pelvis 8, legs 9-10-11
and 12-13-14 (thigh, shin, foot), hair tail 15-16.

Torso, head, pelvis, upper arms and legs keep the original's own faces, rounded (each cut in four, its edges bowed
along the surface), so their painted art (his face, shorts, toes) stays on the face it was drawn for. On that: a knee
is a ball about the shin's pivot, so the joint stays closed through its swing; the feet get five toes out of their
front edge; the head's own spikes are drawn in to a round cap under the thick spikes of LOCKS, with ears (EAR)
over the painted ones, found by their brown texels, and a small nose. Hands are a palm, four fingers and a thumb,
curled into a fist or, on the game's open-hand block, spread. Forearms keep the original, inside the wristband the
game draws around them. The hair tail cards become spikes.

New shapes are textured from the original: each triangle is projected back along its piece's own direction (out of
the head's centre, across a palm) and samples the face it lands on, its corners where they land when the texels
between them run on unbroken, else that face's own plane when it stays inside the face; anything else (a triangle
across a UV seam) takes the colour its middle lands on. Toes and joints are flat, the colour of the nearest face's most
used palette entry; fingers, ears and locks take set entries of his skin and hair palettes. No face's texels stretch past it. Their corner colours carry a soft key light and
ambient occlusion baked by Cycles over the whole part, so the new shapes read in an unlit emitter and the gaps between
locks and an ear's bowl fall into shadow.
"""

from __future__ import annotations

import json
import math
import sys
from collections import Counter
from collections.abc import Callable
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
from better_tomba_pack import PAGE, clut_colours, read_glb, write_glb

FORWARD, DOWN, ACROSS = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))  # his frame: he faces +x, y is down
LIGHT = Vector((0.5, -1.0, 0.35)).normalized()  # above, in front and to one side
SEAM = (0.5, 2.0)  # texels per unit across a triangle, against its face's, that still read as one unbroken run
REACH = 0.2  # how far past its face's edge (in barycentric weight) a corner may sample
HAIR = (7, 6, 8)  # his hair's warmest mid palette entries (least blue), one per lock in turn, so neighbours differ
ROOT_TO_TIP = (0.55, 1.2)  # a lock's brightness at its root and its tip
STRANDS = (1.22, 0.74, 1.1, 0.68, 1.0)  # brightness round a lock: light and dark strands along it
SPIKE = 0.7  # a lock's spine against its LOCKS length, the tip carrying it on
LOCK_STATIONS = 3  # rings along a lock: at play distance a third reads no rounder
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

    def __init__(self, path: Path, page: np.ndarray, vram: np.ndarray):
        self.vertices, self.indices, self.extras = read_glb(path)
        self.page = page
        self.vram = vram
        self.points = [Vector(v["p"]) for v in self.vertices]
        self.faces = [tuple(self.indices[i:i + 3]) for i in range(0, len(self.indices), 3)]
        self.tree = BVHTree.FromPolygons(self.points, self.faces, all_triangles=True, epsilon=0.0)
        self.unique = [Vector(p) for p in {tuple(v["p"]) for v in self.vertices}]
        self.centre = sum(self.unique, Vector()) / len(self.unique)
        self._texel: dict[int, tuple[float, float]] = {}

    def axes(self) -> list[Vector]:
        """Principal axes, longest first."""
        pts = np.array([tuple(p) for p in self.unique])
        _, v = np.linalg.eigh(np.cov((pts - pts.mean(0)).T))
        return [Vector(v[:, i]) for i in (2, 1, 0)]

    def span(self, axis: Vector) -> tuple[float, float]:
        d = [p.dot(axis) for p in self.unique]
        return min(d), max(d)

    def radius(self, origin: Vector, direction: Vector, fallback: float) -> float:
        """Distance from `origin` along `direction` to the original's outer surface, cast inward from outside."""
        hit = self.tree.ray_cast(origin + direction * 400.0, -direction, 800.0)[0]
        return fallback if hit is None else max((hit - origin).dot(direction), 0.0)

    def hit(self, p: Vector, direction: Vector) -> tuple[Vector, int] | None:
        """The original's surface nearest `p` along the line through it in `direction`."""
        best = None
        for d in (direction, -direction):
            point, _, face, distance = self.tree.ray_cast(p, d, 200.0)
            if point is not None and (best is None or distance < best[2]):
                best = (point, face, distance)
        return None if best is None else (best[0], best[1])

    def nearest(self, p: Vector) -> int:
        return self.tree.find_nearest(p)[2]

    def corner(self, face: int, k: int) -> dict:
        return self.vertices[self.faces[face][k]]

    def uv(self, face: int, weights) -> tuple[float, float]:
        return tuple(sum(weights[k] * self.corner(face, k)["t"][axis] for k in range(3)) for axis in range(2))

    def weights(self, face: int, p: Vector) -> tuple[float, float, float]:
        return barycentric(p, *(self.points[i] for i in self.faces[face]))

    def clut(self, face: int) -> int:
        return self.extras["records"][self.corner(face, 0)["r"]][2] >> 16

    def colour(self, face: int, index: int) -> np.ndarray:
        """Palette entry `index` of the face's CLUT as RGB."""
        return clut_colours(self.vram, self.clut(face))[index]

    def index(self, uv: tuple[float, float]) -> int:
        return int(self.page[min(max(int(uv[1]), 0), PAGE - 1), min(max(int(uv[0]), 0), PAGE - 1)])

    def density(self, face: int) -> float:
        """Texels per unit across the face."""
        p = [self.points[i] for i in self.faces[face]]
        t = [Vector((*self.corner(face, k)["t"], 0.0)) for k in range(3)]
        area = (p[1] - p[0]).cross(p[2] - p[0]).length
        return math.sqrt((t[1] - t[0]).cross(t[2] - t[0]).length / area) if area > 1e-6 else 1.0

    def shade(self, face: int, index: int) -> tuple[float, float]:
        """The middle of a texel of palette entry `index` in the face's CLUT: in the face, else in any face of that CLUT,
        else the face's own colour."""
        clut = self.clut(face)
        for f in [face] + [g for g in range(len(self.faces)) if g != face and self.clut(g) == clut]:
            t = [self.corner(f, k)["t"] for k in range(3)]
            for y in range(math.floor(min(c[1] for c in t)), math.ceil(max(c[1] for c in t)) + 1):
                for x in range(math.floor(min(c[0] for c in t)), math.ceil(max(c[0] for c in t)) + 1):
                    w = barycentric(Vector((x + 0.5, y + 0.5, 0)), *(Vector((*c, 0)) for c in t))
                    if min(w) >= -1e-6 and self.index((x + 0.5, y + 0.5)) == index:
                        return (x + 0.5, y + 0.5)
        return self.texel(face)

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


Direction = Callable[[Vector], Vector]


class Mesh:
    """Triangles under construction, each with how it takes its texture: ("project", direction of a point),
    ("flat", a point on the original), ("shade", a face of the original, an entry of its palette) or ("retail", the
    original's corner records, texels and colours)."""

    def __init__(self):
        self.points: list[Vector] = []
        self.faces: list[tuple[int, int, int]] = []
        self.modes: list[tuple] = []
        self.inside: list[Vector | None] = []  # a point inside each face's piece, where its piece is not convex
        self.mode: tuple = ("flat", Vector())
        self.tone: dict[int, float] = {}  # a point's brightness beside its light and occlusion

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


def tube(mesh: Mesh, centres: list[Vector], radii: list[tuple[float, float]], *, ring: int,
         across: Vector | None = None, caps: tuple[float, float] = (0.0, 0.0), point: bool = False) -> None:
    """A tube through `centres`, elliptical rings (radius along u, along v), its ends capped `caps` radii deep: 0 flat,
    negative open, past 0 a dome; `point` ends it in a tip."""
    rings = []
    count = len(centres)
    for s, c in enumerate(centres):
        ahead = centres[min(s + 1, count - 1)] - centres[max(s - 1, 0)]
        u, v = frame(ahead.normalized(), across)
        ru, rv = radii[s]
        rings.append([mesh.add(c + (u * (ru * math.cos(2 * math.pi * k / ring)) +
                                    v * (rv * math.sin(2 * math.pi * k / ring))))
                      for k in range(ring)])
    for s in range(count - 1):
        middle = (centres[s] + centres[s + 1]) / 2.0
        for k in range(ring):
            mesh.quad(rings[s][k], rings[s + 1][k], rings[s + 1][(k + 1) % ring], rings[s][(k + 1) % ring], middle)
    for end in (0, count - 1):
        depth = caps[0 if end == 0 else 1]
        if depth < 0.0 and not (point and end == count - 1):
            continue
        c = centres[end]
        direction = (centres[end] - centres[end + 1 if end == 0 else end - 1]).normalized()
        r = sum(radii[end]) / 2.0
        inside = c - direction * r * 0.5
        edge = rings[end]
        if point and end == count - 1:
            tip = mesh.add(c + direction * max(depth * r, 0.5))
        elif depth > 0.0:
            mid = [mesh.add(c + (mesh.points[i] - c) * 0.72 + direction * (depth * r * 0.7)) for i in edge]
            for k in range(ring):
                a, b, m0, m1 = edge[k], edge[(k + 1) % ring], mid[k], mid[(k + 1) % ring]
                mesh.quad(a, m0, m1, b, inside)
            edge = mid
            tip = mesh.add(c + direction * (depth * r))
        else:
            tip = mesh.add(c)
        for k in range(ring):
            a, b = edge[k], edge[(k + 1) % ring]
            mesh.tri(a, tip, b, inside)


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
    """Each point's ambient occlusion (1 open, 0 shut in), baked by Cycles over the whole part, so locks shade the
    gaps between them and an ear its bowl."""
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
    return [min(x * scale * mesh.tone.get(i, 1.0), 255.0) for i, x in enumerate(light)]


def projected(source: Source, corners: list[Vector], direction: Direction) -> tuple[int, list]:
    """The face a triangle lands on and its corners' texels where they land on the original, or, where it can only be
    flat, the texel its middle lands on (the face's own colour where that one is clear)."""
    centroid = sum(corners, Vector()) / 3.0
    landed = source.hit(centroid, direction(centroid))
    face = landed[1] if landed is not None else source.nearest(centroid)
    middle = source.uv(face, source.weights(face, landed[0] if landed is not None else centroid))
    density = source.density(face)

    def unbroken(uvs) -> bool:
        if density < 1e-3:  # a face drawn in one texel's colour
            return False
        for k in range(3):
            length = (corners[k] - corners[(k + 1) % 3]).length
            if length < 0.5:
                continue
            run = math.hypot(uvs[k][0] - uvs[(k + 1) % 3][0], uvs[k][1] - uvs[(k + 1) % 3][1])
            if not SEAM[0] <= run / (length * density) <= SEAM[1]:
                return False
        middle = tuple(sum(t[a] for t in uvs) / 3.0 for a in range(2))
        return all(source.index(t) != 0 for t in (*uvs, middle))

    hits = [source.hit(p, direction(p)) for p in corners]
    if all(h is not None and source.clut(h[1]) == source.clut(face) for h in hits):
        uvs = [source.uv(h[1], source.weights(h[1], h[0])) for h in hits]
        if unbroken(uvs):
            return face, uvs
    weights = [source.weights(face, p) for p in corners]
    if all(min(w) >= -REACH for w in weights):
        uvs = [source.uv(face, w) for w in weights]
        if unbroken(uvs):
            return face, uvs
    return face, [middle if source.index(middle) != 0 else source.texel(face)] * 3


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
        if mode[0] == "project":
            face, uvs = projected(source, corners, mode[1])
        elif mode[0] == "shade":
            face = mode[1]
            uvs = [source.shade(face, mode[2])] * 3
        else:
            face = source.nearest(mode[1])
            uvs = [source.texel(face)] * 3
        record = source.corner(face, 0)["r"]
        for p, i, t in zip(corners, (a, b, c), uvs):
            grey = round(bright[i])
            indices.append(len(vertices))
            vertices.append({"p": tuple(float(round(x)) for x in p), "t": t, "c": (grey, grey, grey), "r": record})
    return vertices, indices


# ---------------------------------------------------------------------------------------------- body parts

def out_of(origin: Vector) -> Direction:
    """Straight out of a point."""
    def direction(p: Vector) -> Vector:
        d = p - origin
        return d.normalized() if d.length > 1e-6 else -DOWN
    return direction


def joint(mesh: Mesh, source: Source, axis: Vector) -> None:
    """A knee: a ball about the shin's pivot (its frame's origin), a little narrower than the part's near
    end, so the joint stays closed however far it bends."""
    lo, hi = source.span(axis)
    near = lo if abs(lo) < abs(hi) else hi
    end = [p for p in source.unique if abs(p.dot(axis) - near) < (hi - lo) * 0.3]
    r = sum((p - axis * p.dot(axis) - (source.centre - axis * source.centre.dot(axis))).length for p in end) / len(end)
    mesh.mode = ("flat", source.tree.find_nearest(Vector())[0])
    ellipsoid(mesh, Vector(), (axis, *frame(axis)), (r * 0.85,) * 3, rings=4, ring=6)


def hand_frame(source: Source) -> tuple[Vector, Vector, Vector]:
    """A hand's axes: along the fingers (away from the wrist, his pivot), across to the thumb, and out of the palm."""
    length, width, thick = source.axes()
    lo, hi = source.span(length)
    if abs(lo) > abs(hi):
        length = -length
    # the thumb is the far point off the fingers' line, nearer the wrist than the fingertips
    lo, hi = source.span(length)
    mid = source.centre - length * source.centre.dot(length)
    near = [p for p in source.unique if p.dot(length) < lo + (hi - lo) * 0.75]
    thumb = max(near, key=lambda p: abs((p - mid).dot(width)))
    if (thumb - mid).dot(width) < 0.0:
        width = -width
    if length.cross(width).dot(thick) < 0.0:  # one handedness for both hands: the palm then faces `thick`
        thick = -thick
    return length, width, thick


def finger(mesh: Mesh, knuckle: Vector, bends: list[tuple[Vector, float]], radius: float, across: Vector) -> None:
    """A finger from its knuckle through each (direction, length) bone, a little bulge at each joint, a rounded tip."""
    points, radii = [knuckle], [(radius * 1.15, radius)]
    for k, (direction, length) in enumerate(bends):
        points.append(points[-1] + direction.normalized() * length)
        radii.append((radius * (1.05 - 0.1 * k), radius * (0.95 - 0.1 * k)))
    tube(mesh, points, radii, ring=4, across=across, caps=(-1.0, 0.7), point=True)


def hand(source: Source) -> Mesh:
    """A fist (four fingers curled tight under the knuckles, the thumb across them) or, for the game's open-hand
    block, an open hand (fingers spread a little and the thumb out to the side); both a palm with volume, skin
    from his palette, and held to the original's extent so they sit where the game draws its hand."""
    length, width, thick = hand_frame(source)
    lo, hi = source.span(length)
    w_lo, w_hi = source.span(width)
    t_lo, t_hi = source.span(thick)
    open_hand = (t_hi - t_lo) < 0.3 * (hi - lo)
    mesh = Mesh()
    centre = source.centre
    base = centre + length * (lo - centre.dot(length))
    span = hi - lo
    w = (w_hi - w_lo) * (0.36 if open_hand else 0.42)
    t = max((t_hi - t_lo) * 0.45, w * 0.35)
    skin = source.nearest(centre)
    palm_end = 0.48 if open_hand else 0.55
    mesh.mode = ("project", lambda p: thick)
    tube(mesh, [base + length * (span * f) for f in (0.0, 0.3, palm_end)],
         [(w * 0.8, t * 0.8), (w, t), (w * 1.02, t * 0.95)], ring=6, across=width, caps=(0.3, 0.4))
    radius = w / 4.0
    knuckle_l = span * palm_end
    mesh.mode = ("shade", skin, 13)
    for f, scale in enumerate((0.95, 1.0, 0.95, 0.8)):
        at = base + length * knuckle_l + width * (w * (0.68 - 0.45 * f)) - thick * (t * 0.2)
        reach = (span - knuckle_l) * scale * (1.1 if open_hand else 1.4)
        if open_hand:
            spread = (length + width * (0.12 - 0.08 * f)).normalized()
            bends = [(spread, reach * 0.5), ((spread + thick * 0.15).normalized(), reach * 0.35),
                     ((spread + thick * 0.3).normalized(), reach * 0.25)]
        else:
            bends = [(length + thick * 0.2, reach * 0.55), (thick + length * 0.1, reach * 0.5),
                     (-length + thick * 0.4, reach * 0.4)]
        finger(mesh, at, bends, radius * scale, width)
    thumb_root = base + length * (span * 0.2) + width * (w * 0.8) + thick * (t * 0.3)
    if open_hand:
        bends = [((width + length * 0.6).normalized(), span * 0.25), ((width * 0.6 + length).normalized(), span * 0.2)]
    else:
        bends = [((length + thick * 0.8).normalized(), span * 0.28), ((-width + thick * 0.4).normalized(), span * 0.25)]
    finger(mesh, thumb_root, bends, radius * 1.15, thick)
    # held to the original's extent on each axis
    for axis in (length, width, thick):
        want, have = source.span(axis), (min(p.dot(axis) for p in mesh.points), max(p.dot(axis) for p in mesh.points))
        scale = (want[1] - want[0]) / (have[1] - have[0])
        def fit(p: Vector) -> Vector:
            return p + axis * ((want[0] + (p.dot(axis) - have[0]) * scale) - p.dot(axis))
        mesh.points = [fit(p) for p in mesh.points]
        mesh.inside = [None if p is None else fit(p) for p in mesh.inside]
    return mesh


def foot(source: Source) -> Mesh:
    """The foot as painted, rounded, with five toes standing out of its front edge, the big one on the inside."""
    mesh = Mesh()
    rounded(mesh, source)
    lo, hi = source.span(FORWARD)
    span = hi - lo
    sole = max(p.y for p in source.unique)
    front = [p for p in source.unique if p.x > lo + span * 0.6]
    z0, z1 = min(p.z for p in front), max(p.z for p in front)
    width = z1 - z0
    inner = z0 if abs(z0) < abs(z1) else z1  # the body's middle is z = 0
    outward = 1.0 if inner == z0 else -1.0
    toe = width / 10.0
    mesh.mode = ("flat", source.tree.find_nearest(Vector((hi, sole, (z0 + z1) / 2.0)))[0])
    for k, size in enumerate((1.3, 1.0, 0.9, 0.8, 0.7)):
        r = toe * size
        z = inner + outward * width * (0.14 + 0.18 * k)
        edge = hi - source.radius(Vector((hi, sole - r, z)), -FORWARD, span * 0.1)  # the front at this toe
        start = Vector((edge - r * 2.5, sole - r, z))
        end = Vector((edge + r * 0.9, sole - r * 0.8, z))
        tube(mesh, [start, end], [(r * 0.8, r), (r * 0.75, r * 0.9)], ring=4, across=DOWN, caps=(-1.0, 0.7),
             point=True)
    return mesh


def rounded(mesh: Mesh, source: Source, points: list[Vector] | None = None) -> None:
    """The original's own faces, each cut in four with its edges bowed out along the surface (a PN triangle's edge
    curve from the corners' smoothed normals), so the shape rounds while every texel stays on the face it was painted
    for; `points` moves its corners first."""
    points = points or source.points
    key = [tuple(round(x, 3) for x in p) for p in source.points]
    normal: dict[tuple, Vector] = {}
    for a, b, c in source.faces:
        n = -(points[b] - points[a]).cross(points[c] - points[a])
        for i in (a, b, c):
            normal[key[i]] = normal.get(key[i], Vector()) + n
    normal = {k: n.normalized() if n.length > 0 else -DOWN for k, n in normal.items()}

    def bowed(i: int, j: int) -> Vector:
        a, b = points[i], points[j]
        na, nb = normal[key[i]], normal[key[j]]
        b1 = (2 * a + b - na * (b - a).dot(na)) / 3.0
        b2 = (2 * b + a - nb * (a - b).dot(nb)) / 3.0
        return (a + 3 * b1 + 3 * b2 + b) / 8.0

    def blend(x: dict, y: dict) -> dict:
        return {"t": tuple((u + v) / 2.0 for u, v in zip(x["t"], y["t"])),
                "c": tuple(round((u + v) / 2.0) for u, v in zip(x["c"], y["c"])), "r": x["r"]}

    for f, (a, b, c) in enumerate(source.faces):
        corner = [source.corner(f, k) for k in range(3)]
        mids = [bowed(a, b), bowed(b, c), bowed(c, a)]
        edge = [blend(corner[0], corner[1]), blend(corner[1], corner[2]), blend(corner[2], corner[0])]
        pa, pb, pc = (mesh.add(points[i]) for i in (a, b, c))
        mab, mbc, mca = (mesh.add(m) for m in mids)
        for tri, records in (((pa, mab, mca), (corner[0], edge[0], edge[2])),
                             ((mab, pb, mbc), (edge[0], corner[1], edge[1])),
                             ((mca, mbc, pc), (edge[2], edge[1], corner[2])),
                             ((mab, mbc, mca), (edge[0], edge[1], edge[2]))):
            mesh.mode = ("retail", records)
            mesh.tri(*tri)


UP = -DOWN
def lock(mesh: Mesh, path: list[Vector], width: float, flat: Vector, face: int, entry: int, ring: int = 5) -> None:
    """A spike of hair along `path`: `width` across and three quarters as thick (across `flat`) at its root, open
    inside the head, narrowing evenly to a sharp tip one more stretch of the path beyond its end; palette `entry` of `face`'s CLUT, brightening from root to tip
    with light and dark strands (STRANDS) running along it."""
    count = len(path)
    rings = []
    for s, c in enumerate(path):
        ahead = (path[min(s + 1, count - 1)] - path[max(s - 1, 0)]).normalized()
        u, v = frame(ahead, flat)
        taper = 1.0 - s / count
        rings.append([mesh.add(c + u * (width * taper * math.cos(2 * math.pi * k / ring)) +
                               v * (width * 0.75 * taper * math.sin(2 * math.pi * k / ring))) for k in range(ring)])
        for k, i in enumerate(rings[-1]):
            mesh.tone[i] = STRANDS[k % len(STRANDS)] * (ROOT_TO_TIP[0] + (ROOT_TO_TIP[1] - ROOT_TO_TIP[0]) * s / count)
    tip = mesh.add(path[-1] + (path[-1] - path[-2]))
    mesh.tone[tip] = ROOT_TO_TIP[1]
    mesh.mode = ("shade", face, entry)
    for s in range(count - 1):
        middle = (path[s] + path[s + 1]) / 2.0
        for k in range(ring):
            mesh.quad(rings[s][k], rings[s + 1][k], rings[s + 1][(k + 1) % ring], rings[s][(k + 1) % ring], middle)
    for k in range(ring):
        mesh.tri(rings[-1][k], tip, rings[-1][(k + 1) % ring], path[-1])


def sweep(root: Vector, start: Vector, end: Vector, length: float, curl: Vector, stations: int = 4) -> list[Vector]:
    """A lock's spine: out of `root` along `start`, turning toward `end`, its last stretch curling toward `curl`."""
    path, p = [root], root.copy()
    for s in range(1, stations):
        t = s / (stations - 1)
        direction = (start * (1.0 - t) + end * t).normalized()
        if t > 0.6:
            direction = (direction + curl * (t - 0.6) * 2.0).normalized()
        p = p + direction * (length / (stations - 1))
        path.append(p.copy())
    return path


# His hair (after the FMV design): thick spikes rising off the forehead and flaring out to both sides, a tall crest,
# long spikes hanging down the back. Each: azimuth (0 ahead, 90 his left), elevation, length and width
# in head radii, then its start and end directions as (out, up, ahead) weights.
LOCKS = (
    (-35, 35, 1.0, 0.52, (0.5, 1.0, 0.3), (0.7, 0.4, -0.8)),   # off the forehead, up and out
    (0, 40, 1.05, 0.52, (0.0, 1.0, 0.3), (0.0, 0.6, -1.0)),
    (35, 35, 1.0, 0.52, (0.5, 1.0, 0.3), (0.7, 0.4, -0.8)),
    (0, 70, 1.1, 0.55, (0.0, 1.0, 0.1), (0.0, 0.7, -0.7)),     # the crest, a tall spike
    (-55, 55, 1.1, 0.52, (0.7, 0.8, -0.1), (0.9, 0.0, -0.8)),  # over the crown, out to the sides
    (55, 55, 1.1, 0.52, (0.7, 0.8, -0.1), (0.9, 0.0, -0.8)),
    (-85, 30, 1.0, 0.5, (1.0, 0.5, 0.0), (0.9, -0.1, -0.4)),   # flaring out over the temples
    (85, 30, 1.0, 0.5, (1.0, 0.5, 0.0), (0.9, -0.1, -0.4)),
    (-120, 40, 1.1, 0.5, (0.6, 0.5, -0.4), (0.5, -0.5, -0.9)),
    (120, 40, 1.1, 0.5, (0.6, 0.5, -0.4), (0.5, -0.5, -0.9)),
    (180, 55, 1.1, 0.5, (0.3, 0.7, -0.6), (0.2, -0.4, -1.0)),
    (-150, 28, 1.1, 0.48, (0.6, 0.2, -0.6), (0.4, -0.6, -0.6)),  # flaring behind the ears
    (150, 28, 1.1, 0.48, (0.6, 0.2, -0.6), (0.4, -0.6, -0.6)),
    (-165, 10, 1.2, 0.46, (0.4, 0.0, -0.8), (0.2, -0.9, -0.3)),  # hanging down the back
    (180, 15, 1.25, 0.5, (0.4, 0.0, -0.8), (0.1, -0.9, -0.3)),
    (165, 10, 1.2, 0.46, (0.4, 0.0, -0.8), (0.2, -0.9, -0.3)),
)

# An ear from its root out: (radius, height along its axis, both in the ear's radius, entry of his skin palette): a
# wide root sunk into the head, the outer wall, the rolled rim (EAR_RIM), the lip into the bowl and the bowl's floor.
EAR = ((1.25, -0.45, 13), (1.0, 0.25, 13), (0.85, 0.55, 14), (0.55, 0.45, 10), (0.0, 0.05, 7))
EAR_RIM = 2
EAR_OPEN = 0.45  # how far the rim drops toward the face, so it reads as a C
EAR_TALL = 1.2


def painted_ear(source: Source, side: float, skin: int, radius: float) -> tuple[Vector, float]:
    """Where the original paints his ear on this side, and how far its texels spread: the brown texels (red over
    green over blue, darker than his skin's light) of the faces off the face's skin CLUT on that side."""
    found = []
    for f, corners in enumerate(source.faces):
        middle = sum((source.points[i] for i in corners), Vector()) / 3.0
        if source.clut(f) == skin or (middle - source.centre).dot(ACROSS) * side < radius * 0.5:
            continue
        for i in range(7):
            for j in range(7 - i):
                w = (i / 6.0, j / 6.0, 1.0 - (i + j) / 6.0)
                index = source.index(source.uv(f, w))
                if index == 0:
                    continue
                r, g, b = source.colour(f, index)
                if r > g > b + 15 and r < 215:
                    found.append(sum((source.points[c] * w[k] for k, c in enumerate(corners)), Vector()))
    mean = sum(found, Vector()) / len(found)
    return mean, math.sqrt(sum((p - mean).length_squared for p in found) / len(found))


def ear(mesh: Mesh, base: Vector, axis: Vector, front: Vector, radius: float, face: int, ring: int = 8) -> None:
    """An ear standing out of the head at `base` along `axis` (EAR), its rim open toward `front`; flat colours of
    `face`'s CLUT."""
    up = axis.cross(front).normalized()
    ahead = up.cross(axis).normalized()
    rows = []
    for s, (rho, h, _) in enumerate(EAR[:-1]):
        row = []
        for k in range(ring):
            t = 2 * math.pi * k / ring
            drop = 1.0 - EAR_OPEN * max(math.cos(t), 0.0) ** 2 if s >= EAR_RIM else 1.0
            row.append(mesh.add(base + axis * (h * radius * drop) +
                                (ahead * math.cos(t) + up * (math.sin(t) * EAR_TALL)) * (rho * radius)))
        rows.append(row)
    for s in range(len(rows) - 1):
        mesh.mode = ("shade", face, EAR[s + 1][2])
        middle = base + axis * ((EAR[s][1] + EAR[s + 1][1]) / 2.0 * radius)
        for k in range(ring):
            quad = (rows[s][k], rows[s + 1][k], rows[s + 1][(k + 1) % ring], rows[s][(k + 1) % ring])
            if s < EAR_RIM:  # the outside wall: its inside is the axis
                inside = middle
            else:  # the bowl: its inside is behind it, out from the axis and down
                at = sum((mesh.points[i] for i in quad), Vector()) / 4.0
                inside = at + (at - middle).normalized() * (radius * 0.2) - axis * (radius * 0.2)
            mesh.quad(*quad, inside)
    floor = base + axis * (EAR[-1][1] * radius)
    centre = mesh.add(floor)
    mesh.mode = ("shade", face, EAR[-1][2])
    for k in range(ring):
        mesh.tri(rows[-1][k], centre, rows[-1][(k + 1) % ring], floor - axis * (radius * 0.2))


def head(source: Source) -> Mesh:
    """The head as painted, rounded, its spikes drawn in to a round cap; on it the locks of LOCKS, large ears (EAR)
    over the painted ones, and a small nose. The face, its painted
    eyes and mouth, is the original's."""
    mesh = Mesh()
    centre = source.centre
    radius = sorted((p - centre).length for p in source.unique)[len(source.unique) // 2]
    hair = source.nearest(centre + UP * (radius * 2.0))
    capped = [centre + (p - centre) * min(1.0, radius * 1.1 / max((p - centre).length, 1e-6)) for p in source.points]
    rounded(mesh, source, capped)

    def direction(azimuth: float, elevation: float) -> Vector:
        a, e = math.radians(azimuth), math.radians(elevation)
        return FORWARD * (math.cos(e) * math.cos(a)) + ACROSS * (math.cos(e) * math.sin(a)) + UP * math.sin(e)

    def surface(d: Vector) -> float:
        return min(source.radius(centre, d, radius), radius * 1.1)

    # ears over the painted ones, covering them, in his skin
    cheek = source.nearest(centre + (FORWARD + DOWN) * (radius * 0.7))
    for side in (1.0, -1.0):
        at, spread = painted_ear(source, side, source.clut(cheek), radius)
        axis = (ACROSS * side + FORWARD * 0.25).normalized()
        size = max(radius * 0.34, spread)
        ear(mesh, at - axis * (size * 0.1), axis, FORWARD, size, cheek)
    # locks
    for n, (azimuth, elevation, length, width, start, end) in enumerate(LOCKS):
        out = direction(azimuth, elevation)
        root = centre + out * (surface(out) * 0.8)
        side = (out - UP * out.dot(UP))
        side = side.normalized() if side.length > 1e-3 else FORWARD
        weights = [Vector(w) for w in (start, end)]
        start_d, end_d = ((side * w.x + UP * w.y + FORWARD * w.z).normalized() for w in weights)
        curl = (end_d + UP * 0.5).normalized()
        path = sweep(root, start_d, end_d, length * radius * SPIKE, curl, stations=LOCK_STATIONS)
        flat = side.cross(UP).normalized() if abs(side.dot(UP)) < 0.9 else ACROSS
        lock(mesh, path, width * radius, flat, hair, HAIR[n % len(HAIR)])
    # a small nose on the face, below the eyes
    at = centre + DOWN * (radius * 0.3)
    hit = source.radius(at, FORWARD, radius * 0.8)
    mesh.mode = ("flat", at + FORWARD * hit)
    ellipsoid(mesh, at + FORWARD * (hit - radius * 0.03), (FORWARD, DOWN, ACROSS),
              (radius * 0.08, radius * 0.07, radius * 0.06), rings=3, ring=6)
    return mesh


def tail(source: Source) -> Mesh:
    """A hair-tail card as a thick lock in the card's colours."""
    mesh = Mesh()
    root_y = min(p.y for p in source.unique)
    top = [p for p in source.unique if p.y < root_y + 2.0]
    root = sum(top, Vector()) / len(top)
    tip = max(source.unique, key=lambda p: (p - root).length)
    width = max((p - root).cross((tip - root).normalized()).length for p in source.unique)
    face = max(range(len(source.faces)), key=lambda f: (source.points[source.faces[f][1]] - source.points[
        source.faces[f][0]]).cross(source.points[source.faces[f][2]] - source.points[source.faces[f][0]]).length)
    path = sweep(root, (tip - root).normalized(), ((tip - root).normalized() - FORWARD * 0.4).normalized(),
                 (tip - root).length, -FORWARD, stations=4)
    lock(mesh, path, max(width * 0.6, 2.0), ACROSS, face, HAIR[0])
    return mesh


# ---------------------------------------------------------------------------------------------- main

def build(part: int, source: Source) -> Mesh | None:
    if part == 1:
        return head(source)
    if part in (4, 7):
        return hand(source)
    if part in (11, 14):
        return foot(source)
    if part in (15, 16):
        return tail(source)
    if part in (3, 6):  # a forearm keeps its shape, inside the wristband the game draws around it
        return None
    # the rest as painted, rounded; a shin also closes the knee above it
    mesh = Mesh()
    rounded(mesh, source)
    if part in (10, 13):
        joint(mesh, source, DOWN)
    return mesh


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
    vram = np.frombuffer((source_dir / "vram.bin").read_bytes(), dtype="<u2").reshape(512, 1024)
    for slot in exported["slots"]:
        part = int(slot["slot"].rsplit("part", 1)[1])
        source = Source(source_dir / slot["file"], page, vram)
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
