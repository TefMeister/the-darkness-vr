# The magazine that dropped with a menu, the hand that stayed put, the hold learned from a moving hand: port b096 (2026-12-24, /lm, simulator, Opus)

`[ID DRK-051]` `[ID DRK-052]` `[ID DRK-053]`, the deep check's DC-001, DC-002, DC-003 (F-540, F-541, F-545). Level NY3_Mansion,
`rtv`, session alone, the pretend headset. Program 1c7cd12b4d65, test copy `build-test-b096`.

## What was changed

| Fault | Cure | Where |
| --- | --- | --- |
| closing the pause menu or the journal with B threw the pistol's magazine out | a B that was already down when the level came back counts for nothing until it is let go, for the eject and for the game's own reload | `LevelB` in `vr_quest_controls.*`, asked by `vr_bridge.cpp` before `NoteB` |
| a long gun put away with the left grip held: the right hand kept the old two-hand direction | `DockStep` clears the two-hand aim when there is no gun or a controller is missing (it runs on every feed; `TwoHandAim` does not) | `vr_one_gun.cpp`, `vr_hand_ik.cpp` |
| "is the hand still?" never said no: two tied hand objects are fed one controller reading, the second always "moved 0" | compared only when the reading's serial number is new | new `vr_hand_still.h` |

Also: a line in the log when a remembered hand object changes its kind (DC-007, nothing acts on it), and the repo's headset start
script is the installed one again (DC-016).

## What was seen, new build against old `[verified-live 2026-12-24, simulator, n=1 run each]`

`dk_dc.py` runs the three checks in under a minute each; the same script on the old build is the control.

| Check | b096 | b095 |
| --- | --- | --- |
| journal closed with B, three times: magazines dropped | 0, 0, 0 | 1, 2, 3 |
| a B in the level right after | ejects | nothing (the magazine was on the floor already) |
| rifle put away with LG held: `two.active` | 0 | 1 (stays) |
| 5 s of a swinging hand: samples the gun learned from | 0 | 190 |
| held still again: the pose is back after | 2.5 s | 1.0 s |

Number tests: 21 of 21; the two new button tests and `tests/hand_still` fail on the old logic.

## "The hands let go for moments" (DC-005) is the game's own drowning film

Off the pier in NY3_Mansion Jackie drowns, and the game plays a film over and over: more than one Jackie, a camera that flies round
them. The hand feed then jumps between three bodies at 48.8, 60 and 77 to 79 units `[verified-live, b095, seen on 12 pictures, n=1]`.
The b093 log of 2026-12-23 has the same bodies, distances and rhythm, after the free camera sent the body off the same pier
`[inferred-static]`. On the ground, with the head turned right round and back, looking far up and down, and crouched: 0 refused.

## Every gun once more on b096 `[verified-live 2026-12-24, simulator, n=1]`

- The moving parts (`dk_moves_all.py`): .50 33 of 33, SO2 33 of 33, assault rifle, tactical rifle, combat shotgun, riot shotgun and
  SMG 8 of 8 each.
- Two hands (`dk_two_all.py`): both shotguns, both rifles and the SMG pass every line. Its six FAIL lines are not b096's: the 1911 was in the hand
  already, so asking for it put it away (twice), and models 220 and 243 are not in the port's gun table (two lines each).

## NOT established

- Running: the shoulders came to 22.3 units below the camera, the limit is 20 (DC-006). A run on dry ground is still to be done.

- The left controller out of the headset's sight with a rifle in both hands: the pretend headset cannot switch one controller off.
- The feed after loading a save.
- Nothing of b096 was worn.
