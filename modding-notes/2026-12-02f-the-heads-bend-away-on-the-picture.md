# The Darkness heads bend away on the picture (2026-12-02 ~20:40-21:05, `/lm`, Opus, pretend headset, session alone)

Port b068 (note `2026-12-02e`) run once, as that note's "The run, in order". Feature DRK-022. **The push shows.**
Installed as `build-home-xr-b068` with the heads on (`DK_VR_HEADS=1` in its headset script); not worn.

## The run

`build-test-b068` (exe d5c4c403b479), `dk_place.py ... NY3_Mansion rtv ... --keep`, B past the boat film, the scripted
darkening, Y (0.15 s): the Darkness out, both heads and four tentacles in view. All readings through the bridge.

| step | reading | what it means |
| --- | --- | --- |
| 1, `heads.on` 0 | `seen0` = `seen1` = 2,175; `pal_hit0` 12,206, `pal_hit1` 12,209; `pal_count` 0; `pal_list` 24,415; `changed` 0 | the drawn head palettes ARE the tables noted at the engine's call (about 5.6 palettes a head a frame: parts and layers); every one comes with a bone list; nothing rewrites the table after the engine gets it |
| 2, `heads.on` 1, `test_z` 5 | the right eye a little higher, the left eye unclear; `moved` 19,116 | too small against the heads' own sway |
| 2, `test_z` 20 | both heads at the top of the view in both eyes, the necks stretched up from their roots | **the push shows** |
| 2, `test_z` 0 | both heads back at the shoulders | |
| 3, `heads.where`, `near0` / `near1` | the heads 19-23 units from the nearer hand at rest; a 36-spot sweep of the pretend left hand: 3 units at the closest (0.5 m ahead, 0.15-0.45 m to a side, eye height); `touches` 78 to 87 | the table is in world units like the hands; touches are found |
| 3, pictures, hand in munin (-0.30, 0, 0.50 m) | push off: the head sits on the hand; push on: it has slipped out from the hand | n=1 pair; the heads' own sway not ruled out |
| 4, frame rate, 3 x 10 s each | 111.1 off, 111.8 on | no cost from the push or the cache clearing |

Tags: steps 1, 2 (20 / 0) and 4 `[verified-live 2026-12-02, simulator, n=1 run]`; the hand-in-head pictures
`[verified-live 2026-12-02, simulator, n=1 pair, sway not ruled out]`.

## What this settles and what it does not

- Settled: the shader's bone numbers right after the game's copy are the place; a head's palette is told by its
  table's address; the cost is nil.
- **The b064 riddle is still not explained**: the table is the drawn one (`pal_hit`) and nothing writes it between
  the engine's call and the copy (`changed` 0), yet a write into it at the engine's call did not show. Not needed
  now; worth one line in the dossier's dead ends.
- **The overlap readouts (`near`, `depth`, `joint`) are taken from the table BEFORE the push**, so they read the
  same with the push on or off (checked: identical pairs). They say where the hand is against the unpushed head, not
  whether the drawn head dodged. A readout of the pushed place would let a script prove the dodge without pictures.
- Not known: how it feels (reach, springiness), whether anything sticks or jumps on other models from the cache
  clearing: Tefa in the headset.

## Tools

- `dk_touch.py at <right> <up> <forward> [s]` (the left hand anywhere) and a sweep script with a bridge reading at
  each spot: written as scratch copies this session (the repo was held by the 20:06 /pd window); to go in.
