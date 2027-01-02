# Enemies

> **Draft.** The first list of moving enemies. It is not final: some may be
> replaced, others added. They are built one at a time, and every number is a
> starting value for balancing. Turrets, mines and other enemies that stand
> still get a list of their own.

## Overview

| # | Name       | What it is                  | Health | Drives | Turns  | Damage                         |
|---|------------|-----------------------------|--------|--------|--------|--------------------------------|
| 1 | **Scout**  | Light tank                  | 20     | Normal | Normal | 10 per shell, every 3 s        |
| 2 | **Grunt**  | Ordinary tank               | 40     | Slow   | Normal | 20 per shell, every 3 s        |
| 3 | **Boomer** | Kamikaze car                | 10     | Fast   | ?      | 50, once                       |
| 4 | **Torch**  | Flamethrower tank           | 30     | Normal | Normal | About 10 per second            |
| 5 | **Mortar** | Artillery tank              | 40     | Slow   | Slow   | 50 in an area                  |
| 6 | **Prism**  | Laser tank                  | 30     | Normal | Fast   | 10 every 0.1 s for 0.5 s (50)  |
| 7 | **Medic**  | Repair car                  | 20     | Fast   | Fast   | None                           |
| 8 | **Salvo**  | Rocket launcher             | 20     | Slow   | Slow   | 5 rockets, 25 each in an area  |
| 9 | **Blink**  | Teleporting tank            | 40     | Normal | Normal | 20 per shell, every 3 s        |
| 10 | **Brute** | Heavy tank with two barrels | 80     | Slow   | ?      | 2 × 20, every 1.5 s            |
| 11 | **Volt**  | Tesla tank                  | 20     | Normal | Normal | 10 every 0.5 s                 |

`?` is not decided yet. The player begins with 100 health and 10 damage per shell, see
[DESIGN.md](DESIGN.md#upgrades-and-bonuses): two hits destroy a Scout, and a Scout needs ten to destroy the player.

The Scout appears in level 1, the Boomer in level 2 and the Grunt in level 4. In level 5 all three attack together.

## Shared behavior: driving

Every tank finds its way in the same manner; the kinds differ only in their tactics.

- It never gets stuck: it drives around what stops it and knows what it can crush.
- Tanks do not push each other away: whoever stands still holds its place. Only wrecks are pushed.
- Tanks let each other pass. Five of them cross a bridge that is wide enough for one, one after another.
- The level says what a tank does until it notices the player: stand still and turn the turret now and then, patrol along
  a way, or drive to a place. A tank may also get the order to hold its place: then it never leaves it.
- Behind sandbags, logs, planks or a fence a tank fires over them, while the shells of the others hit them until they break. This is
  the same for the player.
- A Scout does not fire the first shot from outside the picture: only when the player can see it or has fired. It turns and
  drives there nevertheless. Each kind has its own rule: artillery is meant to fire from outside the picture.

## Shared behavior: hunting

Most enemies look for the player in the same way, called **hunting** below:

1. **Wander.** After appearing, drive to a random point of the level, then to
   the next one.
2. **Notice.** The player is seen inside the sight radius with nothing in
   between.
3. **Engage.** Drive towards the player, but keep a certain distance, and
   attack.
4. **Search.** When the player leaves the radius or hides behind something
   large, drive to the place where the player was last seen. If nobody is
   there, wander again.

Whoever has a post chases the player only up to 30 m from it, see [ROADMAP.md](ROADMAP.md).

## The enemies

### 1. Scout
The weakest enemy and the first that is built, as large as the tank of the player, with a round turret. Its drivers are
recruits: it drives straight towards the player, stops at some distance and fires its single barrel. It does not
try to avoid shells. The first hit tears parts off, sets it on fire for some seconds and makes it half as fast, the
second one destroys it.

### 2. Grunt
Fights like the Scout, but is stronger, a little larger than it and slower. Its turret is square.

### 3. Boomer
Hunts, but keeps no distance: once it notices the player, it tries to touch
them and explodes.

### 4. Torch
Hunts at a shorter distance than the Grunt, because its flame ends after a short
way. The flame is a cone of about 30° and hurts everything in it.

### 5. Mortar
Hunts by radius only: obstacles do not hide the player from it, and its radius
is large. When it notices the player, it takes 1 s to put out four supports and
raise the barrel. Its shells fly in an arc and hurt an area where they land.
Drives away when the player comes close.

### 6. Prism
Hunts. When it sees the player, it aims the laser for 1 s and may keep driving
meanwhile. If the player hides, aiming stops. If the player was seen for the
whole second, it fires a straight continuous beam for 0.5 s.

### 7. Medic
Knows where all enemies are and drives to the nearest damaged one. When they
touch, both stop and it repairs 10 health in 0.5 s, then drives to the next.
Drives away from a player who comes close. Wanders when nobody is damaged.

### 8. Salvo
Moves like the Mortar. When it notices the player, it takes 1 s to raise the
launcher and fires five rockets, one every 0.3 s, at random points in a small
radius around the player. Then it lowers the launcher and reloads.

### 9. Blink
Behaves like the Grunt. When a shell of the player has almost reached it, it
teleports to another place near the player. It can do this three times; after
that it is an ordinary Grunt.

### 10. Brute
Hunts. Large and slow, fires both barrels at the same time.

### 11. Volt
Hunts. A tesla antenna stands in place of a gun. It keeps striking a player who
is within its range and never has to aim, so the player must keep away.

## Open questions

Answered when the enemy is built.

| Enemy  | Question |
|--------|----------|
| All    | Whether enemies hurt each other (flame, explosions, rockets) |
| Boomer | Turning speed; whether it explodes when it is shot |
| Mortar | Time between shots; when it folds the supports and drives on |
| Prism  | Time between two beams |
| Salvo  | Whether 4 s is the reload alone or includes lowering the launcher (1 s) |
| Brute  | Turning speed |
| Volt   | Whether obstacles stop its lightning |
