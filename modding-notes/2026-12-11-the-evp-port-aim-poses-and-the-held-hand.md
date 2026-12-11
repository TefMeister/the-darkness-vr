# 2026-12-11: the Enhanced VR Presence port: the gun's aim, the finger pose files, the held left hand (DRK-039)

The step-by-step log is `enhanced-vr-presence` `docs/PORTING.md`, steps 5 to 9 (what the app needed, where it was found in
the game, what was written, the proof). This note keeps only what matters for The Darkness's port itself.

## What the port gained

| Port | Part | What |
|---|---|---|
| b084 | `vr_gun_aim.cpp` | zones.json `aim` (pitch yaw roll, x y z, size). The turn and the move go in where the right controller's axes and place are made (`vr_hand_ik.cpp` `ControllerAxes` / `ControllerPoint`), so the hand, the dock, the touch, the two-hand aim and the line-up's learning all see the same controller. The size is the last write on the gun's matrices in the set-up hook (`vr_gun_model.cpp`). Values `gunaim.*`, `gunmodel.size`, `gunmodel.sized`. |
| b084 | `vr_gun_poses.cpp` | picks `hand_poser/guns/<gun>[ @ <spot>].json` five times a second and hands the joints to `vr_hand_poser_link.cpp`'s writer, which now also reports all 30 finger joints. Switch `poser.files` (DK_POSES=0). Values `poses.*`. |
| b084 | `vr_evp_link.cpp` | the state file: `tabs` now zones, poses, weapon, holsters, freeze, game; `gunname`, `lspot`, `rspot`, `lpose`, `rpose`, `lj`, `rj`. |
| b085 | `vr_one_gun.cpp` `DockStep`, `AppHold` | the app holds the left hand on a zone: the hand's place and grip swapped at the top of the dock step; `dock.app_solves`. |

## Measured on the simulator (the pistol, NY3_Mansion, n=1 each) `[verified-live 2026-12-11]`

- Aim: yaw 30 swung the muzzle 30 degrees to the gun's left in the picture; pitch 30 + size 40 drew the gun pitched and
  bigger (`gunmodel.size` 1.4). The gun's learned place in the hand stayed "barrel 0 -1 0, scale 1.00" throughout: the
  line-up does not see the aim. Through the app's Weapon tab: weapon 124's own numbers written and answered; RESET ALL.
- Finger file: the right index at 60 60 40 read back exactly; changed live; file gone = the game's own fingers.
- Hold: the slide row opened in the app: dock 1 on "part", the hand's distance to the zone 0.433 m -> 0; the app ended
  abruptly: the hand free again within four seconds.

## Not checked `[hypothesis]` until run

- The pitch's sign by eye in a headset; roll; the move's three directions one by one.
- A shot's direction with a turned gun (read from the code: the shot leaves along the drawn muzzle with shot.aim 2, so it
  should follow).
- Long guns: aim, size (their bone tables), the hold on a sliding front grip. The well with a magazine in hand.
- `poser.files` is ON by default and runs the finger read after every hand solve: worn for the first time on b085.
- Letting a held hand go by clicking the open row again (the test's click missed the renamed button).

## Found on the way

- With the robot hand's level pose the pistol points straight down: the simulator's identity pose has the handle axis
  forward. Raise and pitch the robot hand for pictures.
- Polling the bridge while `dk_evp_start.bat` asks for the pistol makes that ask miss (one program at a time on the
  pipe): the gun did not come until asked again.
- The live checker reports "LOG FAIL" for a run from a test copy (it watches the installed copy's log): a Lanes fault,
  filed.
