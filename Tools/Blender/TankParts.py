# What all tanks have in common: materials, wheels, tracks and small parts. Used by MakePlayerTank.py and MakeEnemyTanks.py.

import math
import os
import shutil
import tempfile

from mathutils import Matrix
from ModelBuilder import ClearScene, FinishNodes, Node, PlaceObjects
from SurfaceBaker import Detail, Surface, SurfaceBaker, Wear

TRACK_PITCH = 0.13  # From one link to the next


class Materials:
    def __init__(self):
        rust = (0.170, 0.062, 0.018)
        self.details = []
        self.paint = Surface("Paint", paint=0.85, roughness=0.26, bare=(0.300, 0.300, 0.310), chips=1.0, mud=1.0)
        self.castPaint = Surface("PaintCast", paint=0.85, roughness=0.28, bare=(0.300, 0.300, 0.310), chips=1.0, mud=1.0,
                                 cast=True)
        self.darkPaint = Surface("PaintDark", paint=0.40, roughness=0.42, bare=(0.260, 0.260, 0.270), chips=0.8, mud=1.0)
        self.steel = Surface("Steel", (0.055, 0.058, 0.065), roughness=0.42, metalness=0.8, bare=(0.300, 0.300, 0.310),
                             chips=0.7, stains=rust, mud=0.6)
        self.track = Surface("Track", (0.060, 0.050, 0.044), roughness=0.60, metalness=0.6, bare=(0.340, 0.330, 0.320),
                             chips=1.2, stains=rust, mud=1.5)
        self.rubber = Surface("Rubber", (0.016, 0.016, 0.017), roughness=0.85, mud=1.2)
        self.canvas = Surface("Canvas", (0.420, 0.270, 0.085), roughness=0.92, stains=(0.200, 0.115, 0.035), weave=True)
        self.wood = Surface("Wood", (0.330, 0.150, 0.045), roughness=0.80, stains=(0.140, 0.055, 0.016))
        self.glass = Surface("Glass", (0.850, 0.800, 0.600), roughness=0.12)
        self.redGlass = Surface("RedGlass", (0.600, 0.015, 0.010), roughness=0.20)
        # What a fire has left of the crew's room. Seen only when the turret is gone, so it is always burnt.
        self.soot = Surface("Soot", (0.014, 0.012, 0.011), roughness=0.95, stains=(0.050, 0.026, 0.013))
        self.burntSteel = Surface("BurntSteel", (0.050, 0.040, 0.034), roughness=0.70, metalness=0.5, bare=(0.240, 0.230, 0.220),
                                  chips=0.9, stains=(0.110, 0.042, 0.016))
        self.burntBrass = Surface("BurntBrass", (0.120, 0.074, 0.026), roughness=0.60, metalness=0.6,
                                  stains=(0.020, 0.017, 0.015))
        self.white = Surface("Marking", (0.780, 0.780, 0.760), roughness=0.60, chips=0.5, bare=None, mud=0.3)


    def GetSurfaces(self):
        return [item for item in vars(self).values() if isinstance(item, Surface)]

    def AddDetail(self, kind, *points, radius=0.0, mirrored=False):
        """A line of joints, welds or bolts through these points of the model, or one rubbed place."""
        for start, end in zip(points, points[1:] or points):
            self.details.append(Detail(kind, start, end, radius))
            if mirrored:
                self.details.append(Detail(kind, (-start[0], *start[1:]), (-end[0], *end[1:]), radius))


def FindTrackPath(circles, offset):
    """The outline of a belt that is pulled tight around the wheels, as (y, z) points."""
    points = sorted({(round(y + (r + offset) * math.cos(math.tau * i / 64), 5),
                      round(z + (r + offset) * math.sin(math.tau * i / 64), 5))
                     for y, z, r in circles for i in range(64)})

    def HalfHull(items):
        hull = []
        for p in items:
            while len(hull) > 1 and ((hull[-1][0] - hull[-2][0]) * (p[1] - hull[-2][1]) -
                                     (hull[-1][1] - hull[-2][1]) * (p[0] - hull[-2][0])) <= 0:
                hull.pop()
            hull.append(p)
        return hull[:-1]

    return HalfHull(points) + HalfHull(points[::-1])


def MakeLinks(m, width, length):
    """The links of a track. There are four, so that the dirt does not repeat too clearly."""
    links = []
    for i in range(4):
        link = Node(f"TrackLink{i + 1}", (3 + i, 0, 0.05))
        link.Box((0, 0, 0), (width, length * 0.84, 0.045), m.track, bevel=0)
        link.Box((0, 0, -0.03), (width * 0.94, length * 0.3, 0.03), m.track, bevel=0)
        links.append(link)
    return links


def PlaceLinks(x, circles, pitch):
    """Where the links of a track lie around its wheels: matrices of the same distance along the track.

    They follow each other in the direction in which the links move when the tank drives forward."""
    path = FindTrackPath(circles, 0.025)
    lengths = [math.dist(a, b) for a, b in zip(path, path[1:] + path[:1])]
    count = round(sum(lengths) / pitch / 4) * 4
    step = sum(lengths) / count
    places, segment, passed = [], 0, 0.0
    for i in range(count):
        while passed + lengths[segment] < i * step:
            passed += lengths[segment]
            segment += 1
        a, b = path[segment], path[(segment + 1) % len(path)]
        t = (i * step - passed) / lengths[segment]
        place = (x, a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t)
        places.append(Matrix.Translation(place) @ Matrix.Rotation(math.atan2(b[1] - a[1], b[0] - a[0]), 4, "X"))
    return places[::-1]


def MakeWheels(nodes, m, x, width, wheels, ends):
    """The road wheels and the end wheels of both sides. Wheels of one kind share their mesh."""
    for side, sideName in ((1, "Right"), (-1, "Left")):
        for first, circles, tire in ((1, wheels, m.rubber), (len(wheels) + 1, ends, m.steel)):
            y, z, radius = circles[0]
            wheel = Node(f"Wheel{sideName}{first}", (side * x, y, z))
            wheel.copies = [(f"Wheel{sideName}{first + i}", (side * x, *circles[i][:2])) for i in range(1, len(circles))]
            out = (side, 0, 0)
            half = width * 0.42
            wheel.Lathe((-side * half, 0, 0), out, [(0, radius), (2 * half, radius)], tire, 24, 0.012)
            rim = radius * 0.80
            wheel.Lathe((side * half, 0, 0), out, [(-0.01, rim), (0.02, rim), (0.022, rim * 0.86), (0.004, rim * 0.80)],
                        m.paint, 24)
            wheel.Lathe((side * half, 0, 0), out, [(0, radius * 0.36), (0.045, radius * 0.30), (0.06, radius * 0.16)],
                        m.darkPaint, 12)
            for i in range(6):
                angle = math.tau * i / 6
                place = (side * (half + 0.004), math.cos(angle) * radius * 0.56, math.sin(angle) * radius * 0.56)
                wheel.Lathe(place, out, [(0, radius * 0.13), (0.004, radius * 0.13)], m.rubber, 10)
            nodes.append(wheel)


def Grille(node, m, center, size, slats, rotation=(0, 0, 0)):
    """A frame with slats across it, for the air of the engine."""
    x, y, z = center
    width, length = size
    node.Box((x, y, z), (width, length, 0.03), m.rubber, rotation, 0)
    for side in (1, -1):
        node.Box((x + side * width / 2, y, z + 0.012), (0.035, length + 0.035, 0.05), m.paint, rotation, 0.006)
        node.Box((x, y + side * length / 2, z + 0.012), (width, 0.035, 0.05), m.paint, rotation, 0.006)
    for i in range(slats):
        node.Box((x, y + length * ((i + 0.5) / slats - 0.5), z + 0.018), (width, length / slats * 0.45, 0.03),
                 m.darkPaint, (28, 0, 0), 0)


def Hatch(node, m, center, radius, height=0.04, handle=True):
    x, y, z = center
    node.Lathe(center, (0, 0, 1), [(0, radius), (height, radius)], m.paint, 20, 0.01)
    node.Box((x, y - radius, z + height * 0.6), (radius * 0.9, 0.06, height * 1.3), m.darkPaint)
    if handle:
        top = z + height
        node.Rail([(x - radius * 0.4, y + radius * 0.4, top), (x - radius * 0.4, y + radius * 0.4, top + 0.045),
                   (x + radius * 0.4, y + radius * 0.4, top + 0.045), (x + radius * 0.4, y + radius * 0.4, top)],
                  0.011, m.steel)


def Cupola(node, m, center, radius, height):
    """The raised hatch of the commander with vision blocks around it."""
    x, y, z = center
    node.Lathe(center, (0, 0, 1), [(0, radius), (height * 0.8, radius * 0.94), (height, radius * 0.84)], m.paint, 20, 0.008)
    for i in range(7):
        angle = math.tau * i / 7 + math.pi / 2
        node.Box((x + math.cos(angle) * radius * 0.96, y + math.sin(angle) * radius * 0.96, z + height * 0.55),
                 (0.05, 0.10, height * 0.42), m.rubber, (0, 0, math.degrees(angle)), 0)
    Hatch(node, m, (x, y, z + height), radius * 0.66, 0.03)


def Headlight(node, m, center, radius=0.075):
    x, y, z = center
    node.Lathe((x, y - 0.09, z), (0, 1, 0), [(0, radius * 0.6), (0.05, radius), (0.12, radius)], m.steel, 14)
    node.Lathe((x, y + 0.03, z), (0, 1, 0), [(0, radius * 0.86), (0.012, radius * 0.7)], m.glass, 14)
    node.Box((x, y - 0.03, z - radius), (0.04, 0.05, radius), m.steel, bevel=0)


def Antenna(node, m, base, height, lean=6):
    x, y, z = base
    node.Lathe(base, (0, 0, 1), [(0, 0.045), (0.05, 0.04), (0.12, 0.02)], m.rubber, 10)
    # Thicker than a real one: the camera of the game would not see what is thinner than a pixel, about 3 cm.
    node.Rod((x, y, z + 0.1), (x, y - math.tan(math.radians(lean)) * height, z + height), 0.017, m.steel, 6)


def TailLights(node, m, x, y, z):
    for side in (1, -1):
        node.Box((side * x, y, z), (0.13, 0.05, 0.08), m.steel)
        node.Box((side * x, y - 0.028, z), (0.09, 0.02, 0.05), m.redGlass, bevel=0)


def TowHooks(node, m, x, y, z, direction):
    for side in (1, -1):
        node.Box((side * x, y, z), (0.05, 0.12, 0.10), m.steel)
        node.Lathe((side * x - 0.035, y + direction * 0.07, z), (1, 0, 0), [(0, 0.055), (0.07, 0.055)], m.steel, 12)


def Shovel(node, m, start, length):
    x, y, z = start
    node.Rod((x, y, z), (x, y + length * 0.72, z), 0.017, m.wood, 8)
    node.Box((x, y + length * 0.85, z), (0.13, length * 0.28, 0.018), m.steel)
    for part in (0.18, 0.55):
        node.Box((x, y + length * part, z), (0.06, 0.03, 0.05), m.darkPaint, bevel=0)


def JerryCan(node, m, center, rotation=(0, 0, 0)):
    x, y, z = center
    node.Box(center, (0.13, 0.30, 0.38), m.canvas, rotation, 0.025)
    node.Box((x, y, z + 0.205), (0.03, 0.18, 0.035), m.canvas, rotation, 0.006)


def SpareLinks(node, m, center, count, width, angle):
    x, y, z = center
    for i in range(count):
        place = x + (i - (count - 1) / 2) * 0.145
        node.Box((place, y, z), (0.125, width, 0.045), m.track, (angle, 0, 0), 0.006)
        node.Box((place, y, z + 0.03), (0.04, width * 0.94, 0.03), m.track, (angle, 0, 0), 0)


def Bolts(node, m, points, direction=(0, 0, 1), radius=0.018):
    for point in points:
        node.Lathe(point, direction, [(0, radius), (0.014, radius * 0.8)], m.darkPaint, 6)


class Slope:
    """A front plate between two (y, z) points: gives the height and the tilt of what lies on it."""

    def __init__(self, low, high):
        self.low, self.high = low, high
        self.angle = -math.degrees(math.atan2(high[1] - low[1], low[0] - high[0]))

    def At(self, x, y, lift=0.0):
        t = (y - self.high[0]) / (self.low[0] - self.high[0])
        return (x, y, self.high[1] + (self.low[1] - self.high[1]) * t + lift)


def SaveTank(make, path, isDraft):
    """Makes the tank, bakes its textures and writes the model. The function gets the materials and returns the nodes, the
    circles of the wheels as (y, z, radius), and how far from the middle the tracks are and how wide."""
    path = os.path.abspath(path)
    name = os.path.splitext(os.path.basename(path))[0]
    ClearScene()
    materials = Materials()
    nodes, circles, trackX, trackWidth = make(materials)
    links = MakeLinks(materials, trackWidth, TRACK_PITCH)

    objects = FinishNodes(nodes + links)
    textures = tempfile.mkdtemp()  # The model file takes a copy of them
    baker = SurfaceBaker(list(objects.values()), materials.GetSurfaces(), materials.details, textures, Wear(), isDraft)
    baker.Bake(name)

    linkObjects = [objects.pop(link.name) for link in links]
    for side, sideName in ((1, "Right"), (-1, "Left")):
        PlaceObjects(f"Link{sideName}", linkObjects, PlaceLinks(side * trackX, circles, TRACK_PITCH))
    for node in nodes:
        node.PlaceCopies(objects)

    triangles = baker.Export(path, without=linkObjects)
    shutil.rmtree(textures)
    print(f"MODEL {name}: {triangles} triangles")
