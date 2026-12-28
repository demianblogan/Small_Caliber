# Makes the first tank of the player.
#
#   blender --background --python MakePlayerTank.py -- <output.glb> [draft]

import math
import os
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from mathutils import Matrix
from ModelBuilder import ClearScene, Mirror, Node, FinishNodes, PlaceObjects
from SurfaceBaker import SurfaceBaker, Surface


class Materials:
    def __init__(self):
        rust = (0.170, 0.062, 0.018)
        self.paint = Surface("Paint", paint=0.85, roughness=0.26, bare=(0.300, 0.300, 0.310), chips=1.0, mud=1.0)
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
        self.white = Surface("Marking", (0.780, 0.780, 0.760), roughness=0.60, chips=0.5, bare=None, mud=0.3)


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


TrackX = 1.0
TrackWidth = 0.36
TrackPitch = 0.13


# A small, quick tank with a low wedge-shaped hull and a narrow turret.
def MakeScout(m):
    nodes = []
    hull = Node("Hull")
    nodes.append(hull)
    wheels = [(y, 0.32, 0.27) for y in (-1.20, -0.62, -0.04, 0.54, 1.12)]
    ends = [(1.62, 0.47, 0.20), (-1.66, 0.47, 0.20)]
    MakeWheels(nodes, m, TrackX, TrackWidth, wheels, ends)

    hull.Solid(Mirror([(0.79, -1.85, 0.9), (0.79, -1.6, 0.34), (0.79, 1.5, 0.34), (0.79, 2.02, 0.68), (0.79, 1.9, 0.9)]),
               m.darkPaint)
    hull.Solid(Mirror([(1.10, -1.92, 0.86), (1.10, 1.30, 0.86), (0.79, 1.98, 0.80), (0.92, -1.80, 1.20), (0.92, 0.75, 1.20)]),
               m.paint)
    front = Slope((1.98, 0.80), (0.75, 1.20))
    for side in (1, -1):
        hull.Box((side * 1.0, -0.25, 0.875), (0.42, 3.45, 0.03), m.paint)
        hull.Box((side * 1.0, 1.66, 0.82), (0.42, 0.46, 0.03), m.paint, (-17, 0, 0))
        hull.Box((side * 1.0, 1.95, 0.70), (0.42, 0.22, 0.03), m.rubber, (-48, 0, 0))
        hull.Box((side * 1.0, -2.02, 0.80), (0.42, 0.22, 0.03), m.rubber, (35, 0, 0))
        Headlight(hull, m, (side * 0.98, 1.60, 0.96))
        Hatch(hull, m, front.At(side * 0.42, 1.02, 0.0), 0.19, 0.05)
        hull.Box(front.At(side * 0.42, 1.30, 0.05), (0.24, 0.09, 0.09), m.darkPaint, (front.angle, 0, 0))
        hull.Box((side * 1.02, -0.55, 0.98), (0.26, 0.72, 0.18), m.darkPaint, bevel=0.015)
        hull.Box((side * 1.155, -0.55, 0.98), (0.02, 0.08, 0.06), m.steel, bevel=0)
    SpareLinks(hull, m, front.At(0, 1.66, 0.03), 5, 0.24, front.angle)
    Shovel(hull, m, (1.15, 0.10, 0.92), 0.95)
    hull.Rod((-1.15, 0.05, 0.92), (-1.15, 1.05, 0.92), 0.022, m.steel, 8)
    for side in (1, -1):
        Grille(hull, m, (side * 0.43, -1.32, 1.205), (0.66, 0.72), 7)
    hull.Box((0, -1.32, 1.21), (0.10, 0.74, 0.04), m.paint)
    Bolts(hull, m, [(side * 0.86, y, 1.20) for side in (1, -1) for y in (-1.70, -0.90, -0.55, 0.60)])
    hull.Lathe((-0.42, -1.98, 1.02), (1, 0, 0), [(0, 0.07), (0.03, 0.10), (0.81, 0.10), (0.84, 0.07)], m.steel, 14)
    hull.Rod((-0.40, -1.98, 1.02), (-0.62, -2.06, 1.05), 0.04, m.steel)
    JerryCan(hull, m, (0.74, -1.97, 1.05), (0, 0, 90))
    TailLights(hull, m, 0.66, -1.90, 0.78)
    TowHooks(hull, m, 0.55, 1.93, 0.62, 1)

    turret = Node("Turret", (0, -0.02, 1.20))
    nodes.append(turret)
    turret.Lathe((0, 0, -0.01), (0, 0, 1), [(0, 0.70), (0.06, 0.70)], m.steel, 32)
    turret.Solid(Mirror([(0.34, 0.80, 0.05), (0.76, 0.30, 0.05), (0.76, -0.42, 0.05), (0.46, -0.86, 0.05),
                         (0.30, 0.52, 0.50), (0.58, 0.18, 0.50), (0.58, -0.40, 0.50), (0.38, -0.76, 0.50),
                         (0.32, 0.72, 0.34)]), m.paint, 0.025)
    turret.Box((0, -0.98, 0.29), (0.74, 0.34, 0.30), m.darkPaint, bevel=0.02)
    turret.Lathe((-0.40, -0.98, 0.51), (1, 0, 0), [(0, 0.09), (0.80, 0.09)], m.canvas, 14, 0.02)
    for x in (-0.24, 0.24):
        turret.Lathe((x - 0.02, -0.98, 0.51), (1, 0, 0), [(0, 0.095), (0.04, 0.095)], m.rubber, 14)
    Cupola(turret, m, (0.25, -0.28, 0.50), 0.23, 0.14)
    Hatch(turret, m, (-0.27, -0.40, 0.50), 0.17)
    turret.Star((-0.20, 0.10, 0.505), 0.19, m.white)
    turret.Box((0.30, 0.16, 0.53), (0.10, 0.08, 0.08), m.rubber)
    for side in (1, -1):
        turret.Rail([(side * 0.66, -0.30, 0.34), (side * 0.75, -0.30, 0.37), (side * 0.75, 0.08, 0.37),
                     (side * 0.66, 0.08, 0.34)], 0.014, m.steel)
    Antenna(turret, m, (-0.42, -0.66, 0.49), 1.1)

    gun = Node("Barrel", (0, 0.66, 0.26), "Turret")
    nodes.append(gun)
    gun.Lathe((-0.27, 0, 0), (1, 0, 0), [(0, 0.17), (0.54, 0.17)], m.darkPaint, 20, 0.015)
    gun.Lathe((0, 0.08, 0), (0, 1, 0), [(0, 0.13), (0.22, 0.12), (0.28, 0.09)], m.paint, 18)
    gun.Lathe((0, 0.3, 0), (0, 1, 0), [(0, 0.066), (0.55, 0.066), (0.56, 0.054), (1.18, 0.050)], m.paint, 16)
    gun.Lathe((0, 1.46, 0), (0, 1, 0), [(0, 0.075), (0.16, 0.075), (0.162, 0.040), (0.10, 0.036)], m.steel, 16)
    gun.Rod((0.19, 0.08, 0.02), (0.19, 0.42, 0.02), 0.022, m.steel)
    return nodes, wheels + ends


def Main():
    path = os.path.abspath(sys.argv[sys.argv.index("--") + 1])
    name = os.path.splitext(os.path.basename(path))[0]
    ClearScene()
    materials = Materials()
    nodes, circles = MakeScout(materials)
    links = MakeLinks(materials, TrackWidth, TrackPitch)

    objects = FinishNodes(nodes + links)
    textures = tempfile.mkdtemp()  # The model file takes a copy of them
    baker = SurfaceBaker(list(objects.values()), list(vars(materials).values()), textures, 1.0, "draft" in sys.argv)
    baker.Bake(name)

    linkObjects = [objects.pop(link.name) for link in links]
    for side, sideName in ((1, "Right"), (-1, "Left")):
        PlaceObjects(f"Link{sideName}", linkObjects, PlaceLinks(side * TrackX, circles, TrackPitch))
    for node in nodes:
        node.PlaceCopies(objects)

    triangles = baker.Export(path, without=linkObjects)
    shutil.rmtree(textures)
    print(f"MODEL {name}: {triangles} triangles")


Main()
