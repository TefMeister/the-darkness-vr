# DRK-028: Jackie's body follows the headset, Village's way (port b082, 2026-12-07 evening, session alone, Opus)

Tefa, away: *"can you look at body turning with the hmd, re8 again is a good example of what you have done, that bit
of lag and dead zones, side step as well"*; then *"body turns with the right stick in the game though, only when
turning around physically it doesn't"*. (First asked on the b035 wear, 2026-11-28: "the body turns with the head like
RE8".)

## 1. What Village does (visceral-re8-vr, note 2026-11-26b section 3, each number worn and chosen by Tefa)

- Turn: the body stays while the head is within 25 degrees of it (*"this is really good now!"*); past that it turns
  all the way to the head with a 0.18 s lag. Walking follows the head.
- Step: nothing moves while the neck (9 cm behind the eyes) is within 12 cm of where the body stands; past that, with
  the left stick at rest, the stick is pushed toward the headset (0.18 there) so the game walks him with its own steps
  and collision; it stops within 6 cm and gives up after 1.5 s.

## 2. What The Darkness had

Walking already follows the head (`ctl.head_walk`, b020). The head turns only the drawn picture
(`vr_xr_head.cpp TurnCamera`); Jackie's body turns only with the game's own turn (the right stick). The head's
position in the room is not used at all. Writing the game's view angles directly is a dead end (2026-11-28: the
picture jumped and the body swung, note 2026-11-28b).

## 3. The design: the game's own turn, and the room turned back

`vr_body_turn_logic.cpp` (pure, `tests/body_turn` 19/19 `[verified-numerically 2026-12-07]`) + `vr_body_turn.cpp`:
- **Turn:** past the dead zone the right stick gets a push of our own (as `ctl.level` already does for the pitch),
  at (head off body) / lag, measured against the game's turn rate (learned while turning). Whatever the game turns
  while the player's own right stick is at rest (and for 0.5 s after our push, as the turn eases out) is added to
  `body.turned`, and the head sampler turns the headset's room back by it (the head's orientation, and the controllers
  about the head) BEFORE the picture, the hands, walking and the HUD see it. So the body turns under a picture that
  holds still. The player's own stick turn is never counted or fought.
- **Step:** Village's, the anchor in the room's own (raw) axes, moved by how far the game's camera really went.
- Hooks: `vr_xr_head.cpp` (Sample / SampleHands), `vr_probe_frame.inc` (the game's own rows and position, before the
  head turns them), `vr_bridge.cpp` (the pad: the pushes, the player's stick always wins).
- Switches: `body.on` (`DK_VR_BODY_TURN`, default 1), `body.step` (`DK_VR_BODY_STEP`, default 1); live:
  `body.dead`, `body.lag`, `body.push`, `body.free`, `body.min`, `body.gsign`, `body.rsign`, `body.reset`; readouts
  `body.off`, `body.turned`, `body.game`, `body.view` (the drawn picture's yaw), `body.rate`, `body.step_off`,
  `body.text`; `[BODY]` log lines. Test tool: `dev-archive/build-scripts/dk_body.py`.

## 4. The run (pretend headset, NY3_Mansion, b082) `[verified-live 2026-12-07, simulator, n=1 run each]`

- The simulator's head yaw in `head_pose_command.json` is in RADIANS, positive = left (a "20" was 66 degrees left).
- Head 60 degrees left: the body turned 58.7 after it in about 1.2 s; `body.view` held at 49.07 throughout (0.6 more
  as the game's turn eased out). Head 89 degrees right: the body turned right, view held at 104.41. Head 57 left,
  sampled every 0.05 s: view 47.11 from the first sample to the last. Both signs (+1, +1) right.
- The first build's smallest push (0.25) left the body 8 degrees short: the game's own stick dead zone swallowed it.
  Now 0.35 (`body.min`).
- The game turns at about 100-200 degrees a second at a full stick (it ramps up), so a big turn takes about 1 s, longer
  than Village's 0.18 s lag: that is the game's own turn speed.
- The player's right stick for 1 s: the game turned 167 degrees, the view with it, `body.turned` unchanged, no push.
- Step: Village's 0.18 push did not move Jackie (inside the dead zone; gave up after 1.5 s); 0.3 crept and gave up;
  **0.4 arrived within about 0.6 s and stopped by itself**, out (30 cm) and back. Default 0.4.
- In the first seconds after a level loads the game turns Jackie's facing by itself (seen 127 -> 106, and 33 degrees
  more that the room did not take); after that, idle, the yaw holds still to the hundredth.
- **Installed:** `build-home-xr-b082` (the Desktop icon picks it): b081 + this, on by default. Saved build
  `body follows the head/v0.1.0-b069`.

## 5. Not established

- How it feels in the headset: the dead zone, the turn's speed (the game's own), the step's push (0.4 here against
  Village's 0.18), and whether turning the room back reads as smooth.
- The hands and the gun while the body turns under them (they ride the turned room: by construction, not looked at).
- The level-start facing drift: if it is taken into the room after a load, the view is off by it until the next
  turn (`body.reset` would jump it back). Not seen as a problem yet.
- Cutscenes and the car ride (the pushes are given only in a level, as walking by the head is).
