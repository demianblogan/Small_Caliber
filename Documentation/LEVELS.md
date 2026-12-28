# Levels

> **Draft.** Notes for the future: where the levels take place and what weather
> they have. The levels are built from version 0.4 on. What they are for is in
> [DESIGN.md](DESIGN.md#levels).

About 40 levels in blocks of five. Every block is a different place, and the
change from one block to the next is sharp.

**Status:** ✅ chosen · 💡 an idea, not decided

## Overview

| Levels | Place                          | Season | Status |
|--------|--------------------------------|--------|--------|
| 1–5    | Fields, village, river, swamp  | Summer | ✅     |
| 6–10   | Desert                         | Summer | ✅     |
| 11–15  | Snow                           | Winter | ✅     |
| 16–20  | Ruined city                    | —      | ✅     |
| 21–40  | Four more places               |        | 💡     |

## 1–5: Summer ✅

| # | Place                                     | Time and weather                       |
|---|-------------------------------------------|----------------------------------------|
| 1 | Meadows that lead into a forest           | Sunny day                              |
| 2 | A village among meadows and forests       | Pleasant evening                       |
| 3 | A river bank with meadows                 | Beautiful night                        |
| 4 | Wheat fields around a windmill            | Foggy morning, dew on the ground       |
| 5 | Swamp                                     | Cloudy day                             |

- The same grass grows on all five; light and weather make the difference.
- **Level 1** has a narrow, shallow brook that a tank can cross everywhere; its plan is
  [below](#level-1-the-scouts-).
- **Level 3** has a deep river with a bridge. Version 0.4 makes a draft of it by day, the
  night follows in 0.5.
- None of them has rain.

### Level 1: the scouts ✅

**Story.** The player is a recruit of a tank division, and this is the first battle. The
general has a task: enemy scouts hide somewhere in the forest, find and destroy all of
them.

**Enemies.** Five Grunts, the most ordinary tank of [ENEMIES.md](ENEMIES.md). Here they do
not wander: each one stands still until it notices the player and then hunts as usual. The
level is won when all five are destroyed.

**Map.** 70 × 150 m, about 1.5 × 5 screens. The player starts at the bottom and moves up;
the higher, the denser the forest. From the bottom to the top:

| Part         | What is there                                                      | Enemies        |
|--------------|--------------------------------------------------------------------|----------------|
| Start        | A dirt road through a meadow, single oaks and birches              | None           |
| Pasture      | On the right: a rail fence and hay bales, all of it can be crushed | 1              |
| Brook        | From the left to the right edge, the road leads through it         | None           |
| Boulders     | On the left: rocks between birches, cover for both sides; a signpost at the fork of the road | 1 |
| Clearing     | On the right: stumps, and piles of logs that stop shells           | 1              |
| Dense forest | Pines and spruces; the road leads straight to the camp, a side path on the left leads to its flank | None |
| Camp         | Sandbags, tents, crates, barrels and a campfire                    | 2              |

The first three enemies stand so far apart that the player can fight each of them alone. The
sight of 18 m is a starting value.

## 6–10: Desert

The place is chosen, and so are an incredibly hot day and a dust storm. How they
are spread over the levels is an idea.

| #  | Place                                    | Time and weather                                  | Status |
|----|------------------------------------------|---------------------------------------------------|--------|
| 6  | Dunes with a road and dry bushes         | Clear morning, long shadows                       | 💡     |
| 7  | Open sand with the skeletons of old cars | Incredibly hot day, the air shimmers              | 💡     |
| 8  | An oasis with palms and water            | Red sunset                                        | 💡     |
| 9  | Ancient ruins, half under the sand       | Cold night with a bright moon and stars           | 💡     |
| 10 | A canyon with an abandoned oil field     | Dust storm: little is seen, lamps glow through it | 💡     |

## 11–15: Snow

The place is chosen, and so are snowfall, a snowstorm and a blizzard. How they
are spread over the levels is an idea.

| #  | Place                              | Time and weather                                    | Status |
|----|------------------------------------|-----------------------------------------------------|--------|
| 11 | A snowy forest with a log cabin    | Sunny frosty day, the snow sparkles                 | 💡     |
| 12 | A village with lights in the windows | Evening, quiet large snowflakes                   | 💡     |
| 13 | A frozen lake                      | Night with northern lights, tanks slide on the ice  | 💡     |
| 14 | A mountain pass                    | Snowstorm, the wind drives the snow sideways        | 💡     |
| 15 | A polar station                    | Blizzard: almost nothing is seen beyond the lamps   | 💡     |

## 16–20: Ruined city

The place is chosen, and so are falling ash, heavy smoke and burning buildings.
How they are spread over the levels is an idea.

| #  | Place                                | Time and weather                                  | Status |
|----|--------------------------------------|---------------------------------------------------|--------|
| 16 | The outskirts: garages and small houses | Gray morning, smoke far away                   | 💡     |
| 17 | A street with crushed cars           | Rain, reflections in the puddles                  | 💡     |
| 18 | A railway station with broken trains | Evening, falling ash                              | 💡     |
| 19 | Burning blocks                       | Night lit by the fires, sparks in the air         | 💡     |
| 20 | The central square                   | Heavy smoke and ash, the sun is a red disk        | 💡     |

## 21–40: ideas 💡

| Levels | Place                     | Why it is different                                               |
|--------|---------------------------|-------------------------------------------------------------------|
| 21–25  | Autumn forest             | Red and yellow trees, falling leaves, fog, a thunderstorm at night |
| 26–30  | Sea coast and a port      | Beach, cranes, containers and ships; ends with a storm            |
| 31–35  | Mountains and a quarry    | Bare rock, tunnels and mines; rockfalls, dry thunderstorm         |
| 36–40  | The enemy's military base | Concrete, hangars, searchlights and alarms; the finale of the game |

Also possible: spring with floods and mud, a jungle with downpours, a volcano
with lava, an industrial zone.

## Weather in play

Weather is also felt, not only seen. Ideas to try, none is decided:

- **Fog, blizzard, dust storm, smoke:** enemies and the player see less far.
- **Ice:** tanks slide. **Mud, deep snow, swamp:** tanks are slower.
- **Before a storm:** shadows of clouds at full strength, as if rain or a storm were
  coming.
- **Night:** headlights show the tank to its enemies.
- **Strong wind:** carries smoke and fire to one side.
- **Rain:** puts fires out.
