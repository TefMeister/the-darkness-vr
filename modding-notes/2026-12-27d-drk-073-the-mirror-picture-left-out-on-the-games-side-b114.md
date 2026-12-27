# 2026-12-27d: DRK-073, the mirror picture left out on the GAME's side for the second eye (port b114, built, not run)

/pd, Fable, 14:10 to 14:45. **The game was not launched; nothing here has been run.** Static read of the recompiled code
(`dev-archive/tools/fn.py`, `callers.py`), then code, tests and a build.

## The question

b112 / b113 skip the mirror picture's draws in the drawing layer for the second eye (+10 to +17 %). The game's own thread
still walks the scene for that picture and writes its draws into the packet. Where does a packet get its 512 x 512 view,
so the second eye's packet is filled without it?

## The answer: one function, `sub_825E5BC8` `[inferred-static 2026-12-27]`

A virtual of the scene drawer (the class whose "draw this model" is `sub_825E45B8`, hooked in `vr_heads.cpp`).
`r3` = the drawer, `r4` = the scene.

- The scene keeps its **side views** in an array: `scene + 1488` the array, 1824 bytes each, `scene + 1496` how many,
  `scene + 1492` a list of the ones in sight, `scene + 1500` how many are in sight (written by this function).
  Inside an entry (from entry + 16): `+68` a corner count, `+336` the corners, `+1280` a distance (the list is sorted by
  it), `+1296` the view's own 416-byte viewport block, `+1812` its texture.
- Per call: every entry is tested against the culler at `scene + 1512` (vtable + 24, with the box of its corners); the
  ones in sight are sorted; then for each one with a texture:
  1. a viewport on the stack is made (`sub_8275EE08`) and **the main view is copied into it** (416 bytes, from the
     packet's current viewport, `[drawer + 64]` + 4 x (1391 + level)); this is the "copy of our view" of the note of
     2026-12-24c;
  2. the texture's size is asked (vtable + 64 on `[RC + 140]`), the copy's rectangle is set to it, `sub_8275EEF8` builds
     its projection (twice: the plain copy and the one with the scale), and the result is **stored in the entry**
     (`memcpy(entry + 16 + 1296, ..., 416)`);
  3. the viewport is pushed into the packet (`sub_825A3298`), **the scene is drawn through it** (drawer vtable + 140:
     the heavy part), `sub_8259D960` writes the resolve into the entry's texture, the viewport is popped
     (`sub_825A3118`).
- With nothing in sight the function leaves at once (`loc_825E67E0`) and restores nothing: **not calling it at all is
  the game's own "no side view in sight" path.**
- The function stores nothing in an entry but the viewport block of step 2 (checked: no store through the entry's
  register besides that copy), and nothing that points into the packet.
- The water's draw (`sub_824C2348`) asks the scene for its two side views by handle (vtable + 176 with `[r25 + 32]`,
  `[r25 + 36]`), leaves if a view's `+1812` is 0, and reads the view's viewport block (`+1296`, its `+268`) for the
  lookup. So with the build left out, the water of the second eye reads the first eye's texture AND the first eye's
  view: the two fit each other (in b113 the second eye's lookup is its own, against the first eye's picture).
- `+1812` is written when a side view is registered (`sub_825E3FA0`, from vtable + 56 on `[scene + 1788]`) and cleared
  in `sub_825E33F8`; whether registration runs every frame was not read. It is not skipped either way.

Dead ends on the way: `sub_8287D340` (called by the water with 0.8: a list walk, not the view); "who writes 1 to
viewport + 256" (18 functions, `sub_8275EE08` is the viewport's own set-up and has 23 callers); the packet's 40-byte
entries at `packet + 56` (count at `+1336`: the drawing layers of a packet, not views).

## What was built: port b114 (`build-test-b114`, exe `7204b4a3748d`) `[compile-verified 2026-12-27]`

- `vr_probe_queue.inc`: a hook on `sub_825E5BC8`. Outside a game packet the call always runs. Inside one,
  `dkmono::SkipBuild(eye, sequence number)` decides; after a call that ran, `dkmono::NoteBuilt` records whether a side
  view was in sight (`scene + 1496` and `+1500`).
- `vr_mono_logic.h`, class `Builds` (the game thread's twin of `Pairs`): the second eye leaves the build out when the
  packet filled just before it (sequence number one lower) was a first eye that built side views, or left them out by
  the rule; with `mono.every` > 1 the first eye of the pairs in between leaves it out too; never unless a packet with
  side views built has been PLAYED since the last filler or loading screen.
- `vr_mono.cpp`: `mono.game` (live) / `DK_MONO_GAME` (at start), **0 by default**, works only with `mono.on`. With it on
  the drawing layer skips nothing any more (two pair counts must not both leave out the same picture). Readouts:
  `mono.game_skips`, `mono.game_builds`.
- `tests/mono`: 32 checks pass (13 new).
- `build-test-b114` = `build-home-xr-b113`'s folder + the new program and map. **b113 stays installed**; the start
  script of the installed build is not touched.

## What this rule does that the drawing-layer rule did not

It knows no size: EVERY side view of every level is built once per pair (a real mirror, a screen showing a camera, a
portal, whatever the scene registers there), not only a 512 x 512 one. That closes the "is 512 x 512 always the mirror"
question for this switch, and widens the "both eyes see the same side picture" cost to all of them.

## Not established (the run decides)

1. That skipping the call leaves the frame whole: the water drawn, nothing else of the frame built inside this function.
   What would show the DERIVATION wrong (not a knob): water missing or black in the second eye; a crash in the water's
   draw; the HUD or the main view gone in the second eye.
2. That the first call per packet is the scene's (the answer is made once per packet; a packet with two scenes gets the
   same answer for both).
3. A first-eye packet that is drained unplayed: the second eye then reads a picture one pair older (the every-2 case).
4. How much it gives. The draws left out are the same as in b113; what is new is the game thread's work for them
   (culling, the draw lists, the packet writes). b113's figures hint the game thread is what a pair waits for.

## The run (FLAT, pretend headset, session alone)

```
python dk_mono_ab.py --var mono.game --off 0 --on 1      (folder build-test-b114, NY3_Mansion, DK_MONO=1, in the dark)
```

- pairs a second clearly above 72 with it on (b113: 71.6 on the pretend headset's own 72, 75 with every 2): it works and
  the game thread was the wait;
- no change: the game thread is not what a pair waits for: `dk_threads.py` next, the switch stays off;
- then a ledger of one pair (`dk_passes.py`, `DK_PASS_LEDGER`): the second eye's frame must hold no 512 x 512 viewport
  and about 2,810 draws, and `mono.game_skips` must count one per pair;
- then the red/cyan picture on the beach in daylight: water and the lighthouse's mirror image in both eyes.
