# Makes the tanks of the enemies.
#
#   blender --background --python MakeEnemyTanks.py -- <Scout or Grunt> <output.glb> [draft]

import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ModelBuilder import Mirror, Node
from TankParts import (Antenna, Bolts, Cupola, Grille, Hatch, Headlight, JerryCan, MakeWheels, SaveTank, Slope, SpareLinks,
                       TailLights, TowHooks)


def Chevron(node, m, center, size, height=0.012):
    """The mark of the enemy: two white strips like the tip of an arrow."""
    x, y, z = center
    for side in (1, -1):
        node.Box((x + side * size * 0.30, y, z), (size * 0.80, size * 0.24, height), m.white, (0, 0, -side * 38), 0)


def Fenders(hull, m, x, width, front, back, z):
    for side in (1, -1):
        hull.Box((side * x, (front + back) / 2, z), (width, front - back, 0.03), m.paint)
        hull.Box((side * x, front + 0.12, z - 0.07), (width, 0.28, 0.03), m.paint, (-30, 0, 0))
        hull.Box((side * x, back - 0.10, z - 0.06), (width, 0.22, 0.03), m.rubber, (32, 0, 0))


def ScaleTank(factor, nodes, circles, trackX, trackWidth):
    for node in nodes:
        node.Scale(factor)
    circles = [tuple(factor * value for value in circle) for circle in circles]
    return nodes, circles, trackX * factor, trackWidth * factor


def MakeInside(m, middle, top, floor, radius):
    """What is seen when the turret is torn off: the ring on which it has turned, and the room of the crew below it."""
    node = Node("Inside", (0, 0, 0), "Hull")
    node.ToothedRing((*middle, top - 0.03), radius - 0.035, radius + 0.06, 0.045, 46, 0.02, m.burntSteel)
    for i in range(16):
        angle = math.tau * (i + 0.5) / 16
        Bolts(node, m, [(middle[0] + math.cos(angle) * (radius + 0.035), middle[1] + math.sin(angle) * (radius + 0.035),
                         top + 0.013)], radius=0.012)
    for i in range(10):  # Ribs along the wall
        angle = math.tau * i / 10
        node.Box((middle[0] + math.cos(angle) * radius * 0.98, middle[1] + math.sin(angle) * radius * 0.98,
                  (top + floor) / 2), (0.03, 0.04, top - floor - 0.06), m.soot, (0, 0, math.degrees(angle)), 0)

    # The shaft to the gearbox
    x, y = middle
    node.Rod((x, y - radius * 0.97, floor + 0.11), (x, y + radius * 0.97, floor + 0.11), 0.055, m.burntSteel, 14)
    for along, size in ((-0.24, 0.17), (0.28, 0.14)):
        node.Box((x, y + along, floor + 0.09), (size, 0.14, 0.15), m.soot, bevel=0.015)

    # Two seats, of which only the frames and the springs are left
    for place, turn in (((-0.25, 0.14), 8), ((0.25, -0.14), -26)):
        sx, sy = x + place[0], y + place[1]
        node.Rod((sx, sy, floor), (sx, sy, floor + 0.12), 0.03, m.burntSteel, 8)
        node.Box((sx, sy, floor + 0.13), (0.23, 0.21, 0.025), m.burntSteel, (4, -5, turn), 0.006)
        node.Box((sx, sy - 0.12, floor + 0.23), (0.21, 0.025, 0.18), m.soot, (-16, 0, turn), 0.006)
        for i in range(3):
            for j in range(3):
                node.Lathe((sx + (i - 1) * 0.065, sy + (j - 1) * 0.06, floor + 0.14), (0, 0, 1), [(0, 0.022), (0.03, 0.014)],
                           m.burntSteel, 8)

    # Shells stand at the wall, and empty cases lie on the floor
    for i in range(6):
        angle = math.radians(150 + i * 15)
        sx, sy = x + math.cos(angle) * radius * 0.84, y + math.sin(angle) * radius * 0.84
        height = 0.26 if i not in (2, 3) else 0.14
        node.Lathe((sx, sy, floor), (0, 0, 1), [(0, 0.034), (height, 0.034), (height + 0.01, 0.028), (height + 0.10, 0.006)],
                   m.burntBrass, 10)
    for place, turn in (((0.20, 0.25), 35), ((0.36, 0.08), 110), ((-0.10, -0.06), 160), ((0.10, -0.36), 70), ((-0.16, -0.33), 20)):
        angle = math.radians(turn)
        along = (math.cos(angle) * 0.08, math.sin(angle) * 0.08)
        start = (x + place[0] - along[0], y + place[1] - along[1], floor + 0.035)
        node.Rod(start, (x + place[0] + along[0], y + place[1] + along[1], floor + 0.035), 0.033, m.burntBrass, 10)

    # Scraps and torn wires
    for i in range(26):
        angle, way = i * 2.4, radius * 0.9 * math.sqrt((i + 0.5) / 26)
        size = (0.03 + 0.05 * (i * 7 % 5) / 4, 0.03 + 0.06 * (i * 3 % 4) / 3, 0.01)
        node.Box((x + math.cos(angle) * way, y + math.sin(angle) * way, floor + 0.015), size,
                 (m.soot, m.burntSteel)[i % 2], (i * 31 % 40 - 20, i * 17 % 40 - 20, i * 50), 0)
    for i in range(3):
        node.Rail([(x + 0.40 - i * 0.04, y + 0.28, top - 0.04), (x + 0.30 - i * 0.04, y + 0.30, floor + 0.26),
                   (x + 0.36 - i * 0.04, y + 0.20, floor + 0.05)], 0.009, m.soot)
    return node


# The weakest enemy: as large as the tank of the player, with a round turret and a spare wheel on its back.
def MakeScout(m):
    TRACK_X, TRACK_WIDTH = 0.76, 0.30
    nodes = []
    hull = Node("Hull")
    nodes.append(hull)
    wheels = [(y, 0.29, 0.24) for y in (-0.84, -0.29, 0.26, 0.81)]
    ends = [(1.22, 0.41, 0.17), (-1.26, 0.41, 0.17)]
    MakeWheels(nodes, m, TRACK_X, TRACK_WIDTH, wheels, ends)

    lower = hull.Solid(Mirror([(0.58, -1.42, 0.75), (0.58, -1.2, 0.30), (0.58, 1.15, 0.30), (0.58, 1.52, 0.56),
                               (0.58, 1.42, 0.75)]), m.darkPaint)
    upper = hull.Solid(Mirror([(0.70, -1.46, 0.72), (0.70, 0.80, 0.72), (0.52, 1.50, 0.64), (0.58, -1.36, 1.02),
                               (0.56, 0.42, 1.02)]), m.paint)

    # The turret covers the hole.
    MIDDLE, TOP, FLOOR, RADIUS = (0, -0.14), 1.02, 0.46, 0.50
    for part in (lower, upper):
        hull.Drill(part, (*MIDDLE, TOP), TOP - FLOOR, RADIUS, m.soot)
    inside = MakeInside(m, MIDDLE, TOP, FLOOR, RADIUS)
    Fenders(hull, m, TRACK_X + 0.01, TRACK_WIDTH + 0.05, 1.16, -1.34, 0.735)
    front = Slope((1.50, 0.64), (0.42, 1.02))
    hull.Box(front.At(0, 0.92, 0.04), (0.46, 0.34, 0.08), m.paint, (front.angle, 0, 0), 0.02)
    hull.Box(front.At(0, 1.11, 0.05), (0.34, 0.03, 0.045), m.rubber, (front.angle, 0, 0), 0)
    for side in (1, -1):
        Headlight(hull, m, (side * 0.74, 1.14, 0.86), 0.085)
        Grille(hull, m, (side * 0.42, -1.08, 1.025), (0.20, 0.48), 5)
    SpareLinks(hull, m, front.At(0, 1.34, 0.03), 4, 0.18, front.angle)

    # These can fly off, so they are nodes of their own.
    spareWheel = Node("SpareWheel", (0, -1.06, 1.08), "Hull")
    spareWheel.Lathe((0, 0, -0.06), (0, 0, 1), [(0, 0.27), (0.10, 0.27)], m.rubber, 24, 0.03)
    spareWheel.Lathe((0, 0, 0.03), (0, 0, 1), [(0, 0.19), (0.02, 0.19), (0.03, 0.15)], m.paint, 20)
    spareWheel.Lathe((0, 0, 0.05), (0, 0, 1), [(0, 0.07), (0.05, 0.05)], m.steel, 10)
    canister = Node("Canister", (-0.76, 0.12, 0.92), "Hull")
    JerryCan(canister, m, (0, 0, 0), (90, 0, 0))

    hull.Box((0.77, -0.40, 0.84), (0.26, 0.62, 0.17), m.darkPaint, bevel=0.015)
    # The game knows where this pipe ends, see SourceCode/Gameplay/GameSession.cpp.
    hull.Lathe((-0.78, -0.98, 0.86), (0, 1, 0), [(0, 0.05), (0.03, 0.085), (0.62, 0.085), (0.65, 0.05)], m.steel, 12)
    hull.Rod((-0.78, -1.0, 0.86), (-0.80, -1.42, 0.92), 0.035, m.steel)
    TailLights(hull, m, 0.48, -1.47, 0.84)
    TowHooks(hull, m, 0.36, 1.48, 0.50, 1)

    # The turret is like half a ball.
    turret = Node("Turret")
    turret.Lathe((0, 0, -0.01), (0, 0, 1), [(0, 0.90), (0.06, 0.90)], m.steel, 36)
    turret.Lathe((0, 0, 0.04), (0, 0, 1), [(0, 0.94), (0.12, 0.95), (0.26, 0.88), (0.40, 0.74), (0.50, 0.56), (0.56, 0.34),
                                           (0.57, 0.20)], m.castPaint, 36)
    turret.Lathe((0.30, -0.22, 0.51), (0, 0, 1), [(0, 0.24), (0.07, 0.24)], m.rubber, 20)  # The dark hole under the hatch
    hatch = Node("Hatch", (0.30, -0.49, 0.56), "Turret")  # Opens around its hinge
    Hatch(hatch, m, (0, 0.27, -0.05), 0.27, 0.09)
    turret.Box((-0.34, 0.12, 0.60), (0.16, 0.18, 0.14), m.rubber)
    Chevron(turret, m, (-0.12, -0.34, 0.625), 0.36, 0.05)  # Thick, because the turret is round
    for side in (1, -1):
        turret.Rail([(side * 0.80, -0.42, 0.26), (side * 0.97, -0.46, 0.30), (side * 1.03, 0.08, 0.30),
                     (side * 0.86, 0.10, 0.26)], 0.03, m.steel)
    antenna = Node("Antenna", (-0.56, -0.52, 0.40), "Turret")
    Antenna(antenna, m, (0, 0, 0), 1.5)

    gun = Node("Barrel", (0, 0.80, 0.26), "Turret")
    gun.Lathe((0, -0.08, 0), (0, 1, 0), [(0, 0.30), (0.14, 0.28), (0.30, 0.17), (0.42, 0.12)], m.paint, 20)
    gun.Lathe((0, 0.30, 0), (0, 1, 0), [(0, 0.075), (1.10, 0.065)], m.paint, 16)
    gun.Lathe((0, 1.36, 0), (0, 1, 0), [(0, 0.07), (0.24, 0.13), (0.242, 0.09), (0.14, 0.05)], m.steel, 16)

    ofTurret = [turret, gun, hatch, antenna]
    for node in ofTurret:
        node.Scale(0.66)
    turret.origin = (0, -0.14, 1.02)

    FACTOR = 1.28
    def At(x, y, z): return tuple(FACTOR * value for value in (x, y, z))
    def OnFront(x, y): return At(*front.At(x, y))
    for y in (-0.90, 0.10):
        m.AddDetail("Joint", At(0.70, y, 0.72), At(0.58, y, TOP), mirrored=True)
    m.AddDetail("Weld", At(-0.57, -0.79, TOP), At(0.57, -0.79, TOP))
    m.AddDetail("Joint", OnFront(0.30, 0.50), OnFront(0.30, 1.44), mirrored=True)
    m.AddDetail("Bolts", OnFront(0.49, 0.56), OnFront(0.46, 1.42), mirrored=True)
    m.AddDetail("Bolts", At(0.666, -1.30, 0.805), At(0.666, 0.62, 0.805), mirrored=True)

    # The ball is cast of two halves.
    def OnTurret(x, y, z): return At(0.66 * x, 0.66 * y - 0.14, 0.66 * z + 1.02)
    m.AddDetail("Ring", OnTurret(0, 0, 0.30), radius=0.88 * 0.66 * FACTOR)
    m.AddDetail("Rubbed", OnTurret(0.30, -0.22, 0.58), radius=0.38)
    return ScaleTank(FACTOR, nodes + [inside, spareWheel, canister] + ofTurret, wheels + ends, TRACK_X, TRACK_WIDTH)


# An ordinary tank, a little larger than that of the player: a square turret on a wide hull with drums at the back.
def MakeGrunt(m):
    TRACK_X, TRACK_WIDTH = 1.08, 0.44
    nodes = []
    hull = Node("Hull")
    nodes.append(hull)
    wheels = [(y, 0.42, 0.37) for y in (-1.46, -0.70, 0.06, 0.82, 1.56)]
    ends = [(2.04, 0.54, 0.22), (-2.04, 0.54, 0.23)]
    MakeWheels(nodes, m, TRACK_X, TRACK_WIDTH, wheels, ends)

    hull.Solid(Mirror([(0.84, -2.1, 1.0), (0.84, -1.85, 0.40), (0.84, 1.85, 0.40), (0.84, 2.36, 0.80), (0.84, 2.2, 1.0)]),
               m.darkPaint)
    hull.Solid(Mirror([(1.02, -2.12, 0.96), (1.02, 1.52, 0.96), (0.84, 2.38, 0.82), (0.94, -2.02, 1.34), (0.92, 0.98, 1.34)]),
               m.paint, 0.03)
    front = Slope((2.38, 0.82), (0.98, 1.34))
    Fenders(hull, m, TRACK_X + 0.03, TRACK_WIDTH + 0.08, 2.08, -2.14, 0.975)
    for side in (1, -1):
        for y in (-1.35, -0.45):
            hull.Box((side * 1.14, y, 1.09), (0.36, 0.80, 0.20), m.darkPaint, bevel=0.02)
        hull.Lathe((side * 1.12, 0.20, 1.10), (0, 1, 0), [(0, 0.08), (0.02, 0.12), (0.72, 0.12), (0.74, 0.08)], m.canvas, 14)
        Headlight(hull, m, (side * 0.74, 1.86, 1.12), 0.10)

        # Drums with fuel
        out = (side, 0, 0)
        hull.Lathe((side * 0.10, -2.24, 1.16), out, [(0, 0.14), (0.02, 0.20), (0.78, 0.20), (0.80, 0.14)], m.paint, 18)
        for x in (0.28, 0.68):
            hull.Lathe((side * x, -2.24, 1.16), out, [(0, 0.21), (0.05, 0.21)], m.steel, 18)
        hull.Rod((side * 0.22, -2.44, 1.03), (side * 0.80, -2.44, 1.03), 0.03, m.steel)
    # The game knows where this pipe ends, see SourceCode/Gameplay/GameSession.cpp.
    hull.Lathe((-1.16, -1.80, 1.10), (0, -0.94, 0.34), [(0, 0.07), (0.04, 0.095), (0.30, 0.095), (0.34, 0.055), (0.50, 0.055)],
               m.steel, 14)

    hull.Box(front.At(0, 1.76, 0.05), (1.62, 0.05, 0.13), m.darkPaint, (front.angle, 0, 0))
    Hatch(hull, m, front.At(-0.42, 1.24, 0), 0.23, 0.05)
    SpareLinks(hull, m, front.At(0.30, 1.40, 0.03), 4, 0.24, front.angle)
    Grille(hull, m, (0, -1.62, 1.345), (1.50, 0.50), 5)
    hull.Rod((-1.0, -1.98, 1.45), (1.0, -1.98, 1.45), 0.10, m.wood, 12)  # A log that helps out of the mud
    for x in (-0.6, 0.6):
        hull.Box((x, -1.98, 1.45), (0.05, 0.23, 0.23), m.steel, bevel=0)
    TowHooks(hull, m, 0.60, 2.34, 0.70, 1)
    TailLights(hull, m, 0.92, -2.12, 1.20)

    # The turret is a box.
    TOP = 0.62
    turret = Node("Turret", (0, 0.02, 1.34))
    nodes.append(turret)
    turret.Lathe((0, 0, -0.01), (0, 0, 1), [(0, 0.88), (0.07, 0.88)], m.steel, 32)
    turret.Solid(Mirror([(0.95, 0.92, 0.06), (0.95, -0.95, 0.06), (0.90, 0.84, TOP), (0.90, -0.90, TOP)]), m.paint, 0.035)
    turret.Box((0, -1.12, 0.34), (1.30, 0.36, 0.42), m.darkPaint, bevel=0.03)
    turret.Lathe((-0.55, -1.12, 0.62), (1, 0, 0), [(0, 0.10), (1.10, 0.10)], m.canvas, 14, 0.02)
    for x in (-0.3, 0.3):
        turret.Lathe((x - 0.02, -1.12, 0.62), (1, 0, 0), [(0, 0.106), (0.04, 0.106)], m.rubber, 14)
    for side in (1, -1):
        for index in range(4):  # Spare links protect the walls.
            turret.Box((side * 0.955, -0.48 + index * 0.17, 0.36), (0.05, 0.145, 0.30), m.track, (0, -5 * side, 0), 0.006)
        Bolts(turret, m, [(side * 0.82, y, TOP) for y in (-0.80, -0.40, 0, 0.40, 0.74)], radius=0.028)
    turret.Box((0.40, -0.36, TOP + 0.03), (0.56, 0.50, 0.06), m.paint, bevel=0.015)
    turret.Box((0.40, -0.36, TOP + 0.07), (0.20, 0.05, 0.04), m.steel)
    Cupola(turret, m, (-0.42, -0.38, TOP), 0.29, 0.18)
    Chevron(turret, m, (0, 0.38, TOP + 0.015), 0.46, 0.04)
    Antenna(turret, m, (0.74, -0.80, TOP), 1.1)

    gun = Node("Barrel", (0, 0.90, 0.33), "Turret")
    nodes.append(gun)
    gun.Solid(Mirror([(0.40, -0.04, 0.20), (0.40, -0.04, -0.18), (0.32, 0.16, 0.15), (0.32, 0.16, -0.14)]), m.darkPaint, 0.03)
    gun.Lathe((0, 0.06, 0), (0, 1, 0), [(0, 0.158), (0.30, 0.140), (0.34, 0.09)], m.paint, 16)
    gun.Lathe((0, 0.36, 0), (0, 1, 0), [(0, 0.09), (1.04, 0.077)], m.paint, 16)
    for y in (1.38, 1.58):  # A brake with two rings
        gun.Lathe((0, y, 0), (0, 1, 0), [(0, 0.09), (0.02, 0.158), (0.12, 0.158), (0.14, 0.09)], m.steel, 16)
    gun.Lathe((0, 1.70, 0), (0, 1, 0), [(0, 0.135), (0.05, 0.135), (0.052, 0.072), (0, 0.063)], m.steel, 16)

    FACTOR = 0.94
    def At(x, y, z): return tuple(FACTOR * value for value in (x, y, z))
    def OnFront(x, y): return At(*front.At(x, y))
    m.AddDetail("Joint", OnFront(-0.08, 1.02), OnFront(-0.08, 1.72))
    m.AddDetail("Bolts", OnFront(0.81, 1.10), OnFront(0.77, 2.20), mirrored=True)
    m.AddDetail("Bolts", OnFront(-0.66, 2.06), OnFront(0.66, 2.06))
    m.AddDetail("Joint", At(-0.93, -1.30, 1.34), At(0.93, -1.30, 1.34))
    for y in (-1.85, -0.90, 0.02, 1.15):
        m.AddDetail("Joint", At(0.85, y, 0.99), At(1.37, y, 0.99), mirrored=True)

    def OnTurret(x, y, z): return At(x, y + 0.02, z + 1.34)
    m.AddDetail("Joint", OnTurret(-0.88, 0.12, TOP), OnTurret(0.88, 0.12, TOP))
    for y in (-0.855, 0.795):
        m.AddDetail("Weld", OnTurret(-0.86, y, TOP), OnTurret(0.86, y, TOP))
    m.AddDetail("Bolts", OnTurret(0.942, -0.84, 0.15), OnTurret(0.942, 0.82, 0.15), mirrored=True)
    m.AddDetail("Bolts", OnTurret(0.46, 0.907, 0.15), OnTurret(0.86, 0.907, 0.15), mirrored=True)
    m.AddDetail("Rubbed", OnTurret(-0.42, -0.38, TOP), radius=0.44)
    m.AddDetail("Rubbed", OnTurret(0.40, -0.36, TOP), radius=0.40)
    m.AddDetail("Rubbed", OnFront(-0.42, 1.24), radius=0.34)
    return ScaleTank(FACTOR, nodes, wheels + ends, TRACK_X, TRACK_WIDTH)


TANKS = {"Scout": MakeScout, "Grunt": MakeGrunt}
arguments = sys.argv[sys.argv.index("--") + 1:]
SaveTank(TANKS[arguments[0]], arguments[1], "draft" in arguments)
