# b121 to b126: the gun's shapes, arm lengths, shapes on body and walls, and a shot in the game's own time (2026-12-28, `/lm`)

Everything here ran on the pretend headset only (OpenXR Simulator + VR Bench, NY3_Mansion). **Nobody has worn any of it.** Installed
stays b116.

| Build | What | Feature |
| --- | --- | --- |
| b121 | the gun's own shapes (`gunshapes.json`): both hands stop at them | DRK-039 |
| b122 | the Body tab's LENGTH and SHOULDER | DRK-091 |
| b123 | shapes on 15 of his bones and in the world (`solids.json`, `solids_world.txt`) | DRK-039 |
| b124 | an ordinary shot's slide left to the game (F-750); a held frame puts the slide (and the flash's thin wisps) on it; PLAY SLOW slows the whole game; the level's name | DRK-093, DRK-039 |
| b125 | thrown away: the shot's clock set by the flash's age. The slide and the flash do not start together, so one clock cannot serve both | - |
| b126 | each gun's slide with its own lead, the flash with its own | DRK-093 |

## What was seen

- **b121** `dk_gunshapes.py` on the .50, SMG, assault rifle, combat shotgun: 0 fails each. A ball put on the .50's muzzle bone stands
  0.6 cm from where the game itself fires. SMG 2.6 cm; rifle and shotgun not judged (the tool knows no muzzle for them). SO2 not run.
- **b122** `dk_limbs.py`: grip point within 0.0005 units of the controller with the arm 25 % longer and the shoulder 20 % wider; the
  control (the solve not told) is off by 4.5. `dk_moves_all.py` on seven guns: 0 fails.
- **b123 / b124** `dk_solids.py`: all 15 parts placed, on the right side and in the right order; a hand 65 mm inside a world ball is
  moved out 66.9 mm (n=3: 65.7, 66.9, 67.0); switched off it is not moved; the ball stands 0.0 mm off after a new start of the game.
- **F-750, the double stroke:** `dk_slide_trace.py` on the .50: b123 two strokes a shot (ours at frame 2, the game's at 10), b124 one.
- **PLAY SLOW at 20 %:** the game's scale 0.20, 6.6 ticks a second, back to 1.00 and 30.0 after (n=2).
- **Slide against flash:** the numbers are in ENGINE-DOSSIER 6y.

## Traps of the day (all in the scripts now)

- **A test that fires runs the gun dry.** A dry gun fires nothing and its slide stands open (1.20): 15 false fails. `dk_kick.refill`
  gives a fresh gun. The game's own reload button is no refill: with rounds left it swaps to the other pistol.
- **The bridge serves one caller.** A script that holds the line and calls a helper with a line of its own waits for ever:
  `dk_kick.hang_up`.
- **The pretend hand is always at the same spot**, and a world shape is known by the spot it was made at: a test ball needs an offset
  of its own or the last run's is found.
- **After a level start wait until he stands**: during the opening move he is more than 8 m from where he will stand.
- One wobbly reading made "2 strokes" out of one: the trace takes the middle of three frames, and first checks itself on two recorded
  lines (one fault, one not).

## Found on the way

- **The head's place is not in the picture** (`DRK-095`): leaning and ducking do nothing; a note in the code has said so since October
  and pointed at a board row that did not exist.
- After a 25 cm step to the side he slid 80 cm backwards by himself (n=1, cause not known).
- The dossier's bone table had left and right the wrong way round; corrected.

## NOT established

**The flash is NOT held.** *(b126. Held since b128: note 28d.)* Pictures of 20 held frames show the thin wisps beside the slide standing still, and never the bright burst at the
muzzle; the same shot with the game slowed to 5 % shows the burst at frame 1.2, gone by 2.6. "The flash drawn on the held frame" in
`dk_kick.py` counts the wisps. PLAY SLOW does show the burst. What draws it: note 28d.

Whether any of this feels or looks right worn; longer arms have not been looked at in a picture; the WW1 rifle's lead; whether a slowed game sounds right.
