# Paint, wear and dirt of a model, baked from procedural materials into three textures that all its parts share.
#
#   Color    RGB: everything that is not paint (metal, rubber, dirt). Alpha: how much paint there is and how light it is.
#            The game adds the two: color = RGB + alpha * color of the player.
#   Surface  R: how open to the sky (occlusion), G: roughness, B: metalness, as glTF wants it.
#   Normal   Joints, weld seams and bolts of the plates, uneven cast metal, chips of the paint, cloth.

import math
import os
from dataclasses import dataclass

import bpy
import numpy
from mathutils import Vector
from mathutils.bvhtree import BVHTree


@dataclass(eq=False)
class Surface:
    """What a part is made of. Colors are linear."""
    name: str
    color: tuple = (0.0, 0.0, 0.0)
    paint: float = 0.0
    roughness: float = 0.5
    metalness: float = 0.0
    bare: tuple = None      # The metal under the paint; without it chips show paint
    chips: float = 0.0      # How easily edges lose their paint
    stains: tuple = None    # Rust or darker spots
    mud: float = 0.0
    weave: bool = False
    cast: bool = False      # Poured into a form and not rolled: uneven

    def __post_init__(self):
        self.material = bpy.data.materials.new(self.name)
        self.material.use_nodes = True


@dataclass
class Wear:
    """What the battles have done to a tank. Every number is 1 for a tank that is in use."""
    chips: float = 1.0      # Paint that broke off at the edges
    scratches: float = 1.0
    rubbed: float = 1.0     # Around the hatches, where the crew climbs in
    dirt: float = 1.0


@dataclass
class Detail:
    """Something on the plates that is too flat for a shape of its own. All places are in the model."""
    kind: str               # "Joint" between two plates, "Weld", "Ring" of a weld, "Bolts" in a row, or "Rubbed"
    start: tuple
    end: tuple
    radius: float = 0.0     # Of a ring or a rubbed place


class _Graph:
    """Writes shader nodes as if they were formulas."""

    def __init__(self, tree):
        self.tree = tree

    def Node(self, kind, inputs=(), **settings):
        node = self.tree.nodes.new(kind)
        for name, value in settings.items():
            setattr(node, name, value)
        for key, value in dict(inputs).items():
            self.Set(node.inputs[key], value)
        return node

    def Set(self, socket, value):
        if isinstance(value, bpy.types.NodeSocket):
            self.tree.links.new(value, socket)
        elif isinstance(value, tuple) and len(value) == 3 and socket.type == "RGBA":
            socket.default_value = (*value, 1.0)
        else:
            socket.default_value = value

    def Math(self, operation, a, b=0.0, c=0.0):
        return self.Node("ShaderNodeMath", {0: a, 1: b, 2: c}, operation=operation).outputs[0]

    def Add(self, a, b): return self.Math("ADD", a, b)
    def Multiply(self, a, b): return self.Math("MULTIPLY", a, b)
    def Invert(self, a): return self.Math("SUBTRACT", 1.0, a)

    def Step(self, value, low, high):
        """0 below the low value, 1 above the high one, smooth between them."""
        node = self.Node("ShaderNodeMapRange", interpolation_type="SMOOTHSTEP")
        for key, item in (("Value", value), ("From Min", low), ("From Max", high)):
            self.Set(node.inputs[key], item)
        return node.outputs["Result"]

    def Mix(self, factor, a, b):
        return self.Add(self.Multiply(a, self.Invert(factor)), self.Multiply(b, factor))

    def MixColor(self, factor, a, b):
        node = self.Node("ShaderNodeMix", data_type="RGBA")
        for index, value in ((0, factor), (6, a), (7, b)):
            self.Set(node.inputs[index], value)
        return node.outputs[2]

    def MakeVivid(self, color, saturation, brightness):
        """Moves a color away from grey and makes it lighter."""
        grey = self.Node("ShaderNodeVectorMath", {0: color, 1: (0.2126, 0.7152, 0.0722)}, operation="DOT_PRODUCT").outputs["Value"]
        channels = self.Node("ShaderNodeSeparateColor", {0: color}).outputs
        vivid = [self.Multiply(self.Math("MAXIMUM", self.Mix(saturation, grey, channel), 0.0), brightness)
                 for channel in (channels[0], channels[1], channels[2])]
        return self.Combine(*vivid)

    def Noise(self, position, scale, detail=4.0, stretch=None):
        if stretch is not None:
            position = self.Node("ShaderNodeVectorMath", {0: position, 1: stretch}, operation="MULTIPLY").outputs[0]
        # Noise stays close to 0.5; this spreads it over 0 to 1.
        noise = self.Node("ShaderNodeTexNoise", {"Vector": position, "Scale": scale, "Detail": detail}).outputs[0]
        return self.Step(noise, 0.28, 0.72)

    def Vector(self, operation, a, b=(0.0, 0.0, 0.0)):
        node = self.Node("ShaderNodeVectorMath", {0: a, 1: b}, operation=operation)
        return node.outputs["Value" if operation in ("DOT_PRODUCT", "LENGTH", "DISTANCE") else "Vector"]

    def Max(self, a, b): return self.Math("MAXIMUM", a, b)
    def Min(self, a, b): return self.Math("MINIMUM", a, b)

    def MeasureSegment(self, position, start, end):
        """How far a place is from a line, and how far along the line it is, in meters."""
        length = math.dist(start, end)
        if length < 1e-4:
            return self.Vector("DISTANCE", position, start), 0.0
        direction = tuple((b - a) / length for a, b in zip(start, end))
        relative = self.Vector("SUBTRACT", position, start)
        along = self.Max(self.Min(self.Vector("DOT_PRODUCT", relative, direction), length), 0.0)
        nearest = self.Node("ShaderNodeVectorMath", {0: direction, "Scale": along}, operation="SCALE").outputs[0]
        return self.Vector("DISTANCE", relative, nearest), along

    def MeasureRing(self, position, center, radius):
        """How far a place is from a level circle."""
        relative = self.Vector("SUBTRACT", position, center)
        outward = self.Add(self.Vector("LENGTH", self.Vector("MULTIPLY", relative, (1.0, 1.0, 0.0))), -radius)
        height = self.Vector("DOT_PRODUCT", relative, (0.0, 0.0, 1.0))
        return self.Math("SQRT", self.Add(self.Multiply(outward, outward), self.Multiply(height, height)))

    def Scratches(self, position, stretch, seed, width):
        """Thin lines: where a smooth noise has one certain value."""
        place = self.Vector("ADD", self.Vector("MULTIPLY", position, stretch), (seed, seed * 1.7, seed * 0.6))
        noise = self.Node("ShaderNodeTexNoise", {"Vector": place, "Scale": 1.0, "Detail": 0.0}).outputs[0]
        line = self.Invert(self.Step(self.Math("ABSOLUTE", self.Add(noise, -0.5)), width * 0.5, width))
        # Only pieces of them, or they would run around the whole tank.
        pieces = self.Node("ShaderNodeTexNoise", {"Vector": self.Vector("ADD", position, (seed, 0.0, seed)), "Scale": 6.5,
                                                  "Detail": 1.0}).outputs[0]
        return line, pieces

    def Combine(self, r, g, b):
        return self.Node("ShaderNodeCombineColor", {0: r, 1: g, 2: b}).outputs[0]


class SurfaceBaker:
    def __init__(self, objects, surfaces, details, directory, wear, isDraft):
        self.wear, self.details = wear, details
        # A draft is several times faster and good enough to judge the look.
        self.colorSize, self.detailSize = (1024, 1024) if isDraft else (2048, 2048)
        self.samples = 1 if isDraft else 4
        self.objects, self.surfaces, self.directory = objects, surfaces, directory
        os.makedirs(directory, exist_ok=True)

        scene = bpy.context.scene
        scene.render.engine = "CYCLES"
        scene.cycles.device = "CPU"
        scene.cycles.use_denoising = False
        scene.render.bake.margin = 6
        scene.view_settings.view_transform = "Standard"

        self._Unwrap()
        self.masks = self._MakeImage("Masks", self.colorSize)
        for surface in surfaces:
            self._BuildMasks(surface.material)
        self._Run(self.masks, "EMIT", 3 * self.samples)
        for surface in surfaces:
            self._BuildSurface(surface)

    def _Unwrap(self):
        bpy.ops.object.select_all(action="DESELECT")
        for item in self.objects:
            item.data.uv_layers.new(name="UVMap")
            item.select_set(True)
        bpy.context.view_layer.objects.active = self.objects[0]
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.0)
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.average_islands_scale()
        bpy.ops.object.mode_set(mode="OBJECT")
        self._ShrinkUnseen()
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(rotate=True, margin_method="FRACTION", margin=0.0015, shape_method="AABB")
        bpy.ops.object.mode_set(mode="OBJECT")

    def _ShrinkUnseen(self):
        """Most of the textures belongs to what the player sees: plates under other parts need only a few pixels."""
        RAYS = [Vector((math.cos(turn) * flat, math.sin(turn) * flat, height))
                for height, flat in ((0.95, 0.31), (0.7, 0.71), (0.4, 0.92)) for turn in (math.tau * i / 8 for i in range(8))]
        SMALL = 0.3
        vertices, polygons = [], []
        for item in self.objects:
            first = len(vertices)
            vertices += [item.matrix_world @ vertex.co for vertex in item.data.vertices]
            polygons += [[first + index for index in polygon.vertices] for polygon in item.data.polygons]
        everything = BVHTree.FromPolygons(vertices, polygons)

        for item in self.objects:
            mesh, turn = item.data, item.matrix_world.to_3x3()
            coordinates = mesh.uv_layers["UVMap"].uv
            # Faces belong to one piece if they share a corner in the texture.
            parents = list(range(len(mesh.polygons)))

            def Find(index):
                while parents[index] != index:
                    parents[index] = parents[parents[index]]
                    index = parents[index]
                return index

            corners = {}
            for polygon in mesh.polygons:
                for loop in polygon.loop_indices:
                    place = coordinates[loop].vector
                    key = (mesh.loops[loop].vertex_index, round(place.x, 5), round(place.y, 5))
                    parents[Find(polygon.index)] = Find(corners.setdefault(key, polygon.index))

            pieces = {}
            for polygon in mesh.polygons:
                pieces.setdefault(Find(polygon.index), []).append(polygon)
            for piece in pieces.values():
                isSeen = False
                for polygon in piece if item.name != "Inside" else ():
                    normal = (turn @ polygon.normal).normalized()
                    points = [mesh.vertices[index].co for index in polygon.vertices]
                    middle = sum(points, Vector()) / len(points)
                    for point in [middle] + [middle.lerp(point, 0.85) for point in points]:
                        start = item.matrix_world @ point + normal * 0.003
                        isSeen = isSeen or any(ray.dot(normal) > 0.1 and everything.ray_cast(start, ray)[0] is None
                                               for ray in RAYS)
                    if isSeen:
                        break
                if not isSeen:
                    for polygon in piece:
                        for loop in polygon.loop_indices:
                            coordinates[loop].vector = coordinates[loop].vector * SMALL

    def _MakeImage(self, name, size):
        image = bpy.data.images.new(name, size, size, alpha=False, float_buffer=True)
        image.colorspace_settings.name = "Non-Color"  # Baked as linear numbers, converted when saved
        return image

    def _Run(self, image, kind, samples):
        """Bakes what the materials show now into the image."""
        bpy.context.scene.cycles.samples = samples
        for material in (surface.material for surface in self.surfaces):
            tree = material.node_tree
            target = tree.nodes.get("Target") or tree.nodes.new("ShaderNodeTexImage")
            target.name, target.image = "Target", image
            for node in tree.nodes:
                node.select = False
            target.select = True
            tree.nodes.active = target
        bpy.ops.object.select_all(action="DESELECT")
        for item in self.objects:
            item.select_set(True)
        bpy.context.view_layer.objects.active = self.objects[0]
        bpy.ops.object.bake(type=kind, use_clear=True)

    def _BuildMasks(self, material):
        """R: open to the sky, G: close to an edge that sticks out, B: in a corner where two parts meet."""
        tree = material.node_tree
        tree.nodes.clear()
        g = _Graph(tree)
        # Only the part itself darkens its corners: the turret turns, so it must leave nothing on the hull.
        opening = g.Node("ShaderNodeAmbientOcclusion", {"Distance": 0.25}, samples=8, only_local=True).outputs["AO"]
        normal = g.Node("ShaderNodeNewGeometry").outputs["Normal"]
        rounded = g.Node("ShaderNodeBevel", {"Radius": 0.03}, samples=8).outputs[0]
        same = g.Node("ShaderNodeVectorMath", {0: normal, 1: rounded}, operation="DOT_PRODUCT").outputs["Value"]
        edge = g.Multiply(g.Step(g.Invert(same), 0.0, 0.055), g.Step(opening, 0.60, 0.90))
        close = g.Node("ShaderNodeBevel", {"Radius": 0.026}, samples=8).outputs[0]
        joined = g.Multiply(g.Step(g.Invert(g.Vector("DOT_PRODUCT", normal, close)), 0.0, 0.10), g.Step(opening, 0.80, 0.60))
        emission = g.Node("ShaderNodeEmission", {"Color": g.Combine(opening, edge, joined)}).outputs[0]
        g.Node("ShaderNodeOutputMaterial", {"Surface": emission})

    def _MeasureDetails(self, g, position, ripples):
        """Returns the height of joints, welds and bolts, where joints are, where metal sticks out, and rubbed places."""
        height, joint, raised, rubbed = 0.0, 0.0, 0.0, 0.0
        for detail in self.details:
            if detail.kind == "Ring":
                distance = g.MeasureRing(position, detail.start, detail.radius)
            else:
                distance, along = g.MeasureSegment(position, detail.start, detail.end)
            if detail.kind == "Joint":
                groove = g.Invert(g.Step(distance, 0.007, 0.016))
                joint = g.Max(joint, groove)
            elif detail.kind in ("Weld", "Ring"):
                bead = g.Invert(g.Step(distance, 0.008, 0.028))
                height = g.Max(height, g.Multiply(bead, g.Add(0.45, g.Multiply(ripples, 0.55))))
            elif detail.kind == "Bolts":
                PITCH, RADIUS = 0.18, 0.027
                fromBolt = g.Multiply(g.Add(g.Math("FRACT", g.Math("DIVIDE", along, PITCH)), -0.5), PITCH)
                radius = g.Math("SQRT", g.Add(g.Multiply(fromBolt, fromBolt), g.Multiply(distance, distance)))
                head = g.Invert(g.Step(radius, RADIUS * 0.72, RADIUS))
                height, raised = g.Max(height, g.Multiply(head, 0.9)), g.Max(raised, head)
            else:
                rubbed = g.Max(rubbed, g.Invert(g.Step(distance, detail.radius * 0.45, detail.radius)))
        return g.Add(height, g.Multiply(joint, -1.0)), joint, raised, rubbed

    def _BuildSurface(self, surface):
        tree = surface.material.node_tree
        tree.nodes.clear()
        g = _Graph(tree)
        wear = self.wear
        masks = g.Node("ShaderNodeSeparateColor", {0: g.Node("ShaderNodeTexImage", image=self.masks).outputs[0]})
        opening, edge, joined = masks.outputs[0], masks.outputs[1], masks.outputs[2]
        geometry = g.Node("ShaderNodeNewGeometry")
        position, normal = geometry.outputs["Position"], g.Node("ShaderNodeSeparateXYZ", {0: geometry.outputs["Normal"]})
        height = g.Node("ShaderNodeSeparateXYZ", {0: position}).outputs["Z"]
        up = g.Step(normal.outputs["Z"], 0.5, 0.9)
        middle, fine, grain = g.Noise(position, 9.0), g.Noise(position, 24.0), g.Noise(position, 60.0)
        isPainted = surface.paint > 0

        color, paint, roughness, metalness = surface.color, surface.paint, surface.roughness, surface.metalness
        color = g.MixColor(1.0, color, color)
        bump = g.Multiply(grain, 0.007)
        joint, raised, rubbed = 0.0, 0.0, 0.0
        if surface.cast:
            bump = g.Add(bump, g.Add(g.Multiply(g.Noise(position, 13.0, 1.0), 0.32), g.Multiply(fine, 0.08)))
        if isPainted:
            ripples = g.Step(g.Node("ShaderNodeTexVoronoi", {"Vector": position, "Scale": 36.0}).outputs["Distance"], 0.75, 0.1)
            shape, joint, raised, rubbed = self._MeasureDetails(g, position, ripples)
            weld = g.Multiply(joined, g.Add(0.35, g.Multiply(ripples, 0.65)))
            bump = g.Add(bump, g.Add(shape, weld))

        # Water leaves thin darker lines on steep plates.
        streaks = g.Step(g.Noise(position, 1.0, 2.0, (34.0, 34.0, 1.3)), 0.72, 1.0)
        paint = g.Multiply(paint, g.Invert(g.Multiply(g.Multiply(streaks, g.Invert(up)), 0.20 * wear.dirt)))
        roughness = g.Add(roughness, g.Multiply(g.Add(fine, -0.5), 0.08))

        if surface.stains is not None:
            amount = g.Multiply(g.Step(g.Add(g.Multiply(middle, 0.6), g.Multiply(fine, 0.6)), 0.66, 0.84), 0.62)
            color = g.MixColor(amount, color, surface.stains)
            roughness = g.Mix(amount, roughness, 0.88)
            metalness = g.Mix(amount, metalness, 0.0)

        if surface.chips > 0:
            # Paint breaks off at edges, and a chip has a sharp border: first the dull ground coat, then the metal.
            broken = g.Add(g.Multiply(fine, 0.56), g.Multiply(grain, 0.44))
            # Only some of the bolts lose theirs: if all did, they would be a row of dots.
            bolts = g.Multiply(raised, g.Multiply(g.Step(middle, 0.55, 0.80), 0.65))
            exposed = g.Max(edge, g.Max(bolts, g.Multiply(joint, 0.40)))
            sensitive = g.Add(g.Multiply(exposed, 0.33 + 0.17 * wear.chips * surface.chips),
                              g.Multiply(rubbed, 0.10 * wear.rubbed))
            value = g.Add(broken, g.Add(sensitive, 0.012 * wear.chips))
            ground, metal = g.Step(value, 0.90, 0.915), g.Step(value, 0.955, 0.97)

            # Most scratches run along the tank, as branches and walls leave them.
            lines = 0.0
            for stretch, seed, rarity in (((9.0, 0.9, 9.0), 3.1, 0.0), ((7.0, 1.6, 7.0), 11.7, 0.02),
                                          ((2.0, 8.0, 8.0), 23.9, 0.06), ((26.0, 3.0, 26.0), 37.3, 0.04)):
                line, pieces = g.Scratches(position, stretch, seed, 0.022 if stretch[0] < 20 else 0.05)
                limit = 0.72 - 0.06 * wear.scratches + rarity
                piece = g.Step(g.Add(pieces, g.Multiply(rubbed, 0.07 * wear.rubbed)), limit, limit + 0.03)
                lines = g.Max(lines, g.Multiply(line, piece))
            metal = g.Max(metal, g.Multiply(lines, g.Step(grain, 0.10, 0.45)))
            ground = g.Max(ground, metal)

            # Hands and boots polish the paint and make it thin.
            polished = g.Multiply(rubbed, g.Multiply(g.Add(0.45, g.Multiply(fine, 0.55)), min(0.42 * wear.rubbed, 0.8)))
            paint = g.Min(g.Multiply(paint, g.Add(1.0, g.Multiply(edge, 0.14))), 1.0)
            paint = g.Multiply(paint, g.Invert(g.Multiply(polished, 0.5)))
            roughness = g.Mix(polished, roughness, 0.20)
            if surface.bare is None:
                color, paint = g.MixColor(ground, color, (0.0, 0.0, 0.0)), g.Mix(ground, paint, 0.8)
            else:
                if isPainted:
                    color = g.MixColor(g.Multiply(polished, 0.5), color, tuple(0.5 * part for part in surface.bare))
                    color = g.MixColor(ground, color, (0.060, 0.050, 0.045))
                    paint = g.Mix(ground, paint, g.Multiply(paint, 0.22))
                color, paint = g.MixColor(metal, color, surface.bare), g.Multiply(paint, g.Invert(metal))
                metalness, roughness = g.Mix(metal, metalness, 0.95), g.Mix(metal, g.Mix(ground, roughness, 0.6), 0.27)
            bump = g.Add(bump, g.Multiply(g.Add(ground, metal), -0.10))

        def Cover(amount, dirt, rough):
            nonlocal color, paint, roughness, metalness
            amount = g.Math("MINIMUM", amount, 0.96)
            color, paint = g.MixColor(amount, color, dirt), g.Multiply(paint, g.Invert(amount))
            roughness, metalness = g.Mix(amount, roughness, rough), g.Multiply(metalness, g.Invert(amount))

        # Grime gathers in corners and joints, mud comes from the ground in drops.
        if surface.name not in ("Glass", "RedGlass"):
            corner = g.Multiply(g.Step(g.Invert(opening), 0.16, 0.60), g.Add(0.65, g.Multiply(fine, 0.35)))
            Cover(g.Max(g.Multiply(corner, min(0.52 * wear.dirt, 0.9)), g.Multiply(joint, 0.72)), (0.034, 0.024, 0.015), 0.90)
        if surface.mud > 0:
            low = g.Multiply(g.Step(g.Invert(height), -0.02, 0.62), surface.mud * wear.dirt)
            crust = g.Step(g.Add(g.Multiply(low, 0.55), g.Add(g.Multiply(fine, 0.30), g.Multiply(grain, 0.20))), 0.66, 0.72)
            drops = g.Node("ShaderNodeTexVoronoi", {"Vector": position, "Scale": 20.0, "Randomness": 1.0}).outputs["Distance"]
            size = g.Multiply(low, g.Multiply(g.Step(middle, 0.35, 0.9), 0.34))
            mud = g.Max(crust, g.Step(g.Add(size, g.Multiply(drops, -1.0)), 0.0, 0.05))
            Cover(g.Multiply(mud, 0.92), g.MixColor(fine, (0.120, 0.070, 0.033), (0.190, 0.120, 0.060)), 0.95)
            bump = g.Add(bump, g.Multiply(mud, g.Add(0.12, g.Multiply(fine, 0.18))))
        if surface.weave:
            threads = g.Node("ShaderNodeTexWave", {"Vector": position, "Scale": 45.0, "Distortion": 4.0}).outputs[1]
            bump = g.Add(bump, g.Multiply(threads, 0.07))

        # The landscape is bright, so a tank in the colors of real metal and mud looks dull in it.
        color = g.MakeVivid(color, 1.45, 1.7)

        # Seen from above, a hull of one color is flat. Plates that look up are lighter than the sides, also in the shade, and
        # a little white makes them lighter than the pure color of the player.
        upward = g.Math("MAXIMUM", normal.outputs["Z"], 0.0)
        glow = g.Multiply(g.Multiply(paint, upward), 0.025)
        color = g.Node("ShaderNodeVectorMath", {0: color, 1: g.Combine(glow, glow, glow)}, operation="ADD").outputs[0]
        paint = g.Math("MINIMUM", g.Multiply(paint, g.Mix(upward, 0.72, 1.12)), 1.0)

        bumped = g.Node("ShaderNodeBump", {"Strength": 1.0, "Distance": 0.014, "Height": bump}).outputs[0]
        self._AddPass(g, "Color", g.Node("ShaderNodeEmission", {"Color": color}).outputs[0])
        self._AddPass(g, "Paint", g.Node("ShaderNodeEmission", {"Color": g.Combine(paint, paint, paint)}).outputs[0])
        self._AddPass(g, "Surface", g.Node("ShaderNodeEmission", {"Color": g.Combine(opening, roughness, metalness)}).outputs[0])
        self._AddPass(g, "Normal", g.Node("ShaderNodeBsdfDiffuse", {"Normal": bumped}).outputs[0])

    def _AddPass(self, graph, name, shader):
        graph.Node("ShaderNodeOutputMaterial", {"Surface": shader}, name=name)

    def _BakePass(self, name, size):
        for material in (surface.material for surface in self.surfaces):
            for node in material.node_tree.nodes:
                if node.type == "OUTPUT_MATERIAL":
                    node.is_active_output = node.name == name
        image = self._MakeImage(name, size)
        self._Run(image, "NORMAL" if name == "Normal" else "EMIT", self.samples)
        pixels = numpy.empty(size * size * 4, dtype=numpy.float32)
        image.pixels.foreach_get(pixels)
        bpy.data.images.remove(image)
        return numpy.clip(pixels.reshape(-1, 4), 0.0, 1.0)

    def _Save(self, name, size, pixels, colorSpace):
        image = bpy.data.images.new(name, size, size, alpha=True)
        image.colorspace_settings.name = colorSpace
        image.alpha_mode = "CHANNEL_PACKED"
        image.pixels.foreach_set(pixels.ravel())
        image.filepath_raw = os.path.join(self.directory, f"{name}.png")
        image.file_format = "PNG"
        image.save()
        # Read again, so that the export takes the file as it is.
        path = image.filepath_raw
        bpy.data.images.remove(image)
        image = bpy.data.images.load(path)
        image.colorspace_settings.name = colorSpace
        image.alpha_mode = "CHANNEL_PACKED"
        return image

    def Bake(self, name):
        """Makes the three textures."""
        color = self._BakePass("Color", self.colorSize)
        color[:, 3] = self._BakePass("Paint", self.colorSize)[:, 0]
        # Written into an sRGB image as it will be stored.
        rgb = color[:, :3]
        color[:, :3] = numpy.where(rgb <= 0.0031308, rgb * 12.92, 1.055 * numpy.power(rgb, 1 / 2.4) - 0.055)
        self.images = {
            "Color": self._Save(f"{name}Color", self.colorSize, color, "sRGB"),
            "Surface": self._Save(f"{name}Surface", self.detailSize, self._BakePass("Surface", self.detailSize), "Non-Color"),
            "Normal": self._Save(f"{name}Normal", self.detailSize, self._BakePass("Normal", self.detailSize), "Non-Color"),
        }

    def Export(self, path, without):
        """Writes the whole scene with one material that has the textures. Returns the number of triangles."""
        material = bpy.data.materials.new("Tank")
        material.use_nodes = True
        g = _Graph(material.node_tree)
        shader = next(node for node in material.node_tree.nodes if node.type == "BSDF_PRINCIPLED")
        images = {key: g.Node("ShaderNodeTexImage", image=image).outputs[0] for key, image in self.images.items()}
        g.Set(shader.inputs["Base Color"], images["Color"])
        channels = g.Node("ShaderNodeSeparateColor", {0: images["Surface"]})
        g.Set(shader.inputs["Roughness"], channels.outputs[1])
        g.Set(shader.inputs["Metallic"], channels.outputs[2])
        g.Set(shader.inputs["Normal"], g.Node("ShaderNodeNormalMap", {"Color": images["Normal"]}).outputs[0])

        bpy.ops.object.select_all(action="DESELECT")
        exported = [item for item in bpy.context.scene.objects if item not in without]
        meshes, triangles = {}, 0
        for item in exported:
            item.select_set(True)
            source = item.data
            if source not in meshes:
                mesh = meshes[source] = source.copy()
                mesh.name = source.name
                mesh.materials.clear()
                mesh.materials.append(material)
                mesh.polygons.foreach_set("material_index", [0] * len(mesh.polygons))
                mesh.calc_loop_triangles()
            item.data = meshes[source]
            triangles += len(item.data.loop_triangles)
        bpy.ops.export_scene.gltf(filepath=path, export_format="GLB", export_yup=True, export_animations=False,
                                  export_tangents=True, use_selection=True)
        return triangles
