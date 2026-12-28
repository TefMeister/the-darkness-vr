# Timings' game half: how the game plays a shot, the flash's clock, and one time scale (DRK-039, the Timings tab)

2026-12-28, the static reader beside a live session. The game was not touched. Speaks to
`engine-research/2026-12-28-body-length-and-timings-plan.md` section 4, and to ENGINE-DOSSIER 6p and 6x. Port code as of
commit 1e32d4d (b122).

## In plain English

1. **Yes, the game's own fire animation moves the slide, bolt or handle**, on every gun but the combat shotgun's pump. The
   exact curve of each gun is in the game's files; the table is below. Peaks from the files match the three measured live.
2. **Found on the way: on the two pistols that matter most (1911 and .50) the port's own slide and the game's make a double
   stroke.** Ours goes back at once and is home by frame 6; the game's starts at frame 3 to 4 and is furthest at frame 7 (1911)
   or 14 (.50). Drawn together: back, nearly home, back again. The fix is the same table: use the game's curve, not ours.
3. **Holding the slide on frame f: draw it from the table.** The game's animation time is just "now", so freezing it is
   possible too, but it does not hold once the game has left the fire state.
4. **Holding the flash on frame f: one hook, one frozen number.** The flash's age is worked out from the time handed in at
   draw. Hand in "the moment of the shot + f/60" and the whole flash stands still.
5. **There is one time scale, and the game uses it itself** (0.75 on some close kills). It slows body, guns, flash, smoke
   and fire rate together; the head, the hands and our own shot clock keep real time.

How sure: read from the generated code, and the numbers in (a) read out of the game's own animation files. Nothing here was
seen live by me; what the live session measured is named as such.

## (a) The held gun's animation

**The machinery** `[inferred-static 2026-12-28]`

- The guns have an animation graph instance of their own at character data (`*(character+396)`, "CD") **+464**; the body's is
  +64. Record A (right gun) is CD+9760, record B (left) CD+9872; record +0 = that graph, record +60 = the token: 0 right, 1 left.
- `sub_821D4BC8(..., r8 = &now, r9 = animation state, ...)` -> `sub_821D3DA0(record, skeleton, state, item matrix, world, &now)`
  -> `sub_82428238(graph, &context, token, layers, &count)` (which sequences, at what time, how strongly) -> the bones by `sub_824220E8`.
- **CORRECTION to dossier 6p:** the last argument of `sub_821D3DA0` is **now** (game seconds, a double), not "the item's
  animation time". A state's place in its sequence = (now - entered) x (sequence speed x state speed) + offset, never below 0.
- **What starts it:** the character's animation event -> `sub_8215DE18` sends message 4152 -> `sub_82162060` -> graph impulse
  {5, 0} by `sub_8242BD30(graph, &time, &impulse, token, 0)`, and right after it the item is activated (`sub_82323DB8` -> ... ->
  `sub_82325CA8`, where the port's shot clock starts). **So the fire animation and our clock start in the same tick.** The
  animation can be drawn up to a tick (2 of our frames) late against ours `[hypothesis]`.
- Just before, `sub_8219B860` writes the rounds in the gun into the graph (property +4); that fits the separate "last shot"
  and "empty" sequences below `[hypothesis: that this property picks them]`.
- **CORRECTION to the 2026-12-27 reload-sounds note:** "item animation 36" (`sub_822C26C8(item, owner, 36)`) is no animation.
  The 36 is a wait in ticks (item+556 = now + 36). The rate note of the same day has it right.

**The curves** `[measured from the files]`: key times in frames of 1/60 s after the graph's own speed, and how far back along -x
in model units. Read from each gun's graph (`ag2weapon_*.xah`, which sequence at what speed) and sequence file (`.xsa`).

| Gun (bone) | Speed | Fire: {frame, units back} |
| --- | --- | --- |
| 1911 (2) | 1.5 | {0,0} {2.7,0} {4,0.06} {5.3,0.60} {6.7,1.53} {8,1.39} {13.3,0.18} {14.7,0.04} {16,0} |
| .50 (3) | 1.0 | {0,0} {4,0} {8,0.36} {12,1.93} {14,2.29} {20,1.13} {22,0.53} {24,0} |
| SO2 (2) | 1.0 | {0,0} {2,0.82} {4,1.00} {6,0.31} {8,0} |
| SMG (2) | 1.0 | {0,0} {2,2.25} {4,0} |
| Assault rifle (3) | 4.0 | {0,0} {8.1,2.13} {14.4,0} |
| Tactical rifle (3) | 1.0 | {0,0} {32.5,2.13} {57.5,0} |
| Riot shotgun (1) | 1.0 | {0,0} {2,0.81} {4,1.63} {6,2.00} {8,1.63} {10,0.81} {12,0} |
| Combat shotgun, pump (3) | 0.8 | never moves on a shot; only in its two reloads |
| Combat shotgun, cover (2) | 0.8 | {0,0} {2.5,2.60} {5,3.00} {7.5,0.55} {10,0} |
| WW1 rifle (2) | 1.0 | {0,0} {62,0} {64,0.56} {68,1.68} {70,2.24} {72,1.68} {76,0.56} {78,0} (the bolt, a second after the shot; turns too) |

- The 1911's last key is 0.04 in the file, not 0; I wrote 0 so a held gun ends home.
- **Check against live:** the session measured 1911 1.53, SMG 2.24, assault rifle 2.11, combat shotgun 0 `[measured
  2026-12-28, n=1 each]`. The files say 1.53, 2.25, 2.13, 0.
- **Last round** (stays back): 1911 1.21 by frame 6.7 then held at 1.61; .50 2.40 by frame 6; SO2 1.05 by frame 7.5; SMG 2.25 by
  frame 2; assault rifle 4.32 by frame 4; riot 2.01 by frame 6, held at 1.92; combat shotgun's cover 3.06 by frame 4.
- **The two rifles share one fire sequence** (`Rfl_Com_Fire`, 0.958 s); the assault rifle's graph plays it four times as fast.
  At speed 1 the tactical's handle would drift back for half a second on each shot. That is what the file says; look at it live.
- Straight lines between keys and full strength from the first frame are my assumption; the matching peaks support it.
- **Not covered:** the revolver (its file is an older format my reader does not take), the Mauser (its graph was not looked
  up), and the two Darkness guns (nothing slides; only turning bones).

**The double stroke** `[verified-numerically]` from `vr_shot_clock_logic.cpp` (kSlide, travel 1.6) and the table, as
`max(ours, game's)`, which is what `SlideBack` + `Want` draw; **not seen live:**

| Frame | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 10 | 12 | 14 | 16 |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 1911 | 0 | 0.80 | 1.60 | 1.60 | 1.07 | 0.53 | **1.06** | **1.50** | 1.39 | 0.93 | 0.48 | 0.11 | 0.04 |
| .50 | 0 | 0.80 | 1.60 | 1.60 | 1.07 | 0.53 | 0.18 | 0.27 | 0.36 | 1.15 | **1.93** | **2.29** | 1.90 |

The SO2, SMG and riot shotgun come out as one stroke. The rifles are left out by `LoadsItself`, rightly: the game moves them.

**What to build**
1. Replace the one built-in slide by the table, per gun (frames and units, no `kick.travel`). On an ordinary shot either draw
   nothing of ours (the game does it), or keep `max(0, want - game_back)` with the same curve, which adds almost nothing.
2. With FIRE held on frame f, `want` = the table at f. No game animation is needed for that.
3. Not advised as the main way: a frozen `now` into `sub_821D3DA0`. It is a pure function of `now` and the playing states,
   but the states come and go on game time, so it holds only while the fire state is still listed `[hypothesis]`.

**Live check:** one ordinary 1911 shot, the slide's drawn position per frame: today two humps, after the change one.

## (b) The muzzle flash's clock

`[inferred-static 2026-12-28]`

- `sub_8232BD90` sends the owner message 4266 twice; `sub_8214D938` (at loc_82153620) hands it to `sub_821D3D08(record, &goal, -, &now,
  speed)`: first "jump to 0", then "run to 10,000,000 at 1.0 a second". So the flash's age = game seconds since the last shot.
- The clock lives in the record: +8 from, +16 to, +24 set at (doubles), +32 speed (float). Read by `sub_821D3C90(out, record,
  &now)` = from + (now - set at) x speed, never past `to`; before `set at` it gives `from`.
- The record is copied whole from the game's side to the drawing side whenever it changes (`sub_821D3EE0` / `sub_821D4268`), so
  a value written into the drawing side's record does not last. Do not write there.
- **Drawing: `sub_821D4E18(record, map, engine, ..., r8 = matrix, r9 = &now, ...)`.** It only reads `now`: the effect gets
  age = `sub_821D3C90(now)` and time = now; the list of timed effects at record+80 (`sub_821D5360`) uses now minus its own start.
- **To hold frame f:** hook `sub_821D4E18`; for the player's record, point r9 at our own double = `record+24` + f/60 and call the
  original. Age becomes f/60 and "now" agrees with it. Nothing is written, so nothing has to be put back.
- The effect model (`CXR_Model_EffectSystem`, table 0x82087858, drawing at +176 `sub_824DC0B8`) fills its working block from
  those two times at every draw and I saw it keep nothing from an earlier frame. Its single layers' own code was not read, so
  "the smoke stands still too" is `[hypothesis]`. It draws nothing once the age is past the effect's length.
- The muzzle **light** is separate: the same message writes tick + 2 at CD+9732 (right) / +9736 (left)
  `[hypothesis: that this is the light]`. It will go out while the flash is held.

**Live check:** hold frame 2 after a shot, two pictures a second apart: star the same in both; then the same with the smoke.

## (c) One time scale: yes

`[inferred-static 2026-12-28]`

- World object (server and client alike): +408 tick, +412 game seconds a tick (never changes), +416 ticks a second, **+424 the
  scale**, +420 = +412 / scale (real seconds a tick). The client also has the sound's own scale at +836.
- The game loop `sub_820F68D8` runs a tick each time +420 real seconds have passed; the drawing gets the fraction from the same
  number (`sub_820F9600`); the client's own clocks multiply real time by +424. So everything in the world slows together.
- **How the game sets it** (server info value `TIMESCALE`, text at 0x82064908):
  `cfg = server->vtbl[504](server)` (`sub_82411A48`); `sub_8275D4F8(cfg, 0x82064908, f1 = scale, r6 = 6)`;
  `server->vtbl[144](server)` (`sub_82412260`: sets +424 and +420, passes it to every client). Offsets are bytes into the table.
- **It has no lower limit there: never pass 0.** The client takes at least 0.01 (`sub_824A6898`) and takes it anew with each
  packet, so writing the client's +424 by hand is undone.
- The game does this itself: `sub_82184D88` (from `sub_8211C540`, on some close kills) sets 0.75, `sub_821A0468` puts 1.0 back.
- **Where the port should do it:** at the end of its existing hook on `sub_8211C540` (`vr_holsters.cpp`): the game's own thread and
  place for this. Only for the player's character, only when the wanted value changes, and leave the game's 0.75 alone while
  ours is 1.
- Dead ends: the console command `timescale` works only when client+7020 is 2; `timeleap(1)` is not a time scale.

**Cautions** (`[hypothesis]` unless marked)
- Our shot clock runs on real time: multiply it by the scale, or the kick ends long before the slide and flash do.
- At 20 % a tick lasts about 167 ms `[verified-numerically]`: a quicker trigger tap may be missed. Stay at 10 % or above, and do
  not hold a shot by a tiny scale; (a) and (b) do that properly.
- Sounds slow with it. Put 1.0 back when the app goes, and before a save or a level change.
- Not checked: whether the value goes into a save, and how it sits with DK_EYES_ONE_STEP's replayed clock.

**Live check:** set 0.2, count ticks a second at world+408: 30 becomes 6; set 1.0: 30 again.

## What was read and what was not

Read: every function named above, the graphs and sequence files of nine guns and the two Darkness guns' (kept in scratch, game
data, not in the repo). Not read: the effect layers' own drawing, which transition ends the fire state and when, what the
0x100 flag on every fire layer means, and the revolver's and Mauser's files.
