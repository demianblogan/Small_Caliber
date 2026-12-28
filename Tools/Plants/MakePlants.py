# Makes the models of trees and bushes from nothing but random numbers: leaf by leaf. The same numbers come out every time, so
# a model changes only when this file does.
#
#   python MakePlants.py <folder>
#
# Every plant is a .glb file with the nodes Trunk (only trees) and Crown. The colors are in a small texture, the palette: a
# column for each color, darker at the top and brighter at the bottom.
#
# What the camera of the game cannot see is left out: it always looks from above. Leaves are few and large, because small ones
# shimmer. Needs numpy; Blender brings a Python with it, see MakePlants.ps1.
#
# Z is up here; the file has Y up, as the game. Lengths are in meters.

import json
import math
import struct
import sys
import zlib
from pathlib import Path

import numpy

PALETTE_COLUMNS = 8
PALETTE_SIZE = 64      # In pixels
MAX_BRIGHTNESS = 2.0   # Of the last row of the palette


def Normalize(vectors):
    return vectors / numpy.maximum(numpy.linalg.norm(vectors, axis=-1, keepdims=True), 1e-6)


def Repeat(vector, count):
    return numpy.repeat(numpy.asarray(vector, float)[None], count, 0)


def MakeIcosphere(subdivisions):
    """The corners of a round thing with the radius 1 and its triangles."""
    t = (1 + math.sqrt(5)) / 2
    corners = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t),
               (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    triangles = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2),
                 (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11),
                 (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    corners = [numpy.array(corner) / math.hypot(*corner) for corner in corners]
    for _ in range(subdivisions):
        middles = {}

        def FindMiddle(a, b):
            key = (min(a, b), max(a, b))
            if key not in middles:
                middles[key] = len(corners)
                corners.append(Normalize(corners[a] + corners[b]))
            return middles[key]

        smaller = []
        for a, b, c in triangles:
            ab, bc, ca = FindMiddle(a, b), FindMiddle(b, c), FindMiddle(c, a)
            smaller += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        triangles = smaller
    return numpy.array(corners), numpy.array(triangles)


class Palette:
    """In linear numbers."""

    def __init__(self, *colors):
        assert len(colors) <= PALETTE_COLUMNS
        self.colors = numpy.array(colors, float)

    def MakePicture(self):
        brightness = (numpy.arange(PALETTE_SIZE) + 0.5) / PALETTE_SIZE * MAX_BRIGHTNESS
        columns = numpy.minimum(numpy.arange(PALETTE_SIZE) * PALETTE_COLUMNS // PALETTE_SIZE, len(self.colors) - 1)
        color = numpy.clip(self.colors[columns][None] * brightness[:, None, None], 0, 1)
        color = numpy.where(color <= 0.0031308, color * 12.92, 1.055 * color ** (1 / 2.4) - 0.055)
        # Alpha is the amount of paint: a plant has none.
        return numpy.concatenate([color * 255 + 0.5, numpy.zeros((PALETTE_SIZE, PALETTE_SIZE, 1))], 2).astype(numpy.uint8)


class Mesh:
    def __init__(self):
        self.positions, self.normals, self.places, self.triangles = [], [], [], []
        self.count = 0

    def Add(self, positions, normals, column, brightness, triangles):
        """The column of the palette and the brightness are given for every corner."""
        self.positions.append(positions)
        self.normals.append(Normalize(normals))
        self.places.append(numpy.stack([(column + 0.5) / PALETTE_COLUMNS,
                                        numpy.clip(brightness / MAX_BRIGHTNESS, 0.01, 0.99)], 1))
        self.triangles.append(triangles + self.count)
        self.count += len(positions)

    def AddFigures(self, corners, triangles, directions, across, out, points, sizes, shade, column, brightness):
        """Many flat things of the same shape. Corners: across the thing, along it and out of its surface."""
        count = len(points)
        positions = numpy.stack([points + (across * x + directions * y + out * z) * sizes for x, y, z in corners], 1)
        first = numpy.arange(count)[:, None, None] * len(corners)
        triangles = (first + numpy.array(triangles)[None]).reshape(-1, 3)

        # The video card draws only the front of a triangle. It has to be the side that the camera sees from above.
        flat = positions.reshape(-1, 3)
        a, b, c = (flat[triangles[:, corner]] for corner in range(3))
        front = numpy.repeat(Normalize(shade) + (0, 0, 0.8), len(triangles) // count, 0)
        isTurned = (numpy.cross(b - a, c - a) * front).sum(1) < 0
        triangles[isTurned] = triangles[isTurned][:, ::-1]

        normals = numpy.repeat((shade + out * 0.55)[:, None], len(corners), 1).reshape(-1, 3)
        self.Add(flat, normals, numpy.repeat(column, len(corners)), brightness.reshape(-1), triangles)

    def AddLeaves(self, points, directions, out, lengths, ratio, shade, column, brightness):
        """Pointed leaves that are folded along the middle and hang down a little."""
        directions = Normalize(directions)
        out = Normalize(out - directions * (out * directions).sum(1, keepdims=True))
        droop, half = 0.25, 0.95 * ratio
        corners = [(0, 0, 0), (-half, 0.45, -droop * 0.2), (0, 0.45, -droop * 0.2 - 0.24 * ratio),
                   (half, 0.45, -droop * 0.2), (0, 1, -droop)]
        vary = numpy.array([0.75, 0.95, 0.85, 1.0, 1.12])
        self.AddFigures(corners, [(0, 2, 1), (0, 3, 2), (1, 2, 4), (2, 3, 4)], directions, numpy.cross(directions, out), out,
                        points, lengths[:, None], shade, column, brightness[:, None] * vary)

    def AddFlower(self, random, point, out, radius, petals, middle):
        """Five petals and a yellow middle. The camera should see its face, so it turns up a little."""
        face = Normalize(out + (0, 0, 0.9))
        side = Normalize(numpy.cross(face, (0.9, 0.2, 0.1)))
        other = numpy.cross(face, side)
        angles = numpy.arange(5) * 2 * math.pi / 5 + random.uniform(0, 6)
        directions = side * numpy.cos(angles)[:, None] + other * numpy.sin(angles)[:, None] + face * 0.25
        corners = [(0, 0, 0), (-0.42, 0.6, 0), (0.42, 0.6, 0), (0, 1, 0)]
        directions = Normalize(directions)
        outs = Normalize(Repeat(face, 5) - directions * (directions @ face)[:, None])
        self.AddFigures(corners, [(0, 2, 1), (1, 2, 3)], directions, numpy.cross(directions, outs), outs,
                        Repeat(point + out * 0.09, 5), numpy.full((5, 1), radius), Repeat(face, 5), numpy.full(5, petals),
                        numpy.outer(numpy.full(5, random.uniform(0.85, 1.1)), (0.75, 1.0, 1.0, 1.1)))
        self.AddBall(point + out * 0.10, numpy.full(3, radius * 0.3), middle, 1.0, 0)

    def AddBall(self, center, radii, column, brightness, subdivisions):
        corners, triangles = MakeIcosphere(subdivisions)
        self.Add(corners * radii + center, corners / radii, numpy.full(len(corners), column),
                 numpy.full(len(corners), brightness), triangles)

    def AddLimb(self, random, path, radii, column, sides=10, flare=0.0, dark=None):
        """A trunk or a branch. Flare makes it wider at the ground, dark is the color of the marks on a birch."""
        path = numpy.array(path, float)
        length = numpy.linalg.norm(numpy.diff(path, axis=0), axis=1).sum()
        rings = max(3, int(length / (0.12 if dark is not None else 0.35)))
        t = numpy.linspace(0, len(path) - 1, rings)
        middles = numpy.stack([numpy.interp(t, range(len(path)), path[:, axis]) for axis in range(3)], 1)
        width = numpy.interp(t, range(len(path)), radii)
        along = Normalize(numpy.gradient(middles, axis=0))
        side = Normalize(numpy.cross(along, (1.0, 0.1, 0)))
        other = numpy.cross(along, side)
        angles = numpy.arange(sides) * 2 * math.pi / sides
        out = side[:, None] * numpy.cos(angles)[None, :, None] + other[:, None] * numpy.sin(angles)[None, :, None]
        foot = numpy.exp(-numpy.maximum(middles[:, 2], 0) / 0.28)[:, None]
        roots = 1 + flare * foot * (0.55 + 0.45 * numpy.sin(angles * 5 + 1)[None])
        positions = middles[:, None] + out * (width[:, None] * roots)[:, :, None]

        columns = numpy.full((rings, sides), column)
        if dark is not None:
            for ring in range(rings):
                if random.random() < 0.4:
                    columns[ring, (random.integers(sides) + numpy.arange(random.integers(3, 6))) % sides] = dark
        ring, corner = numpy.arange(rings - 1)[:, None] * sides, numpy.arange(sides)[None]
        following = (corner + 1) % sides
        triangles = numpy.stack([ring + corner, ring + following, ring + sides + following, ring + corner,
                                 ring + sides + following, ring + sides + corner], -1).reshape(-1, 3)
        self.Add(positions.reshape(-1, 3), out.reshape(-1, 3), columns.reshape(-1),
                 random.uniform(0.75, 1.2, rings * sides), triangles)


def MakeRing(random, count, distance, height, radius, flatness, jitter=0.18, turn=0.0):
    """Lumps of a crown in a circle: the middle and the three radii of each."""
    lumps = []
    for index in range(count):
        angle = turn + index * 2 * math.pi / count + random.uniform(-0.2, 0.2)
        size = radius * random.uniform(1 - jitter, 1 + jitter)
        lumps.append(((math.cos(angle) * distance, math.sin(angle) * distance, height + random.uniform(-0.2, 0.2)),
                      (size, size, size * flatness)))
    return lumps


def AddCrown(mesh, random, lumps, count, leaf, ratio, columns, core, lift=0.95, down=0.55, tones=(1.0,)):
    """Covers the lumps with leaves. Returns where the leaves are and which way is out there, for flowers."""
    centers = numpy.array([lump[0] for lump in lumps], float)
    radii = numpy.array([lump[1] for lump in lumps], float)
    for center, radius in zip(centers, radii):
        mesh.AddBall(center, radius * 0.84, core, 1.0, 1)  # Dark, seen between the leaves

    # Large lumps get more leaves.
    area = radii[:, 0] * radii[:, 1] + radii[:, 2] * (radii[:, 0] + radii[:, 1])
    lump = random.choice(len(lumps), count, p=area / area.sum())
    way = Normalize(random.normal(size=(count, 3)))
    points = centers[lump] + way * radii[lump] * random.uniform(0.86, 1.06, (count, 1))
    out = Normalize(way / radii[lump])

    # Nobody sees leaves inside of another lump or below the crown.
    isSeen = out[:, 2] > -0.3
    for index, (center, radius) in enumerate(zip(centers, radii)):
        isSeen &= (lump == index) | ((((points - center) / radius) ** 2).sum(1) > 0.8)
    points, out, lump = points[isSeen], out[isSeen], lump[isSeen]
    count = len(points)

    side = Normalize(numpy.cross(out, random.normal(size=(count, 3))))
    directions = Normalize(side + out * lift - numpy.array((0, 0, down)) * (1 - numpy.abs(out[:, 2:])) * 1.2)
    sizes = leaf * random.uniform(0.75, 1.25, count)
    # The light should show the shape of the whole crown and not only of single leaves.
    shade = Normalize(out * 0.7 + Normalize(points - centers.mean(0)) * 0.6)
    height = (points[:, 2] - points[:, 2].min()) / numpy.ptp(points[:, 2])
    brightness = random.uniform(0.75, 1.25, count) * (0.42 + 0.45 * height + 0.42 * numpy.clip(out[:, 2], 0, 1))
    brightness = brightness * numpy.array(tones)[lump % len(tones)]
    column = random.choice(columns, count)
    starts = points - directions * sizes[:, None] * 0.35
    outs = out + random.normal(size=(count, 3)) * 0.25
    mesh.AddLeaves(starts, directions, outs, sizes, ratio, shade, column, brightness)
    return points, out


# --- The plants --------------------------------------------------------------

def MakeOak():
    palette = Palette((.040, .130, .026), (.052, .155, .030), (.032, .105, .024), (.008, .026, .007), (.13, .075, .04))
    random = numpy.random.default_rng(4)
    lumps = (MakeRing(random, 7, 2.35, 3.2, 1.0, 0.7, 0.2) + MakeRing(random, 5, 1.25, 4.3, 0.92, 0.75, 0.15, 0.5) +
             [((0.1, 0, 5.1), (0.9, 0.9, 0.7))])
    trunk, crown = Mesh(), Mesh()
    trunk.AddLimb(random, [(0, 0, -0.1), (0.05, 0, 1.2), (0, 0.05, 2.4), (0, 0, 4.2)], [0.46, 0.36, 0.32, 0.15], 4, 12, 0.75)
    for index, (center, _) in enumerate(lumps[:7]):
        trunk.AddLimb(random, [(0, 0, 1.7 + 0.1 * index), numpy.array(center) * (0.55, 0.55, 0.8), center],
                      [0.19, 0.13, 0.06], 4, 6)
    AddCrown(crown, random, lumps, 3400, 0.50, 0.36, (0, 1, 2), 3, tones=(1, 1.45, 0.8, 1.2))
    return palette, trunk, crown


def MakePine():
    """Flat clouds of needles at different heights, with the trunk between them."""
    palette = Palette((.058, .135, .040), (.074, .160, .046), (.046, .112, .036), (.012, .030, .010), (.20, .095, .045))
    random = numpy.random.default_rng(12)
    clouds = [((1.75, 0.35, 3.5), 1.05), ((-1.35, 1.25, 3.9), 1.0), ((-0.75, -1.55, 3.3), 1.05), ((0.75, 1.45, 4.7), 0.85),
              ((-1.0, -0.15, 5.1), 0.85), ((0.75, -0.65, 5.4), 0.95), ((0.0, 0.25, 6.1), 1.05)]
    lumps = [(center, (radius, radius, radius * 0.42)) for center, radius in clouds]
    trunk, crown = Mesh(), Mesh()
    trunk.AddLimb(random, [(0, 0, -0.1), (0.1, 0.05, 2), (-0.05, 0.1, 4), (0, 0.2, 6)], [0.40, 0.30, 0.22, 0.07], 4, 12, 0.6)
    for center, _ in clouds[:6]:
        trunk.AddLimb(random, [(0, 0.05, center[2] - 0.9), numpy.array(center) * (0.6, 0.6, 1) - (0, 0, 0.35), center],
                      [0.13, 0.09, 0.05], 4, 6)
    AddCrown(crown, random, lumps, 3600, 0.44, 0.15, (0, 1, 2), 3, lift=1.5, down=0.2)
    return palette, trunk, crown


def MakeBirch():
    palette = Palette((.150, .270, .045), (.185, .310, .055), (.120, .230, .040), (.030, .065, .012), (.86, .84, .78), (.03, .028, .025))
    random = numpy.random.default_rng(6)
    trunk, crown, lumps = Mesh(), Mesh(), []
    for x, y, z in ((-0.50, 0.25, 4.1), (0.55, 0.35, 3.6), (0.05, -0.55, 3.2)):
        trunk.AddLimb(random, [(x * 0.12, y * 0.12, -0.1), (x * 0.45, y * 0.45, z * 0.45), (x, y, z + 0.35)],
                      [0.115, 0.085, 0.03], 4, 8, 0.3, dark=5)
        lumps += [((x, y, z), (0.52, 0.52, 0.62)), ((x * 1.15 + 0.3, y * 1.1 - 0.25, z - 0.75), (0.42, 0.42, 0.55)),
                  ((x * 1.15 - 0.3, y * 1.2 + 0.2, z - 0.95), (0.42, 0.42, 0.55))]
    AddCrown(crown, random, lumps, 2300, 0.26, 0.40, (0, 1, 2), 3, down=1.3)
    return palette, trunk, crown


def MakeSpruce():
    """Skirts of needles one above the other; from above every skirt is a star."""
    palette = Palette((.036, .108, .034), (.047, .132, .041), (.028, .088, .029), (.006, .020, .007), (.12, .07, .045))
    random = numpy.random.default_rng(9)
    trunk, crown = Mesh(), Mesh()
    trunk.AddLimb(random, [(0, 0, -0.1), (0, 0, 4.6)], [0.13, 0.03], 4, 8, 0.4)
    skirts = 7
    for skirt in range(skirts):
        share = skirt / (skirts - 1)
        top, width, height = 1.25 + 3.5 * share, 1.45 * (1 - share) + 0.30, 0.95 - 0.3 * share
        count = int(420 * (1 - share) + 90)
        angles = random.uniform(0, 2 * math.pi, count)
        reach = numpy.sqrt(random.uniform(0.03, 1, count))
        away = width * reach * (0.80 + 0.26 * numpy.cos(angles * 8 + skirt * 1.3))
        cosine, sine = numpy.cos(angles), numpy.sin(angles)
        points = numpy.stack([cosine * away, sine * away, top - height * reach ** 1.3], 1)
        slope = numpy.stack([cosine, sine, numpy.full(count, -0.55)], 1)
        out = Normalize(numpy.stack([cosine * 0.6, sine * 0.6, numpy.ones(count)], 1))
        side = numpy.stack([-sine, cosine, numpy.zeros(count)], 1) * random.normal(size=(count, 1)) * 0.45
        sizes = 0.40 * random.uniform(0.8, 1.2, count)
        crown.AddLeaves(points - Normalize(slope) * sizes[:, None] * 0.5, slope + side, out, sizes, 0.19, out,
                        random.integers(3, size=count),
                        (0.22 + 1.05 * reach ** 1.6) * random.uniform(0.85, 1.15, count))
        crown.AddBall(numpy.array([0, 0, top - height * 0.62]), numpy.array([width * 0.6, width * 0.6, height * 0.42]), 3,
                      1.0, 1)
    return palette, trunk, crown


def MakeHazel():
    """Wide, with large round leaves."""
    palette = Palette((.058, .138, .024), (.074, .165, .028), (.046, .115, .021), (.008, .022, .005))
    random = numpy.random.default_rng(21)
    lumps = MakeRing(random, 5, 0.72, 0.62, 0.58, 0.9) + [((0.05, 0, 1.15), (0.68, 0.68, 0.52))]
    crown = Mesh()
    AddCrown(crown, random, lumps, 1100, 0.36, 0.58, (0, 1, 2), 3, lift=0.7)
    return palette, None, crown


def MakeDogRose():
    palette = Palette((.038, .115, .028), (.050, .140, .034), (.008, .024, .007), (.78, .50, .54), (.70, .48, .06))
    random = numpy.random.default_rng(22)
    lumps = MakeRing(random, 5, 0.55, 0.42, 0.5, 0.95) + [((0, 0.05, 0.7), (0.58, 0.58, 0.5))]
    crown = Mesh()
    points, out = AddCrown(crown, random, lumps, 1500, 0.22, 0.42, (0, 1), 2)
    placed = []
    for index in random.permutation(len(points)):
        if out[index][2] > 0.05 and all(numpy.linalg.norm(points[index] - other) > 0.22 for other in placed):
            placed.append(points[index])
            crown.AddFlower(random, points[index], out[index], 0.16, 3, 4)
        if len(placed) == 16:
            break
    return palette, None, crown


def MakeJuniper():
    """A bunch of upright tips of needles."""
    palette = Palette((.125, .195, .085), (.155, .230, .105), (.100, .165, .070), (.026, .045, .018))
    random = numpy.random.default_rng(23)
    lumps = [((x * 1.25, y * 1.25, z * 0.95), (0.36, 0.36, z * 1.1)) for x, y, z in
             ((0, 0, 0.85), (0.42, 0.12, 0.62), (-0.36, 0.28, 0.70), (-0.22, -0.42, 0.58), (0.28, -0.38, 0.50), (0.08, 0.50, 0.52))]
    crown = Mesh()
    AddCrown(crown, random, lumps, 2000, 0.27, 0.17, (0, 1, 2), 3, lift=0.5, down=-1.6)
    return palette, None, crown


PLANTS = {
    "Oak": MakeOak,
    "Pine": MakePine,
    "Birch": MakeBirch,
    "Spruce": MakeSpruce,
    "Hazel": MakeHazel,
    "DogRose": MakeDogRose,
    "Juniper": MakeJuniper,
}


# --- The files ---------------------------------------------------------------

def MakePNG(pixels):
    height, width, _ = pixels.shape
    rows = numpy.concatenate([numpy.zeros((height, 1), numpy.uint8), pixels.reshape(height, -1)], 1)

    def Chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + Chunk(b"IHDR", header) + Chunk(b"IDAT", zlib.compress(rows.tobytes(), 9)) +
            Chunk(b"IEND", b""))


class ModelFile:
    def __init__(self):
        self.numbers = b""
        self.description = {"asset": {"version": "2.0", "generator": "MakePlants.py"}, "scene": 0, "scenes": [{"nodes": []}],
                            "nodes": [], "meshes": [], "accessors": [], "bufferViews": [], "images": [], "textures": []}

    def _AddBytes(self, data):
        self.numbers += b"\0" * (-len(self.numbers) % 4)
        self.description["bufferViews"].append({"buffer": 0, "byteOffset": len(self.numbers), "byteLength": len(data)})
        self.numbers += data
        return len(self.description["bufferViews"]) - 1

    def _AddNumbers(self, values, componentType, kind, **more):
        self.description["accessors"].append({"bufferView": self._AddBytes(values.tobytes()), "componentType": componentType,
                                              "count": len(values), "type": kind, **more})
        return len(self.description["accessors"]) - 1

    def AddNode(self, name, mesh):
        FLOAT, UNSIGNED = 5126, 5125
        positions = numpy.concatenate(mesh.positions)[:, [0, 2, 1]] * (1, 1, -1)
        normals = numpy.concatenate(mesh.normals)[:, [0, 2, 1]] * (1, 1, -1)
        # The palette has no dents, so any direction along the surface will do.
        isUpright = numpy.abs(normals[:, 1:2]) > 0.9
        tangents = Normalize(numpy.cross(normals, numpy.where(isUpright, (1.0, 0, 0), (0, 1.0, 0))))
        tangents = numpy.concatenate([tangents, numpy.ones((len(tangents), 1))], 1)
        positions = positions.astype(numpy.float32)
        attributes = {
            "POSITION": self._AddNumbers(positions, FLOAT, "VEC3", min=positions.min(0).tolist(),
                                         max=positions.max(0).tolist()),
            "NORMAL": self._AddNumbers(normals.astype(numpy.float32), FLOAT, "VEC3"),
            "TANGENT": self._AddNumbers(tangents.astype(numpy.float32), FLOAT, "VEC4"),
            "TEXCOORD_0": self._AddNumbers(numpy.concatenate(mesh.places).astype(numpy.float32), FLOAT, "VEC2"),
        }
        indices = self._AddNumbers(numpy.concatenate(mesh.triangles).astype(numpy.uint32).reshape(-1), UNSIGNED, "SCALAR")
        self.description["meshes"].append(
            {"name": name, "primitives": [{"attributes": attributes, "indices": indices, "material": 0}]})
        self.description["scenes"][0]["nodes"].append(len(self.description["nodes"]))
        self.description["nodes"].append({"name": name, "mesh": len(self.description["meshes"]) - 1})

    def AddTexture(self, pixels):
        self.description["images"].append({"bufferView": self._AddBytes(MakePNG(pixels)), "mimeType": "image/png"})
        self.description["textures"].append({"source": len(self.description["images"]) - 1})
        return {"index": len(self.description["textures"]) - 1}

    def Save(self, path):
        self.numbers += b"\0" * (-len(self.numbers) % 4)
        self.description["buffers"] = [{"byteLength": len(self.numbers)}]
        text = json.dumps(self.description, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        size = 12 + 8 + len(text) + 8 + len(self.numbers)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, size) + struct.pack("<I4s", len(text), b"JSON") + text +
                         struct.pack("<I4s", len(self.numbers), b"BIN\0") + self.numbers)


def Main():
    folder = Path(sys.argv[1])
    for name, make in PLANTS.items():
        palette, trunk, crown = make()
        file = ModelFile()
        if trunk is not None:
            file.AddNode("Trunk", trunk)
        file.AddNode("Crown", crown)

        def MakePlain(*color):
            return numpy.full((4, 4, 4), color, numpy.uint8)

        file.description["materials"] = [{
            "pbrMetallicRoughness": {
                "baseColorTexture": file.AddTexture(palette.MakePicture()),
                "metallicRoughnessTexture": file.AddTexture(MakePlain(255, 215, 0, 255)),  # Open to the sky, rough
            },
            "normalTexture": file.AddTexture(MakePlain(128, 128, 255, 255)),
        }]
        path = folder / f"{name}.glb"
        file.Save(path)
        triangles = sum(len(part) for mesh in (trunk, crown) if mesh is not None for part in mesh.triangles)
        print(f"{name}: {triangles} triangles, {path.stat().st_size // 1024} KB")


Main()
