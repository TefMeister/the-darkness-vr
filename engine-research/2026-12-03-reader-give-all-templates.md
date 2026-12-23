# Reader: the 14 give names against NY3_Mansion's files (2026-12-03, static; nothing run)

From: the static reader. I searched the shipped files read-only (`Content/Xdf`, `Content/Registry/Sv.xcr`) with
scratch scripts in `~/github-backups/staging/the-darkness-vr/` (`xdfweap.py`, `xdfwho.py`, `svmodels.py`).
The search counts are **measured**. What they mean for a crash is inferred.

## Templates: all 14 are in the global registry

All 14 names are in `Sv.xcr`, which every level shares.

- Only ShgCombat, ShgRiot, Automatic, SMG, Tactical and Heligun are also named in `NY3_Mansion_Common.XDF`.
- Ancient_1/2 are named in no Mansion file, yet Jackie carries them there (measured earlier). So the template lookup is
  global `[inferred-static 2026-12-03]`. **What decides a crash is whether the model and anim graph are loaded.**

## Model and anim graph per name

I looked in the Mansion files (`_Common`, `_Precache`, `_00001040`) and in the always-loaded `GameContext_Create.XDF`.

| name | model | anim graph | in reach |
| --- | --- | --- | --- |
| ShgCombat / ShgRiot / SMG / Tactical | shg_combat, shg_riot, smg, ass_tactical | yes | yes |
| Automatic, Heligun | ass_automatic (global XDF) | automatic / heligun | yes |
| Revolver_01..03 | gun_revolver_01..03 | revolver | yes |
| Ancient_1/2 | gun_darkness_01/02 | darkness01/02 | yes (already carried: they merge, no new entry) |
| **OW_Rifle_1/2** | ww1_rifle_01 (+ gun_mauser_01) | owrifle | **no**: only in the OW1 / OW2 levels |
| **nailgun** | gun_nail | nailgun | **no: in none of the 218 XDFs** |

Which model goes with OW_Rifle is my reading of the registry `[inferred-static]`.

## Prediction for give.set 2 in NY3_Mansion

- The **danger names are weapon_OW_Rifle_1, weapon_OW_Rifle_2 and weapon_nailgun.** The nailgun looks unshipped.
- I did not establish whether a missing model gives a null or a crash `[hypothesis]`. Give those three last and one at a time.
- The other 11 should be safe `[inferred-static]`.

## Magazine part on long guns

- **Not established.** The model files keep no readable part names that I could find.
- **Corrected 2026-12-23 `[measured, Sv.xcr]`: the shotgun set is on the two shotguns; WEAPON_TACTICAL has the assault set.** Was:
- The registry puts the shotgun reload set (`AnimSet_ShotGunReload`) on WEAPON_TACTICAL, which suggests shell-by-shell
  loading with no magazine part `[hypothesis]`.
- The Automatic uses `AnimSet_AssaultReload`, so that is the likelier one to have a magazine part `[hypothesis]`.
- The way to settle it is a live part listing of the held gun, the way the pistol's part 4 was found.
