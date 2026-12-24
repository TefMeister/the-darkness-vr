# The wrong blacks: the border of the game's colour table got into every dark colour (2026-12-24 evening, /lm, simulator, Opus)

`[ID DRK-056]` F-585, and the old `[ID DRK-012]` row of 2026-11-12. Tefa 2026-11-12: *"like tinted, brownish-almost like a photo
negaive kind of a look to it"*; 2026-12-24: *"i know it changed at some point, it was not always like that"*. Both exactly right.

## The cause

The last step of the picture (pixel shader C57519CE18756580, one of `XREngine_Final5`) looks every colour up in a table: a 324 x 18
picture, 18 slices of 16 x 16 colours, each with a border one texel wide. The game copies the table with two or three small draws
(FDC5E32EC6045BE1, 37AC93F53126ABB7, 54D655FC471D594A) and looks up from texel centre to texel centre, so the console never reads
the border.

The port draws everything larger for the headset (`draw_resolution_scale` 2 x 3, since b018, 2026-11-10), the copies of the table
too. The extra pixels lie between the texels, and next to the border they take 1/4 of it; the lookup of pure black then gets 1/8 of
the border in each direction that is drawn twice as large:

| Drawn | "Black" on the journal page | |
| --- | --- | --- |
| 2 x 3 (what is installed) | (22, 10, 20), purple | pictures of 2026-11-14, another level |
| 1 x 2 | (11, 25, 9), green | `[measured 2026-12-24, NY3_Mansion]` |
| 2 x 2 (the test copies) | (31, 31, 26), grey-brown = the two added | `[measured 2026-12-24, NY3_Mansion]` |

A little above black the border's part fades out, so nearly black places came out darker than black ones: the photo negative.

## The cure: SDK patch 21 (`DxbcShaderTranslator::DkColorTableCoordinates`)

For a texture of exactly 324 x 18, in a shader with at most 8 reads: the copies take the centre of the guest texel (each texel becomes
one flat block); the lookup (two reads of the same table) does the console's own linear filter at the seam between two blocks. The rest
of the picture keeps its full size. `DK_LUT_FIX=0` = as before. Patch 20 is a log of the pixel shaders (`DK_PS_LOG=<file>`), off unless
asked for.

`[verified-live 2026-12-24, simulator, 2 x 3, n=2, the second on the exact files of b097]`: the journal's black is (0, 0, 0), 0.0 % green or purple dark points in 8 pictures;
before, 5.9 % on the journal and up to 77 % in the drowning film's fade to black. Jackie's coat and hair are black.

## Looked at and cleared `[measured 2026-12-24, simulator, n=1 each]`

- The drawing method: `rov` and `rtv` give the same (31, 31, 26). The first guess of the evening, and wrong.
- The game's auto exposure, on or off: the same.
- Colours below zero cut off (the console's 7e3 format has no sign): the same; that change was taken out again.
- The game's own black level, contrast, saturation: untouched (0, 1, 1), engine object +0x260 to +0x300, written by `xr_cc_*` and
  `xr_ppexposure*` (sub_825EC690).
- The console's anti-aliasing back on (`DK_VR_NO_AA=0`): the same.
- For a while (31, 31, 26) looked like 1/8 of this level's white (255, 255, 215). A coincidence: drawn 1 x 2 it is green.

## Tools

- `dk_journal.py`: what black comes out as; `dk_colour.py`: tinted dark points at fixed moments; `dk_grade.py`: turns one colour
  switch at a time on the still journal page.

## The pale sky was not a fault

b017's orange sky against today's pale one looked like a second fault. It is the level's own eclipse ("the sun shall fall into darkness"): it
opens in full sun and gets darker by itself. Today's build goes from (255, 255, 215) to (71, 65, 49) in about two minutes, b017 from (228, 169, 110)
to (108, 72, 49) in its 45 s; b017 was filmed later in it, because `dk_place.py` waits 90 s for a log line b017 does not have. A picture at a fixed
moment after "live" does not compare two builds here: use `dk_minute.py`. `[measured 2026-12-24, simulator]`

Frame rate on the beach at 2 x 3: 111 game frames a second with the fix, 95 without (n=1 each: no cost seen, not a gain proved).

Installed as `build-home-xr-b097` (exe 1c7cd12b4d65 = b096's, rexgpu-xenos.dll 05e663e9267f), saved `DRK-056/v0.1.0-b079`.

## 23:10 to 23:30: the menus, the fades and the death scenes, the fix on against off (F-311, DRK-012)

The exact installed files (`build-test-b098`), pretend headset, level OW1_Trench, one run each way `[verified-live 2026-12-24, simulator, n=1 each]`:

| Picture | Fix on | Fix off (`DK_LUT_FIX=0`) |
| --- | --- | --- |
| main menu, darkest third | (0,0,0), 0 % coloured | (15,10,12), purple between the lights |
| the fade out of the menu | black | flat dark brown (17,14,14) |
| a death scene (Skip top right) | hair and shadows neutral | the dark hands purple (13,10,12) |
| the trench itself | (4,5,5) | (5,6,5), hardly different: "in play they look right" |

That is Tefa's report of 2026-11-12 word for word: wrong in menus and small scenes, right in play.

**The spotlight scenes** (Jackie talking while a level loads) are the map keys `VOCAP` (who and what he says) and `LOADINGCC` (a colour
table for the scene, OW1_Trench: `cc_loadmono_02`), drawn by `CGameGUI::RenderLoadingScene` (0x8235D788) `[inferred-static]`. They did not
come up by robot: not in a jump without `cg_blackloading()` (`dk_place.py --scene`), not with the game's own `changemap('OW1_Trench', 4)` from
the pause-menu doorway in SUB_Canal. Bit 25 of the client word at +40696 skips the 3D part; who sets it was not looked for. Loads take 3 s here.

In a level the pause menu is the LEFT controller's menu button held 0.7 s; the right one does nothing there.
