# What the generators of models have in common: meshes, a small texture with their colors, and .glb files. Used by
# Tools/Plants/MakePlants.py and Tools/Props/MakeProps.py.
#
# The colors of a model are in the palette: a column for each color, darker at the top and brighter at the bottom. A model that
# needs finer details has textures of its own instead.
#
# Z is up here; the file has Y up, as the game. Lengths are in meters.

import json
import math
import struct
import zlib

import numpy

PALETTE_COLUMNS = 8
PALETTE_SIZE = 64      # In pixels
MAX_BRIGHTNESS = 2.0   # Of the last row of the palette


def Normalize(vectors):
    return vectors / numpy.maximum(numpy.linalg.norm(vectors, axis=-1, keepdims=True), 1e-6)


def Repeat(vector, count):
    return numpy.repeat(numpy.asarray(vector, float)[None], count, 0)


def MakeIcosphere(subdivisions):
    """The corners of a round thing with the radius 1 and its triangles."""
    t = (1 + math.sqrt(5)) / 2
    corners = [(-1, t, 0), (1, t, 0), (-1, -t, 0), (1, -t, 0), (0, -1, t), (0, 1, t), (0, -1, -t), (0, 1, -t),
               (t, 0, -1), (t, 0, 1), (-t, 0, -1), (-t, 0, 1)]
    triangles = [(0, 11, 5), (0, 5, 1), (0, 1, 7), (0, 7, 10), (0, 10, 11), (1, 5, 9), (5, 11, 4), (11, 10, 2),
                 (10, 7, 6), (7, 1, 8), (3, 9, 4), (3, 4, 2), (3, 2, 6), (3, 6, 8), (3, 8, 9), (4, 9, 5), (2, 4, 11),
                 (6, 2, 10), (8, 6, 7), (9, 8, 1)]
    corners = [numpy.array(corner) / math.hypot(*corner) for corner in corners]
    for _ in range(subdivisions):
        middles = {}

        def FindMiddle(a, b):
            key = (min(a, b), max(a, b))
            if key not in middles:
                middles[key] = len(corners)
                corners.append(Normalize(corners[a] + corners[b]))
            return middles[key]

        smaller = []
        for a, b, c in triangles:
            ab, bc, ca = FindMiddle(a, b), FindMiddle(b, c), FindMiddle(c, a)
            smaller += [(a, ab, ca), (b, bc, ab), (c, ca, bc), (ab, bc, ca)]
        triangles = smaller
    return numpy.array(corners), numpy.array(triangles)


class Palette:
    """In linear numbers."""

    def __init__(self, *colors):
        assert len(colors) <= PALETTE_COLUMNS
        self.colors = numpy.array(colors, float)

    def MakePictures(self):
        def MakePlain(*color):
            return numpy.full((4, 4, 4), color, numpy.uint8)

        # Open to the sky, rough and without dents.
        return self._MakeColors(), MakePlain(255, 215, 0, 255), MakePlain(128, 128, 255, 255)

    def _MakeColors(self):
        brightness = (numpy.arange(PALETTE_SIZE) + 0.5) / PALETTE_SIZE * MAX_BRIGHTNESS
        columns = numpy.minimum(numpy.arange(PALETTE_SIZE) * PALETTE_COLUMNS // PALETTE_SIZE, len(self.colors) - 1)
        color = numpy.clip(self.colors[columns][None] * brightness[:, None, None], 0, 1)
        color = numpy.where(color <= 0.0031308, color * 12.92, 1.055 * color ** (1 / 2.4) - 0.055)
        # Alpha is the amount of paint: a plant has none.
        return numpy.concatenate([color * 255 + 0.5, numpy.zeros((PALETTE_SIZE, PALETTE_SIZE, 1))], 2).astype(numpy.uint8)


class Mesh:
    def __init__(self):
        self.positions, self.normals, self.places, self.triangles = [], [], [], []
        self.tangents = []  # Only with textures
        self.count = 0
        self.turn = numpy.identity(3)  # The axes along the sides of the thing, for the game to know its true size

    def Add(self, positions, normals, column, brightness, triangles):
        """The column of the palette and the brightness are given for every corner."""
        self.positions.append(positions)
        self.normals.append(Normalize(normals))
        self.places.append(numpy.stack([(column + 0.5) / PALETTE_COLUMNS,
                                        numpy.clip(brightness / MAX_BRIGHTNESS, 0.01, 0.99)], 1))
        self.triangles.append(triangles + self.count)
        self.count += len(positions)

    def AddBall(self, center, radii, column, brightness, subdivisions):
        corners, triangles = MakeIcosphere(subdivisions)
        self.Add(corners * radii + center, corners / radii, numpy.full(len(corners), column),
                 numpy.full(len(corners), brightness), triangles)


    def AddTextured(self, positions, normals, tangents, places, triangles):
        """For a model with textures of its own. The places are those in the textures."""
        self.positions.append(positions)
        self.normals.append(normals)
        self.tangents.append(tangents)
        self.places.append(places)
        self.triangles.append(triangles + self.count)
        self.count += len(positions)


class MeshCopy:
    """A node with a mesh that other nodes have, too: the video card draws all of them at once. The turn and the place lead from
    the axes of the mesh to those of the model."""

    def __init__(self, mesh, turn, place):
        self.mesh, self.turn, self.place = mesh, turn, place
        self.triangles = mesh.triangles


class Textures:
    """The three pictures of a model that is not colored by a palette."""

    def __init__(self, color, surface, normal):
        self.pictures = (color, surface, normal)

    def MakePictures(self):
        return self.pictures


def MakePNG(pixels):
    height, width, _ = pixels.shape
    rows = numpy.concatenate([numpy.zeros((height, 1), numpy.uint8), pixels.reshape(height, -1)], 1)

    def Chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", width, height, 8, 6, 0, 0, 0)
    return (b"\x89PNG\r\n\x1a\n" + Chunk(b"IHDR", header) + Chunk(b"IDAT", zlib.compress(rows.tobytes(), 9)) +
            Chunk(b"IEND", b""))


class ModelFile:
    def __init__(self, generator):
        self.numbers = b""
        self.description = {"asset": {"version": "2.0", "generator": generator}, "scene": 0, "scenes": [{"nodes": []}],
                            "nodes": [], "meshes": [], "accessors": [], "bufferViews": [], "images": [], "textures": []}
        self.sharedMeshes = {}

    def _AddBytes(self, data):
        self.numbers += b"\0" * (-len(self.numbers) % 4)
        self.description["bufferViews"].append({"buffer": 0, "byteOffset": len(self.numbers), "byteLength": len(data)})
        self.numbers += data
        return len(self.description["bufferViews"]) - 1

    def _AddNumbers(self, values, componentType, kind, **more):
        self.description["accessors"].append({"bufferView": self._AddBytes(values.tobytes()), "componentType": componentType,
                                              "count": len(values), "type": kind, **more})
        return len(self.description["accessors"]) - 1

    def AddNode(self, name, mesh):
        if not isinstance(mesh, MeshCopy):
            self._AddNodeOf(name, self._AddMesh(name, mesh), mesh.turn, numpy.zeros(3))
            return

        if id(mesh.mesh) not in self.sharedMeshes:
            self.sharedMeshes[id(mesh.mesh)] = self._AddMesh(name, mesh.mesh)
        self._AddNodeOf(name, self.sharedMeshes[id(mesh.mesh)], mesh.turn, mesh.place)

    def _AddNodeOf(self, name, mesh, turn, place):
        self.description["scenes"][0]["nodes"].append(len(self.description["nodes"]))
        node = {"name": name, "mesh": mesh}
        if not numpy.array_equal(turn, numpy.identity(3)) or numpy.any(place):
            toFile = numpy.array([(1, 0, 0), (0, 0, 1), (0, -1, 0)])
            matrix = numpy.identity(4)
            matrix[:3, :3] = toFile @ turn @ toFile.T
            matrix[:3, 3] = toFile @ place
            node["matrix"] = matrix.T.reshape(-1).tolist()  # Column by column
        self.description["nodes"].append(node)

    def _AddMesh(self, name, mesh):
        """Returns its number."""
        FLOAT, UNSIGNED = 5126, 5125
        isTurned = not numpy.array_equal(mesh.turn, numpy.identity(3))

        def Unturn(vectors):
            return vectors @ mesh.turn if isTurned else vectors

        positions = Unturn(numpy.concatenate(mesh.positions))[:, [0, 2, 1]] * (1, 1, -1)
        normals = Unturn(numpy.concatenate(mesh.normals))[:, [0, 2, 1]] * (1, 1, -1)
        if mesh.tangents:
            tangents = Unturn(numpy.concatenate(mesh.tangents))[:, [0, 2, 1]] * (1, 1, -1)
        else:
            # The palette has no dents, so any direction along the surface will do.
            isUpright = numpy.abs(normals[:, 1:2]) > 0.9
            tangents = Normalize(numpy.cross(normals, numpy.where(isUpright, (1.0, 0, 0), (0, 1.0, 0))))
        tangents = numpy.concatenate([tangents, numpy.ones((len(tangents), 1))], 1)
        positions = positions.astype(numpy.float32)
        attributes = {
            "POSITION": self._AddNumbers(positions, FLOAT, "VEC3", min=positions.min(0).tolist(),
                                         max=positions.max(0).tolist()),
            "NORMAL": self._AddNumbers(normals.astype(numpy.float32), FLOAT, "VEC3"),
            "TANGENT": self._AddNumbers(tangents.astype(numpy.float32), FLOAT, "VEC4"),
            "TEXCOORD_0": self._AddNumbers(numpy.concatenate(mesh.places).astype(numpy.float32), FLOAT, "VEC2"),
        }
        indices = self._AddNumbers(numpy.concatenate(mesh.triangles).astype(numpy.uint32).reshape(-1), UNSIGNED, "SCALAR")
        self.description["meshes"].append(
            {"name": name, "primitives": [{"attributes": attributes, "indices": indices, "material": 0}]})
        return len(self.description["meshes"]) - 1

    def AddTexture(self, pixels):
        self.description["images"].append({"bufferView": self._AddBytes(MakePNG(pixels)), "mimeType": "image/png"})
        self.description["textures"].append({"source": len(self.description["images"]) - 1})
        return {"index": len(self.description["textures"]) - 1}

    def Save(self, path):
        self.numbers += b"\0" * (-len(self.numbers) % 4)
        self.description["buffers"] = [{"byteLength": len(self.numbers)}]
        text = json.dumps(self.description, separators=(",", ":")).encode()
        text += b" " * (-len(text) % 4)
        size = 12 + 8 + len(text) + 8 + len(self.numbers)
        path.write_bytes(struct.pack("<4sII", b"glTF", 2, size) + struct.pack("<I4s", len(text), b"JSON") + text +
                         struct.pack("<I4s", len(self.numbers), b"BIN\0") + self.numbers)


def SaveModel(path, generator, colors, meshes):
    """The colors are a Palette or Textures. The meshes are found by the names of their nodes. Those that are None are left out."""
    file = ModelFile(generator)
    for name, mesh in meshes.items():
        if mesh is not None:
            file.AddNode(name, mesh)

    color, surface, normal = colors.MakePictures()
    file.description["materials"] = [{
        "pbrMetallicRoughness": {
            "baseColorTexture": file.AddTexture(color),
            "metallicRoughnessTexture": file.AddTexture(surface)
        },
        "normalTexture": file.AddTexture(normal),
    }]
    file.Save(path)
