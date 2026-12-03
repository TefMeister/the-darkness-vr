# The heads shy away (b069) and long guns in both hands (b070) (2026-12-03 ~09:30-10:30, Build PC, Opus, no game run)

Tefa: *"as far as i could tell, snakes in The Darkness did not react to touch yesterday, maybe see what you did in re8,
as you got it working there"*, then *"please build the next version now, then see if you can get two handing long
weapons working in the darkness"*. **Nothing here has been run.** Both ports are built and installed; b070 contains b069.

## 1. Why the heads did not react (DRK-022)

Tefa wore b068 on 2026-12-02 23:03-23:1x (log `build-home-xr-b068/logs`, heads on) `[reported, n=1]`. The log:
both head palettes found at 23:04:59, then **30 touches** (hugin and munin, mostly the root joint 1 and the head
joint 10) but only **0.1 to 2.3 units deep** (average about 1, i.e. 2-3 cm) `[measured]`. The push was exactly the
overlap against balls of 2.0 (hand) / 1.6 (neck) / 2.8 (head) units: a head slid a few cm out of the hand at most,
lost in its own sway. The same fault as RE8's first hand wall (RE8-104/106, "everything still goes through
everything" until the shapes were widened; then *"tried with just hands and it works!"*).

## 2. Port b069 (`build-home-xr-b069`, saved `heads/v0.1.0-b062`)

- Balls 3.0 / 2.4 / 4.0 (about 7.5 / 6 / 10 cm); the head is asked away **2.5 x the overlap** (`heads.gain`) and
  **holds there 0.35 s** after the hand leaves (`heads.hold`) before the spring takes it back; `max_push` 10.
- A log line when a touch and its hold end: `head N let go: it was pushed X units at most (about Y cm)`, so a wear
  can be read from the log without the bridge.
- The rules: `tests/heads` 39 of 39 (the 30 old ones kept on b068's numbers, 9 new on the flinch and the hold)
  `[verified-numerically 2026-12-03]`. `[compile-verified 2026-12-03]`.
- **The bridge's variable table 256 -> 512** (`src/bridge/bridge.c` in the build tree only; the repo does not hold
  the bridge; backup `bridge.c.bak-2026-12-03-before-512` beside it). FAULTS row: fixed, not checked.

## 3. Port b070: a long gun in both hands (DRK-024; `build-home-xr-b070`, saved `two hands/v0.1.0-b063`)

`src/vr_two_hand_logic.h/.cpp` (pure rules, `tests/two_hand` 17 of 17 `[verified-numerically]`), wired in
`vr_one_gun.cpp`, `vr_hand_ik.cpp`, `vr_holsters.cpp` `[compile-verified 2026-12-03]`.

- **Which guns are long:** the held item's class, read from its vtable by the holster readout (4 times a second):
  CRPG_Object_ShotGun, ShotGun_Pit, Rifle, MiniGun (dossier 6j's class table). **Which class the game's SMGs and
  assault rifles are is NOT known** (the dossier never checked a template); if they turn out to be the pistols'
  CRPG_Object_Gun, `two.gun 1` counts that class too. A `[TWO] in the right hand: item #N class C vtable V` line
  names every new item in hand, so the first run with any gun settles it.
- **The aim:** while the left hand is docked on a long gun's front grip (LG, as on the pistol), the right
  controller's axes are turned by the smallest turn that lays the barrel from the right hand onto the left
  controller; the right hand's cant (roll) stays. Done in the hand feed before the dock and the body touch, and
  again in the rotation hook, so the drawn gun, the docked left hand and the shot (since b041 along the model's own
  barrel, `shot.aim 2`) all follow. Hands nearer than 6 units (15 cm): no two-hand aim.
- **Where the left hand sits:** on a long gun the front-grip spot slides along the fore-end with the left controller,
  13 to 66 cm ahead of the right hand (`two.back_max` -5, `two.back_min` -26), at the pistol grip spot's side and
  height; it catches within 6 units of that line (`two.reach`). The slide and the magazine well zones are off on a
  long gun (they are the pistol's).
- Bridge: `two.on` (default 1, `DK_VR_TWO_HAND`), `two.gun`, `two.min_sep`, `two.back_min`, `two.back_max`,
  `two.reach`; readouts `two.vt`, `two.long`, `two.active`, `two.frames`.

## What is NOT established

| question | how a run shows it |
| --- | --- |
| Do the heads now visibly flinch? | Tefa's word; the `let go` lines say how far each head went |
| Which class are the SMGs / assault rifles? | the `[TWO] in the right hand` line with one in hand |
| Does the two-hand aim turn the drawn gun and the shot? | `two.active` 1, the gun and the hit point follow the left hand |
| Is "back" really along the barrel for a long gun's model? | the gun pointing at the left hand, not across it; if not, the barrel row differs per model |
| Where to get a long gun | the car ride's shotgun (DRK board: "shotgun by hand in the car ride"), or a level whose enemies drop them; the campaign guns are not in NY3_Mansion's inventory (note 2026-11-30b) |

## 4. The run (10:44-11:00, `/lm`-style session alone with Tefa's yes, pretend headset, NY3_Mansion) and port b071

Test copies `build-test-b070` / `-b071` (dk_clone.py), the level jump (dk_place.py --keep), all readings through the bridge.

- **No long gun could be put in Jackie's hands.** The developer menu's own item commands run from the pause-menu doorway
  (`DK_DEVMENU_GAME_CMD`): `cl_additem("weapon_ShgCombat"); cl_additem("Weapon_Automatic"); cl_additem("weapon_SMG")`
  and, second run, `cmd_forced(giveall)` (the menu's "Level-kit"): both ran (`[DEVMENU] cheat #2 ... console_found=1`),
  the inventory stayed the same 5 items `[measured, n=1 each]`. The template names are in `Content/Gui/CubeWnd.xcr`
  (INGAME_ITEM): weapon_ShgCombat, weapon_ShgRiot, Weapon_Automatic, weapon_SMG, weapon_Tactical, weapon_OW_Rifle_1/2,
  weapon_Heligun, weapon_nailgun, weapon_Revolver_01..03. Next ways: a level whose enemies drop them, or the car ride.
- **The class readout works:** the pistol in hand logs `[TWO] in the right hand: item #1 class 3 vtable 8206F578`
  `[verified-live 2026-12-03]` (the dossier's CRPG_Object_Gun).
- **The two-hand aim, on the pistol counted long (`two.gun 1`)**, shots read from `[SHOT] final` `[verified-live, n=1 each]`:
  one hand 26 deg down along the pistol; two hands, the left hand 30 cm ahead on the line: 33 deg down (8 deg LOW: b070
  laid the barrel through the left hand, but the fore-end sits 1.76 units below the barrel line); the left hand 15 cm
  higher: level; 15 cm to the side: the shot swings 29 deg (27 expected). `two.active` 1 while docked, 0 on letting go.
- **Port b071** (`build-home-xr-b071`, saved `two hands/v0.1.0-b064`): the aim turns so the FRONT GRIP lands on the left
  hand. Run: the left hand on the fore-end at 30 and at 50 cm: the shot exactly as one-handed (0.654 0.618 -0.437 all
  three); 20 cm higher: about 30 deg up; the dock reads 0.0 units from its spot `[verified-live 2026-12-03, n=1 each]`.
  Rules `tests/two_hand` 20 of 20.
- **The heads (b069, inside b070 / b071):** Darkness out, the pretend left hand held in a head 30 s: picture pair with
  `heads.on` 1 / 0: the touched head lifted well clear of the hand with it on, at the shoulder by the hand with it off;
  log: `head 1 let go: pushed 10.0 units (about 25 cm)` (the limit), head 0: 13 cm and 6 cm `[verified-live, n=1]`.
  **Seen:** a hand held still at a head makes it come back into the hand after the hold and flinch again (touches 5..11
  in 30 s): a pecking loop. Tefa to judge whether that reads as alive or as twitching (`heads.hold` longer calms it).
- Controls learnt (KNOWN.md): in a level the Quest's **Y is the left controller's** (the Darkness); the menu button
  tapped = the journal, held 0.8 s = the pause menu, then the left X = the developer doorway.
- Tool: `build-scripts/dk_two.py <right> <back> <up> [s] [--no-grip] [--fire]`: both hands on a gun, the left hand
  along the right controller's gun rows, the grip squeezed, one shot.

## 5. Looking for a long gun (11:10-11:45, session alone, Tefa's yes)

- **`cl_additem` is a stub in the shipped game** `[inferred-static 2026-12-03]`: the name `additem` (0x82080304) is
  registered in `sub_823FF1D0` with the handler `sub_82401390` = a jump to the client object's table slot +1128 =
  `sub_823FCA88`, which copies an EMPTY local buffer (not its argument) into the object at + 7884 and destroys the
  argument. The item name is never read. That is why the debug menu's item entries did nothing (section 4).
- **`giveall` is control command 35** (`sub_82401178(this, "giveall", 35)` in the same registrar; givedarknesslevel1..5
  and the demon arm follow); where command 35 is handled was NOT found (`sub_8217B810` compares 35 but as the '#'
  character of a text parser). It ran and gave nothing; whether it is stubbed or gated is not known.
- **A level jump always starts Jackie with the same kit** `[measured 2026-12-03, n=3 maps]`: OW1_Trench: the two
  pistols and the empty hands; NY3_Ship and NY3_Mansion: the same plus the two Darkness guns (#7). Every story level's
  `_Common.XDF` holds the long guns' templates (weapon_shgcombat, _shgriot, _smg, _automatic, _tactical; NY1_Tunnel only
  weapon_shgcombatintro), so they exist in the level, but only as pickups or in enemies' hands.
- So a long gun in hand needs ONE of: (a) Jackie picks one up in a level (an enemy's dropped gun; play), (b) the game's
  real "add item by template" found and called from our code (a static dig: the pickup path, `autopickup` in the item
  flags table, dossier 6p), (c) a save from a playthrough that has one.
- Tool: `build-scripts/dk_kits.py <test build> <map>[:state] ...` jumps to each map and writes what Jackie carries
  (dk_kits.tsv beside it).
