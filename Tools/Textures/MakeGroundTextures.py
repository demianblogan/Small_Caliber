# Makes the textures of the ground from nothing but random numbers: grass is painted blade by blade. The same numbers come
# out every time, so a texture changes only when this file does.
#
#   python MakeGroundTextures.py <folder>
#
#   <Material>Color.png    RGB: the color. Alpha: the height, from which the shader takes the shadows between the blades.
#   <Material>Normals.png  Red and green: how far the surface leans to +X and +Z, 128 is not at all.
#   GroundSpots.png        What makes large areas different, so that nobody sees the squares repeat. Red: how dry the place
#                          is. Green: how dark. Blue: where the second copy of a material covers the first.
#
# All of them are seamless. A material covers 8 x 8 m, the spots 64 x 64 m. Needs numpy; Blender brings a Python with it,
# see MakeTextures.ps1.

import struct
import sys
import zlib
from pathlib import Path

import numpy

MATERIAL_LENGTH = 8.0  # In meters
MATERIAL_SIZE = 1024   # In pixels
SPOTS_LENGTH = 64.0
SPOTS_SIZE = 256

# Everything is painted twice as large and then halved: that smooths the edges.
CANVAS_SIZE = MATERIAL_SIZE * 2
PIXELS_PER_METER = CANVAS_SIZE / MATERIAL_LENGTH


def Colors(*colors):
    return numpy.array(colors, numpy.float32)


# In linear numbers.
FRESH_GRASS = Colors((.060, .185, .020), (.085, .235, .026), (.045, .150, .020), (.120, .270, .035))
SUMMER_GRASS = Colors((.110, .205, .028), (.075, .170, .024), (.165, .240, .040), (.055, .135, .022))
DRY_GRASS = Colors((.300, .260, .085), (.240, .235, .070), (.360, .300, .120))
MEADOW_SOIL = Colors(.050, .080, .018)
EARTH = Colors(.170, .098, .050)
CRUMBS = Colors((.17, .10, .055), (.22, .135, .075), (.13, .075, .04))
STONES = Colors((.260, .235, .200), (.190, .165, .135), (.330, .300, .260), (.220, .170, .120))
SAND = Colors(.560, .370, .165)


def SmoothStep(start, end, values):
    t = numpy.clip((values - start) / (end - start), 0, 1)
    return t * t * (3 - 2 * t)


def MakeNoise(random, size, length, spot, falloff=1.6):
    """Seamless spots of about this length in meters. The mean is 0, the usual distance from it 1."""
    frequency = numpy.hypot(numpy.fft.fftfreq(size)[:, None], numpy.fft.rfftfreq(size)[None, :]) * size
    main = length / spot
    strength = numpy.where(frequency > 0, 1 / (1 + (frequency / main) ** 2) ** falloff, 0)
    strength = numpy.where(frequency < main * 0.25, strength * (frequency / (main * 0.25)), strength)
    spectrum = numpy.fft.rfft2(random.standard_normal((size, size))) * strength
    noise = numpy.fft.irfft2(spectrum, s=(size, size)).astype(numpy.float32)
    return noise / noise.std()


class Canvas:
    """A square seen from above. Every point knows its height, and what is higher covers what is lower."""

    def __init__(self, seed):
        self.random = numpy.random.default_rng(seed)
        self.height = numpy.zeros(CANVAS_SIZE ** 2, numpy.float32)
        self.color = numpy.zeros((CANVAS_SIZE ** 2, 3), numpy.float32)

    def Noise(self, spot, falloff=1.6):
        return MakeNoise(self.random, CANVAS_SIZE, MATERIAL_LENGTH, spot, falloff)

    def Fill(self, height, color):
        self.height[:] = height.ravel()
        self.color[:] = color.reshape(-1, 3)

    def _Put(self, x, y, height, colors):
        """The first axis of the arrays is the thing, the others its points. Every thing has one color."""
        points_per_thing = height[0].size
        columns = numpy.mod(x, CANVAS_SIZE).astype(numpy.int32)
        index = (numpy.mod(y, CANVAS_SIZE).astype(numpy.int32) * CANVAS_SIZE + columns).ravel()
        height = height.ravel().astype(numpy.float32)
        seen = numpy.flatnonzero(height > self.height[index])
        seen = seen[numpy.argsort(height[seen], kind="stable")]  # The highest is written last
        self.height[index[seen]] = height[seen]
        self.color[index[seen]] = colors(seen, points_per_thing)

    def _Scatter(self, count, share):
        """Random places; the share says how many of them stay at every point."""
        x, y = self.random.random(count) * CANVAS_SIZE, self.random.random(count) * CANVAS_SIZE
        if share is not None:
            stays = self.random.random(count) < share[y.astype(int), x.astype(int)]
            x, y = x[stays], y[stays]
        return x, y

    def _Tint(self, colors, count, darkest, brightest):
        chosen = colors[self.random.integers(0, len(colors), count)]
        return chosen * self.random.uniform(darkest, brightest, (count, 1))

    def AddBlades(self, count, length, width, colors, lowest, highest, share=None):
        """Bent blades of grass that lie in all directions and rise from the ground. Lengths are in meters."""
        for start in range(0, count, 20000):  # In portions, because all of them would need gigabytes
            portion = min(20000, count - start)
            x, y = self._Scatter(portion, share)
            portion = len(x)
            if portion == 0:
                continue

            lengths = self.random.uniform(*length, portion) * PIXELS_PER_METER
            angle = self.random.random(portion) * 6.283
            bend = self.random.normal(0, 0.5, portion)
            widths = self.random.uniform(*width, portion) * PIXELS_PER_METER
            steps = int(lengths.max() * 1.1) + 2
            along = numpy.linspace(0, 1, steps, dtype=numpy.float32)[None, :, None]
            across = numpy.linspace(-0.5, 0.5, max(3, int(widths.max() * 1.4) + 1), dtype=numpy.float32)[None, None, :]

            direction = angle[:, None, None] + bend[:, None, None] * along
            side = across * widths[:, None, None] * (1 - along ** 2 * 0.85)  # Pointed at the end
            forward = along * lengths[:, None, None]
            blade_x = x[:, None, None] + numpy.cos(direction) * forward - numpy.sin(direction) * side
            blade_y = y[:, None, None] + numpy.sin(direction) * forward + numpy.cos(direction) * side
            top = self.random.uniform(lowest, highest, portion)[:, None, None]
            height = top * (0.35 + 0.65 * numpy.sin(along * 2.2)) - numpy.abs(across) * 0.05
            tint = self._Tint(colors, portion, 0.82, 1.2)
            self._Put(blade_x, blade_y, height, lambda seen, points, tint=tint: tint[seen // points])

    def _Around(self, radius):
        """The points of a square around a thing."""
        reach = int(radius.max()) + 2
        line = numpy.arange(-reach, reach + 1, dtype=numpy.float32)
        y, x = numpy.meshgrid(line, line, indexing="ij")
        return x.ravel()[None], y.ravel()[None]

    def AddRoundThings(self, count, radius, colors, lowest, highest, narrowest, share=None):
        """Leaves, crumbs and stones: round, but never exactly, and higher in the middle."""
        x, y = self._Scatter(count, share)
        count = len(x)
        radii = (radius[0] + (radius[1] - radius[0]) * self.random.random(count) ** 3) * PIXELS_PER_METER
        angle = self.random.random(count) * 6.283
        narrowness = self.random.uniform(narrowest, 1, count)
        around_x, around_y = self._Around(radii)
        cosine, sine = numpy.cos(angle)[:, None], numpy.sin(angle)[:, None]
        distance = (numpy.abs((around_x * cosine + around_y * sine) / radii[:, None]) ** 2.6
                    + numpy.abs((around_y * cosine - around_x * sine) / (radii * narrowness)[:, None]) ** 2.6)
        top = self.random.uniform(lowest, highest, count)[:, None] * (0.6 + 0.4 * (radii / radii.max())[:, None])
        bulge = 0.55 + 0.45 * numpy.sqrt(numpy.clip(1 - distance, 0, 1))
        tint = self._Tint(colors, count, 0.75, 1.2)
        self._Put(x[:, None] + around_x, y[:, None] + around_y, numpy.where(distance < 1, top * bulge, -1),
                  lambda seen, points: tint[seen // points])

    def AddFlowers(self, count, size, petal_color, middle_color, share):
        x, y = self._Scatter(count, share)
        count = len(x)
        radii = self.random.uniform(*size, count) * PIXELS_PER_METER * 0.5
        angle = self.random.random(count) * 6.283
        around_x, around_y = self._Around(radii)
        distance = numpy.hypot(around_x, around_y) / radii[:, None]
        edge = 0.72 + 0.28 * numpy.cos((numpy.arctan2(around_y, around_x) + angle[:, None]) * 6)  # Six petals
        is_middle = (distance < 0.36).ravel()
        tint = petal_color * self.random.uniform(0.9, 1.05, (count, 1))
        self._Put(x[:, None] + around_x, y[:, None] + around_y,
                  numpy.where(distance < edge, 0.99 - 0.06 * distance, -1),
                  lambda seen, points: numpy.where(is_middle[seen][:, None], middle_color, tint[seen // points]))

    def Save(self, folder, name, relief):
        """The larger the relief, the more the light shows the shape."""
        color, height = _Halve(numpy.clip(self.color, 0, 1)), _Halve(numpy.clip(self.height, 0, 1))
        _WritePNG(folder / f"{name}Color.png", numpy.concatenate([_ConvertToSRGB(color), height], 2))

        height = height[..., 0]
        slope_x = (numpy.roll(height, 1, 1) - numpy.roll(height, -1, 1)) * relief
        slope_z = (numpy.roll(height, 1, 0) - numpy.roll(height, -1, 0)) * relief
        length = numpy.sqrt(1 + slope_x ** 2 + slope_z ** 2)
        normals = numpy.stack([slope_x / length, slope_z / length, numpy.zeros_like(length)], 2) * 0.5 + 0.5
        _WritePNG(folder / f"{name}Normals.png", normals)


def _Halve(pixels):
    return pixels.reshape(MATERIAL_SIZE, 2, MATERIAL_SIZE, 2, -1).mean((1, 3))


def _ConvertToSRGB(color):
    return numpy.where(color < 0.0031308, color * 12.92, 1.055 * numpy.maximum(color, 1e-6) ** (1 / 2.4) - 0.055)


def _WritePNG(path, pixels):
    """Three or four channels from 0 to 1."""
    rows, columns, channels = pixels.shape
    content = (pixels * 255 + 0.5).astype(numpy.uint8)
    differences = content.copy()
    differences[:, 1:] -= content[:, :-1]  # The filter "Sub" of PNG: differences pack better than colors
    filters = numpy.ones((rows, 1), numpy.uint8)
    packed = zlib.compress(numpy.concatenate([filters, differences.reshape(rows, -1)], 1).tobytes(), 9)

    def Chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    header = struct.pack(">IIBBBBB", columns, rows, 8, {3: 2, 4: 6}[channels], 0, 0, 0)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + Chunk(b"IHDR", header) + Chunk(b"IDAT", packed) + Chunk(b"IEND", b""))
    print("Made", path.name)


def MakeMeadow(folder):
    """Grass in summer: clover and white flowers in some places, dry blades and yellow flowers in others."""
    canvas = Canvas(seed=4809)
    coarse, fine = canvas.Noise(0.5), canvas.Noise(0.03, 1.2)
    canvas.Fill(numpy.clip(0.10 + 0.10 * (0.5 * coarse + 0.5 * fine), 0.01, 0.5),
                MEADOW_SOIL * (1 + 0.10 * coarse + 0.10 * fine)[..., None])

    dryness = canvas.Noise(0.9)
    canvas.AddBlades(115000, (.06, .16), (.008, .016), SUMMER_GRASS, .30, .90)
    canvas.AddBlades(30000, (.08, .18), (.007, .012), DRY_GRASS, .45, .95, SmoothStep(.2, 1.6, dryness) * .8)
    canvas.AddRoundThings(26000, (.016, .030), FRESH_GRASS * .9, .55, .85, .8, SmoothStep(.3, 1.2, -dryness))
    canvas.AddFlowers(1500, (.045, .070), Colors(.80, .80, .74), Colors(.75, .42, .02), SmoothStep(.4, 1.5, -dryness))
    canvas.AddFlowers(700, (.040, .055), Colors(.80, .52, .02), Colors(.60, .25, .01), SmoothStep(.5, 1.5, dryness))
    canvas.Save(folder, "Meadow", relief=1.6)


def MakeDirt(folder):
    """Brown earth of a road with many small stones."""
    canvas = Canvas(seed=3395)
    coarse, fine = canvas.Noise(0.22), canvas.Noise(0.03, 1.2)
    canvas.Fill(numpy.clip(0.32 + 0.10 * coarse + 0.06 * fine, 0.01, 0.7),
                EARTH * (1 + 0.22 * coarse + 0.14 * fine)[..., None])
    canvas.AddRoundThings(26000, (.006, .022), CRUMBS, .40, .62, .6)
    canvas.AddRoundThings(5200, (.012, .055), STONES, .55, .95, .6)
    canvas.Save(folder, "Dirt", relief=3.0)


def MakeSand(folder):
    """Golden sand with ripples of the wind: long slopes on one side, short ones on the other."""
    canvas = Canvas(seed=3297)
    along = numpy.arange(CANVAS_SIZE, dtype=numpy.float32)[:, None] / CANVAS_SIZE
    phase = (along * 36 + canvas.Noise(1.3) * 0.55 + canvas.Noise(0.35) * 0.55 * 0.18) % 1
    ripples = numpy.where(phase < 0.68, phase / 0.68, (1 - phase) / 0.32)
    ripples = SmoothStep(0, 1, ripples) * SmoothStep(-1.8, 0.3, canvas.Noise(1.6))
    fine, coarse = canvas.Noise(0.012, 1.0), canvas.Noise(0.8)
    canvas.Fill(numpy.clip(0.3 + 0.30 * ripples + 0.025 * fine, 0, 1),
                SAND * (0.90 + 0.14 * ripples + 0.05 * fine + 0.04 * coarse)[..., None])
    canvas.Save(folder, "Sand", relief=5.0)


def MakeSpots(folder):
    random = numpy.random.default_rng(64)
    large = 0.5 + 0.17 * MakeNoise(random, SPOTS_SIZE, SPOTS_LENGTH, 11.0)
    small = 0.5 + 0.20 * MakeNoise(random, SPOTS_SIZE, SPOTS_LENGTH, 2.5)
    second = 0.5 + 0.20 * MakeNoise(random, SPOTS_SIZE, SPOTS_LENGTH, 3.5)
    dry = SmoothStep(.35, .75, large)
    dark = SmoothStep(.55, .85, 1 - large * .7 - small * .3)
    _WritePNG(folder / "GroundSpots.png", numpy.stack([dry, dark, numpy.clip(second, 0, 1)], 2))


if __name__ == "__main__":
    target = Path(sys.argv[1])
    target.mkdir(parents=True, exist_ok=True)
    MakeMeadow(target)
    MakeDirt(target)
    MakeSand(target)
    MakeSpots(target)
