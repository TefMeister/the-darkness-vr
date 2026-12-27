# 2026-12-27: a magazine in the left hand on every magazine gun (port b109, DRK-069), built, not run

Tefa 2026-12-27, after wearing b108: "Mags need to appear in hand for all guns, but functionally they all seem to work."
Built as /pd work while another game's session held the PC: no game was started. `[compile-verified]` only.

Test folder: `build-test-b109` (a clone of `build-home-xr-b108` with the new program, exe sha256 starts a960443ede1e).
The installed build is still b108.

## Why the hand was empty

A magazine in the left hand has always been the game's SECOND pistol with all but its magazine folded away
(`vr_gun_model_logic.h`, 2026-12-02). That needs the game to have put a second gun in the left hand by itself. A rifle, a
shotgun, an SMG or a single pistol has none, and both character drawers then never ask about the left hand at all
`[inferred-static 2026-12-27]`: sub_82165D20 (around 0x82168190) and sub_82129D90 set up record B (ClientData + 9872)
only when

- record B's model number (u16, ClientData + 9914) is not 0,
- the flags byte ClientData + 10104 has bit 0x8 set and bit 0x2 clear,
- (ClientData + 388 | + 404 | + 408) has bit 0x20 clear.

Record A (the right hand) is asked about first, same rules, flags byte + 10064, hide bit 0x80000000.

sub_821D4BC8 itself reads of a record: + 42 the model number, + 50 the attach point, + 59 the bone, + 36 (u16), + 54
(u8), + 64 (u32); its caller reads + 38 and + 40 (u16) afterwards. Record B, whenever the game filled it, was bone 23,
attach point 1 `[measured: 679 "[GUN] ... record B" lines of the kept run logs]`; record A bone 22, attach point 0.

## What b109 does

1. **The left hand is lent the held gun's model** (`vr_left_mag.cpp`, rules in `vr_left_mag_logic.h`). When a drawer
   asks about record A of the DRAWN player body, and a magazine is to be seen in the left hand, and the right hand's gun
   has a magazine that comes out, and record B is empty: the fields above are written into record B from record A's,
   with bone 23, attach point 1 and a flags byte that lets the drawer through. The drawer looks at record B right after
   that, finds a gun, asks, and the existing code folds everything but the magazine away.
   - Only on the ClientData that is drawn (a draw copy), only those fields.
   - Given back exactly as it stood the moment the magazine is gone (pushed home, dropped, half way in the well), at the
     question about record A or record B, whichever comes first.
   - If the game wrote record B itself meanwhile, it is the game's: nothing is put back over it (`leftmag.taken`).
   - Never with the one-gun rule off, never with an empty right hand, never when the game holds a second gun there (that
     one is the magazine, as before).
   - `DK_VR_LEFT_MAG=0` or `leftmag.on 0` switches it off.
2. **The magazine is brought into the palm** (`dkgm::LeftOff`). The left copy is held as the game holds a second gun: the
   model's origin (the top of the pistol grip) in the hand. A pistol's magazine is inside that grip. A long gun's hangs
   ahead of it (the assault rifle's 4 world units), so its bone is moved until its pivot sits where the 1911's magazine
   has its own (0.33, 0, 0.77), read from the skeleton as it is drawn. Pistols are not moved (as worn since b063).
   Tune for every gun: `gunmodel.left_x / _y / _z` (the model's own space: x along the barrel, y side, z up).

Guns it covers: 1911, .50, SO2, SMG, assault rifle, tactical rifle, the riot shotgun's drum.
**Not covered:** the combat shotgun (shells), the WW1 rifle and the Mauser (clips), the revolver (rounds). Their models
have no part that comes out, so there is nothing of the game's to show; that needs a drawn model of our own (or a part
borrowed from another gun's model, which has to be loaded in the level first). Left on the board.

## Checks

- `tests/left_mag` (new): 25 checks, 0 failed. `tests/gun_model`: 26, 0 failed. All 27 folders pass.
- The port builds (build errorlevel 0); the new file's objects are in the build log.
- `dk_reload_all.py` has two new lines per magazine gun: "3 the magazine is drawn in the left hand" (gunmodel.left 1 and
  gunmodel.left_draws going up for half a second) and "4 pushed home: the left hand's record is given back".

## What the first run has to show (pretend headset, then a picture)

| Seen | Means |
| --- | --- |
| `leftmag.lends` goes up at the hip, `gunmodel.left_draws` counts, a magazine in the picture's left hand | it works; then tune its place per gun |
| `leftmag.lends` up, `gunmodel.left_draws` stays | the drawer still skips record B: read (ClientData + 388/404/408) bit 0x20, and the draw copy being refreshed between the two questions |
| `gunmodel.left_draws` counts, nothing in the picture | the bones were changed but the magazine sits far from the hand (LeftOff's guess about the pivot) or `gunmodel.no_inst` counts (no skeleton instance for a lent record) |
| a whole second gun in the left hand | the fold did not happen; the hook's own guard should have answered "empty": look at `gunmodel.other` |
| `leftmag.taken` counts every frame | the draw copy is rewritten from the game's own each frame after our write: lend later (at record B's gate) instead |

`[hypothesis]` to settle there: a magazine bone's pivot is at its top end on every gun; the draw copy keeps what was
written between the question about A and the look at B (the same function, a few lines apart: likely).

## Inspector

`vr_one_gun.cpp` grew by 3 lines (now 849, soft limit 800): its split is already owed on DRK-069's row.

## RUN 2026-12-27 ~02:10 to 02:45 (pretend headset, session alone, NY3_Mansion): it works; installed as b110

- **b109** `[verified-live 2026-12-27, simulator, n=1]`: `gunmodel.left_draws` counted for every magazine gun and the log
  said "first left-hand magazine draw changed (no animation playing, instance put back)". Two faults of mine: the
  `leftmag.*` readouts were registered at the first use, too late for the bridge (they read -999); and the log wrote one
  line per draw, because **the drawn ClientData is made anew from the game's own every frame** (record B read empty again
  at each draw, counted wrongly as "the game's own"). So a lent record needs no giving back in practice: it is lent again
  for every draw while wanted. The hypothesis "the draw copy keeps what was written between the question about A and
  the look at B" holds.
- **b110** = b109 + the readouts registered at start (`vr_one_gun.cpp` RegisterVars), a `refreshed` case in the rules
  (not "taken"), one log line per magazine (`leftmag.shows`). `tests/left_mag` 27 checks.
- `dk_reload_all.py g3 g5 g2 g4 g1 g15 g16` on b110, fresh level: **86 PASS, 0 FAIL**. Lines 3 and 4 pass on the assault
  rifle, tactical rifle, riot shotgun (lent 1), and on the SMG, .50 and SO2 (lent 0: for these the game itself holds a
  second gun of the kind in the left hand, so the old way draws the magazine and nothing is lent).
- Pictures (the simulator's own left eye; `dk_left_mag_shots.py`, new, with `DK_HOLD_S`): the assault rifle's curved
  magazine, the riot shotgun's drum and the SMG's stick magazine are drawn at the left hand, and the gun in the right hand
  shows its well empty. The magazine sits where a fist round a pistol grip would hold it: with the open hand the pretend
  headset shows, that is at the heel of the hand, a little behind the fingers. Left as it is for Tefa's eyes
  (`gunmodel.left_x / _y / _z`). The .50's picture was too dark to read.
- A run of the same test straight after the picture script failed from "shot dry" on, for every gun: the picture script
  takes a magazine and drops it, which leaves each gun with its magazine out (the reload state is kept per gun). A test
  artefact; the fresh-level run is the one that counts. Tool note: run `dk_left_mag_shots.py` last, or restart the level.
- The riot shotgun's line 7 failed once on b109 ("another gun in the right hand") and passed on b110: not explained, n=1.
- **NY3_Mansion goes from daylight to night by itself**: sunset about 60 s after the level is live, dark by about 120 s
  `[verified-live 2026-12-27, n=3 level starts, pictures]`. Tefa's "when it gets dark" is this; DRK-073's stage 0 needs no
  trick to get it dark, only two ledgers taken at the right moments.
- The game window's own picture is still pure black (F-011); the simulator's capture works.
- Installed: `build-home-xr-b110` (exe sha256 starts 00f5ff7a99e9), saved `DRK-069/v0.1.0-b084`; the Desktop icon picks
  it up by itself. Tefa's hand pose, zone and poser state files were carried over from b108 unchanged.
