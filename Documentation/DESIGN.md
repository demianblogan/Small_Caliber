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

The camera looks from above at a slight tilt and never turns, so `W` always means
up on the screen. The picture is **46 m wide** and the tilt is **60°** on every
level. The camera follows the tank softly and stops at the edge of the level. A
level that fits on the screen therefore has a camera that stands still: small
first levels and large later ones need no different rules.

Two players share one picture: the camera keeps both of them in it and moves away
up to a limit, beyond which they cannot drive apart.

## Controls

| Action        | Keyboard and mouse  | Gamepad       |
|---------------|---------------------|---------------|
| Drive         | `W` `A` `S` `D`     | Left stick    |
| Aim           | Mouse               | Right stick   |
| Fire          | Left mouse button   | Right trigger |

The keys and the stick give a **direction on the screen**, not "forward" and
"turn": `W` drives up, `D` right, `W`+`D` diagonally, and the hull turns to where
the tank drives. The stick allows any direction through 360° and also driving slowly. Driving
diagonally is not faster.

**Every action can be changed** in the settings of the game and may have a
second, alternative button. The table shows the values at the first start.

The exact feel (whether the tank turns in place, how fast the hull and the
turret turn) is found by trying it in version 0.2, with
sliders in the developer console. The numbers are kept in a file of the game.

**The device that is touched is used**, without a setting: a stick or a button of the
gamepad, a key, or a movement of the mouse. With a stick, the aim is always
10 m away from the tank in the direction of the stick, and stays there when the
stick is let go.

The aim follows the mouse at once, the turret follows the aim a little later: this
feels direct and still has weight. A dotted line from the barrel shows where a
shot would go now.

**The look of the aim is a matter of taste**, so the player chooses it in the
Gameplay settings:

| Setting            | At the first start | Other choices                    |
|--------------------|--------------------|----------------------------------|
| Shape              | Cross              | Ring, sight, corners             |
| Position           | Flat               | Facing the screen                |
| Color              | White              | Green, yellow, orange, red, blue |
| Size               | 100%               | 50% to 200%                      |
| Line of the barrel | Dotted             | Solid, fading, none              |

The settings also decide whether the tape at the edge of the level is always
visible.

**The pointer stays in the window** while the game is played, and this is not a
setting: a click beside the window would interrupt a fight. It is free while the
developer console is open, later also in the pause menu.

## Levels

About 40 levels. They get their variety from three things that are combined:

1. **Landscape**: the ground, the plants and the objects.
2. **Time of day**: morning, day, evening, night.
3. **Weather**: it is seen and it also affects play.

The levels come in blocks of five, and every block is a different place: summer
fields, the desert, snow, a ruined city and four more. The places and the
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
| Bridge                      | It drives across; the railings keep it on the bridge |
| Big tree, rock              | It has to drive around                              |
| Small tree, lamp post       | It knocks it down with a short run, and the thing sinks into the ground; a slow tank is stopped |
| Bush, fence                 | It crushes it                                       |

What stops a tank must be recognized at once: a big tree has a much thicker trunk than
one that can be felled.

**Large levels.** A level may be larger than the screen; the test ground of 0.2 is
116 × 60 m, about 2.5 × 2 screens. That gives room for
missions with several tasks, one after another, and needs a hint where enemies
outside of the picture are.

**Settings of the game** (the page "Gameplay"): the tape is always visible or, at the
first start, only near a tank. Later: the hints to enemies outside of the picture
are shown or not.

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
| How many levels there are: about 40 small ones or fewer large ones | 0.4 |
| The hint where enemies outside of the picture are: arrows or a small map | 0.7 |
| How many upgrades there are, and what each of them changes | 0.7 |
| The final list of enemies | 0.7, one by one |
| The list of bonuses | 0.7 |
| Goals of the missions | 0.8 |
| Rules of co-op: lives, shared or separate upgrades, friendly fire | 0.8 |
| Three stars for a level, and what they are given for | 0.8 |
