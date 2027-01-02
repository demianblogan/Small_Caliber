# Game Design

> **Draft.** What the game is and what is already decided. Everything still
> open is listed in [Open questions](#open-questions) and decided when its
> turn comes. How things look is in [ART_DIRECTION.md](ART_DIRECTION.md); when
> they are built is in [ROADMAP.md](ROADMAP.md).

## The game

**Small Caliber** is a top-down 3D action game about small toy tanks, inspired by
Tank-O-Box. The player drives a tank through compact levels, fights enemy
tanks and destroys their buildings.

| | Tank-O-Box | Small Caliber |
|-|------------|-------------|
| Driving | Arrow keys | The hull turns freely through 360° |
| Aiming | The gun points where the tank drives | The turret turns on its own and follows the mouse |
| Devices | Keyboard | Keyboard and mouse, gamepad |
| Players | One | One, or two on one computer |
| Light | Simple | Modern lighting, time of day, weather |
| Levels | About 30 | 30, in six different landscapes |

## Camera

The camera looks from above at a slight tilt and never turns, so `W` always means
up on the screen. The picture is **46 m wide** and the tilt is **60°** on every
level. The camera follows the tank softly and stops at the edge of the level. A
level that fits on the screen therefore has a camera that stands still: small
first levels and large later ones need no different rules.

**The camera looks where the player aims.** Because of the tilt it shows 18 m above the tank,
but only 12.6 m below it, less than a Scout sees. When the cross comes near the edge of the
picture, or the right stick is pushed, the camera moves softly to that side: up to 7 m down,
3 m up and 4 m to the sides. It can be weakened or switched off, and is off for two players.

**The player can come nearer**, down to 23 m, with the mouse wheel or by pressing the right
stick, which switches between the two ends. Nobody sees more than 46 m, so the zoom is a
matter of taste and no advantage.

Two players share one picture: the camera keeps both of them in it and moves away
up to a limit, beyond which they cannot drive apart.

## Controls

| Action        | Keyboard and mouse  | Gamepad       |
|---------------|---------------------|---------------|
| Drive         | `W` `A` `S` `D`     | Left stick    |
| Aim           | Mouse               | Right stick   |
| Fire          | Left mouse button   | Right trigger |
| Turn round    | `Space`, held       | Left trigger, held |
| Missions      | `Tab`               | D-pad up      |

The keys and the stick give a **direction on the screen**, not "forward" and
"turn": `W` drives up, `D` right, `W`+`D` diagonally, and the hull turns to where
the tank drives. The stick allows any direction through 360° and also driving slowly. Driving
diagonally is not faster.

A tank that is sent to the side of its rear drives backwards, which is slower. While **Turn round** is held, the front of
the hull turns to where the tank drives, without stopping, so the player decides when to drive forwards again. Without an
order to drive nothing happens.

**Every action can be changed** in the settings of the game and may have a
second, alternative button. The table shows the values at the first start.

The exact feel (whether the tank turns in place, how fast the hull and the
turret turn) is found by trying it in version 0.2, with
sliders in the developer console. The numbers are kept in a file of the game.

**The device that is touched is used**, without a setting: a stick or a button of the
gamepad, a key, or a movement of the mouse.

**A shell explodes where the aim is**, if nothing stops it before. The aim is at least 4 m
and at most 25 m away from the tank; if the mouse goes farther, the aim waits at the edge. If a
tank is up to 1.5 m behind the aim, the shell flies on and hits it. A stick gives only the
direction: the aim is always as far away as possible, but in the picture, and stays there when the stick is let go.
Right behind sandbags, logs or planks, where only shells clear the way, the stick aims at them, but as soon as an enemy is in
that direction the shells fly over them, as over every cover.

The aim follows the mouse at once, the turret follows the aim a little later: this
feels direct and still has weight. A dotted line from the barrel shows where a
shot would go now. **The stick turns the turret itself**: the cross stays at the barrel and is as fast as the turret, which
slows down softly before it points where the stick does.

**The aim tells what a shot would do.** It is a white cross that faces the screen. When a shot would hit an enemy now,
because the barrel points at it and nothing is between, the cross turns red with a white edge and four red corners close
around the enemy. When a shell hits, a slanting cross jumps out of the aim, and the lost health flies up beside the enemy.
If the enemy is destroyed, both are red and stay longer. A small bar above an enemy that was hit shows how many more shells it
needs: one cell is one shell, and the last one blinks. The player can change the size of the aim from 50% to 200% and turn the
numbers and the bars off.

The settings also decide whether the tape at the edge of the level is always
visible, and whether the aim of a gamepad slows down a little at enemies.

**The pointer stays in the window** while the game is played, and this is not a
setting: a click beside the window would interrupt a fight. It is free while the
developer console is open, later also in the pause menu.

## Levels

30 levels. They get their variety from three things that are combined:

1. **Landscape**: the ground, the plants and the objects.
2. **Time of day**: morning, day, evening, night.
3. **Weather**: it is seen and it also affects play.

The levels come in blocks of five, and every block is a different place: summer
fields, the desert, snow, a ruined city and two more. The places and the
weather of every level are collected in [LEVELS.md](LEVELS.md).

**Borders.** A level ends where its designer says, without walls and without
landscape made for that purpose. A tank that comes close sees a moving tape on
the ground with red and white stripes and the words "NO ENTRY", as in a racing game.
The stripes go straight across: slanted ones make a flat tape look bent. The landscape goes on
behind it to the edges of the screen, so a level never looks like a board with an
end.

**The landscape is flat** and affects how a tank gets through:

| Thing                       | What happens to a tank                              |
|-----------------------------|-----------------------------------------------------|
| Deep water                  | It cannot drive in; dark blue shows how deep it is  |
| Ford, brook                 | It drives through, 15 % slower, and splashes        |
| Mud                         | It drives through, about 40 % slower, sinks in a little and leaves deep tracks |
| Bridge                      | It drives across; the railings keep it on the bridge |
| Big tree, rock              | It has to drive around                              |
| Small tree, lamp post       | It knocks it down with a short run, and the thing sinks into the ground; a slow tank is stopped |
| Bush, fence                 | It crushes it                                       |

What stops a tank must be recognized at once: a big tree has a much thicker trunk than
one that can be felled.

**Large levels.** A level may be larger than the screen; the test ground of 0.2 is
116 × 60 m, about 2.5 × 2 screens. That gives room for
missions with several tasks, one after another.

**Settings of the game** (the page "Gameplay"): the tape is always visible or, at the
first start, only near a tank.

**Weather in play.** Examples to try: ice makes tanks slide, mud slows them
down, fog shortens the sight of enemies.

**Level editor.** Levels are made in an editor inside the game.

## Destruction

Things are destroyed in the way that suits them: tanks fly apart into pieces,
fences and cars are crushed under the tracks, trees break. Every kind of object
gets its own behavior when it is added.

## Enemies and buildings

- More than five kinds of moving enemies; the first list of eleven is in
  [ENEMIES.md](ENEMIES.md).
- **Noise.** From level 4 on, enemies also hear the player: the faster the tank, the farther away. On the keyboard a key
  for driving quietly is held.
- Enemies are added **one at a time**: the next one is started when the current
  one works completely and is fun to fight.
- Buildings known from Tank-O-Box: factories that produce tanks, radars that
  tell the enemies where the player is, turrets.

## Upgrades and bonuses

The player's tank can be upgraded; this is certain. Every level starts with the
first tank. Upgrades appear in the level as bonuses: a tank that picks one up
becomes stronger and **looks different**. So the first tank looks light and
simple, to leave room for the stronger ones.

The upgrades begin with level 6. Every bonus *upgrade* takes the tank one step further:

| Tank | Health | Damage       | What else changes                                               | How it looks |
|------|--------|--------------|-----------------------------------------------------------------|--------------|
| 1    | 100    | 10           | The speeds of today                                             | Light and simple |
| 2    | 125    | 20           | Drives, turns and aims a tiny bit faster                        | A larger turret, a thicker barrel |
| 3    | 150    | 30           | Fires a little faster; a small drone flies beside the tank and repairs it very slowly. Nothing can destroy the drone | Larger and more serious |
| 4    | 200    | 2 × 30       | Two guns fire at the same time; the drone stays; a turret at the side fires a homing rocket by itself when an enemy is near | Two barrels and the rocket launcher |

- The upgrade also gives the health that the tank has gained.
- **The rocket** rises at a slant and then flies to the enemy. An obstacle in its way stops it. If the
  enemy is destroyed before the rocket arrives, the rocket explodes in the air.
- The models of the tanks and the drone are chosen from variants in 0.7.

| Bonus       | What it does                                | First seen |
|-------------|---------------------------------------------|------------|
| Armor       | Gives back 25 % of the armor, never above 100 % | Level 2 |
| Shield      | Nothing can hurt the tank for 10 s          | Level 5    |
| Upgrade     | The tank becomes stronger and looks different | Level 6  |

Known from Tank-O-Box and possible later: speed, an air strike. There will be more of them than
there.

## Story

A simple story leads from one level to the next. The player is a recruit who has just left the
military academy and goes into the first battle. What happens in each level is in
[LEVELS.md](LEVELS.md).

- **Briefing.** The loading screen of every level tells in a text where the player goes, what there is to
  do, and which enemies and friends are there, and how many.

**Tutorial.** In level 1 a book explains how to play. The game stops while it is open. It comes three times at the start, for
driving, the turret and firing, and later where a small book above a ring on the ground marks it. The pictures move as in the
game, and they show the keyboard and the mouse or a gamepad, whichever is used.

A training level at a large base, offered before level 1, is an idea for later.

## Missions

Every level is special and, if possible, brings a new task. The first five have: destroy all enemies;
survive waves; fetch somebody and get away; reach a place in time; defend a base. For waves the
player sees how many enemies are left, the number of the wave and the time until the next one.

**Every level has an extra task.** It gives a star and makes the next level easier: more bonuses, more time or
fewer enemies. The best saved result of the level before counts. The extra
tasks of the first five are in [LEVELS.md](LEVELS.md#15-summer-).

**Green is where to go, yellow is what to take.** A place that only has to be reached is a glowing green circle, and a second
ring rises from it again and again and is gone at once in the air. When the player drives in, rings fly up and a column of
light flashes. A thing to take has a yellow outline from the start of the level; it flies into the tank, and the tank shines.
A place where the player has to stay for a while will look different.

**The missions are on a note of paper.** At the start of a level it is large at the top, then it flies into the corner and
hides behind the left edge. Two bookmarks stay there: a red one for the main missions and a smaller blue one for the
additional ones, with one cell for each mission. The note looks out for a moment when something has changed. A mission that
the player learns of later is written while they watch.

**At the end of a level comes a report**, on paper like the note: a stamp with VICTORY or DEFEAT, the main and the additional
missions, the time, the destroyed enemies, the accuracy and the hits that the player has taken. The time that is needed for a
star stands beside the time of the player. The buttons are *Main Menu*, *Restart* and, after a victory, *Continue*.
*Main Menu* waits for version 0.7. *Restart* has no key on purpose.

***Continue* leads to the next level.** After the last one that exists comes a sheet of paper, "To be continued", with a button that
leads back to level 1. The game starts with the first level that was not won yet, or with the last one if all are won.

**The best result of every level is saved**: the best time and every star that was ever won. It decides the reward for the
extra task, also if the last try was worse.

## Stars and skins

Every level can be finished with three stars, which are shown where a level is chosen:

1. The player was not hit once. Perhaps too hard for the large levels; it has to be tried.
2. The level was finished quickly. Every level has its own time for this, and the report shows it.
3. The extra task of the level, which the briefing names.

Five levels with all stars give a **skin**. It changes only the paint of the tank, while an upgrade
changes its parts, so both can be seen together. Skins are chosen in the main menu and in the
pause menu.

## Two players

Local co-op for two on one screen, and perhaps other modes. They are an addition beside the
campaign, which is made for one player.

## Languages

The game will support many languages. They are added near the end, when all texts are
written.

## Open questions

| Question | Decided in |
|----------|------------|
| The places of levels 21–30 | 0.8 |
| Whether short messages by radio are needed: the note with the missions may say enough | Later |
| Whether a hint shows where enemies outside of the picture are; levels 1–5 do without it | 0.7 |
| The final list of enemies | One by one |
| The list of bonuses | One by one |
| How much the player sees in the rainy night of level 4, and what helps if it is too little | 0.6 |
| Rules of co-op: lives, shared or separate upgrades, friendly fire | 0.12 |
| The extra tasks from level 6 on | With the level |
