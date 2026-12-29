# Levels

> **Draft.** Notes for the future: where the levels take place and what weather
> they have. The levels are built from version 0.4 on. What they are for is in
> [DESIGN.md](DESIGN.md#levels).

30 levels in blocks of five. Every block is a different place, and the
change from one block to the next is sharp.

**Status:** ✅ chosen · 💡 an idea, not decided

## Overview

| Levels | Place                          | Season | Status |
|--------|--------------------------------|--------|--------|
| 1–5    | Meadows, rivers, wheat, swamp  | Summer | ✅     |
| 6–10   | Desert                         | Summer | ✅     |
| 11–15  | Snow                           | Winter | ✅     |
| 16–20  | Ruined city                    | —      | ✅     |
| 21–30  | Two more places                |        | 💡     |

## 1–5: Summer ✅

| # | Place                                              | Time and weather     | Task                         |
|---|----------------------------------------------------|----------------------|------------------------------|
| 1 | Meadows that lead into a forest                    | Sunny day            | Destroy the scouts           |
| 2 | A small camp of our own with obstacles             | Afternoon            | Survive three waves          |
| 3 | The enemy's base on an island between rivers       | Evening              | Free the prisoner and escape |
| 4 | Fields of wheat                                    | Deep rainy night     | Reach our base in time       |
| 5 | Our central base in a swamp                        | Cloudy day           | Defend the base              |

- The same grass grows on all five; light and weather make the difference.
- **Level 1** has a narrow, shallow brook that a tank can cross everywhere; its plan is
  [below](#level-1-the-scouts-).
- **Level 3** has deep rivers and two bridges. Version 0.4 makes a draft of it by day, the
  evening follows in 0.6.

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

### Level 2: the answer ✅

One of the scouts has told the enemy about the attack, and reinforcements come. The player starts at once in
a small camp of our own.

- **Three waves** of 3, 4 and 5 tanks. The player sees how many enemies are on the map, the number of the wave
  and the time until the next one.
- **New:** the bonus armor. Two of them lie on the left and on the right of the player.

### Level 3: the prisoner ✅

Our command has found out from where the reinforcements came: a base on an island, with only two bridges. A
prisoner is held there.

- The player drives into the base and stops at a marked place. The prisoner, a small figure, runs out and gets
  into the tank. Then the player has to leave the base.
- The level begins at the upper left and ends at the lower right. As soon as the prisoner is in the tank, many
  enemies appear at the upper right, drive to the base and search for the player.
- **New:** a second kind of tank, and tanks on patrol.

### Level 4: the way home ✅

The prisoner is wounded, so there is little time to bring them to our base on a long way.

- A timer runs, and the player has to reach a certain place. Enemies may be destroyed or avoided; there are too many
  to simply race past them.
- Hidden ways lead around some of the fights, for players who look around.
- **New:** wheat hides a tank from its enemies. Mines.

### Level 5: the siege ✅

The prisoner knows that a large attack on our base is coming.

- **Five waves:** at first from one side, then from another, at the end from all sides. The swamp slows the
  enemies down.
- The enemies try to destroy the turrets and the base. If the base falls, the level is lost.
- **New:** a building to defend; turrets, here on our side; the bonus shield.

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

## 21–30: ideas 💡

Two of these places will be chosen. The base of the enemy suits the finale.

| Levels | Place                     | Why it is different                                               |
|--------|---------------------------|-------------------------------------------------------------------|
| –      | Autumn forest             | Red and yellow trees, falling leaves, fog, a thunderstorm at night |
| –      | Sea coast and a port      | Beach, cranes, containers and ships; ends with a storm            |
| –      | Mountains and a quarry    | Bare rock, tunnels and mines; rockfalls, dry thunderstorm         |
| 26–30  | The enemy's military base | Concrete, hangars, searchlights and alarms; the finale of the game |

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
