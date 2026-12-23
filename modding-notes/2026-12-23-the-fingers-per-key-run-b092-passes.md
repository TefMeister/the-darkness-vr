# The fingers per key of a move: port b092 run and passed (2026-12-23, /lm, simulator, Opus)

`[ID DRK-039]`. The build and its plan: `2026-12-22d-the-fingers-per-key-of-a-move.md`. Level NY3_Mansion, `rtv`, the
robot's hands started after the level was live, the pistol asked for twice.

## What passed

- `dk_moves.py` on `build-test-b092` with the 1911: **29 of 29** `[verified-live 2026-12-23, simulator, n=2 full passes]`.
  Group 6, the new one: the test joint reads 10.0 / 40.0 / 70.0 degrees at frame 0 / 30 / 60; with the slider run end to
  end without a stop the drawn joint is behind the slider by at most 8.5e-07 degrees (allowed 0.3), seen going
  58 49 49 40 31 31 22 12 over 139 hand solves; the magazine's move half way reads 40.0.
- Installed as `build-home-xr-b092` (saved `DRK-039/v0.1.0-b077`). Settings as b091's (2 x 3 drawing; the test copy's 2 x 2
  had come along with the clone and was put back). Its line-up file has the .50, SO2, revolver, Mauser and WW1 rifle.
- The give queue (`F-511`): five gives in a row, then two more, each landed, `give.waiting` 0 every time
  `[verified-live 2026-12-23, simulator, n=7 gives]`.
- Enhanced VR Presence rebuilt in the live root from the pulled source (self-test OK), so the Desktop icon starts the app
  that names the key files by the row's `spot`.

## The baseline for the next build

`dk_moves.py` with the **SO2** in hand (model 3434, table gun 2, 4 bones) on b092: everything passes but one line, "the
pistol's own magazine was drawn moved" (`gunmodel.moved` stood still at 2829) `[measured 2026-12-23, simulator, n=1]`. That
is right for b092: only the 1911's bones are moved (`IsPistol()` in `vr_gun_model.cpp` leaves every other gun alone). It is
the "before" for port b093. The .50 was not run.

## Gold Digger's two facts of 2026-12-22, looked into

1. **The 0.7 unit touch push during a magazine move is harmless.** A docked hand is never pushed
   (`vr_body_touch_logic.cpp` skips it). All four `[TOUCH]` lines of today fall on the same millisecond as "let go of well":
   the single solve in which the hand changes rows and is not docked `[measured 2026-12-23, n=4 of 4]`. Nothing to change.
2. **The pistol's learned place.** With the hands started after the level was live it came out again at 0.22 right, -0.70
   back, 1.36 up with the barrel straight, as in the good launch of 2026-12-22 `[verified-live, simulator, n=2 launches]`.
   That the bad launch learned it before the gun's own hand pose was taken stays `[hypothesis]`: not provoked on purpose.

## Learned on the way

- **A gun's uid changes** whenever the game shuffles its two-gun hands: asked for by uid 9 "the SO2" brought the 1911. Read
  `holster.inv` right before `holster.want_uid`. In NY3_Mansion the rounds tell the pistols apart: SO2 12 of 12, .50 8 of
  8, revolver 6 of 6, 1911 7 of 7.
- The bridge's own `shot` does give a usable picture in a level (dark after the scripted darkening, gun and hand visible).

## NOT established

- The real app driving it, by hand, at the monitor; and anything worn. The blend was judged on one joint of one finger.
- The SO2's learned place is rolled about 15 degrees with the barrel straight. Not looked into.
