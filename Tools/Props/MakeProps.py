# Makes the models of rocks, fences and the things of level 1 from random numbers. The same numbers come out every time, so
# a model changes only when this file does.
#
#   python MakeProps.py <folder>
#
# Every thing is a .glb file. A fence is put together from sections of 2 m; each has a post at its left end, and a single post
# closes the row. Every part that flies away when a tank breaks a thing is a node of its own. The game reads from the name
# what happens to it: Post, Stone and Log only when the hull itself touches them, Barrel rolls, Hay and Tent are pressed flat,
# Ash stays, and all others fly away together. See SourceCode/Gameplay/Breakables.cpp.
#
# Needs numpy; Blender brings a Python with it, see MakeProps.ps1. Z is up here, lengths are in meters.

import math
import sys
from pathlib import Path

import numpy

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "Models"))
from PaletteModel import MakeIcosphere, Mesh, Normalize, Palette, SaveModel

SECTION_LENGTH = 2.0


def MakeNoise(random, points, size, layers):
    """Smooth random numbers from about -1 to 1 for points in space. Size is that of the largest spots."""
    result, strength = numpy.zeros(len(points)), 1.0
    for _ in range(layers):
        grid = random.uniform(-1, 1, (16, 16, 16))
        place = points / size + random.uniform(0, 16, 3)
        cell = numpy.floor(place).astype(int)
        share = place - cell
        share = share * share * (3 - 2 * share)
        for corner in numpy.ndindex(2, 2, 2):
            weight = numpy.prod(numpy.where(corner, share, 1 - share), 1)
            result += grid[tuple(((cell + corner) % 16).T)] * weight * strength
        size, strength = size / 2, strength / 2
    return result


class PropMesh(Mesh):
    def AddRock(self, random, radii, height, planeCount, sharpness, moss):
        """A ball that is cut by planes. The more planes, the rounder it is; the sharpness is that of the edges between them."""
        STONE, MOSS = 0, 1
        points, triangles = MakeIcosphere(4)
        planes = Normalize(random.normal(size=(planeCount, 3)))
        distances = random.uniform(0.72, 1.0, planeCount)
        reach = (numpy.maximum(points @ planes.T, 0.001) / distances) ** sharpness
        reach = numpy.minimum(reach.sum(1) ** (-1 / sharpness), 1.25)
        dents = MakeNoise(random, points, 0.55, 3)
        fine = MakeNoise(random, points, 0.16, 2)
        positions = points * (reach * (1 + 0.06 * dents + 0.02 * fine))[:, None] * radii
        positions[:, 2] += height

        a, b, c = (positions[triangles[:, corner]] for corner in range(3))
        fronts = numpy.cross(b - a, c - a)
        normals = numpy.zeros_like(positions)
        for corner in range(3):
            numpy.add.at(normals, triangles[:, corner], fronts)
        normals = Normalize(normals)

        # Dark at the ground, light on the edges; moss lies on top.
        light = (1 + 0.24 * dents + 0.22 * fine) * (0.60 + 0.40 * numpy.clip(positions[:, 2] / 0.7, 0, 1))
        mossiness = normals[:, 2] + 0.55 * dents + 0.20 * fine - 1.0 + 0.35 * moss
        # The two colors are neighbors in the palette, so the edge between them runs smoothly through the triangles.
        column = STONE + (MOSS - STONE) * numpy.clip(0.5 + mossiness * 4, 0, 1)
        self.Add(positions, normals, column, light, triangles)

    def AddSolid(self, middle, triangles, column, brightness):
        """Flat sides that are turned away from the middle."""
        triangles = numpy.array(triangles, float)
        fronts = numpy.cross(triangles[:, 1] - triangles[:, 0], triangles[:, 2] - triangles[:, 0])
        isTurned = ((triangles.mean(1) - middle) * fronts).sum(1) < 0
        triangles[isTurned] = triangles[isTurned][:, ::-1]
        fronts[isTurned] *= -1
        count = len(triangles) * 3
        # Weather makes the lower parts darker.
        points = triangles.reshape(-1, 3)
        light = brightness * (0.80 + 0.20 * numpy.clip(points[:, 2] / 0.8, 0, 1))
        self.Add(points, numpy.repeat(fronts, 3, 0), numpy.full(count, column), light, numpy.arange(count).reshape(-1, 3))

    def AddBoard(self, middle, size, column, brightness, tilt=0.0, cut=0.02, turn=None):
        """A box with its edges cut off. The tilt turns it around the axis from the front to the back; a matrix can turn it in
        any way instead."""
        middle, half = numpy.array(middle, float), numpy.array(size, float) / 2
        cosine, sine = math.cos(tilt), math.sin(tilt)
        if turn is None:
            turn = numpy.array([(cosine, 0, -sine), (0, 1, 0), (sine, 0, cosine)])

        def FindCorner(axis, signs):
            """The corner of the side that looks along the axis."""
            inner = half - cut
            inner[axis] = half[axis]
            return turn @ (inner * signs) + middle

        triangles = []

        def AddSide(corners):
            triangles.extend([(corners[0], corners[1], corners[2]), (corners[0], corners[2], corners[3])])

        for axis in range(3):
            first, second = (axis + 1) % 3, (axis + 2) % 3
            for sign in (-1, 1):
                def MakeSigns(a, b):
                    signs = numpy.empty(3)
                    signs[axis], signs[first], signs[second] = sign, a, b
                    return signs

                AddSide([FindCorner(axis, MakeSigns(a, b)) for a, b in ((-1, -1), (1, -1), (1, 1), (-1, 1))])
                for other in (-1, 1):  # The cut edge between this side and the next one
                    low, high = MakeSigns(other, -1), MakeSigns(other, 1)
                    AddSide([FindCorner(axis, low), FindCorner(axis, high), FindCorner(first, high), FindCorner(first, low)])
        for signs in numpy.ndindex(2, 2, 2):
            triangles.append([FindCorner(axis, numpy.array(signs) * 2 - 1) for axis in range(3)])
        self.AddSolid(middle, triangles, column, brightness)

    def AddBrokenBar(self, outerEnd, breaks, middle, size, column, freshColumn, brightness, tilt):
        """One half of a bar along X, with its long edges cut off. It ends in splinters: the breaks say where each long edge
        does."""
        cut, y, z = 0.02, size[0] / 2, size[1] / 2
        outline = [(-y + cut, -z), (y - cut, -z), (y, -z + cut), (y, z - cut), (y - cut, z), (-y + cut, z), (-y, z - cut),
                   (-y, -z + cut)]

        def FindRing(ends):
            return [numpy.array((x, middle[0] + a, middle[1] + b + x * tilt)) for x, (a, b) in zip(ends, outline)]

        outer, inner = FindRing([outerEnd] * len(outline)), FindRing(breaks)
        sides, fresh = [], []
        for k in range(len(outline)):
            following = (k + 1) % len(outline)
            sides += [(outer[k], outer[following], inner[following]), (outer[k], inner[following], inner[k]),
                      (outer[k], outer[following], sum(outer) / len(outer))]
            fresh.append((inner[k], inner[following], sum(inner) / len(inner)))
        center = (sum(outer) + sum(inner)) / (2 * len(outline))
        self.AddSolid(center, sides, column, brightness)
        self.AddSolid(center, fresh, freshColumn, brightness)

    def AddPicket(self, x, y, width, depth, low, high, column, brightness):
        """An upright board with a pointed top."""
        outline = [(x - width / 2, low), (x + width / 2, low), (x + width / 2, high - width * 0.6), (x, high),
                   (x - width / 2, high - width * 0.6)]
        front = [(a, y - depth / 2, z) for a, z in outline]
        back = [(a, y + depth / 2, z) for a, z in outline]
        triangles = [(side[0], side[k], side[k + 1]) for side in (front, back) for k in (1, 2, 3)]
        for k in range(5):
            following = (k + 1) % 5
            triangles += [(front[k], front[following], back[following]), (front[k], back[following], back[k])]
        self.AddSolid(numpy.array((x, y, (low + high) / 2)), triangles, column, brightness)


    def AddSurface(self, positions, normals, column, brightness, triangles):
        """Turns every triangle to the side to which its normals point."""
        a, b, c = (positions[triangles[:, corner]] for corner in range(3))
        isTurned = (numpy.cross(b - a, c - a) * normals[triangles].sum(1)).sum(1) < 0
        triangles = numpy.where(isTurned[:, None], triangles[:, ::-1], triangles)
        self.Add(positions, normals, numpy.full(len(positions), column), numpy.broadcast_to(brightness, len(positions)),
                 triangles)

    def AddRound(self, base, profile, column, brightness, axis=(0, 0, 1), sides=16, random=None, spots=0.12):
        """What a lathe makes: the profile is a list of radii and distances along the axis, from the base on. It is smooth
        around the axis and has an edge at every point of the profile. With random numbers its brightness gets spots."""
        axis = Normalize(numpy.array(axis, float))
        first = Normalize(numpy.cross(axis, (0, 1, 0) if abs(axis[1]) < 0.9 else (1, 0, 0)))
        angles = numpy.arange(sides + 1) * 2 * math.pi / sides
        around = numpy.cos(angles)[:, None] * first + numpy.sin(angles)[:, None] * numpy.cross(axis, first)
        count = sides + 1
        for (startRadius, start), (endRadius, end) in zip(profile, profile[1:]):
            positions = numpy.concatenate([around * startRadius + axis * start, around * endRadius + axis * end]) + base
            normals = Normalize(numpy.tile(around * (end - start) - axis * (endRadius - startRadius), (2, 1)))
            k = numpy.arange(sides)
            triangles = numpy.concatenate([numpy.stack([k, k + 1, k + count + 1], 1),
                                           numpy.stack([k, k + count + 1, k + count], 1)])
            light = numpy.full(len(positions), float(brightness))
            if random is not None:
                light *= 1 + spots * MakeNoise(random, positions, 0.5, 3)
            self.AddSurface(positions, normals, column, light, triangles)

    def AddRod(self, start, end, radius, column, brightness, sides=8):
        start, end = numpy.array(start, float), numpy.array(end, float)
        length = numpy.linalg.norm(end - start)
        self.AddRound(start, [(0, 0), (radius, 0), (radius, length), (0, length)], column, brightness, end - start, sides)

    def AddCutWood(self, middle, radius, axis, columns, brightness):
        """The end of a log with its rings. The columns are those of the fresh wood and of the rings."""
        fresh, ring = columns
        for outer, inner, column in ((0.98, 0.60, fresh), (0.60, 0.52, ring), (0.52, 0.24, fresh), (0.24, 0, ring)):
            self.AddRound(middle, [(radius * outer, 0), (radius * inner, 0)], column, brightness, axis, 14)

    def AddCloth(self, place, away, column, brightness, random, steps=(10, 10)):
        """Cloth over a frame. The function gives its points for two numbers from 0 to 1; it looks away from a point."""
        rows, columns = steps
        points = numpy.array([[place(i / rows, j / columns) for j in range(columns + 1)] for i in range(rows + 1)], float)
        normals = numpy.cross(numpy.gradient(points, axis=0), numpy.gradient(points, axis=1))
        # Where the cloth ends in one point, it has the direction of the rest.
        isPoint = numpy.linalg.norm(normals, axis=2) < 1e-6
        normals[isPoint] = normals[~isPoint].mean(0)
        normals = Normalize(normals)
        if ((points - away) * normals).sum() < 0:
            normals = -normals
        k = (numpy.arange(rows)[:, None] * (columns + 1) + numpy.arange(columns)).reshape(-1)
        triangles = numpy.concatenate([numpy.stack([k, k + 1, k + columns + 2], 1),
                                       numpy.stack([k, k + columns + 2, k + columns + 1], 1)])
        points, normals = points.reshape(-1, 3), normals.reshape(-1, 3)
        self.AddSurface(points, normals, column, brightness * (1 + 0.10 * MakeNoise(random, points, 0.9, 3)), triangles)

    def AddPlate(self, points, middle, column, brightness, thickness=0.02):
        """A flat piece with corners in a row, seen from the side that looks away from the middle."""
        points = numpy.array(points, float)
        front = Normalize(numpy.cross(points[1] - points[0], points[2] - points[0]))
        if ((points.mean(0) - middle) * front).sum() < 0:
            front = -front
        back = points - front * thickness
        count = len(points)
        triangles = [(points[0], points[k], points[k + 1]) for k in range(1, count - 1)]
        for k in range(count):
            following = (k + 1) % count
            triangles += [(points[k], points[following], back[following]), (points[k], back[following], back[k])]
        self.AddSolid(back.mean(0), triangles, column, brightness)

    def AddSack(self, random, place, heading, column, seam):
        """A flat pillow with a seam at both ends."""
        points, triangles = MakeIcosphere(2)
        size = (numpy.abs(points[:, 0]) ** 3.2 + numpy.abs(points[:, 1]) ** 3.2 + numpy.abs(points[:, 2]) ** 2.2) ** (1 / 3.2)
        points = points / size[:, None]
        ends = numpy.abs(points[:, 0]) ** 5
        points = points * numpy.stack([numpy.full(len(points), 0.42), 0.26 * (1 - 0.22 * ends), 0.14 * (1 - 0.55 * ends)], 1)
        normals = Normalize(points / numpy.array((0.42, 0.26, 0.14)) ** 2)
        turn = MakeTurn(heading, random.normal() * 0.05)
        brightness = random.uniform(0.74, 1.2)
        self.AddSurface(points @ turn.T + place, normals @ turn.T, column,
                        brightness * (1 + 0.10 * MakeNoise(random, points, 0.3, 2)), triangles)
        for end in (-1, 1):
            self.AddBoard(turn @ (end * 0.42, 0, 0) + place, (0.06, 0.30, 0.045), seam, brightness, cut=0.01, turn=turn)


def MakeTurn(heading, pitch=0.0, roll=0.0):
    """First the roll around X, then the pitch around Y, then the heading around the vertical axis."""
    (a, b, c), (d, e, f) = numpy.cos((heading, pitch, roll)), numpy.sin((heading, pitch, roll))
    return (numpy.array([(a, -d, 0), (d, a, 0), (0, 0, 1)]) @ numpy.array([(b, 0, e), (0, 1, 0), (-e, 0, b)]) @
            numpy.array([(1, 0, 0), (0, c, -f), (0, f, c)]))


def MakeHalves(random, half, middle, size, column, freshColumn, brightness, tilt=0.0):
    """A bar that is already broken near its middle, which nobody sees until its halves fly apart."""
    breaks = random.uniform(-0.2, 0.2) + random.uniform(-0.09, 0.09, 8)
    halves = []
    for end in (-half, half):
        mesh = PropMesh()
        mesh.AddBrokenBar(end, breaks, middle, size, column, freshColumn, brightness, tilt)
        halves.append(mesh)
    return halves


# --- The things --------------------------------------------------------------

ROCK_COLORS = Palette((.300, .295, .280), (.085, .150, .026))


def MakeBoulder():
    """Round, with a cap of moss."""
    rock = PropMesh()
    rock.AddRock(numpy.random.default_rng(3), (1.70, 1.55, 1.40), 0.60, 17, 26, 0.65)
    return ROCK_COLORS, {"Rock": rock}


def MakeFlatBoulder():
    """Lower and with more edges, so that a group does not look like copies of one rock."""
    rock = PropMesh()
    rock.AddRock(numpy.random.default_rng(8), (1.42, 1.45, 1.10), 0.45, 13, 34, 0.45)
    return ROCK_COLORS, {"Rock": rock}


RAIL_COLORS = Palette((.290, .150, .062), (.235, .118, .048), (.330, .180, .080), (.560, .360, .170))


def AddRailPost(mesh, random):
    mesh.AddBoard((0, 0, 0.62), (0.18, 0.18, 1.44), 1, 1.0, random.uniform(-0.02, 0.02), 0.035)


def MakeRailFence():
    """The fence of a pasture: two rails on thick posts. The lower one is just above the grass."""
    FRESH = 3
    random = numpy.random.default_rng(5)
    post = PropMesh()
    AddRailPost(post, random)
    post.positions = [positions - (SECTION_LENGTH / 2, 0, 0) for positions in post.positions]
    nodes = {"Post": post}
    for name, height, column in (("LowRail", 0.74, 2), ("HighRail", 1.16, 0)):
        left, right = MakeHalves(random, SECTION_LENGTH / 2 + 0.04, (-0.12, height), (0.075, 0.18), column, FRESH,
                                 random.uniform(0.9, 1.1), random.uniform(-0.012, 0.012))
        nodes |= {name + "Left": left, name + "Right": right}
    return RAIL_COLORS, nodes


def MakeRailFencePost():
    post = PropMesh()
    AddRailPost(post, numpy.random.default_rng(6))
    return RAIL_COLORS, {"Post": post}


PICKET_COLORS = Palette((.740, .720, .660), (.640, .620, .560), (.560, .380, .200))


def AddPicketPost(mesh):
    mesh.AddBoard((0, 0.11, 0.60), (0.13, 0.13, 1.40), 1, 1.0, 0, 0.03)


def MakePicketFence():
    """White pointed boards, as around a garden."""
    FRESH = 2
    random = numpy.random.default_rng(7)
    post = PropMesh()
    AddPicketPost(post)
    post.positions = [positions - (SECTION_LENGTH / 2, 0, 0) for positions in post.positions]
    nodes = {"Post": post}
    for name, height in (("LowRail", 0.50), ("HighRail", 0.98)):
        left, right = MakeHalves(random, SECTION_LENGTH / 2, (0.03, height), (0.05, 0.11), 1, FRESH, 0.95)
        nodes |= {name + "Left": left, name + "Right": right}
    count = 8
    for index in range(count):
        x = ((index + 0.5) / count - 0.5) * SECTION_LENGTH
        picket = PropMesh()
        picket.AddPicket(x, -0.02, 0.155, 0.05, 0.06, 1.26 + random.uniform(-0.02, 0.02), 0, random.uniform(0.9, 1.06))
        nodes[f"Picket{index + 1}"] = picket
    return PICKET_COLORS, nodes


def MakePicketFencePost():
    post = PropMesh()
    AddPicketPost(post)
    return PICKET_COLORS, {"Post": post}


LOG_COLORS = Palette((.185, .110, .060), (.640, .440, .215), (.420, .255, .110), (.270, .220, .165), (.330, .350, .370))
BARK, FRESH_WOOD, RING, GREY_WOOD, STEEL = range(5)


def AddLog(mesh, random, x, z, length, radius, turn=0.0):
    """Lies from the front to the back."""
    radius *= random.uniform(0.93, 1.05)
    axis = numpy.array((math.sin(turn), math.cos(turn), 0))
    base = numpy.array((x, random.uniform(-0.09, 0.09), z)) - axis * length / 2
    brightness = random.uniform(0.80, 1.18)
    mesh.AddRound(base, [(radius * 0.98, 0), (radius, 0.08), (radius * 1.02, length / 2), (radius * 0.96, length)], BARK,
                  brightness, axis, 14, random, 0.25)
    mesh.AddCutWood(base, radius, -axis, (FRESH_WOOD, RING), 1.0)
    mesh.AddCutWood(base + axis * length, radius * 0.98, axis, (FRESH_WOOD, RING), 1.0)


def AddLogRows(mesh, random, counts, length, radius):
    for row, count in enumerate(counts):
        for index in range(count):
            AddLog(mesh, random, (index - (count - 1) / 2) * 2.05 * radius, radius * (1 + 1.74 * row), length, radius,
                   random.normal() * 0.008)


def MakeLogPile():
    """Nine thin logs between stakes."""
    random, logs = numpy.random.default_rng(21), PropMesh()
    AddLogRows(logs, random, (4, 3, 2), 4.0, 0.27)
    for y in (-1.3, 1.3):
        for side in (-1, 1):
            logs.AddBoard((side * 1.19, y, 0.60), (0.1, 0.1, 1.4), GREY_WOOD, random.uniform(0.9, 1.1), side * 0.06)
    return LOG_COLORS, {"Logs": logs}


def MakeThickLogs():
    """Five thick logs, and one that has rolled down."""
    random, logs = numpy.random.default_rng(22), PropMesh()
    AddLogRows(logs, random, (3, 2), 4.6, 0.42)
    AddLog(logs, random, 1.95, 0.36, 3.9, 0.36, 0.09)
    return LOG_COLORS, {"Logs": logs}


def AddStump(mesh, random, radius, height):
    """Its roots spread at the ground."""
    SIDES, ROOTS = 30, 5
    start = random.uniform(0, 2 * math.pi, 2)
    angles = numpy.arange(SIDES + 1) * 2 * math.pi / SIDES
    root = numpy.maximum(numpy.cos(angles * ROOTS + start[0]), 0) ** 1.5
    rings = []
    for z, spread in ((-0.05, 1.1), (0.08, 0.75), (0.22, 0.35), (height * 0.7, 0.06), (height, 0)):
        reach = radius * (1 + spread * (0.75 * root + 0.12) + 0.04 * numpy.sin(angles * 3 + start[1]))
        rings.append(numpy.stack([numpy.cos(angles) * reach, numpy.sin(angles) * reach, numpy.full(SIDES + 1, z)], 1))
    mesh.AddCloth(lambda a, b: rings[round(a * 4)][round(b * SIDES)], (0, 0, height / 2), BARK, 1.0, random, (4, SIDES))
    mesh.AddCutWood((0, 0, height), radius * 1.05, (0, 0, 1), (FRESH_WOOD, RING), 1.05)


def MakeStump():
    random, stump = numpy.random.default_rng(24), PropMesh()
    AddStump(stump, random, 0.44, 0.85)
    return LOG_COLORS, {"Stump": stump}


def MakeStumpWithAxe():
    random, stump = numpy.random.default_rng(25), PropMesh()
    AddStump(stump, random, 0.48, 0.85)
    stump.AddRod((0.10, -0.05, 0.92), (0.78, -0.25, 1.42), 0.032, FRESH_WOOD, 0.75)
    head = MakeTurn(-0.29, -0.63)
    stump.AddBoard((0.10, -0.05, 0.94), (0.30, 0.06, 0.20), STEEL, 1.0, cut=0.015, turn=head)
    stump.AddBoard((0.02, -0.03, 0.88), (0.10, 0.03, 0.30), STEEL, 1.4, cut=0.01, turn=head)
    for _ in range(9):
        angle, distance = random.uniform(0, 2 * math.pi), random.uniform(0.8, 1.3)
        stump.AddBoard((math.cos(angle) * distance, math.sin(angle) * distance, 0.60), (0.26, 0.10, 0.05), FRESH_WOOD,
                       random.uniform(0.85, 1.1), cut=0.01, turn=MakeTurn(angle * 2, *random.normal(0, 0.3, 2)))
    return LOG_COLORS, {"Stump": stump}


SACK_COLORS = Palette((.470, .365, .205), (.300, .230, .125))


def MakeSandbagWall():
    random, sacks = numpy.random.default_rng(31), PropMesh()
    for row in range(5):
        for index in range(6 - row % 2):
            place = ((index - 2.5 + row % 2 / 2) * 0.90, random.normal() * 0.02, 0.13 + row * 0.25)
            sacks.AddSack(random, place, random.normal() * 0.04, 0, 1)
    return SACK_COLORS, {"Sacks": sacks}


def MakeSandbagArc():
    """Half a circle that protects a tank from the front. Its radius is 2.6 m."""
    random, sacks = numpy.random.default_rng(32), PropMesh()
    for row in range(5):
        count = 10 - row % 2
        for index in range(count):
            angle = (index - (count - 1) / 2) * 0.342
            place = (math.sin(angle) * 2.6, 1.7 - math.cos(angle) * 2.6, 0.13 + row * 0.25)
            sacks.AddSack(random, place, angle + random.normal() * 0.04, 0, 1)
    return SACK_COLORS, {"Sacks": sacks}


TENT_COLORS = Palette((.215, .230, .100), (.290, .305, .145), (.018, .020, .014), (.560, .490, .340), (.270, .220, .165))
CLOTH, LIGHT_CLOTH, DARKNESS, ROPE, POLE = range(5)


def AddRope(mesh, start, end):
    mesh.AddRod(start, end, 0.018, ROPE, 1.0, 5)
    mesh.AddBoard((end[0], end[1], 0.10), (0.07, 0.07, 0.34), POLE, 1.0)


def MakeRidgeTent():
    """For two or three soldiers. The cloth hangs a little between the poles."""
    random, tent = numpy.random.default_rng(41), PropMesh()
    LENGTH, WIDTH, HEIGHT = 1.9, 1.45, 1.80  # Half of the length and of the width
    for side in (-1, 1):
        def FindPlace(along, down):
            hang = math.sin(math.pi * along)
            return (side * (WIDTH * down - 0.10 * math.sin(math.pi * down) * (0.5 + 0.5 * hang)), (along * 2 - 1) * LENGTH,
                    HEIGHT * (1 - down) - 0.10 * hang * (1 - down))

        tent.AddCloth(FindPlace, (0, 0, 0.3), CLOTH, 1.0, random)
        tent.AddPlate([(side * WIDTH * 0.96, -LENGTH - 0.01, 0), (side * 0.42, -LENGTH - 0.05, 0),
                       (side * 0.03, -LENGTH - 0.02, HEIGHT - 0.04)], (0, 0, 0.5), LIGHT_CLOTH, 1.1)
        for y in (-LENGTH * 0.9, 0, LENGTH * 0.9):
            AddRope(tent, (side * WIDTH * 0.52, y, HEIGHT * 0.45), (side * (WIDTH + 0.6), y, 0.1))
    for y in (-LENGTH + 0.04, LENGTH - 0.04):
        tent.AddPlate([(-WIDTH * 0.95, y, 0), (WIDTH * 0.95, y, 0), (0, y, HEIGHT - 0.06)], (0, 0, 0.5),
                      DARKNESS if y < 0 else CLOTH, 1.0)
        end = math.copysign(LENGTH, y)
        AddRope(tent, (0, end, HEIGHT), (0, end * 1.6, 0.1))
    tent.AddRod((0, -LENGTH - 0.08, -0.05), (0, -LENGTH - 0.08, HEIGHT + 0.14), 0.04, POLE, 1.0)
    return TENT_COLORS, {"Tent": tent}


def MakeArmyTent():
    """The large one of the staff, with walls, windows and an entrance at the front."""
    random, tent = numpy.random.default_rng(42), PropMesh()
    WIDTH, LENGTH, WALL, HEIGHT, EDGE = 1.75, 2.6, 1.30, 2.45, 0.18
    ridge = LENGTH - 1.0
    tent.AddBoard((0, 0, WALL / 2 - 0.05), (WIDTH * 2, LENGTH * 2, WALL + 0.1), CLOTH, 0.9)
    corners = [numpy.array((x * (WIDTH + EDGE), y * (LENGTH + EDGE), WALL - 0.10))
               for x, y in ((-1, -1), (1, -1), (1, 1), (-1, 1))]
    front, back = numpy.array((0, -ridge, HEIGHT)), numpy.array((0, ridge, HEIGHT))
    for a, b, c, d in ((corners[0], corners[3], back, front), (corners[1], corners[2], back, front),
                       (corners[0], corners[1], front, front), (corners[3], corners[2], back, back)):
        def FindPlace(along, up):
            low, high = a + (b - a) * along, d + (c - d) * along
            return low + (high - low) * up - numpy.array((0, 0, 0.07)) * math.sin(math.pi * up) * math.sin(math.pi * along)

        tent.AddCloth(FindPlace, (0, 0, 0.5), LIGHT_CLOTH, 0.92, random)
        tent.AddRod(a, b, 0.04, CLOTH, 0.8, 6)  # The hem
    for start, end in ((corners[0], front), (corners[1], front), (corners[2], back), (corners[3], back), (front, back)):
        tent.AddRod(start, end, 0.035, CLOTH, 0.8, 6)
    for side in (-1, 1):
        for y in (-0.95, 0.95):
            tent.AddBoard((side * WIDTH, y, 0.78), (0.05, 0.72, 0.44), DARKNESS, 1.0)
        tent.AddBoard((side * 0.58, -LENGTH - 0.03, 0.58), (0.20, 0.10, 1.2), LIGHT_CLOTH, 1.1)
        for y in (-LENGTH, -LENGTH / 3, LENGTH / 3, LENGTH):
            AddRope(tent, (side * (WIDTH + EDGE), y, WALL - 0.08), (side * (WIDTH + 1.05), y, 0.1))
    tent.AddBoard((0, -LENGTH, 0.55), (0.98, 0.06, 1.15), DARKNESS, 1.0)
    return TENT_COLORS, {"Tent": tent}


CRATE_COLORS = Palette((.300, .155, .065), (.420, .240, .110), (.150, .075, .030))


def MakeCrate():
    """1 m high, with a frame of lighter boards. It is empty: the boards stand close together."""
    random, nodes = numpy.random.default_rng(7), {}

    def AddPart(name, turn, middle, size, column, spread):
        part = PropMesh()
        part.turn = turn
        part.AddBoard(turn @ middle, size, column, random.uniform(1 - spread, 1 + spread), turn=turn)
        nodes[f"{name}{len(nodes) + 1}"] = part

    turns = [MakeTurn(quarter * math.pi / 2) for quarter in range(4)]
    for index in range(4):
        k = (index - 1.5) * 0.243
        AddPart("Top", turns[0], (k, 0, 0.965), (0.238, 0.98, 0.06), 0, 0.2)
        for turn in turns:
            AddPart("Side", turn, (k, -0.47, 0.49), (0.238, 0.05, 0.94), 0, 0.2)
    for side in (-1, 1):
        AddPart("Lath", turns[0], (0, side * 0.43, 1.01), (1.02, 0.13, 0.05), 1, 0.05)
    for turn in turns:
        for z in (0.09, 0.91):
            AddPart("Lath", turn, (0, -0.52, z), (1.05, 0.05, 0.14), 1, 0.05)
    return CRATE_COLORS, nodes


def AddBarrel(mesh, random):
    mesh.AddRound((0, 0, 0), [(0.29, 0), (0.33, 0.02), (0.30, 0.05), (0.30, 0.29), (0.335, 0.32), (0.30, 0.35), (0.30, 0.62),
                              (0.335, 0.65), (0.30, 0.68), (0.30, 0.94), (0.33, 0.97), (0.30, 0.99), (0.28, 0.96), (0, 0.96)],
                  0, 1.0, sides=20, random=random, spots=0.10)
    mesh.AddRound((0.14, 0.09, 0.95), [(0.05, 0), (0.05, 0.05), (0, 0.05)], 1, 1.0, sides=8)


def MakeBarrel():
    barrel = PropMesh()
    AddBarrel(barrel, numpy.random.default_rng(8))
    return Palette((.640, .235, .020), (.040, .040, .040)), {"Barrel": barrel}


def MakeBlueBarrel():
    barrel = PropMesh()
    AddBarrel(barrel, numpy.random.default_rng(9))
    return Palette((.045, .140, .285), (.040, .040, .040)), {"Barrel": barrel}


def MakeHayBale():
    """A roll that lies on its side, with stalks that stick out."""
    random, hay = numpy.random.default_rng(9), PropMesh()
    RADIUS, LENGTH, STALKS = 0.78, 1.4, 1500
    axis = numpy.array((1.0, 0, 0))
    base = numpy.array((-LENGTH / 2, 0, RADIUS - 0.03))
    hay.AddRound(base, [(RADIUS * 0.96, 0), (RADIUS, 0.06), (RADIUS, LENGTH - 0.06), (RADIUS * 0.96, LENGTH)], 0, 0.85,
                 axis, 28, random, 0.2)
    for end, direction in ((base, -axis), (base + axis * LENGTH, axis)):  # The layers of the roll
        for layer in range(9):
            outer = RADIUS * 0.96 * (1 - layer / 9)
            hay.AddRound(end, [(outer, 0), (outer - RADIUS * 0.96 / 9, 0)], layer % 2, 0.9, direction, 24)
    angles = random.uniform(0, 2 * math.pi, STALKS)
    out = numpy.stack([numpy.zeros(STALKS), numpy.cos(angles), numpy.sin(angles)], 1)
    along = numpy.stack([random.normal(0, 0.35, STALKS), -numpy.sin(angles), numpy.cos(angles)], 1) + out * 0.25
    starts = base + axis * random.uniform(0.03, LENGTH - 0.03, STALKS)[:, None] + out * RADIUS * 0.99
    along = Normalize(along) * random.uniform(0.16, 0.34, STALKS)[:, None]
    side = Normalize(numpy.cross(along, out)) * 0.018
    positions = numpy.stack([starts - side, starts + side, starts + along], 1).reshape(-1, 3)
    for column in range(3):
        chosen = numpy.repeat(numpy.arange(STALKS) % 3 == column, 3)
        count = STALKS // 3
        hay.AddSurface(positions[chosen], numpy.repeat(out, 3, 0)[chosen], column,
                       numpy.repeat(random.uniform(0.8, 1.2, count), 3), numpy.arange(count * 3).reshape(-1, 3))
    return Palette((.560, .390, .110), (.430, .285, .070), (.660, .500, .190)), {"Hay": hay}


def MakeSignpost():
    """Two boards that point to different sides. They lean back, so that they are seen from above."""
    random, pole = numpy.random.default_rng(10), PropMesh()
    WOOD, WHITE, POST = 0, 1, 2
    pole.AddBoard((0, 0, 1.1), (0.17, 0.17, 2.5), POST, 1.0)
    nodes = {"Pole": pole}
    for name, height, heading, front in (("Right", 2.02, 0.12, -1), ("Left", 1.42, math.pi - 0.20, 1)):  # Front is the camera
        board = PropMesh()
        board.turn = MakeTurn(heading, 0, front * 0.75)
        outline = [(-0.40, -0.24), (1.15, -0.24), (1.52, 0), (1.15, 0.24), (-0.40, 0.24)]
        y = front * 0.15
        board.AddPlate([board.turn @ (x, y, z) + (0, 0, height) for x, z in outline],
                       board.turn @ (0.4, 0, 0) + (0, 0, height), WOOD, random.uniform(0.95, 1.1), 0.07)
        for index in range(5):
            board.AddBoard(board.turn @ (index * 0.25 - 0.10, y * 1.05, 0) + (0, 0, height), (0.16, 0.02, 0.14), WHITE, 1.0,
                           cut=0.004, turn=board.turn)
        nodes["Board" + name] = board
    return Palette((.330, .175, .075), (.740, .720, .660), (.270, .220, .165)), nodes


def MakeWoodenBridge():
    """Planks across the way, over beams on piles that stand in the bed of the river. It is higher in the middle, and railings
    keep a tank on it. The same measures are in World::Bridge and Props.cpp."""
    random, bridge = numpy.random.default_rng(12), PropMesh()
    LENGTH, WIDTH, FLAT, LOW, HIGH = 12.0, 4.8, 3.0, 0.04, 0.54
    PLANK, WORN, BEAM, RAIL, IRON = range(5)

    def FindHeight(x):
        share = min(max((abs(x) - FLAT / 2) / (LENGTH / 2 - FLAT / 2), 0), 1)
        return HIGH + (LOW - HIGH) * share * share * (3 - 2 * share)

    def AddBeam(start, end, y, above, size, column, brightness):
        """From one x to another one, always at the same height above the planks."""
        first, last = FindHeight(start) + above, FindHeight(end) + above
        bridge.AddBoard(((start + end) / 2, y, (first + last) / 2), (math.hypot(end - start, last - first) + 0.04, *size),
                        column, brightness, math.atan2(last - first, end - start))

    PLANKS = 38
    step = LENGTH / PLANKS
    for index in range(PLANKS):
        x = (index + 0.5) * step - LENGTH / 2
        slope = math.atan2(FindHeight(x + step / 2) - FindHeight(x - step / 2), step)
        width, side = WIDTH + 0.25 + random.uniform(-0.12, 0.10), random.uniform(-0.05, 0.05)
        brightness = random.uniform(0.80, 1.16)
        lift = random.uniform(-0.012, 0.0)
        # Tracks have worn the planks in two strips, so the middle of a plank has another color there.
        bridge.AddBoard((x, side, FindHeight(x) - 0.045 + lift), (step - 0.035, width, 0.09), PLANK, brightness, slope,
                        0.018, None)
        for y in (-1.15, 1.15):
            bridge.AddBoard((x, y + random.uniform(-0.04, 0.04), FindHeight(x) - 0.040 + lift),
                            (step - 0.075, random.uniform(0.70, 0.95), 0.09), WORN, brightness, slope, 0.008, None)
        for y in (-2.02, 2.02):
            bridge.AddBoard((x, y, FindHeight(x) + 0.002 + lift), (0.05, 0.05, 0.02), IRON, 1.0, slope, 0.006, None)

    POSTS = (-5.6, -3.75, -2.1, 0.0, 2.1, 3.75, 5.6)
    for y in (-2.4, 2.4):
        for x in POSTS:
            isPile = abs(x) == 2.1
            low = -1.35 if isPile else FindHeight(x) - 0.25
            top = FindHeight(x) + 1.02
            size = 0.24 if isPile else 0.17
            bridge.AddBoard((x, y, (low + top) / 2), (size, size, top - low), BEAM, random.uniform(0.92, 1.08), 0, 0.035)
        for start, end in zip(POSTS, POSTS[1:]):
            AddBeam(start, end, y, 0.92, (0.15, 0.11), RAIL, random.uniform(0.92, 1.08))
            AddBeam(start, end, y, 0.50, (0.08, 0.13), RAIL, random.uniform(0.86, 1.02))
            AddBeam(start, end, y - math.copysign(0.17, y), 0.07, (0.16, 0.15), BEAM, random.uniform(0.95, 1.1))
            AddBeam(start, end, y - math.copysign(0.10, y), -0.20, (0.16, 0.22), BEAM, 0.8)
    for x in (-2.1, 2.1):
        bridge.AddBoard((x, 0, FindHeight(x) - 0.34), (0.22, 5.3, 0.22), BEAM, 0.8)
    return Palette((.330, .190, .085), (.420, .275, .145), (.185, .105, .050), (.370, .205, .090), (.060, .058, .056)), {
        "Bridge": bridge}


def AddAsh(mesh, random, coal, powder, scorched):
    """What is left on the ground after a fire: pale ash in the middle, coal around it, and scorched earth that ends in single
    spots. It is flat and consists of small triangles, each with a color of its own."""
    RADIUS, STEP = 0.98, 0.035
    count = math.ceil(RADIUS / STEP)
    k = numpy.arange(-count, count + 1)
    x, y = (axis.reshape(-1) for axis in numpy.meshgrid(k * STEP, k * STEP, indexing="ij"))
    points = numpy.stack([x, y, numpy.zeros(len(x))], 1)
    points[:, :2] += random.uniform(-0.4, 0.4, (len(points), 2)) * STEP
    points[:, 2] = 0.02 + 0.03 * numpy.clip(1 - numpy.hypot(x, y) / 0.7, 0, 1) + random.uniform(0, 0.008, len(points))
    side = 2 * count + 1
    corner = (numpy.arange(side - 1)[:, None] * side + numpy.arange(side - 1)).reshape(-1)
    triangles = numpy.concatenate([numpy.stack([corner, corner + side, corner + side + 1], 1),
                                   numpy.stack([corner, corner + side + 1, corner + 1], 1)])
    middles = points[triangles].mean(1)
    middles[:, 2] = 0

    # Large lumps give the outline and the places of the ash, small ones the grain.
    def MakeSpots(size):
        return MakeNoise(random, middles, size, 3)

    distance = numpy.hypot(middles[:, 0], middles[:, 1]) / RADIUS + 0.12 * MakeSpots(0.5) + 0.05 * MakeSpots(0.14)
    grain = random.uniform(-1, 1, len(middles))
    column = numpy.where(distance + 0.05 * grain < 0.60, coal, scorched)
    column = numpy.where((distance < 0.62) & (MakeSpots(0.34) + 0.22 * grain > 0.9 * distance - 0.25), powder, column)
    brightness = numpy.clip(1 + 0.25 * MakeSpots(0.10) + 0.22 * grain, 0.5, 1.6)
    isThere = distance + 0.17 * random.uniform(-1, 1, len(middles)) < 0.80
    corners = points[triangles[isThere]].reshape(-1, 3)
    normals = numpy.tile((0.0, 0.0, 1.0), (len(corners), 1))
    mesh.Add(corners, normals, numpy.repeat(column[isThere], 3), numpy.repeat(brightness[isThere], 3),
             numpy.arange(len(corners)).reshape(-1, 3))
    for _ in range(26):  # Pieces of coal
        angle, reach = random.uniform(0, 2 * math.pi), 0.75 * math.sqrt(random.uniform(0, 1))
        size = random.uniform(0.04, 0.10)
        mesh.AddBoard((math.cos(angle) * reach, math.sin(angle) * reach, 0.05), (size * 1.6, size * 0.8, size * 0.7), coal,
                      random.uniform(0.6, 1.7), cut=0.008, turn=MakeTurn(random.uniform(0, 3), random.normal() * 0.2))


def MakeCampfire():
    """A ring of stones with the burnt wood of the last evening, and two logs to sit on."""
    random, ash = numpy.random.default_rng(51), PropMesh()
    WOOD, FRESH, INNER, STONE, ASH, POWDER, SCORCHED = range(7)
    AddAsh(ash, random, ASH, POWDER, SCORCHED)
    nodes = {"Ash": ash}
    points, triangles = MakeIcosphere(1)
    for index in range(11):
        angle = index * 2 * math.pi / 11
        size = random.uniform(0.17, 0.22) * numpy.array((1.1, 0.9, 0.85))
        corners = points * size * (1 + 0.12 * MakeNoise(random, points, 0.9, 1))[:, None]
        stone = PropMesh()
        stone.turn = MakeTurn(angle)
        stone.AddSolid((0, 0, 0), corners[triangles] @ stone.turn.T, STONE, random.uniform(0.8, 1.15))
        stone.positions[-1] = stone.positions[-1] + (math.cos(angle) * 0.75, math.sin(angle) * 0.75, 0.12)
        nodes[f"Stone{index + 1}"] = stone
    for index in range(6):
        angle = index * math.pi / 3 + 0.2
        way = numpy.array((math.cos(angle), math.sin(angle), 0))
        start, end = way * 0.55 + (0, 0, 0.06), way * -0.04 + (0, 0, 0.46)
        stick = PropMesh()
        stick.turn = MakeTurn(angle, math.atan2(0.40, 0.59))
        stick.AddRod(start, end, 0.06, ASH, 1.6)
        nodes[f"Stick{index + 1}"] = stick
    for index, angle in enumerate((0.5, 2.6)):
        middle = numpy.array((math.cos(angle) * 1.65, math.sin(angle) * 1.65, 0.20))
        axis = numpy.array((-math.sin(angle), math.cos(angle), 0))
        log = PropMesh()
        log.turn = MakeTurn(angle)
        log.AddRound(middle - axis * 0.85, [(0.21, 0), (0.22, 0.8), (0.20, 1.7)], WOOD, 1.0, axis, 14, random, 0.25)
        for end in (-1, 1):
            log.AddCutWood(middle + axis * 0.85 * end, 0.205, axis * end, (FRESH, INNER), 1.0)
        nodes[f"Log{index + 1}"] = log
    return Palette((.185, .110, .060), (.640, .440, .215), (.420, .255, .110), (.300, .295, .280), (.040, .034, .030),
                   (.175, .165, .155), (.105, .072, .048)), nodes


PROPS = {
    "Boulder": MakeBoulder,
    "FlatBoulder": MakeFlatBoulder,
    "RailFence": MakeRailFence,
    "RailFencePost": MakeRailFencePost,
    "PicketFence": MakePicketFence,
    "PicketFencePost": MakePicketFencePost,
    "LogPile": MakeLogPile,
    "ThickLogs": MakeThickLogs,
    "Stump": MakeStump,
    "StumpWithAxe": MakeStumpWithAxe,
    "SandbagWall": MakeSandbagWall,
    "SandbagArc": MakeSandbagArc,
    "RidgeTent": MakeRidgeTent,
    "ArmyTent": MakeArmyTent,
    "Crate": MakeCrate,
    "Barrel": MakeBarrel,
    "BlueBarrel": MakeBlueBarrel,
    "HayBale": MakeHayBale,
    "Signpost": MakeSignpost,
    "Campfire": MakeCampfire,
    "WoodenBridge": MakeWoodenBridge,
}


def Main():
    folder = Path(sys.argv[1])
    for name, make in PROPS.items():
        palette, meshes = make()
        path = folder / f"{name}.glb"
        SaveModel(path, "MakeProps.py", palette, meshes)
        triangles = sum(len(part) for mesh in meshes.values() for part in mesh.triangles)
        print(f"{name}: {triangles} triangles, {path.stat().st_size // 1024} KB")


Main()
