# Port b101 run and installed; a pistol vanished from the wheel (the game's hidden left partner): fixed as port b105 (DRK-066); the uploads lead closed (b100)

2026-12-26, 02:10 to about 04:00, /lm, Fable, the pretend headset (OpenXR Simulator + VR Bench), NY3_Mansion by the level jump,
session alone (it started after the Silent Hill 2 session had ended). One reader beside it (static only).

## 1. Port b101: the ten holster slots and the wheel on B (DRK-063, DRK-064, DRK-046), and b099's pistols (DRK-054)

- `dk_slots.py` on `build-test-b101` (exe 282c3d6349d6): 0 failed, three whole passes (one of them the `leave` form)
  `[verified-live 2026-12-26, simulator, n=3]`. `dk_slots.py leave`, the game closed by its own window, started again,
  `dk_slots.py kept`: the two guns were still at the right back `[verified-live 2026-12-26, n=1]`.
- The control: `dk_slots.py` on `build-test-b099` cannot run (no `holster.reset` there), so it does not pass there `[measured, n=1]`.
- `dk_dc.py` whole: b, two, still pass (n=2). `pistols` passed once and stopped twice with "(1, 12) is not in list": that is
  section 2, a real fault, not the test.
- A FAIL that was the test's own: "a B pressed in the level: ejects 1 -> 1" came when `dk_dc.py` ran after `dk_slots.py`,
  whose last line leaves the 1911's magazine out; with a magazine in the gun it passes (n=2). And a `dk_dc.py` that stops
  half way left `holster.place_ms` at 0, after which `dk_slots.py` failed 17 lines for nothing. Both scripts now put the
  setting back themselves.
- The picture of the open wheel (the simulator's own left eye; the window picture is black there): 7 slices, every name
  inside its slice. Two slices are both called "Darkness guns" (the 38 and the 8), and the two bottom names nearly touch:
  F-676, a board row.
- `dk_reload.py`: the magazine is taken at the hip and pushed home `[verified-live, n=3]`.
- **Installed as `build-home-xr-b101`** (a clone of `build-home-xr-b098` with b101's program), 02:33. F-546 fixed.

## 2. The fault: a pistol leaves the wheel while another pistol is held `[measured 2026-12-26, port b101, n=3 runs]`

With the .50 in the right hand the SO2 was gone from the carried list: no wheel slice, and its holster slot would have
been silent. `holster.inv` showed it: `inv2(1): *#513 uid 25 ... [12/12]`. The game pairs every pistol. When one comes
into the right hand it moves another item of the same item NUMBER into inventory 2 as the left gun (number + 512), the
first it finds, and copies the right gun only when it finds none. All pistols are number 1, so the left gun of a .50 can be
the SO2 or the 1911, by carrying order. `gun.one` hides that left gun, and the port lists what is carried from
inventory 0 only. The control run of the new check on b101: 13 lines failed.

The reader's reading of the pairing (`sub_8232D4E0`, callers, the way back `sub_8232D880`, the per-tick re-pair) is in
`engine-research/2026-12-26-reader-two-different-guns.md` and `-hidden-left-partner.md` `[inferred-static 2026-12-26]`;
what the runs here confirm of it: the arguments (r3 = the right item + 896, r5 = the RPG object, r7 = the right item:
`pair.odd` stayed 0 over about 30 pairings a run), a uid written to r3 is the item the game takes, and with the other
kinds out of sight it copies the right gun `[verified-live 2026-12-26, n=4 runs]`.

## 3. The fix: port b105 (DRK-066), `vr_pair.cpp` + `vr_pair_logic.h`

A hook in front of the game's pairing, for the PLAYER's pistols (number 1) and SMG (number 4), while `gun.one` is on and
inventory 2 is empty:
- a carried gun of the SAME KIND (number and magazine size) with rounds in it is named as the partner (of several the one
  with the fewest rounds, so the fuller ones stay spares);
- with none, the other kinds of that number are out of the game's sight for the length of the call (their + 320 changed
  and put back), so the game makes its own copy of the right gun, as it always did for a lone pistol.
- The Darkness guns (number 7) are two different guns on purpose and stay the game's. Other characters pair their guns
  through the same routine (calls with an SMG of uid 1 were seen): theirs stay the game's (`dkhol::PlayerRpg`).
- `pair.kind 0` = the game's own pairing again; readouts `pair.same / .copy / .left / .odd / .uid`.

Two things had to follow:
- **The reload's spare.** With two guns of a kind the second one now always IS the hidden left gun, so the hip found no
  spare (b102: `reload.spares` 0 with two 1911s). The readout counts the left gun of the same kind as a spare, after the
  ones in inventory 0 (b103).
- **It keeps one round** (b104): a hand reload never takes the hidden gun's last round, because what the game does with
  an empty left gun is not known. Seen: 7 rounds gave 3 and 3, then stood at 1 and the hip said "no spare".

Desk test `tests/pair` 13 checks; all 24 desk tests pass `[verified-numerically 2026-12-26]`.
New live checks: `dk_pair.py` (each pistol from the wheel, ten more switches: the hidden gun is the right gun's kind,
every pistol stays on the wheel, the number of items carried does not grow) and `dk_refill.py` (three shots, B, the hand
reload, the gun full again; the hidden gun never empty).

What the copies do: each lone kind gets one copy the first time it is held (7 items became 9 with three kinds), and
after that the same copy is used again: ten more switches, still 9 `[verified-live, n=4 runs]`. On b101 the count grew
(uids up to 28 in one run): this is most of DRK-015's "extra pistol".

The builds on the way (test copies only, never installed): b102 the hook (bf6725ce97af), b103 + the spare
(447d3ba9c248), b104 + the last round kept (b79b92fe2da2), b105 + the player only (bccd698f95bb).

**The runs of b105** (`build-test-b105`, exe bccd698f95bb) `[verified-live 2026-12-26, simulator, n=2 whole passes]`:
`dk_refill.py 4`, `dk_pair.py`, `dk_dc.py` whole and `dk_slots.py`: 0 failed, twice, each pass on a fresh start of the
level; `pair.same` 13, `pair.copy` 2, `pair.odd` 0; no pairing line for another character's gun. `dk_slots.py leave`,
a restart, `dk_slots.py kept`: PASS (n=1). The control: `dk_pair.py` on `build-test-b101` fails 13 lines (the SO2 off
the wheel, a 12-round gun hidden beside the .50).
One line failed once and is NOT explained: in the `leave` run, started seconds after the level was live, the first
wheel pick of the assault rifle left the hand empty ("B held, aimed, let go: (13, 20) in hand (0, 0)"); the same line
passed in the eight other runs of tonight (b101 three, b102 to b105 five). The rifle's number is not one the hook
touches. What that run's log shows `[measured, n=1]`: the wheel named the rifle ("slice 4 = Assault rifle"), no equip line followed, and for the next seconds the two player-kind characters of the level's start disagreed: one held model 1021 (the rifle), the other model 0. Lead `[hypothesis]`: in the level's first seconds (the boat film) two Jackies are live, the readout was of the one and the gun went to the other (F-364's family). A check should wait about 20 s after the level is live.
**Installed as `build-home-xr-b105`**, saved `DRK-066/v0.1.0-b081`, 03:42. `build-home-xr-b101` stays beside it.

## 4. Port b100: the memory uploads moved in front of the draws (DRK-011) `[measured 2026-12-26, simulator, n=1 each]`

`build-test-b100`, NY3_Mansion, standing still, read 80 s after the level was live, `DK_UPLOAD_STATS` on:

| | switch off | `DK_HOIST_UPLOADS=1` |
| --- | --- | --- |
| pages moved in front of the draws | 0 of ~530,000 per 200 submissions | all of them |
| state changes of the buffer between draws | ~58,000 per 200 submissions | 0 |
| eye pairs a second (last 12 readings) | 60 to 65 | 50 to 59 |
| game frames a second | 119 to 132 | 108 to 119 |

So the rules let every upload through and every state change is gone, and the frame rate did not go up (it read lower,
one run each, the recorder running in both). By the note's own table this is "most moved, frame rate the same: the state
changes were never the cost". The first measurement of the counts themselves: about 340 requests and 290 state changes a
submission.
Repeated in the other order (switch on first, then off): on 51 to 59 eye pairs a second, off 61 to 66
`[measured 2026-12-26, n=2 each, both orders]`. So with the switch on it is about a tenth SLOWER, not faster. The lead
is closed: the switch stays off (it is off unless `DK_HOIST_UPLOADS=1`), SDK patch 22 stays in the tree as the
measuring tool (`DK_UPLOAD_STATS`). The per-draw cost is in the draws themselves; next by the note of 2026-12-25b:
fewer draws (the velocity pass, the depth pre-pass).

## NOT established
- Nothing of this was worn. The ten slots, the wheel on B and the pairing are simulator results.
- Why the game's own search skipped a same-kind gun in some runs (the reader: flag bits 0x00080000 / 0x8 of + 580).
- What the game does with an EMPTY left gun (avoided, not answered).
- Whether a level loaded with a different-kind partner already in inventory 2 keeps it until the gun is put away once
  (the reader's reading; not run).
- Whether the player's own pairing at the very first tick of a level can come before `PlayerRpg` knows the player
  (then that one pairing is the game's own; the next put-away mends it).
- The magazine drawn in the left hand is cut from the hidden left gun's model: with a same-kind partner it is now always
  the right gun's own magazine `[hypothesis, not looked at]`.
- The recorder's refusal to start (F-675): cause not known, cured by restarting it.
