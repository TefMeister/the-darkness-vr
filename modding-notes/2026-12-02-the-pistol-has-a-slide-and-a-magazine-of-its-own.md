# The pistol has a slide and a magazine of its own (port b063, 2026-12-02, `/pd`, Fable, static)

`[ID DRK-015]`. Tefa, 2026-12-02: *"is there any fable work that needs doing? like rloads and actually getting a mag in
hand or the slides to move when racking?"*; his order of 2026-12-01: the magazine from the GAME'S OWN models where they
can be used; and in the headset on port b061: *"just holding LG and bringing the mag up to the gun will have to do ...
get the mag, take it to the well and it automatically goes in half way, then needs a little push. then LG + LT to rack
the slide."*

**The game was not launched. Nothing here has been run.** Port b063 is compiled and its rules are tested with numbers;
what it does in the game is for the first run on the pretend headset.

## What was found

**The game's pistol is built from separately movable parts** `[measured 2026-12-02, static]`.
`models\weapons\gun_1911.xmd` was read out of `GUIPrecache.XDF` and `GameContext_Create.XDF` (the two hold different
pieces of the file; merged they cover 290,053 of its 671,847 bytes, the skeleton and the first vertex buffer among
them). Its `SKELETON` / `NODES` block has 5 bones, and its `BONEDEFORM` block ties each of the 1,716 points of the
first vertex buffer to exactly one bone (weight 255):

| bone | points | box in the model (x along the barrel, z up) | pivot | what it is |
| --- | --- | --- | --- | --- |
| 0 | 1,012 | x -1.94 .. 6.07, z -2.99 .. 1.61 | 0, 0, 0 | the frame |
| 1 | 0 | | 0, 0, 0 | the parent of 2, 3, 4 |
| 2 | 532 | x -0.86 .. 6.00, z 0.46 .. 1.78 | 1.89, 0, 1.06 | **the slide** |
| 3 | 98 | x -1.30 .. -0.54, z 0.44 .. 1.54 | -0.74, 0, 0.65 | the hammer |
| 4 | 74 | x -1.38 .. 0.99, y +-0.25, z -3.03 .. 1.16 | 0.33, 0, 0.77 | **the magazine** |

- That bone 2 is the slide and bone 4 the magazine is read from the boxes (the long top part; the narrow part filling
  the handle from its lowest point up) `[inferred-static]`. The magazine is 4.3 units long and leans (0.18, 0, 0.98),
  like the handle (its main axis, worked out from its 74 points).
- New file-format facts `[measured]`: `VERTEXFRAMES` = a 52-byte head (u32, radius, box min, box max, ..., count at
  + 48), then count x 6 bytes of positions (3 x u16, spread over the box), then count x 9 bytes of the rest;
  `BONEDEFORM` = count, count x 4 bytes, a second count, count x 2 bytes (bone, weight).
- Other files seen in the name list (13,669 names): `models\pickups\ammo.xmd` exists **only in the multiplayer maps**
  (ctf_*, dm_*): not usable in the campaign; every gun has a `_shell` model (the casing) in the campaign levels; no
  magazine model of its own anywhere. `gun_1911.xmd` itself is only in the two always-loaded archives.

**Where the game sets a held item's bones** `[inferred-static 2026-12-02, generated code]`:
- `sub_821D4BC8` (the held-item record's set-up, hooked since port b048) fills the draw's animation state (r9, 88
  bytes: + 0 / + 8 two times, + 16 a u16, + 44, + 64 the skeleton instance, + 84) and the item's world matrix (r10).
  When its caller hands it a place to make things (r5; the character drawer `sub_82165D20` does) it makes a skeleton
  instance for the frame (`sub_8228E4C0`: node count, track counts from skeleton + 2056 / + 2060) and stores it at
  animation state + 64; otherwise it keeps one in the record (+ 108).
- Its last call is `sub_821D3DA0(record, skeleton, animation state, item world 4x4, r7, &time)`, called from nowhere
  else: it asks the item for its animation layers (`sub_82428238`, up to 4) and, with at least one, works the bones out
  (`sub_824220E8`: tracks by `sub_82421250`, the root track from the item's world matrix, the tree by `sub_82420B88`).
  **With no layer playing it stores 0 at animation state + 64**: the item is then drawn stiff, from its world matrix.
- The instance is the kind the fingers are posed in (dossier 6i): `*(instance + 36) + 64 * bone` = the bone-to-world
  4x4, rows = axes, row 3 = position, a point is a row vector.
- `sub_821D4E18` (after it, in the drawer) draws up to three MORE models hung on the item's attach points (record
  + 44 / + 46 / + 48, attach point bytes at + 51..53) and `sub_821D5360` timed effect models (record + 80): that is why
  skipping `sub_821D4E18` did not remove the pistols on 2026-11-29. The gun's model has 3 attach points.

## What port b063 does

1. **The slide moves** (`vr_gun_model.cpp`, `vr_gun_model_logic.cpp`): after the game's own set-up of the drawn
   player's right-hand gun, bone 2's matrix is moved along the model's -x by how far the hand has the slide back.
2. **The slide is locked back while the gun is empty or a rack is due** (the 2026-10-31 rule): it sits 75 % of its
   travel back; the hand docks on it THERE, and the rack is the rest of the travel pulled (LG + LT) and let go
   (`vr_gun_parts.cpp`).
3. **The magazine without the left trigger** (Tefa's b061 words): a magazine held with LG and brought to the well is
   "half way in" by itself (2 units still out), the hand holding it there; a push up the handle of 1 unit (2.5 cm) takes
   it home (the hand rides up with it) and the rounds move as before.
4. **The magazine is seen**:
   - in the gun: the gun's own bone 4;
   - the old one **drops out** when a new one is taken from the left hip: bone 4 slides down the handle, faster and
     faster, for 0.35 s, then the well is empty (the bone folded away: all its points on one spot);
   - **in the left hand**: the game's second pistol (the left-hand record the one-gun rule hides) is drawn again with
     its frame, slide and hammer folded away, so only its magazine shows, where the left hand would hold a pistol;
   - docked on the well: the left-hand copy is not drawn; the gun's own magazine shows part of the way in.
   This is the look only: the rounds are the game's and stay where they were (a gun whose magazine was dropped still
   fires what it holds).
5. Only a model with the pistol's 5 bones and pivots is touched; anything else is left alone and counted.

Tests `[verified-numerically 2026-12-02]`: `tests/gun_model` 18 of 18 (the rules; the matrix moves against points
pushed through by hand), `tests/gun_parts` 26 of 26 (the old dock still step for step; the new well; the locked
slide), `tests/reload` 21 of 21. The port compiles and links `[compile-verified 2026-12-02]`.

Port b063: `build-test-b063` (a test copy; **not installed**: the Desktop icon still starts b062), saved
`one gun/v0.1.0-b058`. ⚠️ `one gun/v0.1.0-b057` is a wrong copy (it holds b062's program: the clone tool had stopped
before copying the new one; its result line says so).

## What is NOT established (the first run decides each)

| question | how the run shows it | if it is the other way |
| --- | --- | --- |
| Does the running pistol have the file's 5 bones and pivots? | `gunmodel.nodes` 5, `gunmodel.pivot_slide_x` 1.89, `..._z` 1.06, `gunmodel.pivot_mag_x` 0.33; `gunmodel.other` stays 0 | the pivots are scaled or another model is in the hand: `gunmodel.any` 1 for a look, then the right numbers into `kPivot` |
| Does the gun play an animation while held still? | `[GUNMODEL] first right-hand gun draw changed (animation playing / no animation playing ...)`; `gunmodel.stiff_made` | nothing to do: both ways are built |
| Is an instance whose bones all equal the item's matrix drawn like no instance? `[hypothesis]` | with the slide pulled and no animation playing the gun looks whole, in place, lit as before | `gunmodel.stiff` 0 (parts then move only while an animation plays), and read how the renderer takes an instance |
| Is bone 2 the slide, bone 4 the magazine, -x back? | a picture with `slide.back` > 0; one with the well empty | swap the numbers in `vr_gun_model_logic.h`; `gunmodel.back_x / _z`, `gunmodel.down_x / _z` turn the directions live |
| Do folded-away bones leave anything on screen (a dot, a shadow)? | a picture of the left hand with a magazine | fold onto a far spot instead of the gun's own |
| Where does the left-hand magazine sit in the hand? | a picture; the hand is posed as for a pistol | an offset for the left copy's bone 4 (`Move` is there for it) |
| Does the hand at the well meet the magazine seen there? | the well spot is from the controller, the magazine from the model: a picture with `well.in` 0 | the Grip Zones window's MAG zone, `well.out`, `gunmodel.out` |
| The drawer's two addresses for record A / B are the only ones that draw | `gunmodel.moved` rises while the gun is out | take the role by the record alone |

**The diagnostic that would show the derivation is wrong, not a number:** `gunmodel.moved` rising while the picture
shows no change at all with `slide.back` at 1.2: then the table written is not the one the renderer reads for a held
item, and the place to look is how `sub_82165D20`'s draw loop hands animation state + 64 on.

## The run, in order (pretend headset, session alone, NY3_Mansion as before)

1. `dk_holster.py` draw; read `gunmodel.nodes`, the four pivots, `gunmodel.other`.
2. `dk_parts.py` (dock on the slide, LT, pull 3 cm): picture with the slide back; `gunmodel.moved`.
3. `dk_shoot.py` to empty: picture: the slide locked back.
4. `dk_reload.py`: at the hip, picture: the old magazine gone from the gun, one in the left hand; at the well, no
   trigger: `well.in` 0, picture; push 3 cm: `[RELOAD] a magazine pushed home`, picture; the rack from the locked spot.

## The run (2026-12-02 18:08-18:24, `/lm`, Opus, pretend headset, NY3_Mansion, session alone)

`[verified-live 2026-12-02, port b063, simulator, n=1 run; the reload done 3 times over 2 launches]`. Pictures (game
content, kept off GitHub): the build folder's `screens/b063-2026-12-02/`.

| check | seen | verdict |
| --- | --- | --- |
| the running pistol | `gunmodel.nodes` 5; pivots 1.887 / 1.056 (slide), 0.328 / 0.771 (magazine); `gunmodel.other` 0, `no_inst` 0 | the file's model, as read |
| the slide pulled 3 cm | `slide.back` 1.18, `gunmodel.moved` rising; from the side the slide sits back and the bare barrel sticks out in front; let go, it reaches the muzzle again | moves |
| shot empty (9 pulls) | `reload.empty` 1, `slide.back` 1.2 (75 % of 1.6); the same picture as pulled | locked back |
| the left hip | "a magazine in the left hand"; `gunmodel.left` 1; a flat magazine seen in the left palm | in the hand |
| at the well, no trigger | `well.in` 0, `gunmodel.left` 0; from the side the gun's own magazine sticks out of the grip, along the handle, about half its length, the left hand holding its end | half way in |
| pushed 3 cm | "a magazine pushed home: 7 rounds from the spare, the gun now 7 of 7", rack due; flush | home |
| the rack from the locked spot | "racked: the gun fires again"; the slide forward | racks |
| no spare left | "no spare carried, no magazine"; the gun keeps its magazine | refused, as built |

- **The gun always played an animation while held** (`gunmodel.stiff_made` 0 all run; the first draw said "animation
  playing"): the "instance put back" path (`gunmodel.stiff`) never ran, so whether it draws whole and lit as before is
  still open. Nothing needs it so far.
- **A full well and an empty one look alike from outside**: the pistol's magazine sits inside the grip (its lowest
  point 0.04 units below the frame's). Switching `gunmodel.on` 0 / 1 and `gunmodel.fall_s` 1000 changed nothing at the
  grip's bottom plate (the frame's). The 0.35 s drop was not caught on a picture.
- The static reader (this session's helper) read the draw path: the bone table is the whole transform to world and is
  read at render time, after our hook `[inferred-static]` (dossier 6p). The run agrees.
- Not judged here (for Tefa in the headset): where the magazine sits in the left hand (it lies across the palm where a
  pistol grip would be), and whether 2 units "half way out" and a 2.5 cm push feel right.

Mistakes of the run, mine: (1) the pretend head moved to the side for pictures moved the body's hip spot with it, so
the first hip squeeze gave nothing; (2) the new "show the magazine in front" step brought the hand DOWN into the well,
so it docked high and the 3 cm push never got home ("the magazine dropped" on letting go). Fixed in the script (the
hand now comes up from under the well); the port was right both times.

Installed: `build-home-xr-b063` (cloned from `build-test-b063`, same program, the shared data a junction): the Desktop
icon starts it. Not worn.

New in the tools: `dk_parts.py rack|seat --hold S` (stay at the full pull for a picture); `dk_reload.py` now goes into
the well WITHOUT the trigger by default (`--trigger` = the old way), from below, and `--pause S` holds each stage.

## Tools and the one fault found

- `dk_clone.py` now leaves the game-data folder out by name: `build-test-b062` and `build-home-xr-b062` each hold a
  REAL copy of the game's data (7.2 GB each, not a link), the clone walked into it and stopped. The b063 folder was
  put right by hand (its copy removed, the link made, the shared data still 499 files).
- The reading scripts are in `staging/the-darkness-vr/gun-model-2026-12-02/` (no game data): `ex.py` (a file out of
  an archive), `strs.py` (the block names), `bones.py` (points per bone and their boxes).

## Also asked this session (ideas, filed)

Tefa: *"collision between Jackies hands and guns, we gotta get that added to the game, would be the coolest little
touch, and then the darkness snakes actually responding by changing colour and hissing or getting angry when hit"*:
both on the ideas page under "Hands & weapons", raw, not judged.
