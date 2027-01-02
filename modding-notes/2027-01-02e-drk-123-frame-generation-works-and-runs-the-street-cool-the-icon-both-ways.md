# 2027-01-02e: DRK-123, frame generation (OFXR-Bridge) works with The Darkness and runs the street 18 W cooler; the Desktop icon both ways

Rows DRK-123, DRK-120 (fault F-843), DRK-099 (fault F-758). Build PC, Opus, pretend headset, session alone, 2027-01-02 ~18:05 to 18:30.

## What Tefa decided

> 7 we do all that we can, when all is exhausted and it still runs hot, we probably dig a bit more and then ship it with the cap recommended. 9 well see
> when the mod is actually finished 10 yes, but if ofxr works with it then i difinitely want to try it and if it really works well, we'll add it as an
> option to the installer

(7 = the heat through the threads is used up, what is left is drawing less; 9 = what exactly ships; 10 = the add-on kept out of the Desktop icon's start.)

## It works `[measured 2027-01-02, n=2 starts, pretend headset at 72]`

OFXR-Bridge build 1344 as set up for Silent Hill 2 (hybrid, multiplier 2; with no DLSS in the game it falls back to working from the picture
`[reported, its readme]`). Its own status: generating, 36 in, 72 out, 45 ms (44 to 64 in the first seconds). The level loads, the street draws
right in the pictures looked at, the add-on's own small info panel floats in view at the start.

The Chinatown street, standing still, no-damage cheat, test copy b161 with its switches off, **no speed cap**, four minutes on end each:

| | watts | hottest core, average / highest | time at 95 or more | drawn / shown a second |
| --- | --- | --- | --- | --- |
| without the add-on (note 2027-01-02d) | 87.9 | 91 / 100 | 15 % | 68 / 68 |
| **with the add-on** | **69.4** | **70 / 85** | **0 %** | 34 to 36 / 72 |

One start each, the two not taken in turns: the one with the add-on began on a cooler chip, which is worth some degrees; 18 W is far over the 5 W
a warm chip adds. So for the heat this is the second thing that works, after the speed limit, and the only one that touches no Windows setting.

## The Desktop icon

`start-newest-vr.ps1` (the one from before is beside it as `start-newest-vr.before-2027-01-02.ps1`) `[verified-live 2027-01-02, n=1 start each way, main menu]`:

- **"The Darkness VR"**: the add-on is kept out of this game's process (`XRFG_DISABLE_OFXR_BRIDGE=1`), whatever its tray program does: its file is not inside the
  running game. That is F-843 mended.
- **"The Darkness VR (OFXR)"**, new, a try-out: the same start with `-FrameGeneration`; starts the tray program when it is not running; its file is inside the game.
- Both: build b159, window 1280 x 720, the speed cap 4,800 while the game is up and off after its own quit.

## Not established

- **Everything that needs eyes and hands:** the hands (they are drawn 36 times a second now), fast turns, edges round the guns, the delay. Tefa's wear decides.
- The real headset: the pretend one only.
- A fight, the films, the menus with the add-on on; a long run.
- Whether the speed cap is still needed beside it: 69 W without says probably not, to be read from the temperature file of Tefa's wear.

## If Tefa likes it

An option in the installer, as planned for Silent Hill 2 (SH2-173): downloaded from its maker's page, never packed in (it holds NVIDIA and PureDark files its
maker cannot license on).
