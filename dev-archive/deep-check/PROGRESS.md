# Deep check: progress

`/dc` reads this mod's own code area by area, with no game running, and writes what is wrong into `FINDINGS.md`.
A file whose code has not changed since the commit named here is skipped next time; one that has changed gets only
`git diff <that commit> -- <file>` read.

Paths are under `dev-archive/port-project/src/`. Our code there: 16,686 lines. The generated game code and the SDK are
not ours and are read only where our code calls them.

## The areas (by what the player would notice)

| Area | State | Read at | Findings |
| --- | --- | --- | --- |
| A. The guns: holding, holsters, reload, two hands, shots | **read 2026-12-23** | `b0235fe` | DC-001 to DC-019 |
| B. The hands and fingers: poses, finger collision, body touch, the app's links | not read (**next**, about 3,300 lines) | | |
| C. The Darkness powers: the heads, the snake ride | not read | | |
| D. Picture and headset: eyes, view, head, effects off | in part, as callers | `b0235fe` | |
| E. Menus, buttons and start: the pad, wheels, body turn, quit | in part, as callers | `b0235fe` | |
| F. HUD, recorders, probes | not read | | |

## The machine's pass, 2026-12-23 (at `b0235fe`)

- All 54 source files checked with every warning on: 0 errors. What was ours is in DC-019; four "may be used without a
  value" were read and cleared.
- The compiler's deep analysis over the same files: one warning (DC-019, `vr_snake_view.cpp` 113).
- The number tests, with traps for broken arithmetic: 17 of 18 folders pass, `tests/snake_level` does not build (DC-017);
  the button test passes, 30 of 30.
- File sizes: `vr_bridge.cpp` 1,192 and `vr_one_gun.cpp` 802 lines, known (DRK-017).

## A. The guns: the files

Read whole, 2026-12-23, at `b0235fe` (5,221 lines):

`vr_one_gun` `vr_holsters` `vr_holster_logic` `vr_hand_reload` `vr_reload_logic` `vr_gun_model` `vr_gun_model_logic`
`vr_gun_table` `vr_gun_parts` `vr_gun_dock` `vr_two_hand_logic` `vr_hand_ik` `vr_gun_aim` `vr_gun_lineup` `vr_shot_aim`
`vr_part_move_logic` `vr_give` `vr_give_logic` (each `.cpp` and `.h`)

Read whole as callers, at the same commit: `vr_xr_head` (area D), `vr_quest_controls` (area E).

Read in part, as callers:

- `vr_bridge.cpp` 395-500 (how the pad is handed out);
- `vr_wide_view.cpp` 55-150 (what counts as a level);
- `vr_wheels.cpp` 120-200 (which guns the wheel offers);
- `vr_zones_link.cpp` 143-155 and 178-192.

Not read: everything else, the areas B to F.

Kept logs used as evidence: b092 to b095 closely; counts over the newest 60 to 260 logs; b068 and b073 for one finding each.

## B. The hands and fingers: the files that wait

`vr_hand_pose` `vr_hand_poser_link` `vr_gun_poses` `vr_pose_keys_logic` `vr_fingers` `vr_fingers_logic` `fingermath.h`
`vr_body_touch` `vr_body_touch_logic` `vr_zones_link` `vr_evp_link`

## C to F: the files

- C: `vr_heads*` `vr_heads_react*` `vr_snake_view` `vr_snake_watch`
- D: `vr_viewport_probe` `vr_probe_*.inc` `vr_wide_view` `vr_plain_clear` `vr_no_velocity`
- E: `vr_bridge` `vr_body_turn*` `vr_menu_quit` `vr_devmenu_unlock` `vr_wheels` `vr_wheel_draw` `vr_wheel_logic` `vr_ctl.h`
  `main.cpp` `darknessrecomp_app.h`
- F: `vr_hud_*` `vr_mem_probe` `vr_skin_probe` `vr_begone`
