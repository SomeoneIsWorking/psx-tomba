"""Tomba's detailed parts for the better Tomba pack (psxport plan 0204), built in Blender.

    blender -b --factory-startup --python tools/better_tomba_detail.py -- <export dir> <models dir>

Reads the parts `better_tomba_pack.py export` wrote (their glTF and records) and writes each part's new mesh
to <models dir>/tomba/partNN.glb, in the part's own frame and about its own pivot, so the game's skeleton moves it as it
moved the original. Parts are recognised by render command (tomba2-decomp docs/notes/tomba-model.md): torso 0, head 1,
arms 2-3-4 and 5-6-7 (upper arm, forearm, hand), pelvis 8, legs 9-10-11 and 12-13-14 (thigh, shin, foot); 15 and 16
keep the original.

Each body part is lofted along its axis from the original's own surface, rings cast inward onto it, rounded and capped
past both ends so a joint stays closed through its swing; hands gain a palm, four fingers and a thumb, feet toes and a
heel, the thighs a hemmed shorts edge, the head a round skull, curved layered hair spikes along the original spikes,
ears, a brow and a nose. Every new triangle takes the record (CLUT, page, flags) of the original face nearest it and
texels and colours from that face, so it samples the same art in the same CLUTs.
"""

from __future__ import annotations

import json
import math
import sys
from pathlib import Path

import bpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from mathutils.geometry import closest_point_on_tri

sys.path.insert(0, str(Path(__file__).resolve().parent))
from better_tomba_pack import read_glb, write_glb

ARMS = ((2, 3, 4), (5, 6, 7))
LEGS = ((9, 10, 11), (12, 13, 14))
RING = 10  # vertices around a limb


class Source:
    """An original part: its faces, records and a BVH over them."""

    def __init__(self, path: Path):
        self.vertices, self.indices, self.extras = read_glb(path)
        self.records = self.extras["records"]
        self.points = [Vector(v["p"]) for v in self.vertices]
        self.faces = [tuple(self.indices[i:i + 3]) for i in range(0, len(self.indices), 3)]
        self.tree = BVHTree.FromPolygons(self.points, self.faces, all_triangles=True, epsilon=0.0)
        unique = {tuple(v["p"]) for v in self.vertices}
        self.centre = sum((Vector(p) for p in unique), Vector()) / len(unique)
        self.unique = [Vector(p) for p in unique]

    def axes(self) -> list[Vector]:
        """Principal axes, longest first."""
        import numpy as np

        pts = np.array([tuple(p) for p in self.unique])
        _, v = np.linalg.eigh(np.cov((pts - pts.mean(0)).T))
        return [Vector(v[:, i]) for i in (2, 1, 0)]

    def span(self, axis: Vector) -> tuple[float, float]:
        d = [p.dot(axis) for p in self.unique]
        return min(d), max(d)

    def radius(self, origin: Vector, direction: Vector, fallback: float) -> float:
        """Distance from `origin` along `direction` to the original's outer surface, cast inward from outside."""
        far = origin + direction * 400.0
        hit, _, _, _ = self.tree.ray_cast(far, -direction, 800.0)
        if hit is None:
            return fallback
        return max((hit - origin).dot(direction), 0.0)


class Mesh:
    """Triangles under construction, wound outward (cross of the edges points out)."""

    def __init__(self):
        self.points: list[Vector] = []
        self.faces: list[tuple[int, int, int]] = []
        self.anchors: list[Vector | None] = []  # a face's texture point on the original, None: its own nearest
        self.anchor: Vector | None = None

    def merge(self, other: Mesh) -> None:
        base = len(self.points)
        self.points += other.points
        self.faces += [(a + base, b + base, c + base) for a, b, c in other.faces]
        self.anchors += [self.anchor] * len(other.faces)

    def add(self, p: Vector) -> int:
        self.points.append(Vector(p))
        return len(self.points) - 1

    def tri(self, a: int, b: int, c: int) -> None:
        self.faces.append((a, b, c))
        self.anchors.append(self.anchor)

    def quad(self, a: int, b: int, c: int, d: int) -> None:
        self.tri(a, b, c)
        self.tri(a, c, d)


def frame(axis: Vector, hint: Vector | None = None) -> tuple[Vector, Vector]:
    """Two unit vectors across `axis`, the first as near `hint` as it can be."""
    hint = hint or (Vector((0, 0, 1)) if abs(axis.z) < 0.9 else Vector((1, 0, 0)))
    u = (hint - axis * hint.dot(axis)).normalized()
    return u, axis.cross(u).normalized()


def tube(mesh: Mesh, centres: list[Vector], radii: list[tuple[float, float]], across: Vector | None = None,
         ring: int = RING, caps: tuple[float, float] = (1.0, 1.0), point: bool = False,
         shapes: list[list[float]] | None = None) -> None:
    """A closed tube through `centres`, elliptical rings (radius along u, along v), domed caps `caps` radii deep (0:
    flat); `point` ends it in a tip; `shapes[s][k]` scales ring s's vertex k."""
    rings = []
    count = len(centres)
    for s, c in enumerate(centres):
        ahead = centres[min(s + 1, count - 1)] - centres[max(s - 1, 0)]
        u, v = frame(ahead.normalized(), across)
        ru, rv = radii[s]
        verts = []
        for k in range(ring):
            a = 2.0 * math.pi * k / ring
            scale = shapes[s][k] if shapes else 1.0
            verts.append(mesh.add(c + (u * (ru * math.cos(a)) + v * (rv * math.sin(a))) * scale))
        rings.append(verts)
    for s in range(count - 1):
        for k in range(ring):
            a, b = rings[s][k], rings[s][(k + 1) % ring]
            c, d = rings[s + 1][(k + 1) % ring], rings[s + 1][k]
            mesh.quad(a, d, c, b)
    for end, sign in ((0, -1.0), (count - 1, 1.0)):
        c = centres[end]
        direction = (centres[-1] - centres[0]).normalized() * sign
        depth = caps[0 if end == 0 else 1]
        r = sum(radii[end]) / 2.0
        if point and end == count - 1:
            tip = mesh.add(c + direction * max(depth * r, 0.5))
        elif depth > 0.0:
            # one mid ring for the dome, then the pole
            mid = []
            for k in range(ring):
                p = mesh.points[rings[end][k]]
                mid.append(mesh.add(c + (p - c) * 0.72 + direction * (depth * r * 0.7)))
            for k in range(ring):
                a, b = rings[end][k], rings[end][(k + 1) % ring]
                cc, d = mid[(k + 1) % ring], mid[k]
                if sign > 0:
                    mesh.quad(a, d, cc, b)
                else:
                    mesh.quad(a, b, cc, d)
            rings_end = mid
            tip = mesh.add(c + direction * (depth * r))
            for k in range(ring):
                a, b = rings_end[k], rings_end[(k + 1) % ring]
                mesh.tri(a, tip, b) if sign > 0 else mesh.tri(a, b, tip)
            continue
        else:
            tip = mesh.add(c)
        for k in range(ring):
            a, b = rings[end][k], rings[end][(k + 1) % ring]
            mesh.tri(a, tip, b) if sign > 0 else mesh.tri(a, b, tip)


def ellipsoid(mesh: Mesh, centre: Vector, axes: tuple[Vector, Vector, Vector], radii: tuple[float, float, float],
              rings: int = 5, ring: int = 8) -> None:
    """A closed ellipsoid: `axes` unit vectors, `radii` along each."""
    a0, a1, a2 = axes
    top = mesh.add(centre + a0 * radii[0])
    bands = []
    for s in range(1, rings):
        t = math.pi * s / rings
        band = []
        for k in range(ring):
            p = 2.0 * math.pi * k / ring
            band.append(mesh.add(centre + a0 * (radii[0] * math.cos(t)) +
                                 a1 * (radii[1] * math.sin(t) * math.cos(p)) +
                                 a2 * (radii[2] * math.sin(t) * math.sin(p))))
        bands.append(band)
    bottom = mesh.add(centre - a0 * radii[0])
    for k in range(ring):
        mesh.tri(top, bands[0][k], bands[0][(k + 1) % ring])
        mesh.tri(bottom, bands[-1][(k + 1) % ring], bands[-1][k])
    for s in range(len(bands) - 1):
        for k in range(ring):
            mesh.quad(bands[s][k], bands[s + 1][k], bands[s + 1][(k + 1) % ring], bands[s][(k + 1) % ring])


def orient(mesh: Mesh, outward_inverted: bool = True) -> None:
    """Winds every face so its edge cross points out of the piece it belongs to, then to the original's convention
    (its edge cross points in)."""
    # Each piece is closed and convex enough that its centroid lies inside.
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
    groups: dict[int, list[int]] = {}
    for i in range(len(mesh.points)):
        groups.setdefault(find(i), []).append(i)
    centre = {g: sum((mesh.points[i] for i in m), Vector()) / len(m) for g, m in groups.items()}
    out = []
    for a, b, c in mesh.faces:
        pa, pb, pc = mesh.points[a], mesh.points[b], mesh.points[c]
        n = (pb - pa).cross(pc - pa)
        outward = n.dot((pa + pb + pc) / 3.0 - centre[find(a)]) > 0.0
        out.append((a, c, b) if outward == outward_inverted else (a, b, c))
    mesh.faces = out


LIGHT = Vector((0.5, -1.0, 0.35)).normalized()  # above, in front and to one side, in the part's frame


def shading(mesh: Mesh, source: Source) -> list[float]:
    """Each point's brightness, 128 = the art as drawn: a key light on its smoothed normal, darkened in its hollows
    (rays out of the surface that hit the part again), scaled so the part keeps the original's mean brightness."""
    normals = [Vector() for _ in mesh.points]
    for a, b, c in mesh.faces:
        n = -(mesh.points[b] - mesh.points[a]).cross(mesh.points[c] - mesh.points[a])  # the original's winding
        for i in (a, b, c):
            normals[i] += n
    tree = BVHTree.FromPolygons(mesh.points, mesh.faces, all_triangles=True, epsilon=0.0)
    reach = max(max(abs(x) for p in source.unique for x in (p - source.centre)) * 0.35, 4.0)
    dirs = [Vector((math.cos(2.4 * k) * math.sqrt(1 - ((k + 0.5) / 16) ** 2),
                    math.sin(2.4 * k) * math.sqrt(1 - ((k + 0.5) / 16) ** 2), (k + 0.5) / 16)) for k in range(16)]
    light = []
    for p, n in zip(mesh.points, normals):
        n = n.normalized() if n.length > 0 else Vector((0, -1, 0))
        u, v = frame(n)
        open_ = 0
        for d in dirs:
            ray = (u * d.x + v * d.y + n * d.z).normalized()
            hit = tree.ray_cast(p + n * 0.25, ray, reach)[0]
            open_ += hit is None
        light.append((0.45 + 0.75 * max(n.dot(-LIGHT), 0.0)) * (0.45 + 0.55 * open_ / len(dirs)))
    original = sum(sum(v["c"]) / 3.0 for v in source.vertices) / len(source.vertices)
    scale = original / (sum(light) / len(light))
    return [min(x * scale, 255.0) for x in light]


def textured(mesh: Mesh, source: Source) -> tuple[list[dict], list[int]]:
    """Every triangle's record and texels from the original face nearest it (or its anchor), its colours shaded."""
    bright = shading(mesh, source)
    vertices, indices = [], []
    for (a, b, c), anchor in zip(mesh.faces, mesh.anchors):
        corners = [mesh.points[a], mesh.points[b], mesh.points[c]]
        centroid = sum(corners, Vector()) / 3.0
        _, _, face, _ = source.tree.find_nearest(anchor if anchor is not None else centroid)
        if face is None:
            continue
        fi = source.faces[face]
        fv = [source.vertices[i] for i in fi]
        fp = [source.points[i] for i in fi]
        for p, i in zip(corners, (a, b, c)):
            if anchor is not None:
                w = barycentric(closest_point_on_tri(anchor, *fp), *fp)
            else:
                # the face's own mapping carried past its edges, as far as half the face again
                w = barycentric(p, *fp)
                w = [max(x, -0.5) for x in w]
                w = [x / sum(w) for x in w]
            t = tuple(sum(w[k] * fv[k]["t"][axis] for k in range(3)) for axis in range(2))
            grey = round(bright[i])
            indices.append(len(vertices))
            vertices.append({"p": tuple(float(round(x)) for x in p), "t": t, "c": (grey, grey, grey), "r": fv[0]["r"]})
    return vertices, indices


def barycentric(p: Vector, a: Vector, b: Vector, c: Vector) -> tuple[float, float, float]:
    v0, v1, v2 = b - a, c - a, p - a
    d00, d01, d11 = v0.dot(v0), v0.dot(v1), v1.dot(v1)
    d20, d21 = v2.dot(v0), v2.dot(v1)
    den = d00 * d11 - d01 * d01
    if abs(den) < 1e-9:
        return (1.0, 0.0, 0.0)
    v = (d11 * d20 - d01 * d21) / den
    w = (d00 * d21 - d01 * d20) / den
    return (1.0 - v - w, v, w)


# ---------------------------------------------------------------------------------------------- body parts

def loft(mesh: Mesh, source: Source, axis: Vector, stations: int, round_: float, caps: tuple[float, float],
         across: Vector | None = None, trim: tuple[float, float] = (0.0, 0.0), hem: bool = False) -> list[Vector]:
    """The original's body lofted along `axis`: rings cast onto its surface, blended `round_` toward their ellipse."""
    lo, hi = source.span(axis)
    lo, hi = lo + (hi - lo) * trim[0], hi - (hi - lo) * trim[1]
    base = source.centre - axis * source.centre.dot(axis)
    u, v = frame(axis, across)
    centres, radii, shapes = [], [], []
    for s in range(stations):
        t = (s + 0.5) / stations
        c = base + axis * (lo + (hi - lo) * t)
        cast = []
        for k in range(RING):
            a = 2.0 * math.pi * k / RING
            d = u * math.cos(a) + v * math.sin(a)
            cast.append(source.radius(c, d, 0.0))
        good = [r for r in cast if r > 0.0]
        fallback = sum(good) / len(good) if good else 4.0
        cast = [r if r > 0.0 else fallback for r in cast]
        # recentre the ring on its own cross-section
        shift = sum(((u * math.cos(2 * math.pi * k / RING) + v * math.sin(2 * math.pi * k / RING)) * cast[k]
                     for k in range(RING)), Vector()) / RING
        c = c + shift
        cast = [max(source.radius(c, u * math.cos(2 * math.pi * k / RING) + v * math.sin(2 * math.pi * k / RING),
                                  fallback), 1.5) for k in range(RING)]
        ru = max(cast[0], cast[RING // 2])
        rv = max(cast[RING // 4], cast[3 * RING // 4])
        ellipse = [1.0 / math.sqrt((math.cos(2 * math.pi * k / RING) / ru) ** 2 +
                                   (math.sin(2 * math.pi * k / RING) / rv) ** 2) for k in range(RING)]
        shapes.append([(1.0 - round_) * cast[k] / ellipse[k] + round_ for k in range(RING)])
        centres.append(c)
        radii.append((ru, rv))
    # no ring thinner than three quarters of the fullest: rounded muscle rather than the original's wedge ends
    full = (max(r[0] for r in radii), max(r[1] for r in radii))
    radii = [(max(ru, full[0] * 0.75), max(rv, full[1] * 0.75)) for ru, rv in radii]
    if hem:
        # a cuff: flared out and turned back under itself
        last = centres[-1]
        ahead = (centres[-1] - centres[-2]).normalized()
        centres += [last + ahead * 2.0, last + ahead * 3.0, last + ahead * 1.5]
        ru, rv = radii[-1]
        radii += [(ru * 1.12, rv * 1.12), (ru * 1.10, rv * 1.10), (ru * 0.9, rv * 0.9)]
        shapes += [shapes[-1]] * 3
        caps = (caps[0], 0.0)
    tube(mesh, centres, radii, across=across, caps=caps, shapes=shapes)
    return centres


def limb(source: Source, axis: Vector, caps=(0.9, 0.9), hem=False, stations=5) -> Mesh:
    mesh = Mesh()
    loft(mesh, source, axis, stations, 0.7, caps, hem=hem)
    return mesh


def hand(source: Source) -> Mesh:
    length, width, thick = source.axes()
    lo, hi = source.span(length)
    if abs(lo) > abs(hi):  # fingers point away from the wrist (the pivot)
        length = -length
        lo, hi = -hi, -lo
    if width.x < 0.0:  # the thumb's side faces forward
        width = -width
    if thick.y < 0.0:  # the palm faces down
        thick = -thick
    mesh = Mesh()
    span = hi - lo
    palm_end = lo + span * 0.58
    base = source.centre - length * source.centre.dot(length)
    # palm: the original's back half, lofted
    centres = []
    radii = []
    for t in (0.06, 0.3, 0.55):
        c = base + length * (lo + span * t)
        rw = max(source.radius(c, width, 4.0), source.radius(c, -width, 4.0))
        rt = max(min(source.radius(c, thick, 3.0), source.radius(c, -thick, 3.0)), 2.5)
        centres.append(c)
        radii.append((rw * 0.95, rt * 0.9))
    tube(mesh, centres, radii, across=width, caps=(0.6, 0.5))
    w = radii[-1][0]
    finger_r = max(w / 4.2, 1.6)
    knuckle = base + length * palm_end
    lengths = (0.92, 1.0, 0.95, 0.8)
    reach = (hi - palm_end) + span * 0.12
    for f, scale in enumerate(lengths):
        off = (-0.75 + 0.5 * f) * w
        start = knuckle + width * off - length * (finger_r * 0.8)
        segs = []
        curl = 0.0
        p = Vector(start)
        d = Vector(length)
        segs.append(p.copy())
        for s, frac in enumerate((0.45, 0.32, 0.23)):
            curl += 0.22
            d = (length * math.cos(curl) + thick * math.sin(curl)).normalized()
            p = p + d * (reach * scale * frac)
            segs.append(p.copy())
        rs = [(finger_r, finger_r * 0.85), (finger_r * 0.95, finger_r * 0.8), (finger_r * 0.85, finger_r * 0.72),
              (finger_r * 0.75, finger_r * 0.65)]
        tube(mesh, segs, rs, across=width, ring=6, caps=(0.3, 0.9))
    # thumb: from the palm's forward side, out and along
    root = base + length * (lo + span * 0.3) + width * (w * 0.75)
    d1 = (length * 0.55 + width * 0.6 + thick * 0.35).normalized()
    j1 = root + d1 * (reach * 0.45)
    d2 = (length * 0.85 + width * 0.25 + thick * 0.45).normalized()
    j2 = j1 + d2 * (reach * 0.38)
    tube(mesh, [root, j1, j2], [(finger_r * 1.2, finger_r), (finger_r * 1.05, finger_r * 0.9),
                                (finger_r * 0.9, finger_r * 0.8)], across=width, ring=6, caps=(0.4, 0.9))
    return mesh


def foot(source: Source) -> Mesh:
    # x forward (toes), y down (sole), z across
    forward, down, across = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
    mesh = Mesh()
    lo, hi = source.span(forward)
    span = hi - lo
    sole = max(p.y for p in source.unique)
    zmid = source.centre.z
    centres, radii = [], []
    for t in (0.05, 0.22, 0.42, 0.62, 0.8, 0.9):
        x = lo + span * t
        probe = Vector((x, sole - 2.0, zmid))
        top = sole - 2.0 - source.radius(probe, -down, 4.0)
        top = min(top, sole - 4.0)
        left = source.radius(Vector((x, (top + sole) / 2.0, zmid)), across, 5.0)
        right = source.radius(Vector((x, (top + sole) / 2.0, zmid)), -across, 5.0)
        c = Vector((x, (top + sole) / 2.0, zmid + (left - right) / 2.0))
        centres.append(c)
        radii.append((max((sole - top) / 2.0, 2.0), max((left + right) / 2.0, 3.0)))
    full = (max(r[0] for r in radii), max(r[1] for r in radii))
    radii = [(max(h, full[0] * 0.4), max(w, full[1] * 0.7)) for h, w in radii]
    tube(mesh, centres, radii, across=down, caps=(0.8, 0.5))
    # heel: a round pad under the back
    ellipsoid(mesh, centres[0] + down * (radii[0][0] * 0.35) + forward * (span * 0.03), (forward, down, across),
              (span * 0.11, radii[0][0] * 0.75, radii[0][1] * 0.85))
    # toes along the front, the big one on the inside (the body's middle is z = 0)
    inner = -1.0 if zmid > 0.0 else 1.0
    ball = centres[4]
    rw = radii[4][1]
    toe_r = max(rw / 4.6, 1.5)
    for k, size in enumerate((1.3, 1.0, 0.9, 0.8, 0.7)):
        z = inner * rw * (0.72 - 0.36 * k)
        start = Vector((ball.x - span * 0.04, sole - toe_r * size * 0.95, ball.z + z))
        reach = (hi - start.x) * (1.0 - 0.07 * k) + toe_r * 0.5
        mid = start + forward * (reach * 0.55) - down * (toe_r * 0.15)
        end = start + forward * reach + down * (toe_r * 0.25)
        r = toe_r * size
        tube(mesh, [start, mid, end], [(r * 0.85, r), (r * 0.8, r * 0.9), (r * 0.7, r * 0.8)], across=down, ring=6,
             caps=(0.3, 0.9))
    return mesh


def head(source: Source) -> Mesh:
    mesh = Mesh()
    centre = source.centre
    dists = sorted((p - centre).length for p in source.unique)
    radius = dists[len(dists) // 2]
    forward, down, across = Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))
    # skull: a sphere pulled onto the original, the spikes cut off, then smoothed
    sphere = Mesh()
    ellipsoid(sphere, centre, (down, forward, across), (radius, radius, radius), rings=8, ring=12)
    dirs = [(p - centre).normalized() for p in sphere.points]
    r = [min(max(source.radius(centre, d, radius), radius * 0.8), radius * 1.25) for d in dirs]
    near: list[set[int]] = [set() for _ in sphere.points]
    for f in sphere.faces:
        for a in f:
            near[a].update(f)
    for _ in range(2):
        r = [0.5 * r[i] + 0.5 * sum(r[j] for j in near[i]) / len(near[i]) for i in range(len(r))]
    sphere.points = [centre + d * x for d, x in zip(dirs, r)]
    mesh.merge(sphere)
    # hair spikes: the original's points well outside the skull, each a curved spike over a shorter one behind it
    tips = [p for p in source.unique if (p - centre).length > radius * 1.3 and (p - centre).dot(forward) < radius * 0.3]
    for tip in tips:
        out = (tip - centre).normalized()
        side = out.cross(down).normalized() if abs(out.dot(down)) < 0.9 else across
        flat = side.cross(out).normalized()
        length = (tip - centre).length - radius * 0.85
        bend = (-forward * 0.7 + down * 0.3).normalized()
        bend = (bend - out * bend.dot(out)).normalized()
        for scale, lift in ((1.0, 0.0), (0.7, -0.18)):
            root = centre + out * (radius * 0.85) + flat * (lift * radius)
            mid = root + out * (length * scale * 0.5) + bend * (length * scale * 0.08)
            end = root + out * (length * scale) + bend * (length * scale * 0.25)
            w = radius * 0.42 * scale
            tube(mesh, [root, mid, end], [(w, w * 0.5), (w * 0.62, w * 0.32), (w * 0.22, w * 0.14)], across=side,
                 ring=4, caps=(0.0, 0.5), point=True)
    # ears, painted on the sides: a shell over the painting, its texture the painting's middle
    for s_ in (-1.0, 1.0):
        side = across * s_
        at = centre + side * source.radius(centre, side, radius) + down * (radius * 0.1)
        mesh.anchor = at
        ellipsoid(mesh, at + side * (radius * 0.04), (down, forward, side),
                  (radius * 0.3, radius * 0.19, radius * 0.09), rings=4, ring=8)
        mesh.anchor = None

    def front(height: float, off: float = 0.0) -> Vector:
        """The face's surface straight ahead of the skull's axis at `height` below the centre, `off` across."""
        at = centre + down * height + across * off
        return at + forward * source.radius(at, forward, radius * 0.8)

    # brows: a ridge over each eye; the eyes sit a tenth of the skull below its centre, either side of the bangs
    for s_ in (-1.0, 1.0):
        brow = front(-radius * 0.06, s_ * radius * 0.3)
        mesh.anchor = brow
        ellipsoid(mesh, brow - forward * (radius * 0.03), (across, forward, down),
                  (radius * 0.2, radius * 0.07, radius * 0.05), rings=3, ring=6)
    # nose, mouth and chin, skin from beside them
    nose = front(radius * 0.36)
    mesh.anchor = front(radius * 0.36, radius * 0.3)
    ellipsoid(mesh, nose, (forward, down, across), (radius * 0.13, radius * 0.11, radius * 0.09), rings=3, ring=6)
    chin = front(radius * 0.85)
    mesh.anchor = chin
    ellipsoid(mesh, chin - forward * (radius * 0.08), (forward, down, across),
              (radius * 0.14, radius * 0.1, radius * 0.26), rings=3, ring=8)
    mesh.anchor = None
    return mesh


# ---------------------------------------------------------------------------------------------- main

def build(part: int, source: Source) -> Mesh | None:
    if part == 1:
        return head(source)
    if part in (4, 7):
        return hand(source)
    if part in (11, 14):
        return foot(source)
    if part in (2, 3, 5, 6):
        return limb(source, Vector((0, 0, 1)), caps=(0.9, 0.9))
    if part in (9, 12):
        return limb(source, Vector((0, 1, 0)), caps=(0.8, 0.0), hem=True)
    if part in (10, 13):
        return limb(source, Vector((0, 1, 0)), caps=(0.9, 0.6))
    if part in (0, 8):
        return limb(source, Vector((0, 1, 0)), caps=(0.5, 0.5), stations=6)
    return None


def main() -> int:
    argv = sys.argv[sys.argv.index("--") + 1:]
    source_dir, out_dir = Path(argv[0]), Path(argv[1])
    exported = json.loads((source_dir / "slots.json").read_text())
    for slot in exported["slots"]:
        part = int(slot["slot"].rsplit("part", 1)[1])
        source = Source(source_dir / slot["file"])
        mesh = build(part, source)
        if mesh is None:
            continue
        orient(mesh)
        vertices, indices = textured(mesh, source)
        write_glb(out_dir / f"{slot['slot']}.glb", vertices, indices)
        print(f"{slot['slot']}: {len(source.faces)} -> {len(indices) // 3} triangles")
    return 0


if __name__ == "__main__":
    bpy.ops.wm.read_factory_settings(use_empty=True)
    raise SystemExit(main())
