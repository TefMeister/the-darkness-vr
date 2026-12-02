# The Darkness heads are pushed at the palette (2026-12-02 ~20:10, `/pd`, Fable, static)

**The game was not launched. Nothing here has been run.** Port b068 is compiled and its rules are tested; whether a
head moves on the picture is for the next run. Feature: DRK-022 (the Darkness heads bend away from Jackie's hands).

## What was asked

Ports b064 and b066 wrote the push into the bone table of the head that the tentacle system's draw hands to the
engine, and the picture did not change; the skin probe's nudge of the shader's bone numbers did move a head (note
`2026-12-02d`, section "The heads"). Find where a head's palette is built at draw time, how to tell a head's draw
there, and write the push at that place.

## The road from the tentacle draw to the shader, read from the code

All `[inferred-static 2026-12-02, generated code and the unpacked image]`.

1. **The engine's "draw this model"** (`sub_825E45B8`, the engine's function table + 100) has three ways, picked by
   r7. The heads come with r7 = 0, the queue: a 240-byte entry in the view's list (`*(view + 1508) + 240 * n`, n at
   `view + 2176`, the limit at `+ 2172`): + 0 the world matrix, + 64 an identity matrix, **+ 128 the 88-byte animation
   state**, + 216 / + 220 two answers of the model, + 224 the flags. The state is copied by the model's table + 44
   (`sub_821386E8`) which calls `sub_8212EC20`: field by field, **the skeleton instance at + 64 is copied as an
   address**, the bones are not copied. r7 = 1 draws at once (`sub_825DFCC8`); 2 sets the model on the view.
2. **The mesh model's function table is at `0x8208DE20`** (`CXR_Model_TriangleMesh`): + 100 `sub_825C4B88`, which
   calls + 104 `sub_825C4C50`, the mesh draw. A model with levels of detail (`*(model + 124)`) passes the same
   arguments on to the chosen level's + 104.
3. **The mesh draw** takes the instance from the state (`*(state + 64)`); a model is skinned when that is set and the
   model has bit `0x20000000` at + 80. It reads **the table `*(instance + 36)` and the count (u16 at + 60)**, and the
   u16 at + 68 (then sets that to 0xFFFF). For every mesh part that is skinned (bit `0x20000` at the part's + 88) it
   takes 16 bytes from the frame's heap (`sub_8259C880`) and fills **the palette descriptor: + 0 the table's address,
   + 4 the part's own bone list (u16 each) or 0, + 8 the number of bones (the part's when it has a list, else the
   instance's), + 12 a u16 0, + 14 the instance's + 68 value**. The descriptor's address goes into the draw's
   attribute (+ 640).
4. **The palette writer** `sub_8224AB18` (called only from the pre-draw step `sub_82248C80`): when `*(attribute + 640)`
   is set and is not the address cached at `RC + 17192`, it stores that address there and copies the bones (at most
   52) into the shader's numbers c96 onward, three a bone, in the constants' shadow `*(RC + 15748) + 3456`: slot i
   takes bone `list[i]` (or bone i), each number one column of the bone's 4x4, so the bone's place is in the three
   `.w`. No multiply: what is in the table is what the shader gets.
5. **The skeleton instance** (`sub_8228E4C0`, one block from the frame's heap): + 32 and + 36 two tables of 64 bytes a
   bone (both set to identity), + 40 a float a bone, + 58 / 60 / 62 the count, + 68 the u16 0xFFFF.
6. **The tentacle draw** `sub_827357E0` after its bone step (`sub_824220E8`, which only runs under a condition): a loop
   at `0x82738120` goes over a bone list and writes the + 36 table again from the + 32 table and its own matrices;
   then the head goes to the engine (r7 = 0) with the state at r1 + 448, and `sub_82739CE0` draws the same model up
   to five times more with a copy of that state (other colours and flags: layers). Later calls with the same state
   are for other models (parts hung on the head).

**What this explains and what it does not.** A write right after the bone step (b066) is followed by the loop of
point 6, which writes the table again: that one would not show `[hypothesis]`. A write at the engine's call (b064)
is, by points 1 to 4, into the very table the palette is copied from, and nothing found in the code writes it again
before the copy; that it did not show is **not explained** by this reading. So b068 does not depend on the answer.

## Port b068: the push goes onto the shader's numbers, right after the game's own copy

`dev-archive/port-project/src/vr_heads.cpp`, rewritten (323 lines; the rules file `vr_heads_logic.cpp` is unchanged).

- **Hook on the palette writer** `sub_8224AB18` (r7 = the descriptor), after the game's copy: if the palette is a
  head's, the push of each neck joint is added to the place (the three `.w`) of every slot whose bone hangs on that
  joint. This is the same spot and the same kind of change as the skin probe's nudge, the one thing a run has shown to
  move a head.
- **Which palette is a head's:** the hook on the engine's call inside the tentacle draw (it did run: `heads.seen0` /
  `seen1`, b064) notes the address of each head's table (48 bones = hugin, 47 = munin). A palette whose table has
  that address, noted less than 0.1 s ago, is that head's (`heads.pal_hit0` / `pal_hit1`). **While no palette has
  ever matched**, a palette of 47 or 48 bones with no bone list is taken as a head instead (`heads.pal_count`), so
  the same run works whichever way the truth is.
- **The joints' places** for the rules are read from the table the palette was just copied from, so they are the
  drawn ones by definition. One step of the spring per frame and head (a frame = a new run of the tentacle draw);
  every further palette of that head in the frame (parts, layers) gets the same push.
- **The palette cache is cleared after a head's palette** (`RC + 17192` = 0): the next skinned draw copies its
  palette afresh, so a pushed palette is never reused for a draw whose descriptor happens to have the same address.
- **Gone from the file:** the writes into the table at the engine's call and after the bone step, the hook on
  `sub_824220E8`, and their test switches (`heads.at`, `test_hide`, `test_x`, `test_y`, ...). 26 bridge variables
  instead of 30 (the bridge holds 256 in all, fault list).
- **Off by default** (`heads.on` 1 or `DK_VR_HEADS=1`); the counting runs either way.
- `[compile-verified 2026-12-02]` (the port builds and links; one known warning, `getenv`). Rules
  `[verified-numerically 2026-12-02]`: `tests/heads` 30 of 30, on the shipped rules file. **The hook itself is not
  covered by a test and has not run.**
- Test copy **`build-test-b068`** (cloned from `build-test-b067`, the new program and map; the game data a link),
  saved `heads/v0.1.0-b061`. **Not installed**: the Desktop icon still starts b067.

## What is NOT established (the run decides each)

| question | how the run shows it | if it is the other way |
| --- | --- | --- |
| Does a head's palette come from the table noted at the engine's call? | Darkness out: `heads.pal_hit0` and `pal_hit1` rise with `heads.seen0` / `seen1` | both 0 and `heads.pal_count` rises: the drawn table is another one; the push still works by the count. Both 0 and `pal_count` 0: the head parts come with bone lists and other tables; log the descriptors (count, list) of a frame and pick by that |
| Was the table changed after the engine got it? | `heads.changed` stays 0 | it rises: something writes the table between the engine's call and the palette; that is why b064 did not show |
| Does the push show? | `heads.on` 1, `heads.test_z` 5: both heads' necks rise on the picture, the root stays | `heads.moved` rises and nothing shows: the numbers are written after the upload; move the write into `sub_82248C80`'s caller (`sub_82249488`, before the original, as the skin probe does) |
| Is the table in world units, like the hands? | `heads.where`: root, head and snout within arm's reach of the camera (`ik.last` cam); `heads.near0` / `near1` fall as the pretend hand goes to a head | the places are far off: the table is in another space; take the world matrix at the engine's call (r5) into account |
| Do the head's parts come with bone lists? | `heads.pal_list` | nothing to do: the list is followed either way |
| Does the cache clearing cost frames? | the frame time with `heads.on` 0 and 1 | drop the clearing and see whether anything sticks |
| Does it feel right (how far, how springy)? | Tefa in the headset | `heads.hand_r`, `neck_r`, `head_r`, `stiff`, `damp`, live |

**The diagnostic that would show the derivation is wrong, not a number:** `heads.pal_hit0` + `pal_hit1` +
`pal_count` all staying 0 while the heads are on the picture (the heads are not skinned through `sub_8224AB18` at
all), or `heads.moved` rising with `heads.test_z` 5 and no change on the picture.

## The run, in order (pretend headset, session alone, NY3_Mansion, after the scripted darkening, Y = the Darkness out)

1. `heads.on` 0: read `heads.calls`, `seen0`, `seen1`, `pal`, `pal_hit0`, `pal_hit1`, `pal_count`, `pal_list`,
   `changed`.
2. `heads.on` 1, `heads.test_z` 5, a picture; `heads.test_z` 0, a picture; `heads.moved`.
3. `heads.where` against `ik.last`; the pretend left hand to a head: `heads.near0` / `near1`, `heads.touches`,
   `heads.joint`, `heads.depth`, pictures with the hand in and out.
4. Frame time with `heads.on` 0 and 1.

## Tool

`dev-archive/tools/vt.py`: `find <function address>` lists where a function's address sits in the image (its
function tables), `slots <table address> <offset> ...` names the functions at those offsets of a table. It found the
mesh model's table from the mesh draw and the state copy behind the engine's call.
