# Enemies

> **Draft.** The first list of moving enemies. It is not final: some may be
> replaced, others added. They are built one at a time, and every number is a
> starting value for balancing. Turrets, mines and other enemies that stand
> still get a list of their own.

## Overview

| # | Name       | What it is                  | Health | Drives | Turns  | Damage                         |
|---|------------|-----------------------------|--------|--------|--------|--------------------------------|
| 1 | **Grunt**  | Ordinary tank               | 75     | Normal | Normal | 25 per shell, every 3 s        |
| 2 | **Boomer** | Kamikaze car                | 25     | Fast   | ?      | 50, once                       |
| 3 | **Torch**  | Flamethrower tank           | 75     | Normal | Normal | About 10 per second            |
| 4 | **Mortar** | Artillery tank              | 100    | Slow   | Slow   | 50 in an area                  |
| 5 | **Prism**  | Laser tank                  | 75     | Normal | Fast   | 10 every 0.1 s for 0.5 s (50)  |
| 6 | **Medic**  | Repair car                  | 50     | Fast   | Fast   | None                           |
| 7 | **Salvo**  | Rocket launcher             | 50     | Slow   | Slow   | 5 rockets, 25 each in an area  |
| 8 | **Blink**  | Teleporting tank            | 75     | Normal | Normal | 25 per shell, every 3 s        |
| 9 | **Brute**  | Heavy tank with two barrels | 200    | Slow   | ?      | 2 × 25, every 1.5 s            |
| 10 | **Volt**  | Tesla tank                  | 50     | Normal | Normal | 10 every 0.5 s                 |

`?` is not decided yet.

## Shared behavior: driving

Every tank finds its way in the same manner; the kinds differ only in their tactics.

- It never gets stuck: it drives around what stops it and knows what it can crush.
- Tanks let each other pass. Five of them cross a bridge that is wide enough for one, one after another.
- The level says what a tank does until it notices the player: stand still and turn the turret now and then, patrol along
  a way, or drive to a place.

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

## The enemies

### 1. Grunt
The scout of level 1 and the first enemy that is built. Its drivers are recruits: it drives straight
towards the player, stops at some distance and fires its single barrel. It does not try to avoid shells.

### 2. Boomer
Hunts, but keeps no distance: once it notices the player, it tries to touch
them and explodes.

### 3. Torch
Hunts at a shorter distance than the Grunt, because its flame ends after a short
way. The flame is a cone of about 30° and hurts everything in it.

### 4. Mortar
Hunts by radius only: obstacles do not hide the player from it, and its radius
is large. When it notices the player, it takes 1 s to put out four supports and
raise the barrel. Its shells fly in an arc and hurt an area where they land.
Drives away when the player comes close.

### 5. Prism
Hunts. When it sees the player, it aims the laser for 1 s and may keep driving
meanwhile. If the player hides, aiming stops. If the player was seen for the
whole second, it fires a straight continuous beam for 0.5 s.

### 6. Medic
Knows where all enemies are and drives to the nearest damaged one. When they
touch, both stop and it repairs 25 health in 0.5 s, then drives to the next.
Drives away from a player who comes close. Wanders when nobody is damaged.

### 7. Salvo
Moves like the Mortar. When it notices the player, it takes 1 s to raise the
launcher and fires five rockets, one every 0.3 s, at random points in a small
radius around the player. Then it lowers the launcher and reloads.

### 8. Blink
Behaves like the Grunt. When a shell of the player has almost reached it, it
teleports to another place near the player. It can do this three times; after
that it is an ordinary Grunt.

### 9. Brute
Hunts. Large and slow, fires both barrels at the same time.

### 10. Volt
Hunts. A tesla antenna stands in place of a gun. It keeps striking a player who
is within its range and never has to aim, so the player must keep away.

## Open questions

Answered when the enemy is built.

| Enemy  | Question |
|--------|----------|
| All    | The health of the player, against which all damage is measured |
| All    | Whether enemies hurt each other (flame, explosions, rockets) |
| Boomer | Turning speed; whether it explodes when it is shot |
| Mortar | Time between shots; when it folds the supports and drives on |
| Prism  | Time between two beams |
| Salvo  | Whether 4 s is the reload alone or includes lowering the launcher (1 s) |
| Brute  | Turning speed |
| Volt   | Whether obstacles stop its lightning |
