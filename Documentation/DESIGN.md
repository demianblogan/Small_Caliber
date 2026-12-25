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
| Levels | About 30 | About 40, in different landscapes |

## Camera

The camera does not move. It looks from above at a slight tilt, and the whole
level fits on the screen. This keeps levels small, and two players never need
a split screen.

## Controls

| Action        | Keyboard and mouse  | Gamepad       |
|---------------|---------------------|---------------|
| Drive         | `W` `A` `S` `D`     | Left stick    |
| Aim           | Mouse               | Right stick   |
| Fire          | Left mouse button   | Right trigger |

The keys and the stick give a **direction on the screen**, not "forward" and
"turn": `W` drives up, `D` right, `W`+`D` diagonally, and the hull turns to where
the tank drives. The stick allows any direction through 360°. Driving
diagonally is not faster.

**Every action can be changed** in the settings of the game and may have a
second, alternative button. The table shows the values at the first start.

The exact feel (whether the tank turns in place, how fast the hull and the
turret turn) is found by trying it in version 0.2.

## Levels

About 40 levels. They get their variety from three things that are combined:

1. **Landscape**: the ground, the plants, the objects and the borders.
2. **Time of day**: morning, day, evening, night.
3. **Weather**: it is seen and it also affects play.

The levels come in blocks of five, and every block is a different place: summer
fields, the desert, snow, a ruined city and four more. The places and the
weather of every level are collected in [LEVELS.md](LEVELS.md).

**Borders.** A level is closed off by its landscape: rocks, dense forest,
water, ruins. The world goes on behind them to the edges of the screen, so a
level never looks like a board with an end.

**Weather in play.** Examples to try: ice makes tanks slide, mud slows them
down, fog shortens the sight of enemies.

**Level editor.** Levels are made in an editor inside the game.

## Destruction

Things are destroyed in the way that suits them: tanks fly apart into pieces,
fences and cars are crushed under the tracks, trees break. Every kind of object
gets its own behavior when it is added.

## Enemies and buildings

- More than five kinds of moving enemies; the first list of ten is in
  [ENEMIES.md](ENEMIES.md).
- Enemies are added **one at a time**: the next one is started when the current
  one works completely and is fun to fight.
- Buildings known from Tank-O-Box: factories that produce tanks, radars that
  tell the enemies where the player is, turrets.

## Upgrades and bonuses

The player's tank can be upgraded; this is certain. Every level starts with the
first tank. Upgrades appear in the level as bonuses: a tank that picks one up
becomes stronger and **looks different**. So the first tank looks light and
simple, to leave room for the stronger ones.

Bonuses known from Tank-O-Box: tank upgrade, speed, invulnerability, an air
strike. There will be more of them than there.

## Missions

Levels have different goals, not only "destroy every enemy".

## Two players

Local co-op for two on one screen, part of version 1.0.

## Open questions

| Question | Decided in |
|----------|------------|
| The places of levels 21–40, and the weather of levels 6–20 | 0.4 |
| How many upgrades there are, and what each of them changes | 0.7 |
| The final list of enemies | 0.7, one by one |
| The list of bonuses | 0.7 |
| Goals of the missions | 0.8 |
| Rules of co-op: lives, shared or separate upgrades, friendly fire | 0.8 |
| Three stars for a level, and what they are given for | 0.8 |
