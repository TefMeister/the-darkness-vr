# Long guns in Jackie's hands, the magazine eject run, and port b075 (2026-12-03, `/lm`, Opus, pretend headset)

`[ID DRK-024]` `[ID DRK-025]`. Session alone (`/lm`, Tefa at work). OpenXR Simulator + VR Bench, NY3_Mansion
(`dk_place.py --keep`), all readings through the bridge and the game's log. Test copies `build-test-b073`,
`-b074`, `-b075`. One background reader (static) answered two questions; its files are
`engine-research/2026-12-03-reader-pickup-refusal.md` and `engine-research/2026-12-03-reader-give-all-templates.md`.

## 1. DRK-024: the give switch works (b073 = b072 + the eject) `[verified-live 2026-12-03, simulator, n=1 each]`

- `give.item 1` -> `weapon_ShgCombat: the game answered 1`, and `holster.inv` grew a new item: **#21, class 6,
  12 of 12**. The game put it straight into the right hand by itself (select 0), from empty hands.
- `[TWO] in the right hand: item #21 class 6 vtable 8206DFF0: a LONG gun` = the dossier's **ShotGun** class.
- The other guns, each given live and put in hand with `holster.want <number>`:

| name | item # | class | vtable (reader's name) | rounds | bones (`gunmodel.nodes`) | long gun? |
| --- | --- | --- | --- | --- | --- | --- |
| weapon_ShgCombat | 21 | 6 | 8206DFF0 ShotGun | 12 | 5 | yes |
| weapon_ShgRiot | 20 | 6 | 8206DFF0 ShotGun | 64 | 3 | yes |
| Weapon_Automatic | 13 | 6 | 8206C490 Rifle | 20 | 4 | yes |
| weapon_Tactical | 14 | 6 | 8206C490 Rifle | 25 | 4 (n=1, may be stale) | yes |
| weapon_OW_Rifle_1 | 9 | 6 | 8206C490 Rifle | 12 | | yes, drawn |
| weapon_OW_Rifle_2 | 10 | 6 | 8206C490 Rifle | 800 | 4 | yes |
| weapon_SMG | 4 | 3 | 8206F578 Gun (as the pistol) | 30 | 4 | **no: the game dual-wields it** (a second SMG in inv2) |
| weapon_Revolver_01..03 | 1 | 3 | | 6 | | no (the pistol slot) |
| weapon_Heligun | (merged into #13) | | | | | |
| weapon_Ancient_1 / _2 | 7 | 3 | | | | no (copies of the Darkness guns) |
| weapon_nailgun | 1 | 3 | | 30 | | no |

- **All 14 given in NY3_Mansion, no crash** `[measured, n=1]`: the reader's three "may crash" names (OW_Rifle_1/2,
  nailgun: their models are not in the level's archives) were given last, one at a time; the game kept running and
  OW_Rifle_1 was drawn. So `give.set 2` is safe here. A second give of a gun already carried merges into it (one
  more spare magazine, `+1`), as the reader read.
- **The two-hand aim on real long guns** (`dk_two.py`, the left hand 40 cm ahead on the barrel line; `[SHOT] final`):
  - shotgun: one hand `(0.725 0.549 -0.416)`, two hands on the line `(0.726 0.548 -0.415)` (the same; at 66 cm the
    same), the left hand 15 cm higher = about 17 deg up, 15 cm aside = about 20 deg sideways (21 expected).
  - assault rifle: one hand `(0.730 0.549 -0.406)`, two hands on the line `(0.705 0.555 -0.442)` = **about 2 deg
    lower** (its fore-end sits a little differently from the shotgun's; not fixed, for Tefa's feel); 15 cm aside
    = about 20 deg. An automatic logs two `final` lines per pull.
  - `two.active` 1 while docked, `two.long` 1.
- Seen from the side (head moved in the simulator) the shotgun is drawn long in the right hand. From the eyes the
  left hand did not look clearly ON the fore-end; the pictures were too dark and foreshortened to judge. For Tefa.
- **B on the shotgun stays the game's** (`reload.ejects` unchanged); whether the game reloads could not be seen: the
  shotgun had no spare shells.

## 2. DRK-025: B ejects the magazine (b073): every check as the note predicted `[verified-live 2026-12-03, simulator]`

1. **B, no LG:** `[EJECT] B: LG not held, the left hand free (16.4 units from the well): it falls`, `reload.ejects`
   1, `reload.chamber` 1. One shot fired (`shot.calls` 12 -> 13), the next was held: `the chamber round fired with the
   magazine out: the slide locks back (empty 1)`, `slide.back` 1.2 `[n=2 with the new eject free step]`.
2. **A magazine from the hip** (`dk_reload.py`): `pushed home: 1 rounds from the spare, the gun now 7 of 7 (rack due
   1)`, then `dk_parts.py rack`: `racked: the gun fires again`.
3. **LG at the well + B** (`dk_parts.py catch`): `caught in the palm` (0.0 units from the well), `the magazine into
   the left palm (6 rounds in it, one in the chamber)`; pulled down 6 cm: `pulled down out of the well: in the left
   hand`; out, back up and pushed: `the gun's own magazine pushed back in: its rounds kept, no fill from a spare`
   `[n=2]`.
4. **LG on the front grip + B:** `LG held, the left hand grip (4.3 units from the well): it falls`.
- **No picture of the empty well or the half-out magazine:** the handle is under Jackie's sleeve from the eyes and
  from the side. The look is for Tefa's wear.
- Tool: `dk_parts.py catch [pull cm] [--hold S]` and `dk_parts.py eject grip|free` (a pretend B press in the same
  write as the hands; `dk_vb_press.py b` works for B alone).

## 3. DK_GIVE at the level start was broken in b072/b073; fixed in port b075

- **b073 with `DK_GIVE=long`:** `4654 waiting` after about 25 s, the same five guns given over and over
  `[measured 2026-12-03, n=1]`. Cause: the switch fired "once for a character other than the last one", and **two
  player-kind characters take turns at the holsters' tick** (Jackie the game plays and the copy it draws, dossier
  6n): every turn read as new. The live `give.*` were not affected.
- **b074** (once per RPG object, a set of the ones met, cleared out of a level; the queue capped at 28): 10 gives,
  then nothing. But the queue gave to whichever Jackie ticked next: each got about half (the log's two alternating
  `[HOLSTER]` lists, 7 and 11 items).
- **b075:** every queued name carries its Jackie and waits for that one's tick; the live `give.*` go to every Jackie
  met. Run: 5 to `DAD5A680`, then 5 to `D8CA8E60`; both lists hold all five long guns; no repeat, no crash
  `[verified-live 2026-12-03, simulator, n=1]`. Rules `tests/give` 31 of 31 `[verified-numerically]`.
- Seen, not changed: the two Jackies disagree on what is in hand (one follows `holster.want`, the other keeps empty
  hands, as at the level start before any give). The picture shows the gun the first one holds.
- **Installed:** `build-home-xr-b075` (the Desktop icon picks it), its headset script with `DK_GIVE=long` (the five
  long guns 4 s into every level; `""` = off). Saved `give items/v0.1.0-b067`. `build-home-xr-b073` stays, without
  DK_GIVE.

## 4. Seen on the way, not chased

- **An extra pistol (and SMG) after a switch away from the dual guns:** with the pistols in hand the game keeps the
  left one in inv2 (#513); after a switch to a long gun it comes back into inv0 as a new item (uid 10, then 11 after
  the next round trip). The count stays at 3 pistols where the level started with 2 `[measured, n=2]`. Whether the
  game's own switch does the same (our `holster.want` forces the switch) is not known.
- Long guns' magazine parts: the bone counts above; which bone (if any) is a magazine is not known. The reader: the
  tactical uses the shotgun's reload set (shell by shell), the assault rifle the assault set (`[hypothesis]`).
  **Corrected 2026-12-23: the shotgun set is on the two shotguns, the tactical rifle has the assault set `[measured, Sv.xcr]`.**

## NOT established

- How a long gun two-handed feels and looks in the headset (Tefa).
- Where the drawn left hand sits on a long gun's fore-end.
- That the game's own reload (B) works on a long gun with spare ammunition.
- The half-out magazine in the palm, as seen.
