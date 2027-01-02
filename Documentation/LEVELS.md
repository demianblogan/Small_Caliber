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

| # | Place                                              | Time and weather     | Task                         | Extra task |
|---|----------------------------------------------------|----------------------|------------------------------|------------|
| 1 | Meadows that lead into a forest                    | Noon, clear, calm    | Destroy the scouts           | Find the crate with supplies |
| 2 | A small camp of our own with obstacles             | Towards evening, the sun begins to sink; more clouds and wind, the first leaves fall | Survive the waves            | Destroy the communication station |
| 3 | The enemy's base on an island between rivers       | Evening, cloudy; light rain, a stronger wind | Free the prisoner and escape | Destroy the four fuel tanks |
| 4 | Fields of wheat                                    | Deep night; heavy rain, an even stronger wind, many leaves, thunder comes nearer | Reach our base in time       | Stay unnoticed |
| 5 | Our central base in a swamp                        | Early morning; a downpour and a storm with lightning, no fog | Defend the base              | Keep three turrets alive |

- The same grass grows on all five; light and weather make the difference. **The weather grows worse from level to level**, but does
  not change within a level for now.
- **The extra task** gives the third star, and it makes the **next level** easier, see
  [DESIGN.md](DESIGN.md#missions).
- **The maps below are plans** and not exact: the levels are made in the editor and change while they are
  tried. All numbers are starting values.
- **Mud** slows a tank down by about 40 % and lets it sink in a little, and deep tracks stay behind. It appears first in
  level 2, where the player sees on one way what it does. It is built in version 0.6.

### Level 1: Tanker Initiation ✅

<img src="Images/Levels/Level1.svg" width="330" alt="Map of level 1: a road from the start at the bottom past a field of wheat, over a brook and through a sawmill and a forest to the camp">

**Story.** The player is a recruit of a tank division, and this is the first real battle. The
general has a task: enemy scouts hide somewhere in the forest, find and destroy all of
them.

**Enemies.** Six Scouts, the weakest tank of [ENEMIES.md](ENEMIES.md). One patrols the camp, two hold their places behind
sandbags, and the others stand still until they notice the player. On the map every one has the sector that it sees.

**Missions.** Destroy all Scouts, and then reach the camp: a circle of green light shows the place once the mission is the next
one. The star for speed needs 90 s, which is a careful drive without mistakes. This is meant to be the easiest level.

**Map.** 80 × 300 m, one to two minutes. The player starts at the bottom and moves up;
the higher, the denser the forest. From the bottom to the top:

| Part         | What is there                                                      | Enemies        |
|--------------|--------------------------------------------------------------------|----------------|
| Start        | A dirt road through a meadow, a place to practice                  | None           |
| Field        | On the right: mown wheat with bales of hay and a cart, behind a rail fence that tanks break; on the left a wood | 1 |
| Brook        | From the left to the right edge, the road leads through it         | None           |
| Sawmill      | On the left the shed, the saw and stacks of planks; on the right piles of logs: cover for both sides | 2 |
| Barrier      | Logs across the road between rocks and trunks: shells open the way | None           |
| Dense forest | The road leads straight to the camp. On the left a narrow, longer way goes around the camp and enters it from behind | None |
| Camp         | Sandbags across the road, tents, crates, barrels, a lookout and a campfire | 3      |

The first three enemies stand so far apart that the player can fight each of them alone.

**Extra task.** A crate with supplies is hidden in the forest. A path that is hard to see begins behind the logs on the right
side of the sawmill. Who comes near sees the crate outlined in yellow, and who drives up to it takes it into the tank. From
version 0.6 on this gives two bonuses *armor* in level 2 instead of one.

**More things for variety:** a cart with hay for the pasture; reeds at the brook; a fallen trunk with moss and
mushrooms in the forest; boxes with shells, a table with a radio, a camouflage net and a wooden lookout for the camp.
The crate with supplies lies beside its orange and white parachute.

**The sawmill:** a shed with a roof of boards; in front of it a bench with a big saw, its red engine and a heap of sawdust;
a stack of planks, which is cover until the second shell hits it; a cart with logs, which falls apart at the first one.

### Level 2: the answer ✅

<img src="Images/Levels/Level2.svg" width="560" alt="Map of level 2: our camp at the bottom and three ways up, the middle one through mud and brooks">

One of the scouts has told the enemy about the attack, and reinforcements come. The player starts at once in
a small camp of our own.

**Map.** Like a pyramid that stands on its top: 50 m wide at the bottom, where our camp is, 110 m at the top, 95 m
high. So the ways spread out from the camp by themselves: a road to the upper left, a road to the upper right, and
between them a way that crosses several small brooks and **mud**. There the player sees the enemies wade
through it and can try it, too.

| Wave | Tanks    | From where                             |
|------|----------|----------------------------------------|
| 1    | 3 Scouts | Upper left                             |
| 2    | 4 Scouts | Upper right                            |
| 3    | 5 Scouts | Above, through the mud and the brooks  |
| 4    | 6 Scouts | All three sides                        |

- **New: the Boomer.** It comes together with the Scouts; in which waves and how many is decided when the level is built.
- The next wave comes after 45 s, even if the last one is not destroyed yet, so nobody can wait forever.
- At the upper left the player sees the wave ("Current wave 1/4") and, below it, the enemies on the map: an icon of a tank
  with their number at its lower right. The time until the next wave is shown, too.
- **New:** the bonus *armor*. One lies beside the player at the start, or two, on the left and on the right,
  if the crate of level 1 was found.
- **Extra task.** Destroy the communication station, a small building at the top in the middle, behind the mud. Then
  there are three waves instead of four. The task has failed as soon as the fourth wave begins.

### Level 3: the prisoner ✅

<img src="Images/Levels/Level3.svg" width="760" alt="Map of level 3: a square base with stone walls on an island, a winding dirt road leads to a bridge and a gate on both sides">

Our command has found out from where the reinforcements came: a base on an island, with only two bridges. A
prisoner is held there.

- The level begins at the upper left and ends at the lower right. The player drives into the base and stops at a marked
  place. The prisoner, a small figure, runs out and gets into the tank. Then the player has to leave the base.
- **Outside of the base** a dirt road winds through the landscape to a bridge on each side. No straight road leads
  through the level.
- **The island has a natural shape.** A river parts above the base, and its two arms wind around the island and
  meet again below it, with beaches, reeds and woods along the banks. Only the base itself is square.
- **The base is a square** of 90 × 90 m with stone walls, a tower at every corner and two at each gate. The
  walls cannot be destroyed, so the two gates are the only ways in and out. Inside, straight roads cross at
  right angles and divide it into nine blocks: a hangar in each corner, the prison in the middle, and stores,
  a garage and barracks between them. The gates do not face each other, and the prison stands in the way.
- **As soon as the prisoner is in the tank, an alarm sounds**, and an arrow shows the way to the exit. Four
  large hangars open, which cannot be destroyed. Each of them sends a tank every 2 s, and the tanks
  patrol through the base and search for the player.
- **The hangars never run empty.** The player has to understand that this fight cannot be won and that it is time to flee.
  Only the number of tanks that drive at the same time is limited, for the sake of the computer; for
  each one that is destroyed the next one comes.
- **New:** the prisoner, hangars that send tanks, and explosions that hurt everything around them.

| Enemies before the alarm | Where                                  |
|--------------------------|----------------------------------------|
| 4 Scouts                 | Two at each bridge                     |
| 2 Scouts                 | On patrol along the walls inside       |
| 3 Scouts, 2 Boomers      | Standing in the middle of the base     |

- Two bonuses *armor* lie in the base.
- **Extra task.** Destroy all four fuel tanks. They explode and hurt everything around them, also the enemies that stand
  there. In level 4 the player then has 30 s more.

**The base needs many things** 💡 to look like one: the stone wall, its towers and gates, the hangars,
the prison, the stores, the garage, the barracks and the fuel tanks, and besides them barbed wire,
concrete barriers, containers, trucks, searchlights, a siren on a pole, a generator, a radio mast and a flag. The models are made in version 0.6.

Version 0.4 had a draft of the level by day with plain blocks for the buildings. It was taken out in 0.5, until the level is
built in 0.6, and is still in the history of Git: `Assets/Levels/ThePrisoner`.

### Level 4: the way home ✅

<img src="Images/Levels/Level4.svg" width="900" alt="Map of level 4: a winding road through five guarded places and over two bridges, with three hidden paths around them">

The prisoner is wounded, so there is little time to bring them to our base on a long, winding way.

**Map.** 210 × 118 m. The road from the upper left to our base at the lower right is about 400 m long. It leads over
two bridges and through wide clearings where the enemies camp:

| Place      | What is there                                              | Enemies            |
|------------|------------------------------------------------------------|--------------------|
| 1 Post     | Sandbags and a barrier at the road                         | 2 Scouts           |
| 2 Hay yard | Hay bales, stacks of hay, a cart                           | 1 Scout, 1 Grunt   |
| 3 Mill     | The largest clearing, with a mill at a brook               | 2 Scouts, 2 Grunts |
| 4 Farm     | A dead end with an abandoned farm; a bonus *armor* lies there | 1 Scout, 1 Grunt |
| 5 Camp     | Tents and crates, the last camp before our base            | 1 Scout, 2 Grunts  |
| The road   | Patrols between the places                                 | 3 Scouts           |

**Three hidden paths** lead around the guarded places, so the whole level can be finished unnoticed:

1. Through the forest and the wheat, around the post.
2. Through a ford in the deep river and a field of wheat, around the hay yard, the mill and both bridges. It is also
   the shortest way.
3. Through wheat, a brook and mud, around the last camp.

- **Water:** two arms of a deep river stop a tank everywhere except at the bridges and the ford. The shallow brooks can be
  crossed everywhere.
- **A timer** of about 4 minutes runs. Enemies may be destroyed or avoided; there are too many to simply race past them.
- **Half a stealth level.** Wheat hides a tank. **The faster the tank drives, the louder it is**, and enemies
  notice it from farther away. On the keyboard a key for driving quietly is held; on a gamepad the stick is enough.
- **New: the Grunt**, stronger, a little larger and slower than the Scout.
- **New:** mines, most of them on the road, a few on the hidden paths. Enemies do not set them off.
- **Extra task.** Reach the goal without being noticed. In level 5 fewer tanks attack then, about a quarter less.

**Things for this level** 💡: a mill, a farmhouse, a barn, stacks of hay, a cart, a well, a fence, a scarecrow, sacks of
grain, a plough, a barrier for the road, mines. The models are made in version 0.6.

### Level 5: the siege ✅

<img src="Images/Levels/Level5.svg" width="600" alt="Map of level 5: our base in the middle with six turrets, swamps in the corners, roads from four sides">

The prisoner knows that a large attack on our base is coming.

- **Five waves** of about 4, 6, 7, 9 and 12 tanks: at first from one side, then from another, at the end from all sides.
- **Three kinds of enemies** attack together: Scouts, Boomers and Grunts.
- The enemies try to destroy the turrets and the base. If the base falls, the level is lost.
- The base stands in the middle, with six turrets around it. The swamp between the roads is mud: it slows the enemies down.
- **New:** a building to defend; turrets, here on our side; the bonus *shield*.
- **Extra task.** At least three turrets are still alive at the end. In level 6 arrows then show where all the stations are.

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
