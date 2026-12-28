# b135 to b139: slower rifles, the sound of the hand on the gun, stick presses, the journal's tab, the wheel round the hand (2026-12-28, `/lm`)

Pretend headset only (OpenXR Simulator + VR Bench, NY3_Mansion). **Nobody has worn any of it.** Installed stays b116.

| Build | What | Feature | Starts |
| --- | --- | --- | --- |
| b135 | the rifles and the SMG fire slower (`rate.assault` 7, `rate.tactical` 6, `rate.smg` 10 shots a second; 0 = the game's own) | DRK-081 | on |
| b135 to b137 | magazine out, magazine or round in, slide / bolt / pump back and home, the dry trigger: the game's own sounds at the gun (`sound.on`) | DRK-079 | on |
| b138 | the sticks clicked in open no wheel (`wheel.sticks` 1 = as before); B held still does | DRK-085 | off |
| b138 | the journal opens on the tab it was closed on (`journal.remember` 0 = the game's own choice) | DRK-087 | on |
| b139 | the wheel opens round the hand whose button it was, facing the eyes; the hand moved out of the middle picks (`wheel.at_hand` 0 = as before) | DRK-086 | on |
| b139 | the wheel no longer stands where the room was once centred | DRK-071, DRK-074 | always |
| b138 | the revolver's cylinder three times as loud (`3@name` in the sound table) | DRK-079 | on |

## Fire rate `[measured 2026-12-28, simulator, n=1 a gun]`

- **The port never fired too fast.** b134: assault rifle 10.3 shots a second, tactical 7.6, SMG 15.7, one round a shot, 30 game ticks a second:
  the game's own pace (`dk_rate.py`).
- b135: 7.2 / 6.0 / 10.0. A magazine lasts 2.6 / 3.8 / 2.7 s, before 1.8 / 3.0 / 1.8. The gap is a whole number of ticks, so the steps are coarse:
  15, 10, 7.5, 6, 5 a second; a rate between two is made by mixing them.
- Not looked at: whether the gun's own fire animation and sound suit the slower pace.

## Sounds of the hand on the gun

- A name gets its number from the level's sound list. **The list is closed once the level is loaded: a name that is not on it can be opened by
  hand and gets a number, but stays silent**, the wave was never loaded (`$fol_wea_aut_01`, `$fol_wea_sgload_003`, 10 plays each).
  `[verified-live 2026-12-28, simulator]` So a step may name two sounds, `first|second`; the second is one every level has.
- Heard by recording the PC's own sound (`dk_sounds.py`, 5 plays a name): 16 of 17 names 10 to 30 dB over the room; the revolver's cylinder only 5.5
  (three times louder in b138: 15 dB). From the hand: 8 to 9 dB between the ears with the gun to one side, quieter with distance. The dry click
  has no place of its own: the same in both ears.
- **Seven guns reloaded by hand on b137 (`dk_reload_all.py`, assault, tactical, SMG, combat and riot shotgun, revolver, .50): each step gave
  exactly one sound, the right one, in the right order** (log `[SOUND]`, n=1 a gun). The 1911 run alone on b138: the same. The Mauser cannot be
  heard in this level: its model belongs to the Otherworld (it passed its reload there on b108); owed in OW1_Cannon.
- b135 played nothing: its guard compared the world's table with two addresses read from the file; the running game has another one. b136 checks
  the entry it calls (+728 = 0x824132D0) instead.

## Journal and stick presses

Reading: `engine-research/2026-12-28-reader-journal-and-stick-presses.md`. Run on b138 with `dk_tabs.py` `[verified-live 2026-12-28, simulator]`, 0 fails:

- Either stick clicked in for 0.6 s opens nothing; B held opens the wheel.
- The game's own choice is as read: closed on INVENTORY / MAP / DARKNESS it opens INVENTORY / INVENTORY / DARKNESS. Ours: 6 of 6 on the tab it
  was closed on, two of each. MAP as the first page draws whole.
- In the headset the pages are turned by either stick, left and right. (The D-pad pressed over the bridge turned nothing; there is none on a Quest.)
- The tab is remembered until the game is closed, not across a restart.

## The wheel round the hand (b139)

- **Why it stood wrong (DRK-071, DRK-074):** the head and hands the port works with are turned back by what the body turned by itself
  (`vr_body_turn.cpp`), but the headset hangs the picture in its own, unturned room. The wheel now works in the headset's own room
  (`dkxr::LastHandsInRoom`). Anything else ever hung there needs the same.
- `dk_handwheel.py`, 0 fails, the head straight and turned 100 degrees in the room (the body turned 98 after it) `[verified-live 2026-12-28, simulator,
  n=2 runs]`: middle within 0.6 mm of the hand, facing the eyes, every slice lit by moving the hand 10 cm that way, nothing lit in the
  middle, let go there nothing changes, a gun picked comes; the same round the left hand for the powers. The middle ends 5 cm out.
- `dk_wheel.py`'s hands now move out of the middle instead of pointing (AT_HAND); `dk_dc.py` and `dk_slots.py` use it, not run again yet.

## Traps

- `dk_kick.put` reads the value back, so it fails on switches that reset themselves: `K.say(name, value)` for those.
- A window of 0.7 s after a sound counted its own tail as the silence: 1.2 s.
- A test of the ears needs a sound with a place: not the dry click.
- An angle worked out by acos from three printed decimals reads up to 2 degrees where it is 0: use atan2 of the cross and dot products.
