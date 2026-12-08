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
front edge; the head gets ears raised over the painted ones and a small nose. Hands are a palm, four fingers curled
into a fist and a thumb. Forearms keep the original, inside the wristband the game draws around them; his hair tail
too.

New shapes are textured from the original: each triangle is projected back along its piece's own direction (out of
the head's centre, across a palm) and samples the face it lands on, its corners where they land when the texels
between them run on unbroken, else that face's own plane when it stays inside the face; anything else (a triangle
across a UV seam) takes the colour its middle lands on. Fingers, toes and joints are flat, the colour of the nearest
face's most used palette entry. No face's texels stretch past it. Their corner colours carry a soft key light and
occlusion, so the new shapes read in an unlit emitter.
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
from better_tomba_pack import PAGE, read_glb, write_glb

FORWARD, DOWN, ACROSS = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))  # his frame: he faces +x, y is down
LIGHT = Vector((0.5, -1.0, 0.35)).normalized()  # above, in front and to one side
SEAM = (0.5, 2.0)  # texels per unit across a triangle, against its face's, that still read as one unbroken run
REACH = 0.2  # how far past its face's edge (in barycentric weight) a corner may sample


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

    def index(self, uv: tuple[float, float]) -> int:
        return int(self.page[min(max(int(uv[1]), 0), PAGE - 1), min(max(int(uv[0]), 0), PAGE - 1)])

    def density(self, face: int) -> float:
        """Texels per unit across the face."""
        p = [self.points[i] for i in self.faces[face]]
        t = [Vector((*self.corner(face, k)["t"], 0.0)) for k in range(3)]
        area = (p[1] - p[0]).cross(p[2] - p[0]).length
        return math.sqrt((t[1] - t[0]).cross(t[2] - t[0]).length / area) if area > 1e-6 else 1.0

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
    ("flat", a point on the original) or ("retail", the original's corner records, texels and colours)."""

    def __init__(self):
        self.points: list[Vector] = []
        self.faces: list[tuple[int, int, int]] = []
        self.modes: list[tuple] = []
        self.mode: tuple = ("flat", Vector())
        self.retail: list[bool] = []

    def add(self, p: Vector) -> int:
        self.points.append(Vector(p))
        return len(self.points) - 1

    def tri(self, a: int, b: int, c: int) -> None:
        self.faces.append((a, b, c))
        self.modes.append(self.mode)

    def quad(self, a: int, b: int, c: int, d: int) -> None:
        self.tri(a, b, c)
        self.tri(a, c, d)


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
        for k in range(ring):
            mesh.quad(rings[s][k], rings[s + 1][k], rings[s + 1][(k + 1) % ring], rings[s][(k + 1) % ring])
    for end, sign in ((0, -1.0), (count - 1, 1.0)):
        depth = caps[0 if end == 0 else 1]
        if depth < 0.0 and not (point and end == count - 1):
            continue
        c = centres[end]
        direction = (centres[-1] - centres[0]).normalized() * sign
        r = sum(radii[end]) / 2.0
        edge = rings[end]
        if point and end == count - 1:
            tip = mesh.add(c + direction * max(depth * r, 0.5))
        elif depth > 0.0:
            mid = [mesh.add(c + (mesh.points[i] - c) * 0.72 + direction * (depth * r * 0.7)) for i in edge]
            for k in range(ring):
                a, b, m0, m1 = edge[k], edge[(k + 1) % ring], mid[k], mid[(k + 1) % ring]
                mesh.quad(a, m0, m1, b) if sign > 0 else mesh.quad(a, b, m1, m0)
            edge = mid
            tip = mesh.add(c + direction * (depth * r))
        else:
            tip = mesh.add(c)
        for k in range(ring):
            a, b = edge[k], edge[(k + 1) % ring]
            mesh.tri(a, tip, b) if sign > 0 else mesh.tri(a, b, tip)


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
        mesh.tri(top, bands[0][k], bands[0][(k + 1) % ring])
        mesh.tri(bottom, bands[-1][(k + 1) % ring], bands[-1][k])
    for s in range(len(bands) - 1):
        for k in range(ring):
            mesh.quad(bands[s][k], bands[s + 1][k], bands[s + 1][(k + 1) % ring], bands[s][(k + 1) % ring])
    return list(range(first, len(mesh.points)))


def orient(mesh: Mesh) -> None:
    """Winds every new face so its edge cross points into the piece it belongs to (the original's convention); a
    piece is a connected run of faces and its centroid lies inside it."""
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
    for n, ((a, b, c), mode) in enumerate(zip(mesh.faces, mesh.modes)):
        if mode[0] == "retail":
            continue
        pa, pb, pc = mesh.points[a], mesh.points[b], mesh.points[c]
        inward = (pb - pa).cross(pc - pa).dot((pa + pb + pc) / 3.0 - centre[find(a)]) < 0.0
        if not inward:
            mesh.faces[n] = (a, c, b)


def brightness(mesh: Mesh, source: Source) -> list[float]:
    """Each point's brightness, 128 = the art as drawn: a soft key light on its smoothed normal, darkened a little in
    its hollows (rays out of the surface that hit the part again), scaled to the original's mean."""
    normals = [Vector() for _ in mesh.points]
    for a, b, c in mesh.faces:
        n = -(mesh.points[b] - mesh.points[a]).cross(mesh.points[c] - mesh.points[a])
        for i in (a, b, c):
            normals[i] += n
    tree = BVHTree.FromPolygons(mesh.points, mesh.faces, all_triangles=True, epsilon=0.0)
    reach = max(max(abs(x) for p in source.unique for x in (p - source.centre)) * 0.35, 4.0)
    dirs = [Vector((math.cos(2.4 * k) * math.sqrt(1 - ((k + 0.5) / 12) ** 2),
                    math.sin(2.4 * k) * math.sqrt(1 - ((k + 0.5) / 12) ** 2), (k + 0.5) / 12)) for k in range(12)]
    light = []
    for p, n in zip(mesh.points, normals):
        n = n.normalized() if n.length > 0 else -DOWN
        u, v = frame(n)
        open_ = sum(tree.ray_cast(p + n * 0.25, (u * d.x + v * d.y + n * d.z).normalized(), reach)[0] is None
                    for d in dirs)
        light.append((0.7 + 0.4 * max(n.dot(-LIGHT), 0.0)) * (0.75 + 0.25 * open_ / len(dirs)))
    original = sum(sum(v["c"]) / 3.0 for v in source.vertices) / len(source.vertices)
    scale = original / (sum(light) / len(light))
    return [min(x * scale, 255.0) for x in light]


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


def hand(source: Source) -> Mesh:
    length, width, thick = source.axes()
    lo, hi = source.span(length)
    if abs(lo) > abs(hi):  # fingers point away from the wrist (the pivot)
        length, (lo, hi) = -length, (-hi, -lo)
    if width.x < 0.0:  # the thumb's side faces forward
        width = -width
    if thick.y < 0.0:  # the palm faces down
        thick = -thick
    mesh = Mesh()
    span = hi - lo
    base = source.centre - length * source.centre.dot(length)
    # palm: the original's back half, its texture straight across its thickness
    centres, radii = [], []
    for t in (0.08, 0.32, 0.56):
        c = base + length * (lo + span * t)
        rw = max(source.radius(c, width, 4.0), source.radius(c, -width, 4.0))
        rt = max(min(source.radius(c, thick, 3.0), source.radius(c, -thick, 3.0)), 2.5)
        centres.append(c)
        radii.append((rw * 0.95, rt * 0.9))
    mesh.mode = ("project", lambda p: thick)
    tube(mesh, centres, radii, ring=8, across=width, caps=(0.0, 0.0))
    w = radii[-1][0]
    finger = max(w / 4.2, 1.6)
    knuckle = base + length * (lo + span * 0.58)
    reach = (hi - (lo + span * 0.58)) + span * 0.12
    mesh.mode = ("flat", source.tree.find_nearest(base + length * hi)[0])
    for f, scale in enumerate((0.92, 1.0, 0.95, 0.8)):
        p = knuckle + width * ((-0.75 + 0.5 * f) * w) - length * (finger * 0.8)
        joints, curl = [p.copy()], 0.0
        for frac, turn in ((0.6, 0.6), (0.5, 1.2)):  # curled into a fist
            curl += turn
            p = p + (length * math.cos(curl) + thick * math.sin(curl)).normalized() * (reach * scale * frac)
            joints.append(p.copy())
        tube(mesh, joints, [(finger, finger * 0.85), (finger * 0.9, finger * 0.78), (finger * 0.75, finger * 0.65)],
             ring=4, across=width, caps=(-1.0, 0.6), point=True)
    root = base + length * (lo + span * 0.3) + width * (w * 0.75)
    j1 = root + (length * 0.55 + width * 0.6 + thick * 0.35).normalized() * (reach * 0.45)
    j2 = j1 + (length * 0.85 + width * 0.25 + thick * 0.45).normalized() * (reach * 0.38)
    tube(mesh, [root, j1, j2], [(finger * 1.2, finger), (finger * 1.05, finger * 0.9), (finger * 0.9, finger * 0.8)],
         ring=4, across=width, caps=(-1.0, 0.6), point=True)
    # held to the original's extent on each axis: where the game tucks the fist inside the arm (an open-hand pose
    # draws another hand over it), the new one stays tucked too
    for axis in (length, width, thick):
        want, have = source.span(axis), (min(p.dot(axis) for p in mesh.points), max(p.dot(axis) for p in mesh.points))
        scale = (want[1] - want[0]) / (have[1] - have[0])
        mesh.points = [p + axis * ((want[0] + (p.dot(axis) - have[0]) * scale) - p.dot(axis)) for p in mesh.points]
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


def rounded(mesh: Mesh, source: Source) -> None:
    """The original's own faces, each cut in four with its edges bowed out along the surface (a PN triangle's edge
    curve from the corners' smoothed normals), so the shape rounds while every texel stays on the face it was painted
    for."""
    key = [tuple(round(x, 3) for x in p) for p in source.points]
    normal: dict[tuple, Vector] = {}
    for a, b, c in source.faces:
        n = -(source.points[b] - source.points[a]).cross(source.points[c] - source.points[a])
        for i in (a, b, c):
            normal[key[i]] = normal.get(key[i], Vector()) + n
    normal = {k: n.normalized() if n.length > 0 else -DOWN for k, n in normal.items()}

    def bowed(i: int, j: int) -> Vector:
        a, b = source.points[i], source.points[j]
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
        pa, pb, pc = (mesh.add(source.points[i]) for i in (a, b, c))
        mab, mbc, mca = (mesh.add(m) for m in mids)
        for tri, records in (((pa, mab, mca), (corner[0], edge[0], edge[2])),
                             ((mab, pb, mbc), (edge[0], corner[1], edge[1])),
                             ((mca, mbc, pc), (edge[2], edge[1], corner[2])),
                             ((mab, mbc, mca), (edge[0], edge[1], edge[2]))):
            mesh.mode = ("retail", records)
            mesh.tri(*tri)


def head(source: Source) -> Mesh:
    mesh = Mesh()
    centre = source.centre
    radius = sorted((p - centre).length for p in source.unique)[len(source.unique) // 2]
    # the head as painted, rounded: the face keeps its eyes and mouth where they were drawn
    rounded(mesh, source)
    # ears, painted on the sides: a low shell over each painting, taking its texture
    mesh.mode = ("project", out_of(centre))
    for side in (ACROSS, -ACROSS):
        at = centre + side * (source.radius(centre, side, radius) + radius * 0.04) + DOWN * (radius * 0.15)
        ellipsoid(mesh, at, (DOWN, FORWARD, side), (radius * 0.22, radius * 0.15, radius * 0.06), rings=3, ring=6)
    # a small nose on the face, below the eyes
    at = centre + DOWN * (radius * 0.3)
    hit = source.radius(at, FORWARD, radius * 0.8)
    mesh.mode = ("flat", at + FORWARD * hit)
    ellipsoid(mesh, at + FORWARD * (hit - radius * 0.03), (FORWARD, DOWN, ACROSS),
              (radius * 0.08, radius * 0.07, radius * 0.06), rings=3, ring=6)
    return mesh


# ---------------------------------------------------------------------------------------------- main

def build(part: int, source: Source) -> Mesh | None:
    if part == 1:
        return head(source)
    if part in (4, 7):
        return hand(source)
    if part in (11, 14):
        return foot(source)
    if part in (3, 6, 15, 16):  # a forearm keeps its shape, inside the wristband the game draws around it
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
