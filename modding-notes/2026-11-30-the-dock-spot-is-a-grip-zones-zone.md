# The dock spot is a Grip Zones zone, and sits 5 cm lower (port b050, 2026-11-30 00:00-00:30, Fable, simulator)

`[ID DRK-004]`. Tefa, 2026-11-29 late, after wearing port b049: *"lets finish one handed shooting first, complete with
holsters and reloading and all that, and we need to het the window view tools working in here now, as the left hand
when docked sits wrong, about 5cm too high"* `[reported 2026-11-29, n=1 wear]`. Before that, the same evening: the
same one-gun system is wanted for the left hand alone (the right hand free), and in the end both together as dual
wielding. **Tefa's order: one-handed shooting first, complete (holsters, reloading); then the left hand; then dual.**

Port **b050** = b049 + the two things below. Test copy `build-test-b050`, installed as `build-home-xr-b050` (the
Desktop icon starts it), saved `one gun/v0.1.0-b050`. Not worn.

## What changed

1. **The built-in dock spot is 5 cm lower:** `dock.y` -0.6 -> -2.57 world units (5 cm = 1.97 units at 39.37 units a
   metre), in `vr_one_gun.cpp` (`kSpotBuiltIn`). "Up" here is the right controller's own up axis; that it is what
   Tefa sees as "high" with the gun held is `[hypothesis]`, and the window below is there to set it by eye.
2. **The link to the Grip Zones window (`vr_zones_link.cpp`, new).** The port keeps the window's two files in
   `reframework\data\grip_zones\` beside the program: it reads `zones.json` (per gun, here "124", over "default":
   "grip": x, y, z, r in metres; +x = to the gun's left, y up, z forward, r = how near the left controller must be)
   within a quarter second of a change and sets the dock from it; it writes `zones_state.json` four times a second
   (the gun in the right hand, `"only": ["grip"]`, the zone's size and the left controller's distance in cm). No file
   = it writes one with the built-in numbers, so the sliders start on the truth. Bridge: `zones.on` (DK_ZONES, default
   1), `zones.reads`, `zones.text`.
3. **Grip Zones (its own repo, the same night):** it takes a game that is not Village when the game's folder holds
   `reframework\data\grip_zones`; it follows whichever game is running (The Darkness is found by its program's name);
   it shows only the zones the game names (`only`). Its self-test: 18 of 18.

## The run `[verified-live 2026-11-30, simulator, n=1 run]`

NY3_Mansion by the level jump, the pistol out, the left hand docked (`[DOCK] ... spot -1.2 -2.6 0.6`). The game wrote
`zones.json` with the built-in numbers (x 0.0305, y -0.0653, z 0.0152, r 0.2032 m). The Grip Zones window, started
with no game named, found the running game and wrote its own marker file there. A zone set through the window's
remote file (`{"seq": 5001, "zone": "grip", "up": -9.0, "right": -3.0, "forward": 1.5, "size": 25.0}`) was answered
`ok: true, group "124"`; 0.6 s later the game's log read `[ZONES] the dock spot from the Grip Zones file: gun 124: x
0.030 y -0.090 z 0.015 r 0.250 m (the gun's own offsets, the gun's own size)`, and the state file's line went from
`r_cm 20.3, hand_cm 7.8` to `r_cm 25.0, hand_cm 10.0`.

## Not established

- Nothing here was worn. Whether 5 cm lower along the controller's up is the right direction; whether the window's
  sliders read the right way round for this game (left / right is turned round for Village's guns: check in the headset).
- The window itself was not looked at (it ran minimised): that it shows the FRONT GRIP box alone is from the code and
  the self-test, not from a picture.
- Window View with The Darkness: not tried here. It was built for and tested on games that draw this way (its own
  stand-in test), and worn only in Village.
- The file reader in `vr_zones_link.cpp` is a small one made for this file's shape; it has no test of its own yet
  beyond this run.

## Next, in Tefa's order (one-handed shooting, complete)

- The hand reload on the one gun (DRK-015: the simulator run of the reload readout first).
- Holsters as in the other Visceral mods (Holster Zones needs the same kind of link as this one).
- The empty left hand's pose (Hand Poser, the link exists since port b033).
- Then the left hand alone (`gun.entry 0`, the left trigger fires, the dock mirrored), then both.

## The build folders' game data (the same night)

23 build folders (home b016, b017, b037 to b044, b049, b050; test b037 to b050) each held a full real copy of the
game's data, 6.8 GB apiece: a plain folder copy walks through the `Assets` junction. Each copy matched the shared
`game-files` file for file by name and size `[measured 2026-11-30]`; on Tefa's yes ("yes please") the copies were
replaced by the junction again: the drive went from 51 GB to 206 GB free. No build's own files were touched.
**New build folders are made with `build-scripts/dk_clone.py`** (it never walks into the junction and makes it again
in the new folder; tried once on a throwaway folder).
