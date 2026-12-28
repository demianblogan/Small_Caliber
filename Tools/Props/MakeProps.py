# Makes the models of rocks and fences from random numbers. The same numbers come out every time, so a model changes only when
# this file does.
#
#   python MakeProps.py <folder>
#
# Every thing is a .glb file. A fence is put together from sections of 2 m; each has a post at its left end, and a single post
# closes the row. Every part that flies away when a tank breaks the fence is a node of its own; the game finds the posts by the name "Post".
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

    def AddBoard(self, middle, size, column, brightness, tilt=0.0, cut=0.02):
        """A box with its edges cut off. The tilt turns it around the axis from the front to the back."""
        middle, half = numpy.array(middle, float), numpy.array(size, float) / 2
        cosine, sine = math.cos(tilt), math.sin(tilt)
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


PROPS = {
    "Boulder": MakeBoulder,
    "FlatBoulder": MakeFlatBoulder,
    "RailFence": MakeRailFence,
    "RailFencePost": MakeRailFencePost,
    "PicketFence": MakePicketFence,
    "PicketFencePost": MakePicketFencePost,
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
