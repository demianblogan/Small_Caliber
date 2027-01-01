# Shared by the scripts that make models: simple solids with beveled edges that are collected into named nodes.
#
# Blender is Z-up. The front of a model faces +Y here, which the glTF export turns into -Z, the front in the game.
# Lengths are in meters, angles in degrees.

import math

import bmesh
import bpy
from mathutils import Euler, Matrix, Vector


def ClearScene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def Mirror(points):
    """The points and their copies on the other side of the YZ plane."""
    return [(side * x, y, z) for x, y, z in points for side in (1, -1)]


class Node:
    """One node of the model. Its parts are placed relative to its origin."""

    def __init__(self, name, origin=(0, 0, 0), parent=None):
        self.name, self.origin, self.parent = name, origin, parent
        self.parts = []
        self.copies = []  # (name, origin) of nodes that show the same mesh
        self.drills = []

    def _Add(self, shape, surface, bevel, sharpAngle, bevelAngle=None):
        mesh = bpy.data.meshes.new(self.name)
        bmesh.ops.recalc_face_normals(shape, faces=shape.faces)
        for face in shape.faces:
            face.smooth = True
        shape.to_mesh(mesh)
        shape.free()
        mesh.materials.append(surface.material)
        part = bpy.data.objects.new(self.name, mesh)
        bpy.context.collection.objects.link(part)

        # Edges flatter than this belong to a round surface and stay smooth.
        mesh.set_sharp_from_angle(angle=math.radians(sharpAngle))
        if bevel > 0:
            modifier = part.modifiers.new("Bevel", "BEVEL")
            modifier.width, modifier.segments = bevel, 1
            modifier.limit_method, modifier.angle_limit = "ANGLE", math.radians(bevelAngle or sharpAngle)
            modifier.harden_normals = True
        part.modifiers.new("Triangulate", "TRIANGULATE")  # Tangents need triangles
        self.parts.append(part)
        return part

    def Solid(self, points, material, bevel=0.02):
        """The convex solid around the points: hulls, turrets, plates."""
        shape = bmesh.new()
        for point in points:
            shape.verts.new(point)
        result = bmesh.ops.convex_hull(shape, input=shape.verts)
        unused = [item for item in result["geom_interior"] + result["geom_unused"]
                  if isinstance(item, bmesh.types.BMVert)]
        bmesh.ops.delete(shape, geom=unused, context="VERTS")
        bmesh.ops.dissolve_limit(shape, angle_limit=math.radians(1), verts=shape.verts, edges=shape.edges)
        return self._Add(shape, material, bevel, 2, 12)

    def Drill(self, part, center, depth, radius, material, segments=40):
        """Makes a round hole into the top of a part. The center is the middle of its edge."""
        x, y, z = center
        above = 0.2
        shape = bmesh.new()
        bmesh.ops.create_cone(shape, cap_ends=True, segments=segments, radius1=radius, radius2=radius, depth=depth + above,
                              matrix=Matrix.Translation((x, y, z + (above - depth) / 2)))
        mesh = bpy.data.meshes.new("Drill")
        shape.to_mesh(mesh)
        shape.free()
        mesh.materials.append(material.material)
        drill = bpy.data.objects.new("Drill", mesh)
        bpy.context.collection.objects.link(drill)
        modifier = part.modifiers.new("Drill", "BOOLEAN")
        modifier.operation, modifier.object, modifier.solver = "DIFFERENCE", drill, "EXACT"
        modifier.material_mode = "TRANSFER"
        part.modifiers.move(len(part.modifiers) - 1, len(part.modifiers) - 2)  # Before the triangles are made
        self.drills.append(drill)

    def ToothedRing(self, center, inner, outer, height, teeth, toothDepth, material):
        """A flat ring with teeth on its inner side."""
        shape = bmesh.new()
        count = teeth * 4
        rings = []
        for i in range(count):
            angle = math.tau * i / count
            radius = inner + (toothDepth if i % 4 < 2 else 0)
            rings.append([shape.verts.new((center[0] + math.cos(angle) * r, center[1] + math.sin(angle) * r, center[2] + z))
                          for r, z in ((radius, 0), (radius, height), (outer, height), (outer, 0))])
        for i in range(count):
            following = rings[(i + 1) % count]
            for k in range(4):
                shape.faces.new((rings[i][k], following[k], following[(k + 1) % 4], rings[i][(k + 1) % 4]))
        self._Add(shape, material, 0, 20)

    def Box(self, center, size, material, rotation=(0, 0, 0), bevel=0.01):
        shape = bmesh.new()
        matrix = Matrix.LocRotScale(Vector(center), Euler([math.radians(a) for a in rotation]), Vector(size))
        bmesh.ops.create_cube(shape, size=1, matrix=matrix)
        self._Add(shape, material, bevel, 30)

    def Lathe(self, center, direction, profile, material, segments=20, bevel=0.0):
        """A round solid. The profile lists (distance along the direction, radius)."""
        shape = bmesh.new()
        turn = Vector((0, 0, 1)).rotation_difference(Vector(direction)).to_matrix().to_4x4()
        matrix = Matrix.Translation(center) @ turn
        rings = [[shape.verts.new(matrix @ Vector((radius * math.cos(math.tau * i / segments),
                                                   radius * math.sin(math.tau * i / segments), distance)))
                  for i in range(segments)] for distance, radius in profile]
        for lower, upper in zip(rings, rings[1:]):
            for i in range(segments):
                following = (i + 1) % segments
                shape.faces.new((lower[i], lower[following], upper[following], upper[i]))
        shape.faces.new(rings[0][::-1])
        shape.faces.new(rings[-1])
        self._Add(shape, material, bevel, 360 / segments + 5)

    def Rod(self, start, end, radius, material, segments=10):
        """A round bar between two points: barrels, handles, antennas."""
        direction = Vector(end) - Vector(start)
        self.Lathe(start, direction, [(0, radius), (direction.length, radius)], material, segments)

    def Rail(self, points, radius, material):
        """A bent bar."""
        for start, end in zip(points, points[1:]):
            self.Rod(start, end, radius, material, 6)

    def Star(self, center, radius, material, rotation=(0, 0, 0)):
        """A flat painted star that looks up."""
        shape = bmesh.new()
        turn = Matrix.LocRotScale(Vector(center), Euler([math.radians(a) for a in rotation]), None)
        points = []
        for i in range(10):
            length, angle = radius * (0.4 if i % 2 else 1.0), math.radians(90 + 36 * i)
            points.append(shape.verts.new(turn @ Vector((length * math.cos(angle), length * math.sin(angle), 0))))
        middle = shape.verts.new(turn @ Vector((0, 0, 0)))
        for i in range(10):
            shape.faces.new((middle, points[i], points[(i + 1) % 10]))
        self._Add(shape, material, 0, 30)

    def Scale(self, factor):
        """Makes everything larger or smaller, also the distance from the origin of the model."""
        for part in self.parts + self.drills:
            part.data.transform(Matrix.Scale(factor, 4))
            for modifier in part.modifiers:
                if modifier.type == "BEVEL":
                    modifier.width *= factor
        self.origin = tuple(factor * value for value in self.origin)
        self.copies = [(name, tuple(factor * value for value in origin)) for name, origin in self.copies]

    def Finish(self, finished):
        """Joins the parts into one object and adds it to the finished ones."""
        graph = bpy.context.evaluated_depsgraph_get()
        for part in self.parts:
            mesh = bpy.data.meshes.new_from_object(part.evaluated_get(graph))
            part.modifiers.clear()
            part.data = mesh
        for drill in self.drills:
            bpy.data.objects.remove(drill)
        result = JoinObjects(self.name, self.parts)
        result.location = self.origin
        if self.parent is not None:
            result.parent = finished[self.parent]
        finished[self.name] = result

    def PlaceCopies(self, finished):
        for name, origin in self.copies:
            copy = bpy.data.objects.new(name, finished[self.name].data)
            copy.location = origin
            bpy.context.collection.objects.link(copy)


def JoinObjects(name, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for item in objects:
        item.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    if len(objects) > 1:
        bpy.ops.object.join()
    result = bpy.context.view_layer.objects.active
    result.name = result.data.name = name
    return result


def FinishNodes(nodes):
    """Returns the objects by the names of the nodes. Parents come before their children in the list."""
    finished = {}
    for node in nodes:
        node.Finish(finished)
    bpy.context.view_layer.update()
    return finished


def PlaceObjects(name, originals, matrices):
    """Nodes that show the meshes of the originals in turns. Their names end with a number, from 1 on."""
    for i, matrix in enumerate(matrices):
        copy = bpy.data.objects.new(f"{name}{i + 1}", originals[i % len(originals)].data)
        copy.matrix_world = matrix
        bpy.context.collection.objects.link(copy)
