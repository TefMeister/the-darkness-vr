# The Darkness speaking: the game's screen effect off, a dark frame of our own in its place (DRK-105, test copy b157)

2027-01-01, Build PC, /pd then the pretend headset (session alone), Fable. The PC was shared with the Silent Hill 2
window: the game ran only while Silent Hill 2 was closed and its claim released.

Tefa, 2027-01-01: "when the Darkness speaks and the screen changes the effects, the framerate dropped significantly. is
there a way to turn off these effects and just dim the whole picture with Vignette at the corners, maybe stylized
vignette with barbed tentacles moving at the side of view or something custom that doesn't attack frame rate?"

## The short of it

- The game's effect is three extra full-screen passes and two extra copies of the picture, about 1 ms of the card's
  time per eye. In the Chinatown street, at one spot, it takes the rate from 72 to 73 eye pairs a second down to 63.
- Switched off, the rate is back at 72 to 73. Our own dark frame in its place costs nothing that can be measured.
- Test copy `build-test-b157` (saved `DRK-105/v0.1.0-b096`, program da7f8b2aece5) has the switch on by default. Not
  installed, not worn. The Desktop icon stays on b153.

## What the game does

- `[inferred-static 2027-01-01]` The player's client data (player object +396) holds an amount at +4376 (0 to 1) and a
  flag byte at +7264. `sub_821A65D8` (r3 = the client data) runs once a game tick: flag bit 1 set = the amount rises
  (a rate read from 0x82A48E40), bit 0 alone = it holds, neither = it falls. `sub_821CED18` (at 0x821D0480) sets the
  amount from a level it asks `sub_827B96C8` for while bit 0 is set. The respawn reset `sub_821A38C0` clears it and
  `sub_821A4820` copies it from another client data.
- `[inferred-static 2027-01-01]` The client screen pass `sub_821570E8` reads both at two sites (0x82159100 and a twin
  further down) and, when the amount is above a small number, draws with the shader `XREngine_RadialBlurInvert`, the
  amount its strength.
- `[inferred-static 2027-01-01]` The player's template in `Sv.xcr` names the keys `DARKNESSVOICE_CC = cc_darknessvoice`
  and `DARKNESSVOICEMIN` (0.2) beside `HURTEFFECT_CC = cc_hurt`; the program precaches `CC_DarknessVoice` between
  `CC_Hurt` and `CC_Hurt_Tunnel` in `sub_82145C58`. The keys are looked up by hash: no reference to their names.
- `[measured 2027-01-01, n=3 starts]` That this amount IS the Darkness speaking: on every start of NY1_Chinatown, as
  Jackie walks from the station into the street, the amount comes up by the game's own doing for about 4 s with flag
  bit 0 set, moving up and down between 0.1 and 0.4 (the voice's loudness), and is gone again. Nobody listened to the
  sound in these runs; that it is a line of the Darkness is `[hypothesis]`, from the key names.
- `[measured 2027-01-01]` The tick runs for two client datas in turn (two addresses in the log), and the amount shows on
  one and reads 0 on the other tick after tick. The screen pass function is called about 2,500 to 2,800 times a second
  at 72 eye pairs a second, so it is not once a frame.

## What it costs (pretend headset, NY1_Chinatown, the street, DK_MONO=1, the no-damage cheat)

Method: the pass ledger and the card's own time stamps of DRK-073 (`dk_card_run.py`), through the new
`dk_voice_run.py <ledger> <tag> <way>`; the effect held up with `fx.voice_force 1` (amount 1.0). Only readings with the
same draw count are compared (1,702 or 1,703 draws a frame); the player's place moved by itself once in the run, and the
readings at 2,300 to 2,500 draws are left out.

| way | eye pairs a second | the card, ms a frame | full-screen passes | copies 1280 x 720 |
| --- | --- | --- | --- | --- |
| plain (nothing forced), 3 readings | 71.7, 71.3 / 73.3, 73.2 / 72.9, 73.4 | 6.8 to 7.3 | 4 passes, 1.05 ms | 1, 0.08 ms |
| the game's effect held up, 1 reading | 62.8, 63.4 | 7.8 | 7 passes, 1.70 ms | 3, 0.47 ms |
| the effect held up, its drawing off, 3 readings | 73.0, 72.2 / 73.2, 73.3 / 73.2, 73.5 | 6.8 to 7.2 | 4 passes, 1.03 ms | 1, 0.08 ms |
| the same with our dark frame shown, 2 readings | 72.7, 73.2 / 73.3, 73.2 | 6.9 to 7.2 | 4 | 1 |
| our dark frame alone, nothing forced, 1 reading | 70.2, 69.7 | 7.2 to 8.3 | 4 | 1 |

- `[measured 2027-01-01, n=1 reading at this draw count; the same picture at 2,300 to 2,500 draws: 53 against 56 to 57]`
  The game's effect costs about 9.5 eye pairs a second at this spot (13 %), and 1.0 ms of the card's time per eye:
  three more full-screen passes (0.65 ms) and two more copies of the picture (0.39 ms).
- `[measured 2027-01-01, n=3]` With its drawing switched off the rate is the plain one.
- `[measured 2027-01-01, n=2]` Our dark frame in its place costs nothing that shows (73.0 against 73.3). The one reading
  of the frame alone (70) is 2 to 3 under plain and was not repeated: a point to look at again, not a finding.
- `[measured 2027-01-01, n=1 each]` A real speech (nothing forced), read by the port itself (screen passes a second in the
  3 s before it against during it): with the game's effect 2,730 before, 2,567 during (6 % down; the amount is 0.1 to
  0.4 there, not 1); with the effect off and our frame 2,765 before, 2,816 during (no dip). The "before" seconds hold
  the pause menu of the cheat and the first steps, so these two are rough.
- On the pretend headset the drop is a sixth at most. On the real headset the street sits at the edge of 72, so the
  same cost can halve the shown rate: that would be the "dropped significantly". `[hypothesis]`, not measured worn.

## What was built

- **SDK patch 29** (`dev-archive/sdk-patches/29-second-overlay-fixed-to-the-head`): the overlay of patch 19 gets a
  second slot, submitted in OpenXR's VIEW space after the room picture: `rex_xr_veil(...)`, the same arguments as
  `rex_xr_overlay`. (The number 28 is kept for DRK-104's scissor.)
- **`port-project/src/vr_voice_fx.cpp`**: hooks on `sub_821A65D8` (reads the amount and the flags of every client data
  that ticks) and on `sub_821570E8` (with `fx.voice_off 1`, the default, the amount and the two flag bits of every
  client data read 0 for the length of the screen pass and are put back after it: the game's own state is not
  changed). `fx.voice_force 1` holds the rising flag up for tests. Live values: `fx.voice_seen`, `fx.voice_flags`,
  `fx.voice_rises`, `fx.voice_hidden`, `fx.voice_spoken`, `fx.voice_spoke_s`, `fx.voice_rate_before`,
  `fx.voice_rate_during`.
- **The dark frame** (`vr_veil_logic.h`, number test `tests/veil`, 24 checks): drawn once on the processor, 512 x 512,
  no picture file: everything dimmed a little (0.22), darker toward the rim (0.92), and fourteen barbed tentacles that
  curl along the rim. It hangs 2 m ahead of the eyes, fixed to the head (`veil.dist`, `veil.tangent` 1.45). It comes
  in from 1.7 times its size over 0.6 s and goes over 1 s on its own clock (the game's amount flickers with the voice),
  and moves by its pose alone: a slow roll of 3 degrees each way in 11 s and a slow breath of 2 %. Only the fade draws
  the picture again: 15 uploads for one speech `[measured 2027-01-01]`. `veil.on` -1 = with the speech, 0 = never,
  1 = always. A watch thread takes it down when the screen passes stop (menus, loading).
- **`dev-archive/build-scripts/dk_voice_run.py`**: the five ways (base, game, off, ours, look) in front of
  `dk_card_run.py`.

## Traps

- `fx.voice_force` back to 0 must take the flag off on EVERY client data: the first version cleared one and the effect
  stayed up, so the first "plain" readings were readings of the effect (run 1, thrown away).
- The game's window grabbed by `dk_try.take_shot` is black here; the pretend headset's own capture shows the picture.
- The street's draw count changed by itself during the run (2,300 to 2,500, then 1,702): look at the draw count of every
  reading before comparing two.
- `tasklist | grep "darknessrecomp\|python" | head` hides the game behind ten python lines: it looked closed and was not.

## Not done, not known

- Nobody has worn it. Whether the frame still reads as "the Darkness is speaking", how dark it should be, and whether
  its tentacles show at the rim of the real headset's view (its view is not the pretend headset's) are Tefa's look.
- The colour table `cc_darknessvoice`: where it is applied was not found. With the effect off the picture in the
  pretend headset kept its colours during the held effect, so it goes with the same switch `[measured, n=1, by eye]`.
- Other places where the Darkness speaks (the template names dialogue for NY1_Orphanage, NY2_GunHill, OW1_Trenches,
  NY3_Pier, OW2_GermanHQ) were not visited.
- The final program of b157 (da7f8b2aece5, the switch on by default) was built and not run: it differs from the program
  that was run by that one default value; the run with `DK_VR_VOICE_OFF=1` went the same way.
