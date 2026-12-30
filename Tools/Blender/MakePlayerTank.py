# Makes the first tank of the player.
#
#   blender --background --python MakePlayerTank.py -- <output.glb> [draft]

import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ModelBuilder import Mirror, Node
from TankParts import (Antenna, Bolts, Cupola, Grille, Hatch, Headlight, JerryCan, MakeWheels, SaveTank, Shovel, Slope,
                       SpareLinks, TailLights, TowHooks)


# A small, quick tank with a low wedge-shaped hull and a narrow turret.
def MakeFirstTank(m):
    TRACK_X, TRACK_WIDTH = 1.0, 0.36
    nodes = []
    hull = Node("Hull")
    nodes.append(hull)
    wheels = [(y, 0.32, 0.27) for y in (-1.20, -0.62, -0.04, 0.54, 1.12)]
    ends = [(1.62, 0.47, 0.20), (-1.66, 0.47, 0.20)]
    MakeWheels(nodes, m, TRACK_X, TRACK_WIDTH, wheels, ends)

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
    return nodes, wheels + ends, TRACK_X, TRACK_WIDTH


arguments = sys.argv[sys.argv.index("--") + 1:]
SaveTank(MakeFirstTank, arguments[0], "draft" in arguments)
