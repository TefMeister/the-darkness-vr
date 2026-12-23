# 2026-12-11 reader: "Next steps 3: Moves" (the magazine's path on the slider), the change plan

From: the /lm session's background reader (read only, nothing built, nothing run).
For: the next build of Enhanced VR Presence (app) and of The Darkness port. Source: `enhanced-vr-presence/docs/PORTING.md`
("What is left" -> Moves; "Next steps" 3). Line numbers are as read on 2026-12-11 (app at de66172, port at 254841f,
Visceral RE8 at 245b690).

## The short of it

- **Village's mod needs no change.** It already reads ANY gun number and ANY move name from tracks.json, and the
  move's own "steps" (`rebuild2/native/src/puppet.cpp` `read_track` 167-191, `track_of` 228-252: the gun from
  `gun_number()`, the move from evp.json's "move") `[inferred-static, read 2026-12-11]`. The fixed words are only in
  the APP.
- **The app**: the gun and the move come from the state file (`"moves"`); with no `"moves"` (Village's mod today) it
  falls back to exactly today's behaviour (gun 3046, "mag-insert", 60 steps, the LEMI's first frame).
- **The port** names `mag-insert` on its three magazine pistols, reads tracks.json for the gun in hand, and while the
  app holds the move it puts the right gun's OWN magazine bone on the key-frame path and the left hand on that
  magazine. No ammo is touched by the app's move.

## (a) The app (C#, `enhanced-vr-presence/app/`)

The state file gains (written by the game, optional):

    "moves": [ { "id": "mag-insert", "steps": 60, "label": "Magazine insert",
                 "from": [x, y, z], "ends": ["AT THE MOUTH", "SEATED"] } ]

`from` = the default first frame in metres in the track's own axes (x = the gun's LEFT, y up, z front: the same as
Village's tracks and the port's zones.json), used only when tracks.json has no such move yet. `"moves": []` = this gun
has none. No `"moves"` key at all = the old rule.

1. **Link.cs**
   - new `class MoveSeen { string Id; int Steps; string Label; double[] From; string[] Ends; }` beside `ZoneSeen` (21-26).
   - `GameState` (28-51): `public List<MoveSeen> Moves;` (null = not said).
   - `Read()` (195-239): parse "moves" next to "tabs" (215-216); a bad entry is skipped; steps clamped 1..600 (the mod's
     own clamp).
   - `EnsureTracks()` (241-261): KEEP as is (Village-only, 3046 / mag-insert; the tests at Program.cs 49-56 and
     220-221 keep passing). ADD `EnsureTracks(string gun, MoveSeen m)`: same never-overwrite rule, any game, writes
     `{"steps", "start" = m.From, "end" = [0,0,0]}` under `gun` / `m.Id`; does nothing when `m.From` is null.
   - `STEPS` (242) stays as the fallback (60).
2. **Tracks.cs**
   - line 25 `GUN = "3046", MOVE = "mag-insert"`: keep as the fallback constants; add instance fields
     `public string TrackGun = GUN, TrackMove = MOVE; public int TrackSteps = STEPS;`.
   - `MoveOf` (31-35): instance (or takes gun, move) and uses TrackGun / TrackMove.
   - `KeysOf` (44-68), `Finish` (109-116), `SetFinish` (117-124), `AddKey` (127-132), `RemoveKey` (135-140): every
     `STEPS` -> the move's steps (the file's "steps" when there, else TrackSteps). Village's file has 60, so nothing
     changes there.
3. **MainWindow.cs**
   - `Tick()` 397-401: after `state = link.Read();` a new `PickMove()`: the move list = `state.Moves` when given; else,
     Village only, `[mag-insert, 60, the LEMI's from]` when `state.Gun == 3046`, else none (today's rule). It sets
     `link.TrackGun = state.Gun.ToString()`, `TrackMove`, `TrackSteps`; on a NEW gun or list it calls
     `EnsureTracks(gun, m)` per move, sets `slider.Maximum`, `marks.Steps`, the slider's end words and the move
     button's text; a move running when the gun changes is let go (`LetGo()`).
   - `StartMove` 245: `link.Move = "mag-insert"` -> the picked move's id.
   - `SetStep` 304, `Refresh2` 445 / 457 / 472: `Link.STEPS` -> `link.TrackSteps`.
   - `Refresh2` 421: "(step 1 knows the LEMI only)" -> the named moves, or "this gun has no moves"; 419-420 The
     Darkness's "no moves yet" -> the same words.
   - `Refresh2` 437-438: `state.Gun == 3046` -> "a move is picked" (`ready`); for Village with no list this is still
     exactly gun 3046.
   - `Tick()` 403, the retake ("lost"): keep it to a game that sends no "moves" (Village's mod), OR rely on the port
     writing an honest "mag" (below). Without one of the two, a port that says puppet true + mag 0 during a move would
     get "take" every 0.6 s `[inferred-static]`.
4. **Shell.cs** (the timeline band): 148 the button's text from `label`; 153 `LAST` -> `link.TrackSteps`; 154 the
   frame label; 162 `marks.Steps`; 167 `slider.Maximum`; 168 `LeftText` / `RightText` from `ends`. A second move per
   gun later = one "MOVE: <label>" cycle button beside it (the THEME button's pattern); not needed for step 3.
5. **Setup.cs**: SAVE SETUP already cuts tracks.json per gun number (`Cut` 70-86): nothing to change. `GunName` 43-46
   could take `state.GunName` for The Darkness (cosmetic).
6. **Program.cs (self-test)**: keep 49-56 and 220-221; add: a Darkness state naming `mag-insert` with a `from` on gun
   124 -> tracks.json gets `"124": {"mag-insert": ...}`; a second call never overwrites; Village state with no list,
   gun 3021 -> no move picked; a 30-step move reads keys up to 30.

## (b) The port's state file (`vr_evp_link.cpp` `WriteState`, 162-218)

Today it writes `"step":0, "steps":0, "mag":0` and no moves (184-185) `[read]`.

- **Which guns have a magazine reload** (`vr_gun_table.cpp` 21-33, `vr_hand_reload.cpp`) `[read]`: only the three
  `kPistol` guns have a LIVE well ("magazine") zone: gun_1911 "the pistol (1911)", gun_50cal "the .50 pistol",
  gun_so2 "the SO2 pistol". SMG / rifles have a magazine zone placed but not live; revolver, Mauser, shotguns and the
  WW1 rifle none. The B eject is item number 1 only (`kPistolNumber`). The magazine seen MOVING is the 1911's alone:
  `vr_gun_model.cpp` `IsPistol` (173-188) tests the 1911's 5 bones and pivots.
- **Add** (one helper, `MovesJson()`): `dkgunmodel::HeldGun(nullptr)`; a `kPistol` gun ->
  `"moves":[{"id":"mag-insert","steps":60,"label":"Magazine insert","from":[0,-L,0],"ends":["AT THE MOUTH","SEATED"]}]`
  with `L` = one magazine length in metres (4.3 world units, the 1911's magazine bone, `vr_gun_model_logic.h` 14, over
  `ik.scale`, about 0.109 m), straight down the handle (the `up` row the dock already pushes the magazine along,
  `vr_gun_parts.cpp` 112) `[inferred-static; Village's tuned LEMI start is -0.001 -0.115 -0.023, the same size]`.
  Any other gun or no gun in the table: `"moves":[]`.
- **Echo what is true**: `"move"` (the app's move while held), `"step"`, `"steps"` (60 while held, else 0), `"puppet"`
  true while the app's move holds the hand, and `"mag"` in Village's codes (0 seated, 2 in the left hand, 4 out of the
  gun, 5 going in): 2 while the app's move holds it (keeps the app's retake quiet), else from `dkreload::Look`.
- The head buffer (183, 360 chars) is near full: put the moves in their own string, as places / spots are.
- Tracks are keyed by the gun number the state says (`"gun"`, the held-item record's model, e.g. 124 for the pistol,
  PORTING step 7). Whether the three pistols have different numbers is not read `[unknown]`; either way works.

## (c) How the port applies a key frame while the app's HOLD drives the step

The app writes `"puppet": true, "lg": true, "move": "mag-insert", "zone": "", "step": n` (and `cmd` "take" / "letgo")
every 30 ms; FLY only moves the camera, the step is the slider / Q-E / the controller buttons `[read: Link.cs 146-168,
MainWindow 245, 304]`.

1. **Read the words** (`vr_evp_link.cpp` `TakeHold` 124-134): today only `zone`. Add a `FindNumber` for "step" (the
   one in `vr_zones_link.cpp` 115 is the model) and `FindText` "move". `puppet && move != "" && zone == ""` (Village:
   a zone wins over a move) -> `dkgun::AppMove(true, step)`; stale or anything else -> `AppMove(false, 0)`.
   "take" / "letgo" need nothing: the app's move is a look-and-tune puppet and never moves rounds.
2. **Read the track**: a small pure-logic pair `vr_move_track.{h,cpp}` + `tests/move_track/` (the port's habit): the
   same rule as Village's `read_track` / `track_at` and the app's `Tracks.cs` `KeysOf` / `At` (keys sorted, straight
   between neighbours, the old start / end = keys at 0 and steps, "finish" kept). The file thread re-reads
   tracks.json when its write time changes (as `vr_gun_poses.cpp` does with pose files) and hands the hand thread
   `off` = the place at `step` (metres, x left, y up, z front).
3. **The left hand** (`vr_one_gun.cpp` `DockStep` 344-473): next to the app zone hold (349-357), while `AppMove` is on
   and the gun's well is on (`g_eff_on[kWell]`): turn `off` into the port's rows exactly as `ZoneSet` (295-304) does,
   `right = -x*u, up = y*u, back = -z*u` (u = `g_units_per_m`), and put the left controller at
   `well spot + off` along `right_ax`. Run `Parts::Step` with `in.grip = false` (the move owns the hand; the dock
   must not catch it or work out its own well_in), then lay the hand's axes on the gun with a turn taken once at the
   move's start (as a dock takes `rel_`, `vr_gun_parts.cpp` 53-54), and let `DockAxes` (512-518) answer true while
   the move holds (today it answers only when docked). Seat (`off` = 0) = the hand where the well zone holds a
   seated magazine now, so the frames line up with play.
4. **The magazine seen** (`vr_gun_model.cpp`, `vr_gun_model_logic.{h,cpp}`): `dkgm::In` gains `track_on` and
   `track_off[3]` in the MODEL's space; `dkgm::Step` (6-36): while `track_on`, `right[kMagazine].off = track_off`,
   `right_changes = true`, `left_draw = false` (the right gun's own magazine bone is the magazine in the hand, so no
   second pistol is needed: today's left-hand magazine is drawn only when a second pistol is carried, 558-578).
   `DockStep` converts the rows offset to the model with the learned place, `off_model[a] = sum_k rows[k] *
   rel.rot[k][a]` (`dkgunmodel::HeldGun(&rel)`, `dkgt::Sane`), and hands it over with a new
   `dkgunmodel::NoteMagTrack(on, off_model)` beside `NoteParts` (467). Not sane = the hand only, said in the text.
   This makes the 3D path visible (Village's lesson: "only slide straight in and out inside the chamber") instead of
   the 1D `well_in`. `well_in` itself is then reported as -1 during the app's move.
5. **The other two pistols' magazines**: `IsPistol` could take the bones from `vr_gun_table.cpp`'s `pivot_bone`
   (the .50: slide 3, magazine 4; the SO2: slide 2, magazine 3) instead of the fixed `dkgm::kSlide` / `kMagazine`
   `[inferred-static]`. Until then the .50 and the SO2 get the hand on the path but not the magazine moving.
6. **Slide travel (a second move, later)**: `"slide-rack"` on the pistols, keys' z only (back = -z), the slide drawn
   at `clamp(-z*u, 0, travel)` through the existing `NoteParts(slide_back, ...)`, the hand at the slide spot plus that
   travel along the back row (`vr_gun_parts.cpp` 111's rule). The app needs only the move picker for it.
7. **In play (later, Village's b211 equivalent)**: `Parts::Step`'s `in_share` 0..1 mapped onto the track's steps
   (and "finish": past the flag the game seats it). Not part of step 3.

## What was measured vs inferred

- Read from source (2026-12-11): every app line above; Village's mod reading any gun / move / steps; the port writing
  step 0 / steps 0 / mag 0 and no moves; `TakeHold` taking only a zone; `well_in` and `slide_back` being single
  numbers fed to the draw by `NoteParts`; the left-hand magazine needing the second pistol's record; the pivot test
  being the 1911's; which guns have a live well.
- Inferred, not run: the app retake storm without an honest "mag"; the default first frame's direction and size; the
  rows-to-model conversion through `rel`; the .50 / SO2 bone numbers being usable by the draw; that `in.grip = false`
  plus `DockAxes` true is enough to keep the dock's own rules out of the app's move. Nothing here has been built or
  run.
