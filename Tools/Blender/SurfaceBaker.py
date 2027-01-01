# Paint, wear and dirt of a model, baked from procedural materials into three textures that all its parts share.
#
#   Color    RGB: everything that is not paint (metal, rubber, dirt). Alpha: how much paint there is and how light it is.
#            The game adds the two: color = RGB + alpha * color of the player.
#   Surface  R: how open to the sky (occlusion), G: roughness, B: metalness, as glTF wants it.
#   Normal   Small dents, chips of the paint, cloth.

import math
import os
from dataclasses import dataclass

import bpy
import numpy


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

    def __post_init__(self):
        self.material = bpy.data.materials.new(self.name)
        self.material.use_nodes = True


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

    def Combine(self, r, g, b):
        return self.Node("ShaderNodeCombineColor", {0: r, 1: g, 2: b}).outputs[0]


class SurfaceBaker:
    def __init__(self, objects, surfaces, directory, wear, isDraft):
        # Wear is about 0.5 for a new tank, 1 for one that is in use and 1.7 after many battles.
        self.wear = wear
        # A draft is several times faster and good enough to judge the look.
        self.colorSize, self.detailSize = (1024, 512) if isDraft else (2048, 1024)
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
        for item in self.objects:
            if item.name == "Inside":  # Burnt when it is seen, so it needs few pixels
                coordinates = item.data.uv_layers["UVMap"].uv
                for point in coordinates:
                    point.vector = point.vector * 0.35
        bpy.ops.object.mode_set(mode="EDIT")
        bpy.ops.mesh.select_all(action="SELECT")
        bpy.ops.uv.select_all(action="SELECT")
        bpy.ops.uv.pack_islands(rotate=True, margin_method="FRACTION", margin=0.0015, shape_method="AABB")
        bpy.ops.object.mode_set(mode="OBJECT")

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
        """R: open to the sky, G: close to an edge that sticks out."""
        tree = material.node_tree
        tree.nodes.clear()
        g = _Graph(tree)
        # Only the part itself darkens its corners: the turret turns, so it must leave nothing on the hull.
        opening = g.Node("ShaderNodeAmbientOcclusion", {"Distance": 0.25}, samples=8, only_local=True).outputs["AO"]
        normal = g.Node("ShaderNodeNewGeometry").outputs["Normal"]
        rounded = g.Node("ShaderNodeBevel", {"Radius": 0.03}, samples=8).outputs[0]
        same = g.Node("ShaderNodeVectorMath", {0: normal, 1: rounded}, operation="DOT_PRODUCT").outputs["Value"]
        edge = g.Multiply(g.Step(g.Invert(same), 0.0, 0.055), g.Step(opening, 0.60, 0.90))
        emission = g.Node("ShaderNodeEmission", {"Color": g.Combine(opening, edge, 0.0)}).outputs[0]
        g.Node("ShaderNodeOutputMaterial", {"Surface": emission})

    def _BuildSurface(self, surface):
        tree = surface.material.node_tree
        tree.nodes.clear()
        g = _Graph(tree)
        wear = self.wear
        masks = g.Node("ShaderNodeSeparateColor", {0: g.Node("ShaderNodeTexImage", image=self.masks).outputs[0]})
        opening, edge = masks.outputs[0], masks.outputs[1]
        geometry = g.Node("ShaderNodeNewGeometry")
        position, normal = geometry.outputs["Position"], g.Node("ShaderNodeSeparateXYZ", {0: geometry.outputs["Normal"]})
        height = g.Node("ShaderNodeSeparateXYZ", {0: position}).outputs["Z"]
        up = g.Step(normal.outputs["Z"], 0.5, 0.9)
        large, middle, fine = g.Noise(position, 1.7), g.Noise(position, 7.0), g.Noise(position, 38.0)

        color, paint, roughness, metalness = surface.color, surface.paint, surface.roughness, surface.metalness
        bump = g.Multiply(fine, 0.10)

        # Paint fades unevenly, and rain leaves darker streaks on steep plates.
        streaks = g.Multiply(g.Noise(position, 1.0, 3.0, (13.0, 13.0, 1.1)), g.Invert(up))
        shade = g.Add(g.Add(0.90, g.Multiply(large, 0.16)), g.Multiply(streaks, -0.16))
        shade = g.Mix(g.Math("MINIMUM", wear, 1.5), 1.0, shade)
        paint = g.Multiply(paint, shade)
        color = g.MixColor(1.0, color, color)
        roughness = g.Add(roughness, g.Multiply(g.Add(middle, -0.5), 0.16))

        if surface.stains is not None:
            amount = g.Multiply(g.Step(g.Add(middle, g.Multiply(fine, 0.35)), 0.65, 1.15), g.Math("MINIMUM", g.Multiply(wear, 0.7), 0.95))
            color = g.MixColor(amount, color, surface.stains)
            roughness = g.Mix(amount, roughness, 0.88)
            metalness = g.Mix(amount, metalness, 0.0)

        if surface.chips > 0:
            # Worn along edges first; a few chips and scratches are on the plates.
            sensitive = g.Add(g.Multiply(edge, g.Add(0.28, g.Multiply(wear, 0.27 * surface.chips))), g.Multiply(wear, 0.05))
            broken = g.Add(g.Multiply(middle, 0.45), g.Multiply(fine, 0.40))
            chips = g.Step(g.Add(sensitive, broken), 0.90, 0.97)
            scratches = g.Multiply(g.Step(g.Noise(position, 1.0, 2.0, (5.0, 70.0, 70.0)), 0.95, 1.0), g.Step(middle, 0.75, 0.90))
            chips = g.Math("MAXIMUM", chips, g.Multiply(scratches, g.Math("MINIMUM", g.Multiply(wear, 0.5), 0.9)))
            # The paint next to an edge is rubbed lighter.
            paint = g.Math("MINIMUM", g.Multiply(paint, g.Add(1.0, g.Multiply(edge, 0.22))), 1.0)
            if surface.bare is None:
                color, paint = g.MixColor(chips, color, (0.0, 0.0, 0.0)), g.Mix(chips, paint, 0.8)
            else:
                color, paint = g.MixColor(chips, color, surface.bare), g.Multiply(paint, g.Invert(chips))
                metalness, roughness = g.Mix(chips, metalness, 0.9), g.Mix(chips, roughness, 0.36)
            bump = g.Add(bump, g.Multiply(chips, -0.5))

        def Cover(amount, dirt, rough):
            nonlocal color, paint, roughness, metalness
            amount = g.Math("MINIMUM", amount, 0.96)
            color, paint = g.MixColor(amount, color, dirt), g.Multiply(paint, g.Invert(amount))
            roughness, metalness = g.Mix(amount, roughness, rough), g.Multiply(metalness, g.Invert(amount))

        # Grime gathers in corners, dust lies on top, mud comes from the ground.
        if surface.name not in ("Glass", "RedGlass"):
            corner = g.Multiply(g.Step(g.Invert(opening), 0.12, 0.55), g.Add(0.45, g.Multiply(middle, 0.55)))
            Cover(g.Multiply(corner, g.Multiply(wear, 0.62)), (0.040, 0.027, 0.016), 0.90)
            Cover(g.Multiply(g.Multiply(up, g.Step(g.Add(g.Multiply(large, 0.6), g.Multiply(middle, 0.4)), 0.45, 0.95)),
                             g.Multiply(wear, 0.17)), (0.330, 0.250, 0.150), 0.95)
        if surface.mud > 0:
            low = g.Multiply(g.Step(g.Invert(height), -0.02, 0.62), surface.mud)
            splashes = g.Add(g.Multiply(middle, 0.55), g.Multiply(fine, 0.45))
            mud = g.Step(g.Add(g.Multiply(low, g.Add(0.25, g.Multiply(wear, 0.42))), g.Multiply(splashes, 0.62)), 0.66, 0.90)
            Cover(g.Multiply(mud, 0.9), g.MixColor(large, (0.120, 0.070, 0.033), (0.200, 0.128, 0.064)), 0.95)
            bump = g.Add(bump, g.Multiply(mud, g.Add(0.3, g.Multiply(fine, 0.5))))
        if surface.weave:
            threads = g.Node("ShaderNodeTexWave", {"Vector": position, "Scale": 45.0, "Distortion": 4.0}).outputs[1]
            bump = g.Add(bump, g.Multiply(threads, 0.25))

        # The landscape is bright, so a tank in the colors of real metal and mud looks dull in it.
        color = g.MakeVivid(color, 1.45, 1.7)

        # Seen from above, a hull of one color is flat. Plates that look up are lighter than the sides, also in the shade, and
        # a little white makes them lighter than the pure color of the player.
        upward = g.Math("MAXIMUM", normal.outputs["Z"], 0.0)
        glow = g.Multiply(g.Multiply(paint, upward), 0.025)
        color = g.Node("ShaderNodeVectorMath", {0: color, 1: g.Combine(glow, glow, glow)}, operation="ADD").outputs[0]
        paint = g.Math("MINIMUM", g.Multiply(paint, g.Mix(upward, 0.72, 1.12)), 1.0)

        bumped = g.Node("ShaderNodeBump", {"Strength": 0.7, "Distance": 0.004, "Height": bump}).outputs[0]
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
