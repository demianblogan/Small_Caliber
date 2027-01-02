# Makes the models of trees and bushes from nothing but random numbers: leaf by leaf. The same numbers come out every time, so
# a model changes only when this file does.
#
#   python MakePlants.py <folder> [<names of the plants, without them all are made>]
#
# Every plant is a .glb file with the nodes Trunk (only trees) and Crown. The colors are in a small texture, the palette: a
# column for each color, darker at the top and brighter at the bottom.
#
# What neither the camera of the game nor the sun can see is left out: both always look from above. In a forest that saves the
# video card a third of its work. Leaves are few and large, because small ones shimmer. They lie over each other like tiles on
# lumps that are only a little darker, so that no holes are seen between them.
#
# Needs numpy; Blender brings a Python with it, see MakePlants.ps1.
#
# Z is up here; the file has Y up, as the game. Lengths are in meters.

import math
import sys
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path

import numpy

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "Models"))
from PaletteModel import MakeIcosphere, Mesh, Normalize, Palette, Repeat, SaveModel


class PlantMesh(Mesh):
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
        """Pointed leaves that hang down a little. The widest place is near the stalk: a rhombus would look like a square."""
        directions = Normalize(directions)
        out = Normalize(out - directions * (out * directions).sum(1, keepdims=True))
        half = ratio * 0.62
        corners = [(0, 0, -0.02), (-half, 0.26, -0.05), (half, 0.26, -0.05), (-half * 0.78, 0.58, -0.10),
                   (half * 0.78, 0.58, -0.10), (0, 1.12, -0.30)]
        vary = numpy.array([0.62, 0.88, 0.94, 0.98, 1.04, 1.2])
        self.AddFigures(corners, [(0, 2, 1), (1, 2, 4), (1, 4, 3), (3, 4, 5)], directions, numpy.cross(directions, out), out,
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


def SpreadPoints(random, count):
    """Points on a ball with the radius 1, about equally far from each other."""
    index = numpy.arange(count) + 0.5
    height = 1 - 2 * index / count
    angles = index * 2.399963 + random.uniform(0, 6)  # The golden angle
    away = numpy.sqrt(1 - height ** 2)
    points = numpy.stack([numpy.cos(angles) * away, numpy.sin(angles) * away, height], 1)
    return Normalize(points + random.normal(size=points.shape) * 0.35 / math.sqrt(count))


class Crown:
    """Lumps of leaves. The light on them shows the shape of the whole crown and not only of single leaves."""

    def __init__(self, lumps, tones):
        self.centers = numpy.array([lump[0] for lump in lumps], float)
        self.radii = numpy.array([lump[1] for lump in lumps], float)
        self.tones = numpy.array(tones)
        self.low = (self.centers - self.radii)[:, 2].min()
        self.high = (self.centers + self.radii)[:, 2].max()

    def FindDistance(self, points, own):
        """To the nearest other lump: below 1 a point is inside of it."""
        distance = numpy.full(len(points), 9.0)
        for index, (center, radius) in enumerate(zip(self.centers, self.radii)):
            other = numpy.linalg.norm((points - center) / radius, axis=1)
            distance = numpy.minimum(distance, numpy.where(own == index, 9.0, other))
        return distance

    def CalculateBrightness(self, points, out, own):
        """Bright above, dark below and between two lumps."""
        height = numpy.clip((points[:, 2] - self.low) / (self.high - self.low), 0, 1)
        fold = 0.55 + 0.45 * numpy.clip((self.FindDistance(points, own) - 0.92) / 0.40, 0, 1)
        light = 0.50 + 0.36 * height + 0.36 * numpy.clip(out[:, 2] * 0.7 + 0.3, 0, 1)
        return light * fold * self.tones[own % len(self.tones)]

    def AddLumps(self, mesh, random, bump, knobCount):
        """What is seen between the leaves. Knobs make it uneven."""
        corners, triangles = MakeIcosphere(1)
        for index, (center, radius) in enumerate(zip(self.centers, self.radii)):
            knobs = SpreadPoints(random, knobCount)
            distances = numpy.sort(numpy.linalg.norm(corners[:, None] - knobs[None], axis=2), 1)
            gap = (distances[:, 0] / (distances[:, 1] + 1e-6)) ** 2  # 0 on a knob, 1 between two of them
            points = center + corners * (1 + bump * (0.45 - gap))[:, None] * radius * 0.93
            out = Normalize(corners / radius)
            brightness = self.CalculateBrightness(points, out, numpy.full(len(points), index)) * (1.12 - 0.42 * gap) * 0.72
            mesh.Add(points, out, numpy.zeros(len(points), int), brightness, triangles)

    def FindPlaces(self, random, spacing, lowest):
        """Where the leaves are, which way is out there and to which lump they belong."""
        places = []
        for index, (center, radius) in enumerate(zip(self.centers, self.radii)):
            flat, upright = (radius[0] * radius[1]) ** 1.6, (radius[0] * radius[2]) ** 1.6
            area = 4 * math.pi * ((flat + 2 * upright) / 3) ** (1 / 1.6)
            ball = SpreadPoints(random, max(6, int(area / spacing ** 2)))
            points, out, own = center + ball * radius, Normalize(ball / radius), numpy.full(len(ball), index)
            # Nobody sees leaves inside of another lump or below the crown.
            isSeen = (out[:, 2] > lowest) & (self.FindDistance(points, own) > 0.93)
            places.append((points[isSeen], out[isSeen], own[isSeen]))
        return [numpy.concatenate(part) for part in zip(*places)]

    def AddLeaves(self, mesh, random, spacing, length, ratio, isUpright):
        """Every leaf points down along its lump and covers the stalks of the next ones, or up as a flame."""
        points, out, own = self.FindPlaces(random, spacing, -0.35)
        count = len(points)
        way = 1 if isUpright else -1
        along = numpy.array((0, 0, way)) - out * out[:, 2:] * way
        isFlat = numpy.linalg.norm(along, axis=1, keepdims=True) < 0.25  # At the top every direction is down
        along = Normalize(numpy.where(isFlat, random.normal(size=along.shape), along) + random.normal(size=along.shape) * 0.5)
        along = Normalize(along - out * (along * out).sum(1, keepdims=True))
        directions = Normalize(along + out * 0.28)

        lengths = length * random.uniform(0.8, 1.2, count)
        shade = Normalize(out + Normalize(points - self.centers.mean(0)) * 0.35)
        brightness = self.CalculateBrightness(points, out, own) * random.uniform(0.96, 1.30, count)
        mesh.AddLeaves(points - directions * lengths[:, None] * 0.4 + out * 0.04, directions,
                       out + random.normal(size=out.shape) * 0.12, lengths, ratio, shade, random.choice(3, count), brightness)


def MakeCrown(lumps, tones, spacing, length, ratio, bump=0.09, knobCount=12, isUpright=False):
    """The first three colors of the palette are those of the leaves."""
    random = numpy.random.default_rng(7)
    mesh, crown = PlantMesh(), Crown(lumps, tones)
    crown.AddLumps(mesh, random, bump, knobCount)
    crown.AddLeaves(mesh, random, spacing, length, ratio, isUpright)
    return mesh, crown


# --- What nobody sees ---------------------------------------------------------

PIXEL = 0.015  # In meters; a little less than a pixel of the game at 2560 x 1440

# How high the camera and the sun can stand above a plant, in degrees. The camera looks down at 60, but at the edges of the
# picture the angle is different.
HEIGHTS = (18, 34, 48, 56, 64, 72)
SIDES = 14  # A plant can be turned to any side

# A tree that has fallen away from the camera shows its lower side.
FALLEN_HEIGHTS = (-30, -8)


def ScatterPoints(corners):
    """Points on the triangles, closer than the pixels. Returns the triangle of every point and its place."""
    a, b, c = corners
    area = numpy.linalg.norm(numpy.cross(b - a, c - a), axis=1) / 2
    counts = numpy.ceil(area / (PIXEL * 0.7) ** 2 * 1.5).astype(int) + 1
    owners = numpy.repeat(numpy.arange(len(a)), counts)
    first, second = numpy.random.default_rng(1).random((2, len(owners), 1))
    first = numpy.sqrt(first)
    return owners, a[owners] * (1 - first) + b[owners] * first * (1 - second) + c[owners] * first * second


def FindSeenTriangles(positions, triangles, heights):
    """Looks at the shape from all around and counts the pixels of every triangle. Less than two are not missed."""
    corners = [positions[triangles[:, corner]] for corner in range(3)]
    fronts = numpy.cross(corners[1] - corners[0], corners[2] - corners[0])
    owners, points = ScatterPoints(corners)
    middle, reach = positions.mean(0), numpy.ptp(positions, 0).sum()
    rowLength = int(2 * reach / PIXEL) + 1

    isSeen = numpy.zeros(len(triangles), bool)
    for index in range(len(heights) * SIDES):
        height, side = math.radians(heights[index % len(heights)]), 2 * math.pi * index / (len(heights) * SIDES)
        toEye = numpy.array((math.cos(height) * math.cos(side), math.cos(height) * math.sin(side), math.sin(height)))
        right = numpy.array((-math.sin(side), math.cos(side), 0))
        up = numpy.cross(toEye, right)

        # The video card draws only the front of a triangle.
        isFront = (fronts @ toEye > 0)[owners]
        shown, places = owners[isFront], points[isFront] - middle
        columns, rows = ((places @ axis + reach) // PIXEL for axis in (right, up))
        pixels = (rows * rowLength + columns).astype(numpy.int64)
        depths = places @ toEye
        nearest = numpy.full(rowLength * rowLength, -numpy.inf)
        numpy.maximum.at(nearest, pixels, depths)
        isSeen |= numpy.bincount(shown[depths == nearest[pixels]], minlength=len(triangles)) >= 2
    return isSeen


def RemoveHidden(mesh, heights):
    """The same mesh without the triangles that are never seen and without their corners."""
    positions, normals, places, triangles = (
        numpy.concatenate(part) for part in (mesh.positions, mesh.normals, mesh.places, mesh.triangles))
    triangles = triangles[FindSeenTriangles(positions, triangles, heights)]
    used, numbers = numpy.unique(triangles, return_inverse=True)
    mesh.positions, mesh.normals, mesh.places = [positions[used]], [normals[used]], [places[used]]
    mesh.triangles, mesh.count = [numbers.reshape(-1, 3)], len(used)


# --- The plants --------------------------------------------------------------

def MakeOak():
    palette = Palette((.040, .130, .026), (.052, .155, .030), (.032, .105, .024), (.13, .075, .04))
    random = numpy.random.default_rng(4)
    lumps = (MakeRing(random, 6, 2.15, 3.3, 1.15, 0.75, 0.15) + MakeRing(random, 4, 1.1, 4.4, 1.05, 0.78, 0.12, 0.5) +
             [((0.1, 0, 5.05), (0.95, 0.95, 0.75))])
    trunk = PlantMesh()
    trunk.AddLimb(random, [(0, 0, -0.1), (0.05, 0, 1.2), (0, 0.05, 2.4), (0, 0, 4.2)], [0.46, 0.36, 0.32, 0.15], 3, 10, 0.75)
    for index, (center, _) in enumerate(lumps[:6]):
        trunk.AddLimb(random, [(0, 0, 1.7 + 0.1 * index), numpy.array(center) * (0.55, 0.55, 0.8), center],
                      [0.19, 0.13, 0.06], 3, 5)
    crown, _ = MakeCrown(lumps, (1, 1.22, 0.88, 1.12), 0.40, 0.66, 0.50, 0.096, 16)
    return palette, trunk, crown


def MakePine():
    """Flat clouds of needles at different heights, with the trunk between them."""
    palette = Palette((.058, .135, .040), (.074, .160, .046), (.046, .112, .036), (.20, .095, .045))
    random = numpy.random.default_rng(12)
    clouds = [((1.7, 0.35, 3.5), 1.15), ((-1.35, 1.25, 3.9), 1.1), ((-0.75, -1.5, 3.3), 1.15), ((0.75, 1.4, 4.7), 0.95),
              ((-1.0, -0.15, 5.1), 0.95), ((0.75, -0.65, 5.4), 1.0), ((0.0, 0.25, 6.1), 1.05)]
    trunk = PlantMesh()
    trunk.AddLimb(random, [(0, 0, -0.1), (0.1, 0.05, 2), (-0.05, 0.1, 4), (0, 0.2, 6)], [0.40, 0.30, 0.22, 0.07], 3, 10, 0.6)
    for center, _ in clouds[:6]:
        trunk.AddLimb(random, [(0, 0.05, center[2] - 0.9), numpy.array(center) * (0.6, 0.6, 1) - (0, 0, 0.35), center],
                      [0.13, 0.09, 0.05], 3, 5)
    lumps = [(center, (radius, radius, radius * 0.5)) for center, radius in clouds]
    crown, _ = MakeCrown(lumps, (1, 1.12, 0.92), 0.36, 0.60, 0.34, 0.096, 15)
    return palette, trunk, crown


def MakeBirch():
    palette = Palette((.150, .270, .045), (.185, .310, .055), (.120, .230, .040), (.86, .84, .78), (.03, .028, .025))
    random = numpy.random.default_rng(6)
    trunk, lumps = PlantMesh(), []
    for x, y, z in ((-0.50, 0.25, 4.1), (0.55, 0.35, 3.6), (0.05, -0.55, 3.2)):
        trunk.AddLimb(random, [(x * 0.12, y * 0.12, -0.1), (x * 0.45, y * 0.45, z * 0.45), (x, y, z + 0.35)],
                      [0.115, 0.085, 0.03], 3, 6, 0.3, dark=4)
        lumps += [((x, y, z), (0.60, 0.60, 0.70)), ((x * 1.15 + 0.3, y * 1.1 - 0.25, z - 0.75), (0.50, 0.50, 0.58)),
                  ((x * 1.15 - 0.3, y * 1.2 + 0.2, z - 0.95), (0.50, 0.50, 0.58))]
    crown, _ = MakeCrown(lumps, (1, 1.1, 0.9), 0.25, 0.38, 0.50)
    return palette, trunk, crown


def MakeSpruce():
    """Skirts of large needles one above the other. Under them is a closed cone, so nobody looks into the tree."""
    palette = Palette((.036, .108, .034), (.047, .132, .041), (.028, .088, .029), (.12, .07, .045))
    random = numpy.random.default_rng(9)
    trunk, crown = PlantMesh(), PlantMesh()
    trunk.AddLimb(random, [(0, 0, -0.1), (0, 0, 4.6)], [0.13, 0.03], 3, 8, 0.4)
    skirts = 7
    for skirt in range(skirts):
        share = skirt / (skirts - 1)
        top, width, height = 1.35 + 3.55 * share, 1.50 * (1 - share) + 0.36, 1.05 - 0.28 * share
        light = 0.62 + 0.42 * share
        tips = round(12 - 5 * share)
        turn = skirt * 1.3

        sides = tips * 2
        angles = numpy.arange(sides) * math.pi / tips + turn
        cosine, sine = numpy.cos(angles), numpy.sin(angles)
        isTip = numpy.arange(sides) % 2 == 0
        edge = 0.86 * (1 + (numpy.where(isTip, 1.0, 0.80) - 0.87) * 0.5)
        wave = numpy.where(isTip, 0.05, -0.05)
        positions = numpy.concatenate([
            numpy.stack([cosine * width * 0.1, sine * width * 0.1, top + wave * 0.1], 1),
            numpy.stack([cosine * width * edge, sine * width * edge, top - height * 0.88 + wave], 1)])
        normals = numpy.tile(numpy.stack([cosine, sine, numpy.ones(sides)], 1), (2, 1))
        brightness = light * numpy.concatenate([numpy.where(isTip, 0.62, 0.50), numpy.where(isTip, 0.78, 0.50)])
        inner = numpy.arange(sides)
        following = (inner + 1) % sides
        triangles = numpy.concatenate([numpy.stack([inner, inner + sides, following + sides], 1),
                                       numpy.stack([inner, following + sides, following], 1)])
        crown.Add(positions, normals, numpy.full(sides * 2, skirt % 3), brightness, triangles)

        for ring, (reach, count, length) in enumerate(((0.92, tips + 5, 0.62), (0.52, max(5, tips - 3), 0.56))):
            angles = numpy.arange(count) * 2 * math.pi / count + turn + ring * 0.4 + random.uniform(-0.1, 0.1, count)
            cosine, sine = numpy.cos(angles), numpy.sin(angles)
            points = numpy.stack([cosine * width * reach, sine * width * reach,
                                  numpy.full(count, top - height * reach * 0.88 + 0.07)], 1)
            directions = Normalize(numpy.stack([cosine, sine, numpy.full(count, -0.62)], 1))
            out = Normalize(numpy.stack([cosine * 0.6, sine * 0.6, numpy.ones(count)], 1))
            lengths = length * (0.75 + 0.35 * (1 - share)) * random.uniform(0.9, 1.12, count)
            crown.AddLeaves(points - directions * lengths[:, None] * 0.72, directions, out, lengths, 0.50, out,
                            random.integers(3, size=count), light * random.uniform(0.92, 1.15, count) * (1.15 - 0.12 * ring))
    return palette, trunk, crown


def MakeHazel():
    """Wide, with large round leaves."""
    palette = Palette((.058, .138, .024), (.074, .165, .028), (.046, .115, .021))
    random = numpy.random.default_rng(21)
    lumps = MakeRing(random, 5, 0.70, 0.60, 0.62, 0.9) + [((0.05, 0, 1.1), (0.74, 0.74, 0.58))]
    crown, _ = MakeCrown(lumps, (1, 1.15, 0.9), 0.29, 0.42, 0.60)
    return palette, None, crown


def MakeDogRose():
    palette = Palette((.038, .115, .028), (.050, .140, .034), (.030, .098, .024), (.78, .50, .54), (.70, .48, .06))
    random = numpy.random.default_rng(22)
    lumps = MakeRing(random, 5, 0.52, 0.42, 0.52, 0.95) + [((0, 0.05, 0.7), (0.60, 0.60, 0.52))]
    mesh, crown = MakeCrown(lumps, (1, 1.12, 0.9), 0.24, 0.33, 0.52)
    points, out, _ = crown.FindPlaces(random, 0.40, 0.05)
    for index in random.permutation(len(points))[:16]:
        mesh.AddFlower(random, points[index] + out[index] * 0.10, out[index], 0.16, 3, 4)
    return palette, None, mesh


def MakeJuniper():
    """A bunch of upright tips of needles."""
    palette = Palette((.125, .195, .085), (.155, .230, .105), (.100, .165, .070))
    lumps = [((x * 1.2, y * 1.2, z * 0.9), (0.36, 0.36, z * 1.05)) for x, y, z in
             ((0, 0, 0.85), (0.42, 0.12, 0.62), (-0.36, 0.28, 0.70), (-0.22, -0.42, 0.58), (0.28, -0.38, 0.50),
              (0.08, 0.50, 0.52))]
    crown, _ = MakeCrown(lumps, (1, 1.12, 0.92), 0.20, 0.36, 0.32, 0.088, 14, isUpright=True)
    return palette, None, crown


def MakeElder():
    """The tallest bush, with flat plates of small cream flowers."""
    palette = Palette((.070, .150, .030), (.090, .180, .036), (.054, .125, .026), (.80, .74, .52))
    random = numpy.random.default_rng(24)
    lumps = (MakeRing(random, 4, 0.58, 0.62, 0.60, 0.95) + MakeRing(random, 3, 0.34, 1.15, 0.50, 0.85, turn=0.6) +
             [((0, 0, 1.45), (0.42, 0.42, 0.34))])
    mesh, crown = MakeCrown(lumps, (1, 1.16, 0.9), 0.27, 0.46, 0.36)
    points, out, _ = crown.FindPlaces(random, 0.50, 0.25)
    for index in random.permutation(len(points))[:13]:
        face = Normalize(out[index] + (0, 0, 1.2))
        side = Normalize(numpy.cross(face, (0.9, 0.2, 0.1)))
        other = numpy.cross(face, side)
        middle, size = points[index] + out[index] * 0.16, random.uniform(0.85, 1.15)
        for angle in numpy.arange(6) * math.pi / 3 + random.uniform(0, 1):
            place = middle + (side * math.cos(angle) + other * math.sin(angle)) * 0.13 * size
            mesh.AddBall(place, numpy.array((0.085, 0.085, 0.05)) * size, 3, random.uniform(0.82, 1.1), 0)
        mesh.AddBall(middle + face * 0.03, numpy.array((0.09, 0.09, 0.05)) * size, 3, 1.1, 0)
    return palette, None, mesh


def MakeHeather():
    """A low, wide cushion of upright tips, and every third one is in flower."""
    palette = Palette((.075, .135, .045), (.100, .165, .055), (.400, .120, .300))
    random = numpy.random.default_rng(25)
    lumps = (MakeRing(random, 6, 0.66, 0.28, 0.46, 1.0) + MakeRing(random, 3, 0.26, 0.44, 0.42, 1.0, turn=0.4))
    crown, _ = MakeCrown(lumps, (1, 1.14, 0.9), 0.17, 0.30, 0.34, 0.088, 14, isUpright=True)
    return palette, None, crown


PLANTS = {
    "Oak": MakeOak,
    "Pine": MakePine,
    "Birch": MakeBirch,
    "Spruce": MakeSpruce,
    "Hazel": MakeHazel,
    "DogRose": MakeDogRose,
    "Juniper": MakeJuniper,
    "Elder": MakeElder,
    "Heather": MakeHeather,
}


def SavePlant(folder, name):
    palette, trunk, crown = PLANTS[name]()
    isFalling = name in ("Birch", "Spruce")
    RemoveHidden(crown, HEIGHTS + FALLEN_HEIGHTS if isFalling else HEIGHTS)
    path = folder / f"{name}.glb"
    SaveModel(path, "MakePlants.py", palette, {"Trunk": trunk, "Crown": crown})
    triangles = sum(len(part) for mesh in (trunk, crown) if mesh is not None for part in mesh.triangles)
    return f"{name}: {triangles} triangles, {path.stat().st_size // 1024} KB"


def Main():
    folder = Path(sys.argv[1])
    names = sys.argv[2:] or list(PLANTS)
    with ProcessPoolExecutor(3) as pool:
        for line in pool.map(SavePlant, [folder] * len(names), names):
            print(line)


if __name__ == "__main__":  # The other processes read this file, too
    Main()
