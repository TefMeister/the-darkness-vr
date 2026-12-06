# Enhanced VR Presence on The Darkness: the basic link, port b076 (2026-12-06, ordinary session, Opus, pretend headset)

`[ID DRK-026]`. Tefa: *"can you try to get the very basic functions to work with The Darkness with EVP app, we will need
to do a whole lot of tuning there too"*. Enhanced VR Presence (repo `enhanced-vr-presence`, made for Visceral RE8) now
knows two games. Test copy `C:\NonSteam\the-darkness\build-test-b076`; the installed headset build stays b075.

## Built

- **Port b076 = b075 + the EVP link.**
  - `vr_evp_link.cpp` (new): reads the app's `evp.json` every 50 ms in the Grip Zones folder this port already shares
    (`<exe>\reframework\data\grip_zones\`), takes only `"fly"`; a file older than 2 s = the app is gone = fly off.
    Writes `evp_state.json` every 250 ms: the gun in the right hand (model number), fly, the three zones (grip, part,
    well) with their sizes, and the head, gun and left hand **in the room** (`cam_w` = `hmd_room` = the head the game
    keeps, `gun_w` / `rhand_w` = the right controller, `lhand_w` = the left one). The app maps world to room from
    `cam_w` against `hmd_room`; both the same head = the map is the room itself, and the drawn hands sit where the
    controllers are (vr_hand_ik.cpp), so the app's "Look at the gun", "Look at left hand" and "round" fly round the
    right places. Bridge: `evp.on`, `evp.fly`, `evp.text`.
  - **The fly camera** (`vr_xr_head.cpp`, `vr_probe_frame.inc`): while flying, the head is split in two. Everything in
    the game that reads the head (`LastHands`: the hand IK, holsters, wheels, walking by the head, the HUD panel; the
    rows `NoteView` keeps for the hand hooks) gets the head as it was when FLY went on; then `FlyView`, after
    `NoteView` in the camera hook, moves the drawn picture alone to the real, flying head: its turn away from that head
    in that head's own axes, and its walk away laid along the camera rows times `fly.scale` (39.37 world units a metre,
    ik.scale's number). Bridge: `fly.scale`, `fly.cm` (the drawn eye's distance from the kept head).
  - `vr_zones_link.cpp`: zones.json read every 50 ms (was 250), the pace RE8's b213 set for EVP.
- **The app** (`enhanced-vr-presence`): `GameKind` Village / Darkness, found by the running program
  (`darknessrecomp.exe`) or `--game <folder>`; it follows a game started after it. The Darkness's data folder is the
  Grip Zones one; its slide zone keeps the key `"part"` in zones.json (Village's is `"slide"`); its guns are named
  "The Darkness gun <number>" in the saves; no moves (tracks.json) are written for it; the status line says what step 1
  has there. Self-test: 5 new checks, all pass.
- **The robot's hands** (`visceral-re8-vr` `dev-archive/rebuild2/tools/sim/puppet.py`): `PUPPET_CMD` / `PUPPET_EVP`
  point it at another game's command file and evp.json (unset = Village's, as before), so its "hold still while FLY is
  on" works here too.
- **One click:** `dev-archive/build-scripts/dk_evp_start.bat`, the Desktop icon **"Darkness EVP test"** (The Darkness's
  own icon): VR Bench on, the test copy into NY3_Mansion (`dk_place.py --keep`), the robot's hands in a minimised
  window of their own, the pistol into the right hand (`dk_evp_gun.py`: asks the bridge's `holster.want` until
  `gun.model_a` is not 0; one ask straight after the level started was let go by the game), the head home, the app.

## Proof `[verified-live 2026-12-06, simulator, n=3 runs]`

- FLY on (the app's evp.json, by a loop and then by the app's own FLY box), the pretend head flown 47 cm aside and turned
  40 degrees: `ik.last` before and after: the hand targets `L(-3486.9 -267.5 -942.8) R(-3471.7 -271.6 -942.8)`, the head
  the hands use `(0, 1.7, 0)` and the hand hooks' camera unchanged to the decimal; `fly.cm` 47.2; the picture shows
  Jackie from beside him, arm and pistol where they were. FLY off: all back as before.
- The app's "Look at the gun" put the camera about 20 cm from the pistol; "round ▶" circled to the back of the hand;
  hands within 0.1 world unit (2.5 mm) through all of it.
- The Grip zones tab: the slide row opened, `+` once: zones.json got `"124": {"part": {"x": -0.001, ...}}` and the
  game logged `part, gun 124: x -0.001 ...` (the gun's own offsets) at once. Put back afterwards.
- The one-click start, run as a double click does: game in the level, robot hands running, gun 124 in hand, app open.

## Found

- **The pretend headset carries its controllers along with its head by itself** when nothing (VR Bench) gives them:
  the first run had VR Bench switched off (`vrbench.py status` after `dk_place.py`), so the hands moved with the flown
  head. With VR Bench switched on before `dk_place.py`, the robot's hands reach the game. FAULTS.md row (dk_place.py's
  own VR Bench start did not leave it on, cause not looked at).
- In The Darkness the controller's place IS the drawn hand's place (to the IK's reach), so room places are enough for the
  app's helpers; no world-to-room map is needed.
- Seen in the flown pictures: the sleeve fills the near view when the camera sits beside the arm (the camera is inside
  Jackie's arm there); the picture's brightness changes with the camera's angle.

## Not in this step (Village's EVP has them)

Puppet mode (the left hand placed by the app), the hand onto a zone when its row is opened, the moves on the slider and
key frames, the zone spheres, picking. Playing with FLY off: the app now writes W A S D into the robot's command file
in the game's test folder (where the one-click start keeps it) `[compile-verified]`; untried on The Darkness.

## Not established

- Tefa has not tried any of it.
- Whether 39.37 world units a metre is the true scale for the fly camera (it is the hands' number, `[inferred-static]`).
- Headset mirror mode (`DK_XR_HEAD_MIRROR=1`) with FLY: written for, not run.
