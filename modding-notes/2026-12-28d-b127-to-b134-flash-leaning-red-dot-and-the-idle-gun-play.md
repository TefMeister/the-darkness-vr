# b127 to b134: the stairs jump, the muzzle flash's size, leaning and ducking, the red dot on the barrel, the idle gun play (2026-12-28, `/lm`)

Everything here ran on the pretend headset only (OpenXR Simulator + VR Bench, NY3_Mansion; the stairs in NY1_Chinatown). **Nobody has
worn any of it.** Installed stays b116.

| Build | What | Feature | Starts |
| --- | --- | --- | --- |
| b127 | on stairs the hands' solve took the wrong copy of him for some pictures: the drawn copy is now told by its own bit | DRK-088 | always |
| b128 | the player's own muzzle flash gets a size (`flash.size`), and a held shot shows the burst | DRK-080, DRK-093 | 0.4 |
| b129 | leaning and ducking: the head's own movement moves the view (`lean.on`) | DRK-095 | off |
| b130 | the sparks of the flash, a layer drawn elsewhere, shrink along (`flash.sparks`) | DRK-080 | follow the size |
| b131, b132 | the game's red dot lies where the barrel points, one a hand with a gun (`dot.gun`), still during the kick (`dot.still`); orders toward it (`point.orders`, not run) | DRK-076 | on |
| b133 | Jackie no longer plays with a pistol in a still hand (`idle.gunplay`) | DRK-096, F-752 | off = he does not |
| b134 | his drawn body goes along with the lean, the feet stay on the floor (`lean.body`, `lean.legs`) | DRK-095 | with the lean |

## What was seen `[verified-live 2026-12-28, simulator]`, n as said

- **Flash** (`dk_flash.py`: points clearly brighter than the same held picture without it, at size 1 / 0.5 / 0.2 / 0): .50 22476 / 4540 / 772 / 540
  (b130; the 540 left are smoke), SMG 23561 / 6601 / 743 (b128), assault rifle 3292 / 774 / 112 / 0 and combat shotgun 7242 / 2243 / 339 / 0
  (b134). n=1 a gun. The shotgun has no spark layer of its own. Another person's flash: 0 layers touched, but nobody else fired in this level.
- **Leaning** (`dk_lean.py`, b129 twice, b134 once: 0 fails): off, the world slides along by the full 10 cm; on, a ball fixed in the world stays
  within 0.21 cm. Shots at 25 cm of lean are re-aimed. He does not walk.
- **The body along with it** (`dk_lean_body.py`, b134, 0 fails, n=1): 293 bones moved; the hips follow the view to 0.03 units at 20, 35 and 50 cm
  down and 15 cm aside; the feet stay to 0.02 units down to 38 cm and sink for the rest, as set. At 50 cm down the hands were 8.9 and 9.6
  units short of the controllers without it, 0.000 with it. The picture there: dark inside of the coat before, a free view after.
  Nothing piles up in 10 s. Not looked at: the shadow, the water's mirror, stairs, a talk view, walking while ducked.
- **Red dot** (`dk_dot.py`, b134, 0 fails): every shot 0.00 degrees off the dot's line; it turns 30.0 with 30 degrees of hand and 15.0 with 15; 0.0003
  degrees of movement during a shot, 6.23 with `dot.still` 0.
- **Idle gun play** (`dk_still.py`, a still hand): b132 3 turns in 60 s (18.3 degrees); b133 0 in 60 s; the switch put back, 2 in 45 s (10.6 and 164.7
  degrees). The cause is the game's own GUNPLAY (`engine-research/2026-12-28-reader-idle-gun-move.md`): the wait at the server character
  +1656 is kept far away, pistols only have it. Draw, reload and melee were not compared one by one; `dk_moves_all.py` was last run on b132.
- **All older checks on b132** in one command (`dk_regress.py`): moves, gun shapes, hand spheres, limbs, solids, kick, flash pass. One line of the
  solids test failed (the head 25 cm aside: 0.0 mm off in the world, 7.3 cm in the room): the room step walking him back while the test looked, the
  known behaviour with leaning off `[inferred-static]`; not looked into.

## Mistakes of the day, so nobody makes them again

- `dk_shoot.hold` takes degrees, not radians; pitch 85 is level, 0 is steeply down.
- `dk_kick.tap()` lays the hand at its own angle: a test that measures the aim during a shot must pull the trigger itself. That gave "the dot
  moved 144 degrees", first blamed on the idle gun play, which it was not.
- The bridge serves one caller: `K.hang_up()` before a helper that has a line of its own, or both wait for ever.
- A long gun held down has its muzzle under the picture: 26 points of flash instead of 3292.
- The pretend hands stay where they are when the pretend head ducks. A person's go along; without that the arm is asked for 1.6 times its length.

## Not established

Everything above in a real headset; the comfort of leaning; whether 0.4 is the right flash; darkling orders, demon arm and black hole toward the dot
(need a level with the Darkness usable); the bodies on stairs (DRK-089).
