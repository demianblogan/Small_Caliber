# Makes the models of rocks, fences and the things of level 1 from random numbers. The same numbers come out every time, so
# a model changes only when this file does.
#
#   python MakeProps.py <folder> [names of things]
#
# Every thing is a .glb file. A fence is put together from sections of 2 m; each has a post at its left end, and a single post
# closes the row. Every part that flies away when a tank breaks a thing is a node of its own. The game reads from the name
# what happens to it: Post, Stone, Log, Shaft and Mushroom only when the hull itself touches them, Barrel and Bale roll, Heap is hidden in the Bale, Hay, Tent,
# Net, Parachute and Reeds are pressed flat, Ash and Sawdust stay, and all others fly away together. See
# SourceCode/Gameplay/Breakables.cpp.
#
# Needs numpy; Blender brings a Python with it, see MakeProps.ps1. Z is up here, lengths are in meters.

import math
import sys
from pathlib import Path

import numpy

sys.path.insert(0, str(Path(__file__).resolve().parent.parent / "Models"))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from PaletteModel import MakeIcosphere, Mesh, MeshCopy, Normalize, Palette, Repeat, SaveModel
from RockSurface import MakeRock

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

def MakeBoulder():
    """Round, with a cap of moss."""
    textures, rock = MakeRock(3, (1.70, 1.55, 1.40), 0.60, 17, 26, 0.65)
    return textures, {"Rock": rock}


def MakeFlatBoulder():
    """Lower and with more edges, so that a group does not look like copies of one rock."""
    textures, rock = MakeRock(8, (1.42, 1.45, 1.10), 0.45, 13, 34, 0.45)
    return textures, {"Rock": rock}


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


def MakeLogs(random, count, length, radius):
    """Some different logs around the origin, for many copies."""
    logs = []
    for _ in range(count):
        logs.append(PropMesh())
        AddLog(logs[-1], random, 0, 0, length, radius)
    return logs


def AddLogRows(nodes, random, logs, counts, radius):
    """Shells break the pile, so every log is a node of its own. A turned copy looks like another log."""
    for row, count in enumerate(counts):
        for index in range(count):
            turn = MakeTurn(random.normal() * 0.008 + random.integers(2) * math.pi) @ MakeTurn(0, random.uniform(-0.6, 0.6))
            place = numpy.array(((index - (count - 1) / 2) * 2.05 * radius, 0, radius * (1 + 1.74 * row)))
            nodes[f"Log{len(nodes) + 1}"] = MeshCopy(logs[random.integers(len(logs))], turn, place)


def MakeLogPile():
    """Nine thin logs between stakes."""
    random, nodes = numpy.random.default_rng(21), {}
    AddLogRows(nodes, random, MakeLogs(random, 3, 4.0, 0.27), (4, 3, 2), 0.27)
    for y in (-1.3, 1.3):
        for side in (-1, 1):
            stake = PropMesh()
            stake.AddBoard((side * 1.19, y, 0.60), (0.1, 0.1, 1.4), GREY_WOOD, random.uniform(0.9, 1.1), side * 0.06)
            nodes[f"Stake{len(nodes) + 1}"] = stake
    return LOG_COLORS, nodes


def MakeThickLogs():
    """Five thick logs, and one that has rolled down."""
    random, nodes = numpy.random.default_rng(22), {}
    AddLogRows(nodes, random, MakeLogs(random, 3, 4.6, 0.42), (3, 2), 0.42)
    nodes["Log6"] = MeshCopy(MakeLogs(random, 1, 3.9, 0.36)[0], MakeTurn(-0.09), numpy.array((1.95, 0, 0.36)))
    return LOG_COLORS, nodes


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


def MakeSacks(random):
    """Some different sacks around the origin. Shells break the walls, so every sack there is a node with one of them."""
    sacks = []
    for _ in range(6):
        sacks.append(PropMesh())
        sacks[-1].AddSack(random, (0, 0, 0), 0, 0, 1)
    return sacks


def AddSackCopy(nodes, random, sacks, place, angle):
    turn = MakeTurn(angle + random.normal() * 0.04 + random.integers(2) * math.pi)
    nodes[f"Sack{len(nodes) + 1}"] = MeshCopy(sacks[random.integers(len(sacks))], turn, numpy.array(place))


def MakeSandbagWall():
    random, nodes = numpy.random.default_rng(31), {}
    sacks = MakeSacks(random)
    for row in range(5):
        for index in range(6 - row % 2):
            place = ((index - 2.5 + row % 2 / 2) * 0.90, random.normal() * 0.02, 0.13 + row * 0.25)
            AddSackCopy(nodes, random, sacks, place, 0)
    return SACK_COLORS, nodes


def MakeSandbagArc():
    """Half a circle that protects a tank from the front. Its radius is 2.6 m."""
    random, nodes = numpy.random.default_rng(32), {}
    sacks = MakeSacks(random)
    for row in range(5):
        count = 10 - row % 2
        for index in range(count):
            angle = (index - (count - 1) / 2) * 0.342
            place = (math.sin(angle) * 2.6, 1.7 - math.cos(angle) * 2.6, 0.13 + row * 0.25)
            AddSackCopy(nodes, random, sacks, place, angle)
    return SACK_COLORS, nodes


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
    return Palette((.560, .390, .110), (.430, .285, .070), (.660, .500, .190)), {
        "Bale": hay, "Heap": MakeHayHeap(random, (0, 0, 0.75), (0.52, 0.48, 0.36), (0, 1, 2))}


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


def MakeRodTurn(start, end):
    """The axes along a rod, X is its length."""
    along = Normalize(numpy.array(end, float) - start)
    across = Normalize(numpy.cross((0, 1, 0) if abs(along[2]) > 0.9 else (0, 0, 1), along))
    return numpy.stack([along, across, numpy.cross(along, across)], 1)


def AddRodNode(nodes, name, start, end, radius, column, brightness, sides=8):
    rod = PropMesh()
    rod.turn = MakeRodTurn(start, end)
    rod.AddRod(start, end, radius, column, brightness, sides)
    nodes[name] = rod


def AddBoardNode(nodes, name, middle, size, column, brightness, turn=None):
    board = PropMesh()
    if turn is not None:
        board.turn = turn
    board.AddBoard(middle, size, column, brightness, turn=board.turn)
    nodes[name] = board


def MakeCartWheel(middle, radius, wood, iron):
    """Upright, with its axle along X."""
    WIDTH, RIM, SPOKES = 0.10, 0.10, 5
    wheel, middle = PropMesh(), numpy.array(middle, float)
    side = middle - (WIDTH / 2, 0, 0)
    axle = (1, 0, 0)
    wheel.AddRound(side, [(radius - RIM, 0), (radius, 0), (radius, WIDTH), (radius - RIM, WIDTH), (radius - RIM, 0)], wood, 0.9,
                   axle, 22)
    wheel.AddRound(side + (0.01, 0, 0), [(radius, 0), (radius + 0.025, 0), (radius + 0.025, WIDTH - 0.02),
                                         (radius, WIDTH - 0.02)], iron, 1, axle, 22)
    for spoke in range(SPOKES):  # Each one goes through the hub
        wheel.AddBoard(middle, (0.05, 0.075, 2 * radius - 0.12), wood, 1.1, cut=0.012,
                       turn=MakeTurn(0, 0, math.pi * spoke / SPOKES))
    wheel.AddRound(middle - (WIDTH, 0, 0), [(0, 0), (0.08, 0), (0.09, WIDTH), (0.08, 2 * WIDTH), (0, 2 * WIDTH)], wood,
                   0.8, axle, 12)
    return wheel


def MakeHayHeap(random, center, radii, columns):
    """A half ball of stalks."""
    STALKS, LENGTH = 900, 0.3
    heap = PropMesh()
    points, triangles = MakeIcosphere(3)
    surface = points * radii * (1 + 0.10 * MakeNoise(random, points, 0.6, 2))[:, None] + center
    heap.AddSurface(surface, Normalize(points / numpy.array(radii)), columns[0],
                    0.85 * (1 + 0.15 * MakeNoise(random, points, 0.4, 2)), triangles)

    out = Normalize(random.normal(size=(STALKS, 3)))
    out[:, 2] = abs(out[:, 2])
    starts = out * radii + center
    along = Normalize(random.normal(size=(STALKS, 3)) * (1, 1, 0.4) + out * 0.25)
    along *= random.uniform(0.5, 1, STALKS)[:, None] * LENGTH
    side = Normalize(numpy.cross(along, out)) * 0.02
    positions = numpy.stack([starts - side, starts + side, starts + along], 1).reshape(-1, 3)
    for index, column in enumerate(columns):
        chosen = numpy.repeat(numpy.arange(STALKS) % len(columns) == index, 3)
        count = chosen.sum() // 3
        heap.AddSurface(positions[chosen], numpy.repeat(out, 3, 0)[chosen], column,
                        numpy.repeat(random.uniform(0.8, 1.25, count), 3), numpy.arange(count * 3).reshape(-1, 3))
    return heap


def MakeHayCart():
    """A farm cart full of hay. No horse is there, so its shafts lie on the ground."""
    random, nodes = numpy.random.default_rng(61), {}
    WOOD, LIGHT, IRON, HAY, DARK_HAY, LIGHT_HAY = range(6)
    for index in range(6):
        AddBoardNode(nodes, f"Floor{index + 1}", ((index - 2.5) * 0.235, 0, 0.80), (0.225, 2.5, 0.06), WOOD,
                     random.uniform(0.8, 1.15))
    for index, side in enumerate((-1, 1)):
        TILT = side * 0.12
        wall = PropMesh()
        for z in (0.98, 1.22):
            wall.AddBoard((side * 0.74, 0, z), (0.05, 2.55, 0.19), LIGHT, random.uniform(0.85, 1.1), TILT)
        for y in (-1.1, 0, 1.1):
            wall.AddBoard((side * 0.79, y, 1.05), (0.06, 0.09, 0.66), WOOD, 0.9, TILT)
        nodes[f"Wall{index + 1}"] = wall
        nodes[f"Wheel{index + 1}"] = MakeCartWheel((side * 0.98, 0.12, 0.60), 0.60, LIGHT, IRON)
        AddRodNode(nodes, f"Shaft{index + 1}", (side * 0.52, -1.2, 0.78), (side * 0.50, -3.0, 0.12), 0.05, LIGHT, 1.0)
        AddBoardNode(nodes, f"End{index + 1}", (0, side * 1.26, 1.02), (1.44, 0.05, 0.34), LIGHT, 1.0)
    AddRodNode(nodes, "Axle", (-0.98, 0.12, 0.60), (0.98, 0.12, 0.60), 0.06, IRON, 1.0)
    AddRodNode(nodes, "ShaftBar", (-0.52, -2.2, 0.45), (0.52, -2.2, 0.45), 0.035, WOOD, 1.0)
    AddBoardNode(nodes, "Prop", (0.3, -1.0, 0.40), (0.08, 0.08, 0.78), WOOD, 1.0)
    nodes["Hay"] = MakeHayHeap(random, (0, 0.05, 1.05), (0.72, 1.2, 0.55), (HAY, DARK_HAY, LIGHT_HAY))
    return Palette((.270, .150, .065), (.390, .225, .100), (.085, .085, .090), (.560, .390, .110), (.430, .285, .070),
                   (.660, .500, .190)), nodes


def AddReedLeaf(mesh, base, heading, lean, height, width, column, brightness):
    """A long leaf that bends to the side. It is seen from both sides."""
    STEPS = 5
    way = numpy.array((math.cos(heading), math.sin(heading), 0))
    across = numpy.array((-way[1], way[0], 0)) * width / 2
    points = []
    for step in range(STEPS + 1):
        share = step / STEPS
        middle = base + way * lean * share ** 2 + (0, 0, height * share * (1 - 0.18 * lean * share))
        half = across * (1 - share ** 2.5)
        points += [middle - half, middle + half]
    points = numpy.array(points)
    triangles = numpy.array([corners for k in range(0, 2 * STEPS, 2) for corners in ((k, k + 1, k + 3), (k, k + 3, k + 2))])
    light = brightness * numpy.repeat(0.65 + 0.5 * numpy.arange(STEPS + 1) / STEPS, 2)  # Dark between the leaves
    for side in (-1, 1):
        mesh.AddSurface(points, Repeat(-way * side + (0, 0, 1.6), len(points)), column, light, triangles)


def MakeReeds():
    """For the banks of a brook."""
    random, reeds = numpy.random.default_rng(64), PropMesh()
    LEAF_KINDS, CATTAIL, STEM = 3, 3, 4

    def ChooseBase(reach):
        angle, distance = random.uniform(0, 2 * math.pi), math.sqrt(random.uniform(0, 1)) * reach
        return angle, numpy.array((math.cos(angle) * distance, math.sin(angle) * distance * 0.62, 0))

    for index in range(58):
        angle, base = ChooseBase(1.0)
        AddReedLeaf(reeds, base, angle + random.normal() * 0.6, random.uniform(0.15, 0.75), random.uniform(1.0, 1.75),
                    random.uniform(0.07, 0.11), index % LEAF_KINDS, random.uniform(0.85, 1.2))
    for _ in range(9):
        _, base = ChooseBase(0.8)
        top = base + (random.normal() * 0.12, random.normal() * 0.12, random.uniform(1.5, 2.0))
        up = Normalize(top - base)
        reeds.AddRod(base, top, 0.022, STEM, 1.0, 6)
        reeds.AddRound(top - up * 0.30, [(0, 0), (0.055, 0.02), (0.062, 0.15), (0.05, 0.29), (0, 0.31)], CATTAIL,
                       random.uniform(0.85, 1.2), up, 10)
        reeds.AddRod(top, top + up * 0.14, 0.014, STEM, 1.2, 5)
    return Palette((.190, .320, .090), (.270, .400, .120), (.380, .450, .150), (.230, .095, .030), (.340, .350, .140)), {
        "Reeds": reeds}


def AddTrunkMoss(mesh, random, start, end, turn, column, findRadius, height):
    """A patch with an uneven edge on the upper side of a trunk along X."""
    waves = random.uniform(0, 2 * math.pi, 3)

    def FindPoint(along, across):
        edge = math.sin(math.pi * along) ** 0.45
        edge *= 0.85 + 0.16 * math.sin(along * 13 + waves[0]) + 0.12 * math.sin(along * 29 + waves[1])
        angle = math.pi / 2 + turn + (across * 2 - 1) * 1.05 * edge
        x = start + (end - start) * along + 0.06 * math.sin(across * 11 + waves[2])
        # Thick in the middle, and in the bark at the edge.
        radius = findRadius(x) + 0.055 * math.sin(math.pi * across) ** 0.5 * min(1, edge * 1.2) - 0.012
        return x, math.cos(angle) * radius, height + math.sin(angle) * radius

    mesh.AddCloth(FindPoint, (0, 0, height), column, 1.0, random, (26, 12))


def MakeFallenTrunk():
    """An old spruce that the wind has thrown over: roots with earth at one end, splinters at the other."""
    random, trunk = numpy.random.default_rng(65), PropMesh()
    BARK, FRESH, INNER, MOSS, LIGHT_MOSS, SOIL = range(6)
    LENGTH, RADIUS, HEIGHT = 5.2, 0.44, 0.40
    foot, top = -LENGTH / 2, LENGTH / 2
    axis = (1, 0, 0)

    trunk.AddRound((foot, 0, HEIGHT), [(RADIUS * 1.18, 0), (RADIUS * 1.02, 0.4), (RADIUS, 1.6), (RADIUS * 0.93, 3.6),
                                       (RADIUS * 0.86, LENGTH)], BARK, 1.0, axis, 18, random, 0.28)
    trunk.AddRound((top, 0, HEIGHT), [(RADIUS * 0.86, 0), (RADIUS * 0.5, 0.03), (0, 0.05)], FRESH, 0.95, axis, 14)
    for index in range(9):
        angle, length = index * 2 * math.pi / 9, random.uniform(0.18, 0.5)
        middle = (top + length / 2 - 0.05, math.cos(angle) * RADIUS * 0.62, HEIGHT + math.sin(angle) * RADIUS * 0.62)
        trunk.AddBoard(middle, (length, 0.16, 0.09), FRESH if index % 3 else INNER, random.uniform(0.8, 1.15), cut=0.03,
                       turn=MakeTurn(0, 0, angle + math.pi / 2))

    trunk.AddRound((foot - 0.16, 0, HEIGHT + 0.10), [(0, 0), (0.62, 0.02), (0.74, 0.10), (0.60, 0.24), (RADIUS, 0.34)], SOIL,
                   1.0, axis, 16, random, 0.35)
    rootStart = numpy.array((foot - 0.02, 0, HEIGHT + 0.10))
    for index in range(11):
        angle = index * 2 * math.pi / 11 + random.normal() * 0.1
        way = numpy.array((-0.25, math.cos(angle), math.sin(angle)))
        start, end = rootStart + way * 0.45, rootStart + way * random.uniform(0.85, 1.25)
        end[2] = max(end[2], 0.02)
        length = numpy.linalg.norm(end - start)
        trunk.AddRound(start, [(0.12, 0), (0.07, length * 0.6), (0.02, length)], BARK, 1.1, end - start, 8)

    for x, angle, length in ((-0.6, 1.1, 0.55), (0.7, 2.2, 0.45), (1.5, 0.7, 0.5), (1.9, 2.6, 0.35), (0.1, 2.5, 0.3)):
        way = Normalize(numpy.array((0.35, math.cos(angle), math.sin(angle))))  # A broken branch
        start = numpy.array((x, math.cos(angle) * RADIUS * 0.85, HEIGHT + math.sin(angle) * RADIUS * 0.85))
        trunk.AddRound(start, [(0.09, 0), (0.06, length), (0, length)], BARK, 1.1, way, 8)
        trunk.AddRound(start + way * (length + 0.004), [(0.055, 0), (0, 0)], FRESH, 1.0, way, 8)

    def FindRadius(x):
        return RADIUS * (1.02 - 0.12 * (x - foot) / LENGTH)

    for start, end, turn, column in ((-2.2, 0.1, 0.15, MOSS), (0.2, 1.5, -0.25, LIGHT_MOSS), (1.55, 2.35, 0.2, MOSS)):
        AddTrunkMoss(trunk, random, start, end, turn, column, FindRadius, HEIGHT)
    return Palette((.150, .092, .052), (.560, .370, .170), (.400, .240, .105), (.150, .230, .035), (.200, .270, .050),
                   (.110, .070, .042)), {"Trunk": trunk}


def MakeMushroom(random, x, y, height, radius, lean, capColumn, hasSpots):
    STEM, UNDER, SPOT = 2, 3, 1
    FLATNESS = 0.72  # Of the cap
    mushroom, base = PropMesh(), numpy.array((x, y, 0))
    axis = numpy.array((*lean, 1.0))
    up = Normalize(axis)
    cap = base + up * height * 0.78
    mushroom.AddRound(base, [(radius * 0.36, 0), (radius * 0.26, height * 0.25), (radius * 0.22, height * 0.8)], STEM, 1.0,
                      axis, 12)
    mushroom.AddRound(base + up * height * 0.55, [(radius * 0.23, 0.03), (radius * 0.42, -0.02), (radius * 0.23, 0.04)], STEM,
                      1.1, axis, 12)
    mushroom.AddRound(cap, [(radius * 0.22, -0.02 * radius), (radius * 0.97, -0.02 * radius)], UNDER, 1.0, axis, 18)

    turn, size = MakeTurn(0, math.atan2(lean[0], 1), -math.atan2(lean[1], 1)), numpy.array((1, 1, FLATNESS))
    points, triangles = MakeIcosphere(3)
    isUpper = numpy.all(points[triangles][:, :, 2] > -0.12, 1)
    mushroom.AddSurface(points * size * radius @ turn.T + cap, Normalize(points / size) @ turn.T, capColumn,
                        1.0 + 0.12 * points[:, 2], triangles[isUpper])
    for index in range(13 if hasSpots else 0):
        angle, rise = index * 2.4, math.pi / 2 - math.sqrt((index + 0.4) / 13) * 1.35
        way = numpy.array((math.cos(angle) * math.cos(rise), math.sin(angle) * math.cos(rise), math.sin(rise)))
        out = Normalize(turn @ (way / size))
        mushroom.AddRound(turn @ (way * size * radius) + cap - out * 0.01,
                          [(radius * random.uniform(0.09, 0.15), 0), (radius * 0.07, 0.025), (0, 0.03)], SPOT, 1.0, out, 8)
    return mushroom


def MakeMushrooms():
    """Larger than real ones, or the grass would hide them."""
    random, nodes = numpy.random.default_rng(66), {}
    RED, BROWN = 0, 4
    SIZE = 0.8
    for x, y, height, radius, column, lean in (
            (0, 0, 0.95, 0.40, RED, (0.05, -0.05)), (0.55, -0.25, 0.62, 0.27, RED, (0.2, -0.1)),
            (-0.48, -0.22, 0.55, 0.23, RED, (-0.2, -0.1)), (0.20, -0.58, 0.44, 0.17, RED, (0.1, -0.25)),
            (-0.35, 0.42, 0.60, 0.25, BROWN, (-0.15, 0.1)), (0.50, 0.40, 0.50, 0.20, BROWN, (0.2, 0.2))):
        nodes[f"Mushroom{len(nodes) + 1}"] = MakeMushroom(random, x * SIZE, y * SIZE, height * SIZE, radius * SIZE, lean,
                                                          column, column == RED)
    return Palette((.560, .050, .020), (.800, .770, .680), (.720, .660, .520), (.600, .500, .340), (.360, .170, .055)), nodes


def MakeAmmoBoxes():
    """Boxes with shells. One is open, and its lid leans on it."""
    random, nodes = numpy.random.default_rng(68), {}
    GREEN, STRAP, WHITE, ROPE, BRASS, TIP, DARK = range(7)
    LENGTH, WIDTH, HEIGHT = 1.35, 0.55, 0.38

    def AddHandles(box, place):
        for side in (-1, 1):
            x = side * LENGTH / 2
            points = [place((x + side * 0.03, -0.13, HEIGHT * 0.6)), place((x + side * 0.09, -0.07, HEIGHT * 0.45)),
                      place((x + side * 0.09, 0.07, HEIGHT * 0.45)), place((x + side * 0.03, 0.13, HEIGHT * 0.6))]
            for start, end in zip(points, points[1:]):
                box.AddRod(start, end, 0.02, ROPE, 1.0, 6)

    def StartBox(corner, heading):
        box = PropMesh()
        box.turn = MakeTurn(heading)
        return box, lambda point: box.turn @ numpy.array(point) + corner

    for corner, heading in (((-0.2, 0.35, 0), 0.04), ((-0.15, -0.32, 0), -0.05), ((-0.2, 0.05, 0.40), 0.13)):
        box, place = StartBox(corner, heading)
        box.AddBoard(place((0, 0, HEIGHT / 2)), (LENGTH, WIDTH, HEIGHT - 0.05), GREEN, random.uniform(0.9, 1.1), turn=box.turn)
        box.AddBoard(place((0, 0, HEIGHT - 0.02)), (LENGTH + 0.05, WIDTH + 0.05, 0.06), GREEN, 1.2, turn=box.turn)
        for x in (-0.42, 0.42):
            box.AddBoard(place((x, 0, HEIGHT + 0.015)), (0.10, WIDTH + 0.07, 0.04), STRAP, 1.0, cut=0.012, turn=box.turn)
        box.AddBoard(place((0, 0, HEIGHT + 0.013)), (0.40, 0.09, 0.01), WHITE, 1.0, cut=0.002, turn=box.turn)
        AddHandles(box, place)
        nodes[f"Box{len(nodes) + 1}"] = box

    box, place = StartBox((1.25, -0.35, 0), 1.35)
    box.AddBoard(place((0, 0, 0.05)), (LENGTH, WIDTH, 0.06), DARK, 2.0, turn=box.turn)
    for side in (-1, 1):
        box.AddBoard(place((0, side * WIDTH / 2, HEIGHT / 2)), (LENGTH, 0.05, HEIGHT), GREEN, 1.0, turn=box.turn)
        box.AddBoard(place((side * LENGTH / 2, 0, HEIGHT / 2)), (0.05, WIDTH + 0.05, HEIGHT), GREEN, 1.1, turn=box.turn)
    AddHandles(box, place)
    nodes["OpenBox"] = box
    axis = box.turn @ (1, 0, 0)
    for index in range(5):
        y, shell = (index - 2) * 0.095, PropMesh()
        shell.turn = box.turn
        shell.AddRound(place((-0.55, y, 0.27)), [(0, 0), (0.045, 0), (0.045, 0.72)], BRASS, random.uniform(0.9, 1.15), axis, 10)
        shell.AddRound(place((0.17, y, 0.27)), [(0.04, 0), (0.035, 0.18), (0, 0.36)], TIP, 1.0, axis, 10)
        nodes[f"Shell{index + 1}"] = shell
    AddBoardNode(nodes, "Lid", place((0, WIDTH / 2 + 0.13, HEIGHT + 0.22)), (LENGTH + 0.04, WIDTH + 0.03, 0.05), GREEN, 1.15,
                 box.turn @ MakeTurn(0, 0, -1.15))
    return Palette((.135, .185, .055), (.250, .190, .090), (.740, .720, .620), (.520, .420, .250), (.640, .400, .080),
                   (.340, .130, .045), (.040, .035, .025)), nodes


def MakeRadioTable():
    """A folding table with a radio, a map with the ways of the enemy and a lamp, and a stool in front of it."""
    random, nodes = numpy.random.default_rng(69), {}
    WOOD, GREEN, DARK, PAPER, LINE, STEEL, LAMP = range(7)
    for index in range(4):
        AddBoardNode(nodes, f"Board{index + 1}", (0, (index - 1.5) * 0.235, 0.82), (1.75, 0.225, 0.05), WOOD,
                     random.uniform(0.85, 1.15))
    for index, side in enumerate((-1, 1)):
        legs = PropMesh()
        for tilt in (-0.62, 0.62):
            legs.AddBoard((side * 0.72, 0, 0.40), (0.07, 0.07, 1.05), WOOD, 0.8, turn=MakeTurn(0, 0, tilt))
        nodes[f"Legs{index + 1}"] = legs
    AddBoardNode(nodes, "Bar", (0, 0, 0.42), (1.5, 0.06, 0.06), WOOD, 0.8)

    radio, front = PropMesh(), (0, -1, 0)
    radio.AddBoard((-0.42, 0.16, 1.07), (0.66, 0.42, 0.44), GREEN, 1.0)
    radio.AddBoard((-0.42, -0.06, 1.07), (0.58, 0.03, 0.36), DARK, 1.6, cut=0.006)
    for x in (-0.60, -0.42, -0.24):
        radio.AddRound((x, -0.075, 1.15), [(0, 0), (0.06, 0), (0.06, 0.02), (0, 0.02)], PAPER, 1.0, front, 12)
    for x in (-0.60, -0.48, -0.36, -0.24):
        radio.AddRound((x, -0.075, 0.97), [(0.035, 0), (0.03, 0.04), (0, 0.04)], STEEL, 1.4, front, 8)
    radio.AddBoard((-0.42, 0.16, 1.30), (0.20, 0.05, 0.03), STEEL, 1.0)
    nodes["Radio"] = radio
    AddRodNode(nodes, "Antenna", (-0.68, 0.30, 1.28), (-0.73, 0.35, 2.60), 0.02, STEEL, 0.8, 6)

    chart = PropMesh()
    chart.turn = MakeTurn(0.12)
    chart.AddBoard((0.42, -0.05, 0.856), (0.72, 0.60, 0.012), PAPER, 1.0, cut=0.003, turn=chart.turn)
    for x, y, heading, length in ((0.3, 0.05, 0.5, 0.35), (0.52, -0.12, -0.4, 0.4), (0.45, 0.12, 1.2, 0.2)):
        chart.AddBoard((x, y, 0.866), (length, 0.025, 0.008), LINE, 1.0, cut=0.002, turn=MakeTurn(heading))
    nodes["Map"] = chart
    lamp = PropMesh()
    lamp.AddRound((0.76, 0.30, 0.845), [(0.09, 0), (0.09, 0.05), (0.05, 0.07), (0.055, 0.22), (0.08, 0.25), (0, 0.32)], LAMP,
                  1.0, sides=12)
    nodes["Lamp"] = lamp

    stool, x, y = PropMesh(), 0.15, -0.95
    stool.AddRound((x, y, 0), [(0.24, 0.42), (0.25, 0.44), (0.25, 0.49), (0, 0.50)], WOOD, 1.1, sides=14)
    for leg in range(3):
        angle = leg * 2 * math.pi / 3 + 0.4
        way = numpy.array((math.cos(angle), math.sin(angle), 0))
        stool.AddRod((x, y, 0.44) + way * 0.13, (x, y, 0) + way * 0.24, 0.03, WOOD, 0.8)
    nodes["Stool"] = stool
    return Palette((.350, .205, .095), (.140, .180, .065), (.035, .036, .034), (.720, .660, .480), (.520, .060, .030),
                   (.180, .185, .190), (.640, .380, .060)), nodes


def MakeCamouflageNet():
    """A net with strips of cloth on five poles. Other things can stand under it."""
    random, net, nodes = numpy.random.default_rng(70), PropMesh(), {}
    POLE, DARK, GREEN, LIGHT, OCHRE, ROPE = range(6)
    HALF_WIDTH, HALF_DEPTH, HEIGHT = 2.9, 2.3, 2.15
    ROWS, COLUMNS = 40, 30

    def FindPoint(u, v):
        x, y = u * 2 - 1, v * 2 - 1
        inside, edge = (1 - x * x) * (1 - y * y), max(abs(x), abs(y))
        # Between the poles it sags, and its sides hang down.
        height = HEIGHT - 0.45 * inside + 0.35 * inside ** 2 - 0.95 * (1 - abs(x * y)) * edge ** 6
        return x * HALF_WIDTH * (0.90 + 0.10 * y * y), y * HALF_DEPTH * (0.90 + 0.10 * x * x), height

    knots = numpy.array([[FindPoint(i / ROWS, j / COLUMNS) for j in range(COLUMNS + 1)] for i in range(ROWS + 1)])
    knots += random.normal(size=knots.shape) * (0.025, 0.025, 0.03)
    corners = numpy.stack([knots[:-1, :-1], knots[1:, :-1], knots[1:, 1:], knots[:-1, 1:]], 2).reshape(-1, 4, 3)
    middles = corners.mean(1)
    spots = MakeNoise(random, middles, 1.0, 2)
    isThere = random.uniform(0, 1, len(middles)) > 0.06
    for column, low, high in ((DARK, -9, -0.25), (GREEN, -0.25, 0.15), (LIGHT, 0.15, 0.5), (OCHRE, 0.5, 9)):
        for cell in numpy.nonzero((spots >= low) & (spots < high) & isThere)[0]:
            first, second = corners[cell, 1] - corners[cell, 0], corners[cell, 3] - corners[cell, 0]
            angle, length, width = random.uniform(0, 2 * math.pi), random.uniform(0.75, 1.35), random.uniform(0.40, 0.70)
            along = (math.cos(angle) * first + math.sin(angle) * second) * length
            across = (math.cos(angle + math.pi / 2) * first + math.sin(angle + math.pi / 2) * second) * width
            strip = middles[cell] + (along, across, -along, -across) + random.normal(size=3) * (0.04, 0.04, 0.03)
            up = numpy.cross(along, across)
            up = up if up[2] > 0 else -up
            brightness = random.uniform(0.8, 1.2)
            for side, light in ((1, 1.0), (-1, 0.7)):
                net.AddSurface(strip, Repeat(up * side, 4), column, brightness * light, numpy.array([(0, 1, 2), (0, 2, 3)]))

    for x in (-1, 1):
        for y in (-1, 1):
            top = numpy.array((x * HALF_WIDTH * 0.97, y * HALF_DEPTH * 0.97, HEIGHT))
            net.AddRod(top, (x * (HALF_WIDTH + 0.75), y * (HALF_DEPTH + 0.55), 0.05), 0.018, ROPE, 1.0, 5)
            AddRodNode(nodes, f"Pole{len(nodes) + 1}", top * (1, 1, 0), top + (0, 0, 0.12), 0.05, POLE, 1.0)
    AddRodNode(nodes, "Pole5", (0, 0, 0), (0, 0, HEIGHT - 0.05), 0.05, POLE, 1.0)
    nodes["Net"] = net
    return Palette((.260, .180, .100), (.075, .125, .035), (.125, .180, .050), (.190, .215, .080), (.330, .240, .095),
                   (.520, .440, .280)), nodes


def MakeLookout():
    """A wooden tower for a guard, with a ladder. It falls into its parts."""
    random, nodes = numpy.random.default_rng(71), {}
    POLE, PLANK, ROOF, LIGHT = range(4)
    FLOOR, TOP, FOOT_REACH, REACH = 3.0, 5.0, 1.25, 0.92

    def FindCorner(x, y, height):
        reach = FOOT_REACH + (REACH - FOOT_REACH) * min(height / FLOOR, 1)
        return numpy.array((x * reach, y * reach, height))

    for x in (-1, 1):
        for y in (-1, 1):
            number = len(nodes) // 2 + 1
            AddRodNode(nodes, f"Leg{number}", FindCorner(x, y, 0), FindCorner(x, y, FLOOR), 0.09, POLE,
                       random.uniform(0.9, 1.1), 9)
            AddRodNode(nodes, f"Pillar{number}", FindCorner(x, y, FLOOR), FindCorner(x, y, TOP - 0.35), 0.07, POLE, 1.0, 9)

    # Crosses between the legs, not at the side of the ladder.
    for side, (a, b) in enumerate((((-1, -1), (-1, 1)), ((1, -1), (1, 1)), ((-1, 1), (1, 1)))):
        for level, (low, high) in enumerate(((0.35, 1.5), (1.6, 2.8))):
            cross = PropMesh()
            cross.AddRod(FindCorner(*a, low), FindCorner(*b, high), 0.045, POLE, 1.1)
            cross.AddRod(FindCorner(*b, low), FindCorner(*a, high), 0.045, POLE, 1.1)
            nodes[f"Cross{side * 2 + level + 1}"] = cross

    for group in range(3):
        floor = PropMesh()
        for index in range(group * 3, group * 3 + 3):
            floor.AddBoard(((index - 4) * 0.245, 0, FLOOR), (0.235, 2.3, 0.07), PLANK, random.uniform(0.8, 1.15))
        nodes[f"Floor{group + 1}"] = floor
    for index, side in enumerate((-1, 1)):
        sideRails, endRails = PropMesh(), PropMesh()
        for z in (FLOOR + 0.45, FLOOR + 0.9):
            sideRails.AddBoard((side * 0.98, 0, z), (0.05, 2.0, 0.13), LIGHT, 1.0)
            endRails.AddBoard((0, side * 0.98, z), (2.0, 0.05, 0.13), LIGHT, 1.0)
        nodes[f"SideRails{index + 1}"], nodes[f"EndRails{index + 1}"] = sideRails, endRails

        for part, boards in enumerate((range(-3, 0), range(0, 4))):
            roof = PropMesh()
            roof.turn = MakeTurn(0, side * 0.46)
            for board in boards:
                roof.AddBoard((side * 0.66, board * 0.375, TOP + 0.02), (1.50, 0.36, 0.05), ROOF, random.uniform(0.78, 1.2),
                              turn=roof.turn)
            nodes[f"Roof{index * 2 + part + 1}"] = roof
    AddRodNode(nodes, "Ridge", (0, -1.4, TOP + 0.36), (0, 1.4, TOP + 0.36), 0.06, POLE, 1.0)

    ladder, foot, top = PropMesh(), numpy.array((0.35, -1.95, 0)), numpy.array((0.35, -1.0, FLOOR + 0.55))
    ladder.turn = MakeRodTurn(foot, top)
    for side in (-0.24, 0.24):
        ladder.AddRod(foot + (side, 0, 0), top + (side, 0, 0), 0.045, LIGHT, 1.0)
    for step in range(9):
        middle = foot + (top - foot) * (0.085 + step * 0.096)
        ladder.AddRod(middle - (0.27, 0, 0), middle + (0.27, 0, 0), 0.032, LIGHT, 1.1)
    nodes["Ladder"] = ladder
    return Palette((.230, .140, .070), (.350, .215, .105), (.300, .195, .105), (.470, .300, .150)), nodes


def MakeSupplyCrate():
    """A steel box with a star of the player's side. The parachute has fallen beside it, so it is seen from far away."""
    random, crate = numpy.random.default_rng(73), PropMesh()
    GREEN, LIGHT, YELLOW, WHITE, STEEL, ORANGE, CLOTH, ROPE = range(8)
    crate.turn = MakeTurn(0.25)

    def Place(*point):
        return crate.turn @ numpy.array(point, float) + (-1.35, -0.5, 0)

    crate.AddBoard(Place(0, 0, 0.52), (1.30, 1.0, 0.88), GREEN, 1.0, turn=crate.turn)
    crate.AddBoard(Place(0, 0, 0.96), (1.38, 1.08, 0.10), LIGHT, 1.0, turn=crate.turn)
    for side in (-1, 1):
        crate.AddBoard(Place(0, side * 0.42, 0.06), (1.3, 0.14, 0.12), STEEL, 1.0, turn=crate.turn)
        crate.AddBoard(Place(side * 0.40, 0, 0.53), (0.12, 1.12, 0.99), YELLOW, 1.0, cut=0.012, turn=crate.turn)
        for end in (-1, 1):
            crate.AddBoard(Place(side * 0.65, end * 0.50, 0.52), (0.10, 0.10, 0.92), STEEL, 1.2, turn=crate.turn)
    corners = [Place(math.sin(k * math.pi / 5) * radius, math.cos(k * math.pi / 5) * radius, 1.016)
               for k, radius in enumerate((0.30, 0.12) * 5)]
    crate.AddSolid(Place(0, 0, 0.5), [(Place(0, 0, 1.016), corners[k], corners[(k + 1) % 10]) for k in range(10)], WHITE, 1.15)

    parachute, middle, GORES, RADIUS = PropMesh(), numpy.array((1.15, 0.45, 0)), 12, 2.0
    for gore in range(GORES):
        def FindPoint(out, across):
            angle = (gore + across) * 2 * math.pi / GORES
            wave = 0.16 * math.sin(angle * 3 + 1) * out + 0.10 * math.sin(angle * 7) * out * out
            # Some air is still under it, and every gore bulges between its seams.
            height = 0.06 + 0.62 * (1 - out ** 2.2) + 0.39 * math.sin(angle * 2 + out * 4) * out * (1 - out)
            height += 0.20 * abs(math.sin(math.pi * across)) * out * (1.05 - out)
            return middle + (math.cos(angle) * RADIUS * out * (1.05 + wave * 0.7),
                             math.sin(angle) * RADIUS * 0.78 * out * (1 + wave * 0.6), max(height, 0.05))

        parachute.AddCloth(FindPoint, middle - (0, 0, 3), ORANGE if gore % 2 else CLOTH, 1.0, random, (12, 6))
    for seam in range(4, 9):
        angle = seam * 2 * math.pi / GORES
        parachute.AddRod(middle + (math.cos(angle) * RADIUS, math.sin(angle) * RADIUS * 0.76, 0.12),
                         (-0.95, -0.42 + 0.1 * (seam - 6), 1.0), 0.016, ROPE, 1.0, 5)
    return Palette((.140, .190, .060), (.210, .260, .095), (.780, .500, .030), (.760, .740, .660), (.080, .082, .085),
                   (.700, .200, .030), (.740, .720, .660), (.550, .480, .330)), {"Supply": crate, "Parachute": parachute}


def MakeShell():
    """A projectile that flies along Y, larger than a real one so that it can be seen. The origin is in its middle."""
    shell = PropMesh()
    shell.AddRound((0, -0.27, 0), [(0, 0), (0.085, 0), (0.085, 0.09)], 0, 0.8, axis=(0, 1, 0), sides=12)
    shell.AddRound((0, -0.18, 0), [(0.085, 0), (0.095, 0.01), (0.095, 0.07), (0.085, 0.08)], 1, 1.0, axis=(0, 1, 0), sides=12)
    shell.AddRound((0, -0.10, 0), [(0.085, 0), (0.085, 0.12), (0.066, 0.24), (0.036, 0.33), (0, 0.39)], 0, 1.0,
                   axis=(0, 1, 0), sides=12)
    return Palette((.75, .42, .14), (.62, .20, .06)), {"Shell": shell}


SAWMILL_COLORS = Palette((.185, .110, .060), (.640, .440, .215), (.420, .255, .110), (.285, .190, .110), (.330, .350, .370),
                         (.740, .520, .220), (.450, .050, .025), (.050, .052, .056))
SAWDUST, ENAMEL, IRON = range(5, 8)  # After the colors of the logs


def AddLyingBoards(nodes, random, name, start, size, counts, gap):
    """Layers of boards along X with thin strips between them, so that the air dries the wood."""
    LENGTH, WIDTH, THICKNESS = size
    x, y, z = start
    for layer in range(counts[1]):
        height = z + layer * (THICKNESS + 0.05) + THICKNESS / 2
        for index in range(counts[0]):
            across = y + (index - (counts[0] - 1) / 2) * (WIDTH + gap)
            length = LENGTH * random.uniform(0.95, 1.02)
            AddBoardNode(nodes, f"{name}{len(nodes) + 1}", (x + random.uniform(-0.07, 0.07), across, height),
                         (length, WIDTH, THICKNESS), FRESH_WOOD, random.uniform(0.80, 1.16),
                         MakeTurn(random.normal() * 0.006))
        if layer + 1 < counts[1]:
            for along in (-0.36, 0, 0.36):
                AddBoardNode(nodes, f"Strip{len(nodes) + 1}", (x + along * LENGTH, y, height + THICKNESS / 2 + 0.025),
                             (0.08, counts[0] * (WIDTH + gap), 0.05), RING, 0.9)


def MakePlankStack():
    """Fresh boards that dry in the yard of the sawmill. The topmost ones lie across."""
    random, nodes = numpy.random.default_rng(81), {}
    for along in (-1.3, 1.3):
        AddBoardNode(nodes, f"Beam{len(nodes) + 1}", (along, 0, 0.08), (0.18, 1.7, 0.16), GREY_WOOD, 0.9)
    AddLyingBoards(nodes, random, "Board", (0, 0, 0.16), (4.0, 0.27, 0.10), (5, 6), 0.03)
    for index, (x, y, turn) in enumerate(((0.1, 0.2, 0.16), (-0.2, -0.32, -0.10))):
        AddBoardNode(nodes, f"Top{index + 1}", (x, y, 1.14 + index * 0.02), (3.9, 0.27, 0.09), FRESH_WOOD, 1.2, MakeTurn(turn))
    AddBoardNode(nodes, "Leaning", (0.5, -0.98, 0.50), (3.6, 0.25, 0.08), FRESH_WOOD, 1.1, MakeTurn(0.05, 0, 1.05))
    return SAWMILL_COLORS, nodes


def MakeLogCart():
    """A long cart with three thick logs between its stakes. No horse is there, so its pole lies on the ground."""
    random, nodes = numpy.random.default_rng(82), {}
    AXLES, RADIUS = (-1.45, 1.45), 0.52
    for axle, y in enumerate(AXLES):
        AddRodNode(nodes, f"Axle{axle + 1}", (-0.98, y, RADIUS), (0.98, y, RADIUS), 0.07, IRON, 1.0)
        AddBoardNode(nodes, f"Bunk{axle + 1}", (0, y, RADIUS + 0.20), (1.66, 0.24, 0.24), GREY_WOOD, 1.0)
        for side in (-1, 1):
            nodes[f"Wheel{axle * 2 + (side + 3) // 2}"] = MakeCartWheel((side * 1.0, y, RADIUS), RADIUS, RING, IRON)
            stake = PropMesh()
            stake.AddBoard((side * 0.83, y, RADIUS + 0.62), (0.10, 0.12, 0.95), RING, 1.1, side * 0.10)
            stake.AddBoard((side * 0.80, y, RADIUS + 0.28), (0.14, 0.16, 0.06), IRON, 1.2, side * 0.10)
            nodes[f"Stake{axle * 2 + (side + 3) // 2}"] = stake
    AddRodNode(nodes, "Spine", (0, -1.9, RADIUS + 0.03), (0, 1.9, RADIUS + 0.03), 0.07, GREY_WOOD, 0.9)
    AddRodNode(nodes, "Pole", (0, -1.7, RADIUS), (0.12, -3.9, 0.06), 0.055, RING, 1.1)
    AddRodNode(nodes, "PoleBar", (-0.32, -3.55, 0.17), (0.54, -3.52, 0.17), 0.035, GREY_WOOD, 1.0)
    for index, (x, z, radius, length) in enumerate(((-0.37, 1.15, 0.35, 4.9), (0.37, 1.13, 0.33, 5.2), (0.01, 1.72, 0.32, 4.6))):
        nodes[f"Log{index + 1}"] = MeshCopy(MakeLogs(random, 1, length, radius)[0], MakeTurn(random.normal() * 0.012),
                                            numpy.array((x, 0.1, z)))
    return SAWMILL_COLORS, nodes


def MakeSawBlade(middle, radius):
    """Upright along X, with its axle along Y."""
    blade, TEETH = PropMesh(), 26
    x, y, z = middle
    blade.AddRound((x, y - 0.025, z), [(0, 0), (radius, 0), (radius, 0.05), (0, 0.05)], STEEL, 1.6, (0, 1, 0), 32)
    for tooth in range(TEETH):
        angle = 2 * math.pi * tooth / TEETH
        points = [(x + math.cos(angle + turn) * reach, y - 0.02, z + math.sin(angle + turn) * reach)
                  for turn, reach in ((0, radius * 0.97), (0.20, radius * 0.97), (0.20, radius * 1.13))]
        blade.AddPlate(points, (x, y + 1, z), STEEL, 1.9, 0.04)
    blade.AddRound((x, y - 0.09, z), [(0, 0), (0.15, 0), (0.15, 0.18), (0, 0.18)], IRON, 1.2, (0, 1, 0), 14)
    return blade


def MakeSawdust(random, middle, radii, height):
    heap = PropMesh()

    def FindPoint(out, around):
        angle = around * 2 * math.pi
        reach = out * (1 + 0.10 * math.sin(angle * 3 + 1) + 0.06 * math.sin(angle * 5))
        return (middle[0] + math.cos(angle) * radii[0] * reach, middle[1] + math.sin(angle) * radii[1] * reach,
                middle[2] + height * (0.5 + 0.5 * math.cos(math.pi * out)) * (1 + 0.1 * math.sin(angle * 2)) - 0.01)

    heap.AddCloth(FindPoint, numpy.array(middle) - (0, 0, 3), SAWDUST, 1.0, random, (9, 26))
    return heap


def MakeSawShed():
    """A roof on six posts with dry boards under it."""
    random, nodes = numpy.random.default_rng(83), {}
    FRONT, BACK, HIGH, LOW, WIDTH, COUNT = -2.5, 2.5, 3.3, 2.35, 9.0, 24
    SLOPE = -math.atan2(HIGH - LOW, BACK - FRONT)

    def FindHeight(y):
        return HIGH + (LOW - HIGH) * (y - FRONT) / (BACK - FRONT)

    for x in (-4.0, 0, 4.0):
        for y in (-2.15, 2.1):
            top = FindHeight(y) - 0.16
            AddBoardNode(nodes, f"Pillar{len(nodes) + 1}", (x, y, top / 2), (0.22, 0.22, top), GREY_WOOD,
                         random.uniform(0.85, 1.1))
    for index, y in enumerate((-2.15, 0, 2.1)):
        AddBoardNode(nodes, f"Beam{index + 1}", (0, y, FindHeight(y) - 0.11), (WIDTH, 0.18, 0.18), RING, 0.95)
    for index in range(COUNT):  # Every second board lies on its neighbours
        isNew, isShort = index in (5, 15, 16), index == 19
        y = 0.6 if isShort else 0
        middle = ((index - (COUNT - 1) / 2) * WIDTH / COUNT, y + random.uniform(-0.07, 0.07),
                  FindHeight(y) + 0.03 + 0.055 * (index % 2))
        AddBoardNode(nodes, f"Roof{index + 1}", middle, (WIDTH / COUNT + 0.07, 3.9 if isShort else 5.6, 0.06),
                     FRESH_WOOD if isNew else GREY_WOOD, 0.95 if isNew else random.uniform(0.82, 1.22),
                     MakeTurn(random.normal() * 0.008, 0, SLOPE))
    AddLyingBoards(nodes, random, "Board", (-2.1, 0.9, 0.05), (3.0, 0.30, 0.12), (4, 3), 0.03)
    return SAWMILL_COLORS, nodes


def MakeSawBench():
    """The saw stands under the open sky, or nobody would see it from above. The log comes from the left, boards leave on the
    right."""
    random, nodes = numpy.random.default_rng(85), {}
    TABLE, BLADE = 0.72, (0.45, 0, 1.05)
    for side in (-1, 1):
        AddBoardNode(nodes, f"Rail{(side + 3) // 2}", (0, side * 0.42, TABLE), (10.4, 0.16, 0.18), GREY_WOOD, 1.1)
    for index, x in enumerate((-4.8, -2.9, -1.0, 1.2, 3.0, 4.8)):
        trestle = PropMesh()
        trestle.AddBoard((x, 0, TABLE - 0.14), (0.16, 1.25, 0.12), RING, 0.9)
        for side in (-1, 1):
            trestle.AddBoard((x, side * 0.52, 0.30), (0.13, 0.13, 0.64), RING, 0.85)
        nodes[f"Trestle{index + 1}"] = trestle
    for index, x in enumerate((1.9, 2.6, 3.7, 4.4)):
        AddRodNode(nodes, f"Roller{index + 1}", (x, -0.42, TABLE + 0.07), (x, 0.42, TABLE + 0.07), 0.06, IRON, 1.6)
    # Not called a log: it would stay in the air when a tank breaks the bench far from its middle.
    nodes["Timber"] = MeshCopy(MakeLogs(random, 1, 4.6, 0.38)[0], MakeTurn(math.pi / 2), numpy.array((-2.45, 0, TABLE + 0.45)))
    for index, side in enumerate((-1, 1)):
        AddBoardNode(nodes, f"Board{index + 1}", (3.15, side * 0.18, TABLE + 0.18), (3.6, 0.28, 0.11), FRESH_WOOD, 1.15,
                     MakeTurn(side * 0.03))
    nodes["Blade"] = MakeSawBlade(BLADE, 0.72)

    # It turns the blade.
    engine, (x, y, z) = PropMesh(), (BLADE[0], 1.35, BLADE[2])
    engine.AddBoard((x, y, 0.12), (1.5, 0.95, 0.24), GREY_WOOD, 0.8)
    engine.AddBoard((x + 0.1, y, 0.68), (1.05, 0.62, 0.90), ENAMEL, 1.1, cut=0.05)
    engine.AddRound((x - 0.2, y, 1.12), [(0, 0), (0.16, 0), (0.16, 0.20), (0.07, 0.24), (0.07, 0.55), (0, 0.55)], IRON, 1.3,
                    sides=12)
    engine.AddRound((x, y - 0.46, z), [(0, 0), (0.34, 0), (0.34, 0.13), (0, 0.13)], IRON, 1.5, (0, 1, 0), 20)
    nodes["Engine"] = engine
    AddRodNode(nodes, "Axle", (x, 0, z), (x, y - 0.4, z), 0.05, STEEL, 1.2)
    nodes["Sawdust"] = MakeSawdust(random, (0.9, -1.25, 0), (1.35, 0.85), 0.45)
    return SAWMILL_COLORS, nodes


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
    "HayCart": MakeHayCart,
    "Reeds": MakeReeds,
    "FallenTrunk": MakeFallenTrunk,
    "Mushrooms": MakeMushrooms,
    "AmmoBoxes": MakeAmmoBoxes,
    "RadioTable": MakeRadioTable,
    "CamouflageNet": MakeCamouflageNet,
    "Lookout": MakeLookout,
    "SupplyCrate": MakeSupplyCrate,
    "Shell": MakeShell,
    "SawShed": MakeSawShed,
    "SawBench": MakeSawBench,
    "PlankStack": MakePlankStack,
    "LogCart": MakeLogCart,
}


def Main():
    folder, names = Path(sys.argv[1]), sys.argv[2:] or PROPS
    for name in names:
        colors, meshes = PROPS[name]()
        path = folder / f"{name}.glb"
        SaveModel(path, "MakeProps.py", colors, meshes)
        triangles = sum(len(part) for mesh in meshes.values() for part in mesh.triangles)
        print(f"{name}: {triangles} triangles, {path.stat().st_size // 1024} KB")


Main()
