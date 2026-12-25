# Deep check: findings

One list, worst first: crash or lost save, wrong in play, slow, leftover. Written by `/dc`, which only reads: nothing
here was seen in a run unless its line says so. A line leaves the open list only as **fixed in build N**,
**cleared: why**, or **kept on purpose: whose words**. Owner: the game's next `/pd` or `/lm`.

CERTAIN = every step was read in the code. SUSPECTED = one step is not proven; the cheapest test that decides it is named.
Files are under `dev-archive/port-project/src/` unless said otherwise; line numbers are those of commit `b0235fe`.

## Open

### Crash or lost save

Nothing found in the files read.

### Wrong in play

- **DC-001 · CERTAIN · the magazine drops out when a menu is closed with B** `[inferred-static 2026-12-23]`, its timing
  `[measured, kept logs, n=5 of 5]`
  ✅ **fixed in build b096** `[verified-live 2026-12-24, simulator, n=3; the old build b095 fails the same check 3 of 3]`:
  the journal closed with B three times, `reload.ejects` stayed; a B pressed in the level still ejects. `LevelB` in `vr_quest_controls`.
  What the player would see: with a pistol in hand, closing the pause menu or the journal with B throws the pistol's
  magazine on the floor (or into the left palm if that hand is at the well with LG held).
  Where: `vr_bridge.cpp` 468-469. In a menu the eject does not own B, so `NoteB(false)` is told every read. The menu
  closes on the press itself, the level is back while B is still down, and `NoteB(true)` then looks like a new press.
  Trigger: closing a menu with B. All five times that happened in the kept logs (four runs, two of them wears, b039 and
  b050) the level was back 11 to 19 ms after the press, with B still held for another 65 to 290 ms. Those runs are older
  than the eject (DRK-025), so the drop itself has not been seen.
  Prove: pretend headset, 1911 in hand, open the journal, close it with B: `reload.ejects` must stay as it was.
  Cure: a B that was already down when the level came back counts for nothing until it is let go.
  The same press also sends the game its own reload with any other gun (the kept logs show it): harmless, same cure.

- **DC-002 · CERTAIN · the right hand keeps pointing the old way after a long gun held in both hands is gone**
  `[inferred-static 2026-12-23]`
  ✅ **fixed in build b096** `[verified-live 2026-12-24, simulator, n=1; b095 fails it]`: the rifle put away with LG held,
  `two.active` 0, taken again 1. Its second half (the left controller out of sight) is NOT tested: the pretend headset has
  no switch for one controller; it goes through the same line of code.
  What the player would see: a rifle put on the shoulder while the left grip is still squeezed: the empty right hand
  stops turning with the controller and stays fixed in the world until another gun is in hand. The same freeze, with the
  rifle still in hand, while the left controller is out of the headset's sight.
  Where: `vr_one_gun.cpp` 699, the only line that ever clears `g_two_valid`, is in `TwoHandAim`, and `vr_hand_ik.cpp`
  380-382 calls that only with a gun in hand and both controllers seen. `TwoHandAxes` (vr_hand_ik.cpp 518) goes on
  handing out the last direction. No kept run put the gun away with the left grip held, so no log shows it.
  Prove: pretend headset, both hands on a rifle, `holster.want 0`: `two.active` must read 0.
  Cure: `DockStep`, which runs on every feed, clears it when there is no gun or a controller is missing.

- **DC-003 · CERTAIN · the "is the hand still?" check never says no** `[inferred-static 2026-12-23]`, the number of
  feeds `[measured, kept logs, 81 runs]`
  ✅ **fixed in build b096** `[verified-live 2026-12-24, simulator, n=1; b095 fails it]`: 5 s of swinging gave 0 samples
  (b095: 190), and held still the pose was back within 2.5 s. `vr_hand_still.h`, number test `tests/hand_still`.
  What the player would see: on a fresh install a gun can sit a little crooked in the hand for good, and the spots
  where the left hand docks can sit off after quick moves. Probably the cause of "a gun's learned place came out far
  off" (note 2026-12-23b).
  Where: `vr_one_gun.cpp` 541-553 compares the right hand with the last feed, not the last controller reading. The
  player has two tied hand objects and both are fed the same reading, so the second feed always finds "moved 0". The
  logs count up to 3.1 feeds a reading (b095: 2,166 feeds for 691 readings). `LastHandFrame` then lets the gun's place
  be learned from a moving hand, and `vr_gun_lineup.cpp` saves the pose of the 300th sample for every later launch.
  Installed copies that already have `dk_gun_lineup.txt` keep their good poses.
  Prove: pretend headset, the right hand swinging: `LastHandFrame` must answer no. A number test needs the check moved
  into a file without the SDK.
  Cure: compare only when the controller sample's `serial` has changed.

- **DC-004 · CERTAIN · only the first pistol carried can be taken out** `[inferred-static 2026-12-23]`
  🔧 **cure written in port b099 (2026-12-25), not run**: note `modding-notes/2026-12-25-every-pistol-can-be-taken-out-b099-built-not-run.md`,
  test `dk_dc.py pistols`.
  What the player would see: carrying the 1911 and the .50 (or the SO2), the wheel offers one pistol and the hip gives
  the 1911; the other one cannot be reached.
  Where: the game gives those pistols one item number (1). `vr_holsters.cpp` lists each number once and asks for a gun
  by number; `vr_wheels.cpp` 136-176 does the same. The route by exact item exists (`EquipUid`, `holster.want_uid`,
  tested 2026-12-22) and is only a test switch today.
  Prove: `give.item 15` beside the 1911, open the right wheel: one slice.

- **DC-005 · SUSPECTED · the hands let go of the controllers for moments when a third Jackie is about**
  `[measured, one kept log]`
  ✅ **cleared 2026-12-24: it is the game's own drowning film, not a fault.** Seen on pictures `[verified-live, b095, n=1]`: off the
  pier in NY3_Mansion Jackie drowns, the game plays a film with more than one Jackie and the camera flying round him, and the
  picks jump between three bodies at 48.8, 60 and 77 to 79 units. The b093 log has the same bodies, distances and rhythm, right
  after the free camera sent the body off the pier `[inferred-static]`. Head turned right round and back on the ground:
  0 refused, never let go (n=2). Not looked at: after loading a save.
  What the player would see: both hands stop following the controllers for about half a second, again and again.
  Seen: the b093 run on the pretend headset, 62 times in 140 seconds (42 s in all, up to 1.5 s each). It began within
  two seconds of the head being swung right round (the body turned after it by 178 degrees and took a step, DRK-028,
  never worn) and of a third body of the player's kind, with empty hands, showing up in the log. Not in b094 or b095.
  Where: `vr_hand_ik.cpp` `UpdatePick` / `OwnView`. The logs then show shoulders 55 to 73 units from the camera, past
  the 45 allowed on the ground plan.
  Not proven: which of the two causes it, what that third body is, and whether play makes one.
  Test: on the next pretend run turn the head right round in one go and read `ik.dist`; then the same after a death and
  after loading a save. More than two objects of kind `82061FE0`, or shoulders over 45 on the ground plan = the cause.

- **DC-006 · SUSPECTED · the "own view" limit is close to normal play** `[measured, one wear's log]`
  Looked at 2026-12-24 `[measured, simulator, b095 and b096, n=2]`: standing, turning, looking far up and down, crouched and
  kneeling (head at 1.1 m) 0 refused, 28 below the camera. A jump: 27 of 287 calls refused, the hands still fed. The first run
  forward came to 22.3 below, 2 above the limit: running stays the open case (both runs ended in the water, so no more is proven).
  What the player would see: a hand that sticks for a moment while moving.
  Where: `vr_hand_ik.cpp` 127, shoulders at least 20 units below the camera. In the b068 wear one of the player's two
  hand objects was refused outside the snake rides with 14.8, 15.0, 17.1, 18.0 and 19.4 (the log writes one line per
  4,000 calls, so there were more). The other object was still fed, so the hands were never both lost.
  Not proven: whether the refused object is the one that moves the drawn arms.
  Test: pretend headset, run, crouch, reload; `ik.own_refused` before and after, with a picture of the hand.

- **DC-007 · SUSPECTED · dead hands for one level** `[inferred-static 2026-12-23]`
  Since b096 the change is logged ("changed its kind ... (DC-007)"); nothing acts on it yet.
  What the player would see: after a level change the hands do not follow the controllers until the next one.
  Where: `vr_hand_ik.cpp` 190-203: a hand object's kind is read once and remembered by its address. If the next level
  puts Jackie at an address an ordinary person had, he counts as an ordinary person.
  Not proven: that the game reuses such an address. In 90 kept runs (7,699 objects) no address was logged with two
  kinds, but a remembered one is never logged again, so the logs cannot show it.
  Test: read the kind on every call and log a change. That is also the cure (one line).

- **DC-008 · CERTAIN · low · the magazine in the palm changes make with the gun** `[inferred-static 2026-12-23]`
  The 1911's own magazine is in the left palm and another pistol is taken: it becomes a fresh magazine for the new gun,
  and the rounds in it are forgotten. Where: `vr_reload_logic.cpp` 68-76, `WeaponChanged` leaves `magazine_` as it is.

- **DC-009 · CERTAIN · low · the hip can hand out a "magazine" for a gun the hand reload does not cover**
  `[inferred-static 2026-12-23]`
  With a long gun in hand and a second item of the same number carried, LG at the left hip fills the hand. Where:
  `vr_hand_reload.cpp` `LeftGripAtHip` and the fill in `GameTick` do not ask `Covered`. Matters for the long guns' hand
  reload: decide it there.

- **DC-010 · CERTAIN · low · a revolver out of sight counts as a hand-loaded pistol** `[inferred-static 2026-12-23]`
  For the first moment, or while it has not been drawn for half a second, a revolver or the Mauser can lose B or have
  its last round held back. Where: `vr_hand_reload.cpp` 85-89 (`gun < 0` answers yes).

- **DC-011 · SUSPECTED · low · rounds written to a gun that is already gone** `[inferred-static 2026-12-23]`
  `vr_holsters.cpp` 396 runs the reload before the list of carried items is read again (every 250 ms), so in the first
  quarter second of a new level a reload still waiting would write to the old level's address. Needs a magazine pushed
  home in the last quarter second of a level.
  Test: none cheap. Cure: read the list first, or drop the request when the player's character changes.

- **DC-012 · SUSPECTED · low · a spot puts away instead of taking out** `[inferred-static 2026-12-23]`
  `g_held` (`vr_holsters.cpp` 165) keeps the last gun when the game has nothing selected, so that gun's own spot would
  answer "put away". Not proven: that the game is ever without a selection in play.
  Test: log it once when it happens.

- **DC-013 · SUSPECTED · monitor only · a rifle swings to the real left controller** `[inferred-static 2026-12-23]`
  While the app holds the left hand on a long gun's front grip, `TwoHandAim` is still given the real left controller's
  place (`vr_hand_ik.cpp` 382). Test: app, assault rifle, hand on the grip row, move the left controller.

- **DC-014 · CERTAIN · test switch only · `holster.on 0` in play freezes the hand reload** `[inferred-static 2026-12-23]`
  An emptied pistol's trigger then stays held for good (`vr_holsters.cpp` 391 returns before the reload's own step).

### Slow

- **DC-015 · CERTAIN · the log fills up when two Jackies hold different guns** `[measured, kept logs]`
  Two lines for every drawn picture: up to 1,477 in one run (b093). Where: `vr_one_gun.cpp`, the `[GUN]` line keeps one
  memory for all bodies. Not seen in the wears since b061.

### Leftovers

- **DC-016 · CERTAIN · the headset start script in this repo is older than the installed one** `[measured 2026-12-23]`
  ✅ **fixed 2026-12-24**: the repo's copy is the installed one again.
  `dev-archive/build-scripts/dk_vr_headset_hands.ps1` stopped at port b043. It lacks `DK_VR_SHOT_AIM=2` (every shot along
  the barrel; the code's own default is 0), `DK_VR_HEADS` and the two test switches. Whoever builds from the repo gets
  another game than Tefa plays. Either bring the copy up to date or make 2 the code's default (the standing rule:
  change the default, not the script).
- **DC-017 · CERTAIN · `tests/snake_level` no longer builds** `[measured 2026-12-23]`: its stand-in lacks `lr` and `r6`,
  which `vr_snake_view.cpp` 146 uses.
- **DC-018 · CERTAIN · two switches aim along the wrong line** `[inferred-static 2026-12-23]`: `aim.gun` and `shot.aim 1`
  are given the gun's UP line as "where the controller points" (`vr_hand_ik.cpp` 520 and 524, `c[2]`), about 90 degrees
  off. Both are off and replaced by `shot.aim 2`: take them out or correct them, do not switch them on.
- **DC-019 · CERTAIN · unused names and old words** `[measured 2026-12-23]`: `AimRecFor`, `kInLineMax`, `kInMaxWords`
  (vr_bridge.cpp), `g_step_said` (vr_evp_link.cpp), `kStateIdle` (vr_heads_react.cpp), `F` (vr_hud_probe.cpp), `kViewFwd`
  (vr_shot_aim.cpp), `g_held_class` (vr_one_gun.cpp), a stored `len` nobody reads (vr_snake_view.cpp 113);
  `vr_gun_dock.*` is built and tested but nothing calls it since `vr_gun_parts.*`; "not run yet" still stands at the top
  of vr_hand_reload.cpp, vr_holsters.cpp and vr_gun_model.cpp.

## Looked at and cleared

- B pressed INSIDE the pause menu or journal does not eject: a paused level does not count as a level
  (`vr_wide_view.cpp`, `InLevel`). Closing it with B is DC-001.
- "Paused" does not stay on for the next level: in 90 kept runs every pause but one was ended (that log stops inside it).
- The hands let go during the snake rides: right, the camera is not Jackie's then (all 8 times in the b068 wear).
- Leaning does not break "is this the player's shot": the head's place is never given to the camera.
- The gun files' locks are always taken in one order: no deadlock found.
- The four "may be used without a value" warnings in `vr_zones_link.cpp`: only read after a successful look-up.
- The finger moves along a part (`vr_part_move_logic.*`) and the give switch (`vr_give*`): nothing found.
