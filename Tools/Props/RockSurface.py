# Makes a rock with textures of its own: chipped stone with cracks, and thick moss on top. Used by MakeProps.py.
#
# A rock is a ball whose every direction has its own distance to the surface. So a cube is laid around it, and each of its six
# sides is a square of the textures. The shape is calculated once at the corners of the triangles and once at every pixel of
# the textures; the difference between the two is what the normal texture shows.
#
# Z is up, lengths are in meters.

import math

import numpy

from PaletteModel import Mesh, Normalize, Textures

GRID_SIZE = 22      # Squares at a side of the cube, each has two triangles
CHART_SIZE = 384    # Pixels at a side of the cube
CHART_BORDER = 6    # Of them at every edge. They repeat what lies behind it, or smaller mip levels would show a seam
CHARTS = (3, 2)     # Columns and rows

# In linear numbers.
STONE = numpy.array((.300, .292, .272))
WARM_STONE = numpy.array((.345, .305, .245))
COLD_STONE = numpy.array((.235, .250, .262))
LICHEN = numpy.array((.500, .505, .400))
CRACK = numpy.array((.050, .046, .040))
DEEP_MOSS = numpy.array((.022, .050, .008))
MOSS = numpy.array((.080, .150, .022))
BRIGHT_MOSS = numpy.array((.190, .270, .045))


def Mix(a, b, share):
    """Colors; the share is given for every point."""
    return a + (b - a) * share[..., None]


def SmoothStep(low, high, values):
    share = numpy.clip((values - low) / (high - low), 0, 1)
    return share * share * (3 - 2 * share)


class Noise:
    """Smooth random numbers from about -1 to 1 for points in space. Size is that of the largest spots."""

    def __init__(self, random, size, layers):
        self.size = size
        self.layers = [(random.uniform(-1, 1, (16, 16, 16)), random.uniform(0, 16, 3)) for _ in range(layers)]

    def __call__(self, points):
        result, size, strength = numpy.zeros(points.shape[:-1]), self.size, 1.0
        for grid, offset in self.layers:
            place = points / size + offset
            cell = numpy.floor(place).astype(int)
            share = place - cell
            share = share * share * (3 - 2 * share)
            for corner in numpy.ndindex(2, 2, 2):
                weight = numpy.prod(numpy.where(corner, share, 1 - share), -1)
                x, y, z = numpy.moveaxis((cell + corner) % 16, -1, 0)
                result += grid[x, y, z] * weight * strength
            size, strength = size / 2, strength / 2
        return result


class Cells:
    """Divides space into cells around random points."""

    def __init__(self, random, size):
        self.size = size
        self.middles = random.uniform(0.1, 0.9, (16, 16, 16, 3))
        self.values = random.uniform(-1, 1, (16, 16, 16))
        self.slopes = random.normal(size=(16, 16, 16, 3))

    def Find(self, points):
        """For every point: the way to the middle of its cell, the distance to the edge of the cell, a random number and a
        random direction of the cell. The lengths are in sizes of a cell."""
        place = points / self.size
        cell = numpy.floor(place).astype(int)
        nearest = numpy.full(points.shape[:-1], numpy.inf)
        second = nearest.copy()
        way, value, slope = numpy.zeros(points.shape), numpy.zeros(points.shape[:-1]), numpy.zeros(points.shape)
        for step in numpy.ndindex(3, 3, 3):
            neighbor = cell + step - 1
            x, y, z = numpy.moveaxis(neighbor % 16, -1, 0)
            toPoint = place - neighbor - self.middles[x, y, z]
            distance = numpy.linalg.norm(toPoint, axis=-1)
            isNearest = distance < nearest
            second = numpy.where(isNearest, nearest, numpy.minimum(second, distance))
            nearest = numpy.where(isNearest, distance, nearest)
            way = numpy.where(isNearest[..., None], toPoint, way)
            value = numpy.where(isNearest, self.values[x, y, z], value)
            slope = numpy.where(isNearest[..., None], self.slopes[x, y, z], slope)
        return way, (second - nearest) / 2, value, slope


class Rock:
    """A ball that is cut by planes. The more planes, the rounder it is; the sharpness is that of the edges between them."""

    def __init__(self, seed, radii, height, planeCount, sharpness, moss):
        random = numpy.random.default_rng(seed)
        self.radii, self.height, self.sharpness, self.moss = numpy.array(radii), height, sharpness, moss
        self.planes = Normalize(random.normal(size=(planeCount, 3)))
        self.distances = random.uniform(0.72, 1.0, planeCount)
        self.dents = Noise(random, 0.55, 3)
        self.fine = Noise(random, 0.16, 2)

        # From here on for the textures, in meters.
        self.warp = [Noise(random, 0.30, 2) for _ in range(3)]
        self.chips = Cells(random, 0.42)
        self.smallChips = Cells(random, 0.15)
        self.cracks = Cells(random, 1.05)
        self.crackPlaces = Noise(random, 0.9, 1)
        self.grain = Noise(random, 0.06, 3)
        self.tint = Noise(random, 0.8, 2)
        self.lichen = Noise(random, 0.22, 3)
        self.mossEdge = Noise(random, 0.30, 4)
        self.tufts = Cells(random, 0.075)
        self.smallTufts = Cells(random, 0.034)

    def FindShape(self, directions):
        """The places on the surface without small details."""
        dents, fine = self.dents(directions), self.fine(directions)
        reach = (numpy.maximum(directions @ self.planes.T, 0.001) / self.distances) ** self.sharpness
        reach = numpy.minimum(reach.sum(-1) ** (-1 / self.sharpness), 1.25)
        return directions * (reach * (1 + 0.06 * dents + 0.02 * fine))[..., None] * self.radii + (0, 0, self.height)

    def FindNormals(self, directions, distance):
        """Of the shape, between points that lie this far around."""
        helper = numpy.where(numpy.abs(directions[..., 2:]) > 0.9, (1.0, 0, 0), (0, 0, 1.0))
        first = Normalize(numpy.cross(helper, directions))
        second = numpy.cross(directions, first)

        def FindSlope(axis):
            return (self.FindShape(Normalize(directions + axis * distance)) -
                    self.FindShape(Normalize(directions - axis * distance)))

        return Normalize(numpy.cross(FindSlope(first), FindSlope(second)))

    def FindSurface(self, directions):
        """For every point: how far the details stand out in meters, the color, and how much of the sky is seen."""
        shape = self.FindShape(directions)
        normals = self.FindNormals(directions, 0.05)
        warped = shape + numpy.stack([warp(shape) for warp in self.warp], -1) * 0.05

        # Stone: flat chips that lean in all directions, and few long cracks.
        stone, chipLight = numpy.zeros(shape.shape[:-1]), numpy.zeros(shape.shape[:-1])
        edges = numpy.zeros(shape.shape[:-1])
        for cells, lean in ((self.chips, 0.085), (self.smallChips, 0.060)):
            way, edge, value, slope = cells.Find(warped)
            stone += ((way * slope).sum(-1) * lean + value * 0.05) * cells.size
            chipLight += value
            edges = numpy.maximum(edges, 1 - SmoothStep(0.0, 0.010 / cells.size, edge))
        grain = self.grain(shape)
        stone += grain * 0.0035
        crackEdge = self.cracks.Find(warped)[1] * self.cracks.size
        crackWidth = 0.013 * SmoothStep(0.10, 0.65, self.crackPlaces(shape))
        crack = 1 - SmoothStep(0.25, 1.0, crackEdge / numpy.maximum(crackWidth, 1e-4))
        stone -= crack * 0.030

        # Moss lies where the rock looks up. Its edge is thick and torn.
        mossiness = (normals[..., 2] + 0.45 * self.dents(directions) + 0.30 * self.mossEdge(shape) - 1.0 +
                     0.35 * self.moss - 0.25 * crack)
        cover = SmoothStep(0.0, 0.05, mossiness)
        way, _, tuftLight, _ = self.tufts.Find(shape)
        smallWay, _, smallLight, _ = self.smallTufts.Find(shape)
        tuft = numpy.clip(1 - numpy.linalg.norm(way, axis=-1) * 1.25, 0, 1)
        smallTuft = numpy.clip(1 - numpy.linalg.norm(smallWay, axis=-1) * 1.25, 0, 1)
        moss = 0.018 + 0.020 * SmoothStep(0, 0.35, mossiness) + 0.030 * tuft + 0.013 * smallTuft

        # Dark at the ground, light where the stone has broken lately.
        tint = self.tint(shape)
        stoneColor = Mix(STONE, WARM_STONE, numpy.clip(tint, 0, 1))
        stoneColor = Mix(stoneColor, COLD_STONE, numpy.clip(-tint, 0, 1))
        stoneColor = stoneColor * (1 + 0.17 * chipLight + 0.22 * grain + 0.28 * edges)[..., None]
        stoneColor = Mix(stoneColor, LICHEN, SmoothStep(0.55, 0.70, self.lichen(shape)) * 0.65)
        stoneColor = Mix(stoneColor, CRACK, crack * 0.9)
        # A dark line under the edge of the moss lets it stand out.
        shadow = SmoothStep(-0.10, 0.0, mossiness) * (1 - cover)
        stoneColor = stoneColor * (1 - 0.55 * shadow)[..., None]

        height = tuft * 0.6 + smallTuft * 0.55 + 0.15 * tuftLight + 0.12 * smallLight
        mossColor = Mix(DEEP_MOSS, MOSS, SmoothStep(0.05, 0.50, height))
        mossColor = Mix(mossColor, BRIGHT_MOSS, SmoothStep(0.50, 1.05, height) * 0.8)

        light = 0.62 + 0.38 * numpy.clip(shape[..., 2] / 0.7, 0, 1)
        color = Mix(stoneColor, mossColor, cover) * light[..., None]
        openness = 1 - numpy.maximum(0.65 * crack * (1 - cover), 0.35 * shadow)
        openness -= cover * 0.35 * (1 - SmoothStep(0.05, 0.55, height))
        return stone * (1 - cover) + moss * cover, color, openness, cover


def FindDirections(side, across, down):
    """From the middle of the ball through a side of the cube. The places on the side go from -1 to 1, a little farther for
    the borders."""
    across, down = numpy.tan(across * math.pi / 4), numpy.tan(down * math.pi / 4)
    front = numpy.ones_like(across)
    x, y, z = [(front, across, -down), (-front, -across, -down), (-across, front, -down), (across, -front, -down),
               (across, -down, front), (across, down, -front)][side]
    return Normalize(numpy.stack([x, y, z], -1))


def ToByte(values):
    return (numpy.clip(values, 0, 1) * 255 + 0.5).astype(numpy.uint8)


def MakeRock(seed, radii, height, planeCount, sharpness, moss):
    """Returns the textures and the mesh."""
    rock = Rock(seed, radii, height, planeCount, sharpness, moss)
    mesh = Mesh()
    columns, rows = CHARTS
    pictures = [numpy.zeros((CHART_SIZE * rows, CHART_SIZE * columns, 4), numpy.uint8) for _ in range(3)]
    inner = CHART_SIZE - 2 * CHART_BORDER

    # One more line of corners around every side of the cube, for the pixels of the borders.
    lines = numpy.arange(-1, GRID_SIZE + 2)
    corners = numpy.stack(numpy.meshgrid(lines, lines), -1) / GRID_SIZE * 2 - 1
    pixels = (numpy.arange(CHART_SIZE) + 0.5 - CHART_BORDER) / inner * 2 - 1
    pixelAcross, pixelDown = numpy.meshgrid(pixels, pixels)

    for side in range(6):
        directions = FindDirections(side, corners[..., 0], corners[..., 1])
        positions = rock.FindShape(directions)
        normals = rock.FindNormals(directions, 1.0 / GRID_SIZE)
        along = numpy.gradient(positions, axis=1)
        tangents = Normalize(along - normals * (along * normals).sum(-1, keepdims=True))

        column, row = side % columns, side // columns
        places = (numpy.array((column, row)) * CHART_SIZE + CHART_BORDER + (corners * 0.5 + 0.5) * inner) / (
            columns * CHART_SIZE, rows * CHART_SIZE)

        count = GRID_SIZE + 1
        first = (numpy.arange(GRID_SIZE)[:, None] * count + numpy.arange(GRID_SIZE)).reshape(-1)
        triangles = numpy.concatenate([numpy.stack([first, first + count, first + 1], 1),
                                       numpy.stack([first + 1, first + count, first + count + 1], 1)])

        def Cut(values):
            return values[1:-1, 1:-1].reshape(-1, values.shape[-1])

        # Seen from outside, the corners of a triangle go around in the same direction everywhere.
        a, b, c = (Cut(positions)[triangles[:, corner]] for corner in range(3))
        isInside = (numpy.cross(b - a, c - a) * Cut(normals)[triangles[:, 0]]).sum(1).mean() < 0
        if isInside:
            triangles = triangles[:, ::-1]
        mesh.AddTextured(Cut(positions), Cut(normals), Cut(tangents), Cut(places), triangles)

        # What the video card sees between the corners.
        place = numpy.stack([pixelAcross, pixelDown], -1) * GRID_SIZE / 2 + GRID_SIZE / 2 + 1
        cell = numpy.clip(numpy.floor(place).astype(int), 0, GRID_SIZE + 1)
        share = place - cell

        def Interpolate(values):
            x, y, right, low = cell[..., 0], cell[..., 1], share[..., :1], share[..., 1:]
            return ((values[y, x] * (1 - right) + values[y, x + 1] * right) * (1 - low) +
                    (values[y + 1, x] * (1 - right) + values[y + 1, x + 1] * right) * low)

        pixelNormals = Normalize(Interpolate(normals))
        pixelTangents = Interpolate(tangents)
        pixelTangents = Normalize(pixelTangents - pixelNormals * (pixelTangents * pixelNormals).sum(-1, keepdims=True))
        pixelBitangents = numpy.cross(pixelNormals, pixelTangents)

        directions = FindDirections(side, pixelAcross, pixelDown)
        relief, color, openness, cover = rock.FindSurface(directions)
        surface = rock.FindShape(directions) + pixelNormals * relief[..., None]
        fronts = Normalize(numpy.cross(numpy.gradient(surface, axis=1), numpy.gradient(surface, axis=0)))
        fronts *= numpy.where((fronts * pixelNormals).sum(-1, keepdims=True) < 0, -1, 1)
        detail = numpy.stack([(fronts * axis).sum(-1) for axis in (pixelTangents, pixelBitangents, pixelNormals)], -1)

        color = numpy.where(color <= 0.0031308, color * 12.92, 1.055 * numpy.maximum(color, 1e-6) ** (1 / 2.4) - 0.055)
        nothing, everything = numpy.zeros(relief.shape), numpy.ones(relief.shape)
        chart = (slice(row * CHART_SIZE, (row + 1) * CHART_SIZE), slice(column * CHART_SIZE, (column + 1) * CHART_SIZE))
        pictures[0][chart] = ToByte(numpy.concatenate([color, nothing[..., None]], -1))
        pictures[1][chart] = ToByte(numpy.stack([openness, 0.80 + 0.15 * cover, nothing, everything], -1))
        pictures[2][chart] = ToByte(numpy.concatenate([detail * 0.5 + 0.5, everything[..., None]], -1))

    return Textures(*pictures), mesh
