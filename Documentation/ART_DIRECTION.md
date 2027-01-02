# Art Direction

> **Draft.** A starting point that changes when the game needs it. Every model,
> texture and effect still follows the rules below, so that everything looks
> like one game.

## Style: detailed miniatures in bright colors

The world looks like a carefully made miniature: tanks and landscapes with
**realistic shapes and many details**, painted in **saturated colors** and lit
by realistic light.

![A blue and a red tank among trees, rocks, crates and barrels, seen from above](Images/StyleReference.png)

*A sketch made in Blender to choose the style, not a picture of the game. The
models of the game are more elaborate; how saturated the colors are is tuned in
the game itself.*

| Yes | No |
|-----|----|
| Believable proportions and construction: track links, wheels, hatches, grilles, tools | Rounded, inflated toy shapes |
| Edges with a small bevel that catches the light | Razor-sharp edges of raw boxes |
| Metal, paint, wood and rubber with believable roughness, light wear and dirt | Flat colors without a material |
| Saturated colors | Grey-brown military realism |
| Soft shadows, light from the sky, warm sun | Black outlines, cel shading |

## What the camera means for the art

The camera looks from above, never turns and is far from every object. So:

- **The silhouette from above comes first.** A tank is recognized by the shape
  of its hull and turret before anything else.
- **Tops matter most**: roofs, turrets, tree crowns. Undersides are not modeled.
- **Detail stops at what can be seen** at 1920 × 1080 from the game camera. The
  main menu may show a tank closer.
- **Nature is simpler than machines.** Grass is made of a few thick round blades: thin ones shimmer
  whenever the camera moves. Its shapes may be those of a cartoon, its colors are calm and natural.
- **Nothing hides a tank.** Tall objects are kept low or stand where nobody
  drives behind them. The crown of a big tree becomes half transparent while a tank is
  under it; its shadow stays. Small trees and bushes do not: they fall or are crushed.

## Color

- **Gameplay reads first.** Players, enemies, shells and bonuses are more
  saturated than the ground and the objects around them.
- The two players and the enemies have their own colors, which stay different
  at night, in fog and for color-blind players. Shape helps as well as color.
- Every landscape has its own palette, made when the landscape is built.
- Color grading finishes the mood of a level: the heat of the desert, the cold of
  winter, an abandoned city. The summer needs none: on the finished level 1 three kinds were compared with the
  picture as it is. Two of them changed almost nothing, because the warm light of the sun does the same already, and a calmer
  green made the meadow look faded. It comes with the first landscape that needs it.
- Bright light is turned into the colors of the screen with the curve *ACES*. *Khronos
  PBR Neutral* and *AgX* were compared with it in the finished light: with Neutral grass
  is darker and turns olive, with AgX everything looks faded.
- Textures contain no painted light or shadow.

## Light

- One main light: the sun or the moon. Its height and color tell the time of
  day.
- Night levels are lit by lamps, headlights, fire and shots. They must stay
  readable.
- A sunny day: the sun at 45°, a little warm, with weak shadows of clouds. The shadows are
  long enough to show the shape of things from above.
- The sun stands still during a level, and every level has its own direction.
- Shadows have soft edges, and corners are darker (ambient occlusion).
- Large soft shadows of clouds move over the ground. Every level sets how strong
  they are, because the weather is different.
- The corners of the picture are darker (vignette, can be switched off), and small details are
  sharpened a little.
- When the player is hit, the edges become darker and their colors drift apart for a moment.
- The whole picture is sharp. A blur at the top and the bottom (tilt-shift) was tried
  and rejected: at the border of a level the words on the tape became unreadable.
- Only fire has a haze of light around it (bloom): flashes, explosions, sparks and the
  traces of shells. It is weak and narrow. The rest of the picture is colorful enough and
  must never look overexposed, so flowers, sand and the sun on the water do not glow.

## Making models

- Models are made by Blender scripts in `Tools/Blender/` and exported to glTF
  (`.glb`), so every model can be changed and exported again.
- **Preview first:** a new model goes into the game only after it is approved.
  `Tools/ModelPreview/Generate.ps1` makes a page where it can be turned, driven
  and seen from the camera of the game.
- Paint, wear and dirt are made by nodes in Blender and **baked** into three
  textures for the whole model (`Tools/Blender/SurfaceBaker.py`):

  | Texture | Red, green, blue                                | Alpha           |
  |---------|-------------------------------------------------|-----------------|
  | Color   | Everything that is not paint: metal, mud, cloth | Amount of paint |
  | Surface | Occlusion, roughness, metalness                 | Not used        |
  | Normal  | Joints, welds, bolts, chips, cast metal, cloth  | Not used        |

  Their sides are powers of two, because the build compresses them in blocks of 4 × 4
  pixels.

  The color of a tank is `RGB + alpha × color of the player`, so one model
  serves every player.
- **Tanks are as vivid as the landscape.** The first paint had the colors of real metal and mud and looked
  dull on the meadow. Now the colors of the players are bright, metal, mud and canvas are more saturated and
  lighter than real ones, the paint has a slight gloss, and plates that look up are lighter than the sides.
- **Tanks look as if they are in service:** neither new nor wrecks. Wear has clear borders, because soft spots looked like
  clouds on the paint: chips down to the metal along edges, a few thin scratches, polished paint around hatches, mud on wheels
  and tracks. Joints of plates, weld seams and rows of bolts are in the textures; each tank lists its own with `AddDetail`.
  Turrets that are cast are a little uneven, plates are smooth: tiny bumps glitter on glossy paint.
- The ground is made by `Tools/Textures/MakeGroundTextures.py`, blade by blade, from random numbers. Its
  materials were chosen on a page with variants: a summer meadow with clover, dry blades and small
  flowers, dark earth with stones, and golden sand with ripples of the wind.
- Trees and bushes are made by `Tools/Plants/MakePlants.py`, leaf by leaf, from random numbers. Leaves are few and
  large, because small ones shimmer, and lie like tiles on lumps of nearly the same color: dark gaps between
  them make a tree look bald. In the wind crowns swing and leaves tremble, thick trunks do not move. A summer meadow has only shades of green; the plants differ by the shade
  and by their shape from above:

  | Kind        | Plants                                                                          |
  |-------------|---------------------------------------------------------------------------------|
  | Big trees   | Oak: wide, deep green. Pine: flat clouds of needles, dark green                 |
  | Small trees | Birch: three light tops on white trunks. Spruce: a dark pointed cone            |
  | Bushes      | Hazel: large round leaves. Dog rose: a few pale flowers. Juniper: grey-green tips. Elder: tall, with flat cream flowers. Heather: a low cushion, every third tip is pink |

  Their colors are in a small texture, the palette. `Trunk` and `Crown` are separate nodes; bushes have only
  a crown.
- Rocks, fences, the things of level 1 (logs, stumps, sandbags, tents, crates, barrels, hay, a signpost, a
  campfire, a hay cart, reeds, a fallen trunk, mushrooms, boxes with shells, a table with a radio, a camouflage net, a
  lookout, a supply crate with its parachute, and for its sawmill a shed, a bench with a saw and its engine,
  a stack of planks and a cart with logs) and the wooden bridge are made by `Tools/Props/MakeProps.py` in the same way, with a
  palette. On the summer meadow there are grey boulders with a cap of moss, fences of wooden rails for pastures and white pickets for gardens. A fence is
  put together from sections of 2 m, and its lowest rail is above the grass, or nobody would see it.
  Rocks have textures of their own instead of the palette (`RockSurface.py`): chipped stone with few cracks, and thick moss
  with a clear edge. With one color for every corner of a triangle they looked blurred.
  Every board and the post are nodes of their own, because they fly apart; rails are already broken in the middle, with
  fresh light wood inside.
- Water is turquoise and calm as in a cartoon, with white strips and foam. Shallow water is light, deep water is dark
  blue, so a player sees at once where a tank can drive. White rings around stones look wrong: foam runs up their
  front and drifts away in torn pieces.
- Tanks are made in Blender by `Tools/Blender/MakePlayerTank.py` and `MakeEnemyTanks.py` from shared parts
  (`TankParts.py`). The enemies differ by the turret from above: the **Scout** is as large as the player's tank, with
  a turret like half a ball and a spare wheel on its back; the **Grunt** is a little larger, with a square turret and
  drums at the back. The player's tank has a white star, enemies have a white arrow.
- Moving parts are separate named nodes: `Hull`, `Turret`, `Barrel`,
  `WheelLeft1`, `LinkLeft1` and so on. The numbers of the links follow the way
  they move when the tank drives forward.
- What stands out against the ground, such as an antenna, is at least 3 cm thick:
  that is a pixel for the camera of the game at 1920 × 1080. Thinner things flicker
  or disappear.
- Scale is in meters. The origin is on the ground in the middle of the model;
  the origin of a turret is on its axis of rotation.
- The front faces −Z in the game.
- Third-party assets are allowed only under a license that permits selling the
  game. Each is listed with its author, source and license in `ASSETS.md`,
  created with the first asset.
