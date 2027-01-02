# Roadmap

A living draft that answers two questions: *where are we now* and *what comes
next*. It is reviewed after every release.

## Principles

- **The graphics engine is the heart of the project.** Visual work comes first,
  game rules follow it.
- **Every version adds something to see.**
- **Only the next versions are fixed.** 0.1 to 0.6 are agreed in detail. The order of the later
  ones is agreed, too, but their branches are planned when they start.
- **Architecture grows with need.** No speculative systems, but refactoring is
  done as soon as a need appears.
- **Versions:** `0.1` … `0.12`, then `1.0`, see
  [GIT_CONVENTIONS.md](GIT_CONVENTIONS.md#7-versions-and-releases).

**Status legend:** ✅ done · 🔨 in progress · ⏳ planned · 💭 sketch

## Overview

| Version | Name          | Status | Content                                                        |
|---------|---------------|--------|----------------------------------------------------------------|
| 0.1     | Foundation    | ✅     | Window, Direct3D 12, developer console, the first 3D model     |
| 0.2     | First Drive   | ✅     | A tank to drive, its turret, gamepad, collisions with walls    |
| 0.3     | Light         | ✅     | HDR, physically based materials, shadows, post-processing; TAA, FSR and DLSS |
| 0.4     | Living World  | ✅     | The first complete landscape: ground, grass, trees, water; level editor; the first level |
| 0.5     | First Battle  | ✅     | Shooting, explosions, fire and smoke, destruction of objects, trying bloom; the first enemy; victory and defeat: level 1 can be played; all sounds of level 1; the editor gets a better look and becomes easier to understand |
| 0.6     | First Campaign | 🔨    | Levels 1 to 5, finished, one leads to the next: the missions are set in the editor, the best results are saved; the tutorial, vibration of the gamepad; the bonuses armor and shield, the reward for the crate of level 1; time of day, rain, wind, a storm; waves, extra tasks, new enemies, mud, mines, noise, turrets, the prisoner, the base; messages by radio |
| 0.7     | Desert        | 💭     | Levels 6 to 10; menus, pause, briefing on the loading screen, choice of the level, settings, the sounds of the new levels; the four tanks of the player with the drone and the rocket |
| 0.8     | Winter        | 💭     | Levels 11 to 15; the stars of every level are shown where it is chosen |
| 0.9     | Ruined City   | 💭     | Levels 16 to 20; skins of the tank                             |
| 0.10    | Fifth Place   | 💭     | Levels 21 to 25                                                |
| 0.11    | Finale        | 💭     | Levels 26 to 30, the end of the story; achievements            |
| 0.12    | Together      | 💭     | Co-op for two and perhaps other modes, beside the campaign     |
| 1.0     | Release       | 💭     | Languages, balance, optimization and polish; no new levels     |

**Five levels with every version.** From 0.6 on, each version brings one landscape and its five levels,
finished, with everything that they need: models, weather, enemies, tasks and bonuses. So the work is
spread evenly, and the campaign can be played from its beginning at any time. The last
version before the release has no new levels, so that nothing has to be balanced in a hurry.

**Grass (0.4).** Where a landscape has grass, it consists of real blades that
sway in the wind. Tanks press it down and leave a trail of flattened grass
behind them. From 0.6 on, the weather decides how strong the wind is. The blast of an
explosion bends it from 0.5 on, together with the shots.

**Help with aiming (0.5).** A stick gives only a direction, so hitting a
distant tank with it is harder than with the mouse. The help works only
with a gamepad, up to about 1.5 m beside the hull of an enemy, never through walls and without
aiming ahead of a moving tank. The player can turn it off in Gameplay.

## 0.1: Foundation ✅

**Goal:** a professional project skeleton and the first 3D model on the screen,
drawn with Direct3D 12.

| # | Branch                    | Status | Steps                                                                 |
|---|---------------------------|--------|-----------------------------------------------------------------------|
| 1 | `docs/project-foundation` | ✅     | Git conventions, code style and configuration files; design, art direction, roadmap and architecture; README and license |
| 2 | `build/cmake-vcpkg-setup` | ✅     | CMake, presets and vcpkg; unit tests; CI on GitHub Actions with a check of the formatting |
| 3 | `feat/core-and-window`    | ✅     | Logging; time and the main loop; the window and input                 |
| 4 | `feat/d3d12-device`       | ✅     | The device and the debug layer, a report of what the video card supports; the swap chain and frame synchronization; a cleared screen |
| 5 | `feat/first-mesh`         | ✅     | Shader compilation; buffers and the depth buffer; a cube seen by a camera |
| 6 | `feat/debug-overlay`      | ✅     | Dear ImGui; frame statistics; the developer console; the display settings: screen mode (windowed, borderless), resolution, V-Sync, FPS limit; the settings file |
| 7 | `feat/first-model`        | ✅     | The first tank model; loading glTF; the archive for players and release 0.1.0 |

**Done when:** the game opens a window and shows the tank model, the
developer console shows the frame time, the debug layer is silent, and CI builds and
tests every PR.

## 0.2: First Drive ✅

**Goal:** the first tank is fun to drive around a test floor.

| # | Branch                 | Status | Steps                                                                  |
|---|------------------------|--------|------------------------------------------------------------------------|
| 1 | `feat/test-ground`     | ✅     | The view and the size of a level, chosen on a page that can be driven on; the game tells the renderer what to draw; a test ground with obstacles; a camera that can follow and stops at the edge |
| 2 | `feat/tank-driving`    | ✅     | The hull drives and turns to the direction of the keys, and the camera follows; smooth movement at any frame rate; the window Player in the developer console with sliders, Save and Reset; turning wheels and moving tracks |
| 3 | `feat/log-console`     | ✅     | The log inside the game, opened with `~`: filters by level and module, opacity, height; no separate console window any more |
| 4 | `feat/turret-aiming`   | ✅     | The aim under the mouse, chosen on a page with variants, and a line from the barrel; the turret follows at its own speed; the pointer stays in the window; the settings Gameplay: shape, position, color and size of the aim, the line, keeping the pointer |
| 5 | `feat/gamepad-support` | ✅     | Gamepads, connected at any time; driving and aiming with the sticks; changing between the devices without a setting; Controls → Gamepad: dead zones and a live picture of the sticks |
| 6 | `feat/wall-collisions` | ✅     | Box2D; the tank stops at obstacles and slides along them; the tape at the edge of the level and its setting in Gameplay; the speed of the game, written down for comparison; release 0.2.0 |

**Done when:** the tank is driven with the keyboard and mouse or with a gamepad,
collides with walls without getting stuck, and moves the same at any frame rate.

## 0.3: Light ✅

**Goal:** the test ground looks like a sunny place and not like a drawing, and
the picture is smooth on every video card.

| # | Branch                       | Status | Steps                                                            |
|---|------------------------------|--------|------------------------------------------------------------------|
| 1 | `feat/hdr-rendering`         | ✅     | The pointer always stays in the window; the render graph; the scene in a texture of its own with HDR; tone mapping with three curves to compare; the aim and the developer console over it in the full size |
| 2 | `feat/sun-shadows`           | ✅     | Soft shadows of the sun, drawn anew in every frame, because trees sway and tanks drive; the window Lighting |
| 3 | `feat/scene-lighting`        | ✅     | The game describes the light instead of constants in the shader; light and reflections of the sky; ambient occlusion (GTAO); shadows of clouds; a window for the light in the developer console |
| 4 | `feat/temporal-antialiasing` | ✅     | How far every pixel has moved; TAA, switched in Display; cheaper shadows and ambient occlusion |
| 5 | `feat/post-processing`       | ✅     | Sharpening and vignette; tilt-shift was tried and rejected, color grading waited for 0.4 and bloom waits for 0.5 |
| 6 | `feat/fsr-upscaling`         | ✅     | A scene smaller than the screen; FSR with its presets in Display → Anti-Aliasing; Resolution is disabled in Borderless |
| 7 | `feat/dlss-upscaling`        | ✅     | The game measures itself with `--measure`, also the time of every pass; DLSS and DLAA with their presets, tried on a GeForce RTX 3060 |
| 8 | `perf/frame-time`            | ✅     | The time of every pass, shown in the game; the profiler Tracy for development builds, with the processor and the video card on one timeline; the test ground and a heavy scene with hundreds of things are measured; what is expensive is made faster, with numbers before and after |
| 9 | `perf/texture-compression`   | ✅     | Compressed textures; a thicker antenna that the anti-aliasing does not remove; the speed of the game, written down for comparison; release 0.3.0 |

The light and the effects were compared on a page with variants before the code.

**Done when:** the tank drives through soft shadows, the player can choose
between TAA, FSR and DLSS, and the interface stays sharp with all of them.

## 0.4: Living World ✅

**Goal:** the test ground gives way to a real place: a summer meadow that moves in the
wind and keeps the traces of the tank, made in the editor of the game.

| # | Branch                    | Status | Steps                                                               |
|---|---------------------------|--------|---------------------------------------------------------------------|
| 1 | `feat/ground`             | ✅     | Meadow, dirt and sand, chosen on a page with variants; a map that says what lies where, with natural edges between them |
| 2 | `feat/grass`              | ✅     | Blades that sway in the wind; tanks press them down and leave tracks, also on dirt and sand, until the end of the level; the menu Graphics in the developer console, where the grass can be turned off |
| 3 | `feat/driving-effects`   | ✅     | Dust behind the tracks; clods of earth and shreds of grass; smoke of the exhaust; the hull sways when the tank starts and brakes |
| 4 | `feat/trees-and-bushes`   | ✅     | Two big trees that stop a tank and two small ones that it fells; three kinds of bushes that it crushes; all of them sway in the wind; crowns become half transparent above a tank; blows against trees are felt by the camera |
| 5 | `feat/props`              | ✅     | Rocks that stop a tank; fences that it breaks into boards; what [level 1](LEVELS.md#level-1-tanker-initiation-) needs besides: piles of logs, stumps, sandbags and a large tent stop a tank; crates fall apart, barrels roll away or are crushed, hay and small tents are pressed flat, a signpost and a cold campfire are knocked over |
| 6 | `feat/water`              | ✅     | A brook that a tank can cross and a deep, dark river that stops it; a wooden bridge; a tank stands lower in water and leans on banks and ramps; splashes, foam that the current carries away, dripping water and wet tracks. A lake waits for a level that needs it |
| 7 | `feat/level-files`        | ✅     | Levels are read from text files; a border of any shape with tape along it; groves that grow out of one line; choosing and reloading levels in the developer console; a program that checks levels and a picture of a whole level from above |
| 8 | `feat/level-editor`       | ✅     | The editor inside the game: things, fences, enemies and groves are placed from a catalog with pictures, moved, turned, copied and deleted, all with undo; F5 drives through the level at once; the border, the starts, the light and a check with a way to every problem; saving, and copies of changes that were not saved |
| 9 | `feat/editor-brushes`     | ✅     | Roads, brooks and rivers are drawn point by point and changed later; fords and bridges with one click, which go along with their stream; a brush for meadow, earth and sand that is seen at once, kept as a picture beside the level |
| 10 | `feat/first-levels`       | ✅     | More things for level 1 and models for the Scout and the Grunt; level 1 complete, the game starts with it; a draft of level 3 by day, with plain blocks for the buildings; color grading was tried and is not needed for the summer |
| 11 | `perf/deep-optimization` | ✅     | The whole frame is measured pass by pass; techniques that the renderer does not use yet are tried one by one, and those that make the game faster without making it uglier stay; the speed, written down for comparison; release 0.4.0 |

Models are made for the level that is built next and not in advance: lamp posts wait for a
level that needs them. The bridge for the rivers of level 3 is ready.

The landscape is flat. Shots, explosions and fire follow in 0.5; until then only tanks
destroy things. The speed is measured once in every branch, before and after. There is no
limit for the time of a frame: the game has to be beautiful and waste nothing, but the slow
card of the development machine does not decide what it may show. The pictures become richer
with every branch, so the last one is only for speed: as many FPS as possible with the same
picture.

**Done when:** level 1 can be driven through from edge to edge, both levels were made in
the editor.

## 0.5: First Battle ✅

**Goal:** level 1 can be played from its start to victory or defeat.

| # | Branch                | Status | Steps                                                               |
|---|-----------------------|--------|---------------------------------------------------------------------|
| 1 | `feat/shots`          | ✅     | The look of a shot, chosen on a page with variants; firing and the flight of the shell; the flash with its light, smoke, recoil; a blast that bends grass, bushes and trees; waves on brooks, rivers and fords, from shells and from tanks that drive through; hits on everything that stays whole and on everything that breaks; bales of hay that roll; barriers that only shells can break; trying bloom |
| 2 | `perf/forest`         | ✅     | The camp of level 1 has half the FPS of its start because of the firs: crowns without triangles that nobody sees, simple crowns for the shadows; a faster model of DLSS |
| 3 | `feat/camera-zoom`    | ✅     | The player looks closer with the mouse wheel or the right stick |
| 4 | `feat/enemy-driving`  | ✅     | The Scout is a tank with numbers of its own; a map of where tanks can drive, and the search for a way; the Scout stands still, patrols or drives to a goal; its order and the visible route are set in the editor; tanks let each other pass, cross a bridge one by one and never get stuck |
| 5 | `feat/aim-distance`   | ✅     | A shell explodes where the player aims, with the mouse; with a stick the aim is always as far away as possible |
| 6 | `feat/scout`          | ✅     | The enemies see far to the front, hear engines and shots; all distances can be set and seen in the editor, for a level, too; the Scout fires, chases, drives around its friends, looks after a noise, searches and returns; damage at the place of the hit and the end of a tank; wrecks that tanks push away; help with aiming for the gamepad |
| 7 | `feat/hud`            | ✅     | Damage to the player and the armor on the screen, chosen on a page with variants; a hit pushes the camera, darkens the edges and splits the colors for a moment; the task on the screen; the window at the end of a level with a button to start again |
| 8 | `feat/level-1`        | ✅     | Level 1 is 300 m long: a field of wheat, a sawmill that can be destroyed, barriers, a dense forest with a hidden path and a way around, a larger camp; firing from behind cover; the hull turns to its way; the camera looks where the player aims; light at the places to reach; the crate with supplies can be taken; with a gamepad the stick turns the turret, and the help with aiming is stronger |
| 9 | `feat/audio`          | ✅     | The system for sounds: from which side and how far away, categories; the window **Audio** with the volume of every sound; all sounds of level 1 and its music |
| 10| `feat/editor-look`    | ✅     | The developer console is tidied up: clear names, no options that nobody needs; it and the editor get a better look; the editor becomes easier to understand, with panels that have fixed places |
| 11| `perf/battle`         | ✅     | The speed in a battle of 18 tanks, which the game measures by itself; fire and smoke in half the size, faster light of fires, less work for the processor; DLSS tried on a GeForce RTX; the editor opens from the developer console in the releases, too; release 0.5.0 |

**Decided:**

- **Bonuses wait for their levels in 0.6**: armor for level 2, the shield for level 5. The crate with supplies
  of level 1 can be found already, but its reward belongs to level 2 and waits, too.
- Barrels and other things explode when a level needs it.
- **An enemy that was hit has a small bar of its armor**, one cell for every shell that it needs; the player can switch
  these bars off. The tank itself shows its damage, too. The Scout has one stage (dents, soot, smoke, the
  spare wheel is gone) and dies from the second hit. The Grunt has three stages. The tank of the player
  shows its damage, too, and has a bar of its armor in the corner of the screen.
- **Every enemy guards its own area**, so nobody can collect all tanks of a level behind them. It chases the player up to
  30 m from its post, which is the place where it stood or its route. At the edge it stops, but fires as long as it sees the player;
  later it drives back. It calls nobody for help. The distance is set for every tank in the editor and may be unlimited, for example
  for waves.
- **A shell that hits nothing** explodes where the player aims, 4 to 25 m from the tank: in the grass, on the ground or in the
  water. The range is the same for the mouse and the gamepad.
- **A tank sees** far to the front and only a little to the rear, and hears shots from all sides. So a way around an enemy is
  worth it.
- **Level 1 becomes longer**, 280 to 300 m, so that it takes one to two minutes: a meadow to practice, a mown field of wheat
  with one enemy, the brook, a sawmill with two enemies and the first barriers, a dense forest with a hidden path to the crate
  and a way around behind the camp, and a larger camp with three enemies, one of them on patrol.
- The rate of fire and the speed and the range of the shell can be changed in the window **Units**.
- **The look of a shot**: a shell with a tracer, a tongue of flame with two jets to the sides, a light haze, an explosion that throws up
  earth.
- **What flies away belongs to the material** and not to the single thing: earth, sand, wood, angular chips of stone, glowing
  splinters of steel and flakes of paint. Water splashes up, and its surface makes waves and becomes calm again.
- **Barriers**, at first logs and sandbags, stop a tank. They catch shells and fall apart after the second hit,
  then the way is free. Who is close behind one fires over it.
- **A bale of hay rolls** when a tank hits it, loses straw and comes to rest. A shell tears it apart.

**Starting values, to be tried in the game:**

- The player reloads for 1 s and fires as long as the button is held; the aim shows the reloading. The Scout
  fires every 3 s.
- The shell can be seen in flight and has about 40 m/s.
- Big trees, rocks and the large tent stop a shell. Small trees fall. It flies through bushes,
  which lose leaves.
- Enemies do not hurt each other: a shell ends at them.
- Wrecks and burnt spots stay until the end of the level and block nobody.
- Sounds are generated with Adobe Firefly and chosen by ear, see [ASSETS.md](ASSETS.md). Others must have the license CC0, for
  music also CC BY.

**Done when:** level 1 can be won and lost.

## 0.6: First Campaign 🔨

**Goal:** levels 1 to 5 are finished, in play and in looks, and are played one after another.

| # | Branch          | Status | Steps                                                                     |
|---|-----------------|--------|---------------------------------------------------------------------------|
| 1 | `feat/campaign` | 🔨     | The missions of a level are set in the editor, and their places are moved on the map; the best result of every level is saved; *Continue* leads to the next level, after the last one to a sheet "To be continued" |
| 2 | `feat/tutorial` | ⏳     | A book that stops the game and explains it, with moving pictures; markers on the road that open further pages |
| 3 | `feat/level-2`  | ⏳     | Time of day; clouds, wind and the first falling leaves; waves, the bonus armor, the reward for the crate of level 1, mud, the communication station, the Boomer |
| 4 | `feat/level-3`  | ⏳     | The models of the base; many lights at the same time; light rain and a stronger wind, clean edges of FSR behind fire and rain; the prisoner, the alarm, the hangars, the fuel tanks |
| 5 | `feat/level-4`  | ⏳     | Night with heavy rain, how much is seen is chosen on a page with variants; noise, driving quietly, wheat that hides a tank, mines, the Grunt, the time limit |
| 6 | `feat/level-5`  | ⏳     | A storm with lightning; turrets, a base to defend, the bonus shield, all three kinds of enemies together |
| 7 | `feat/gamepad-vibration` | ⏳ | Vibration of the gamepad, once all five levels show what it suits |
| 8 | `perf/campaign` | ⏳     | The speed of all five levels, written down for comparison; release 0.6.0 |

**Decided:**

- **The weather grows worse from level to level**, see [LEVELS.md](LEVELS.md#15-summer-). It does not change within a level for
  now. Every level brings the weather that it needs in its own branch.
- **New kinds of missions** are built together with the level that needs them.
- **The tutorial does not change the map of level 1.** The game stops and darkens, and a book with a thickness that can be seen opens,
  held by rings that throw shadows on the paper. Its pictures move and look like the game. There are no page numbers.
  Three pages come at the start: driving, the turret, firing. The others wait on the road, each at a small book above a ring
  that lies on the ground: the first enemy, cover at the sawmill, and what can be crushed or destroyed at the log barrier.
- **The book shows the device that is used.** With a gamepad it draws one, and the part that does what the text
  describes moves or is pressed.
- **Until there is a menu**, the game starts with the first level that is not won yet, or with the last one if all are won.
  Any other level is chosen in the developer console.
- **The best result of a level** keeps the best time and every star that was ever won. It decides what the next level gives, also if
  the last try was worse. Driving from the editor and measurements are not saved.
- The buttons of the report are clicked with the mouse until the menus of 0.7.

**Done when:** the five levels can be played from the first to the last without the developer console.
