# Fire rate: does the port make the rifles fire too fast, and how to set a rate per gun (DRK-081)

2026-12-28, the static reader beside a live session. The game was not touched and nothing was run. This builds on
`modding-notes/2026-12-27e-b114-b115-run-...md` ("Fire rate: where it lives"), which found the key, item +308 / +556 and
the table of guns; I re-read its gate and closed two of its open points. Tags: `[inferred-static 2026-12-28]` = read in
the code, `[measured, kept logs]` = counted in logs that already existed, `[hypothesis]` = a guess.

## The answer

1. **The wait is counted in whole game ticks.** Not seconds, not drawn frames, not calls. `[inferred-static 2026-12-28]`
2. **Two eyes cannot make a gun fire faster**, and neither can the trigger code running twice in a tick, or running
   again for an older tick. `[inferred-static 2026-12-28]`
3. **The game's ticks come at about 30 a real second in our build**, at any frame rate from 30 to 90.
   `[measured, kept logs]`, indirect: see below.
4. So by all I can read the port fires as fast as the flat game: AK 10 a second, a 20-round magazine in 2.0 s. **"Too
   quickly" is then the game's own rate.** No shot was timed yet; one log line per shot proves it.
5. **A rate per gun is best set at item +556 after the shot, not at +308.** Reason below.

## The gate, re-read `[inferred-static 2026-12-28]`

- `sub_8211C540` (trigger handler; right hand at 0x8211D3xx, second gun at 0x8211D7xx, the same shape): fires only when
  **item +556 < T**, T = client data +32, the tick being played. At the shot it writes +556 = T.
- Then the shot's count `sub_82325CA8` (when its r8 is set and +308 > 0) calls `sub_822C26C8`: now = the owner's answer to
  message 4097, or world +408 if that is 0. If +556 is ahead of now: +556 = +556 + I; else +556 = now + I. I = item +308.
- So +556 is never less than T + I, whichever of the two "now" values is ahead. **Shots are never closer than I + 1
  ticks.** This closes the note's open point (b), two clocks that might differ.
- A second run in the same tick finds +556 at or above T: no shot. A replay of an older tick has a smaller T: no shot.
- `sub_8211C540` is called from `sub_82116B10` and `sub_82117FB0`, both reached only through tables; not followed.

## The tick's real pace `[measured, kept logs]`

The hand hook is fed on two copies of the player. Over 985 standing stretches in 90 runs the feeds fit **2.000 per head
sample + 30.40 per second** (rest spread 2.3), from 30 to 90 head samples a second. The second part belongs to the copy
that is not drawn, on the game's main thread, and does not follow the frame rate. That it is posed once per tick is
`[hypothesis]`, but it fits the 30 ticks a second of the dossier. 30.4 against 30 is 1.3 percent, not a fault anybody
would feel. This closes open point (a) as far as old logs can.

## Where the value is kept `[inferred-static 2026-12-28]`

- `RELOADTIME` (seconds) is read by `sub_822BF848` into **item +308** = whole part of (seconds x ticks a second); "anim"
  gives -1. It is in the item itself, so each gun has its own.
- **item +312** is a second wait, used by `sub_82325E70` on one of its ways out, not the ordinary shot. If its own key
  left it at -1 it is copied from +308 at load (`sub_822C1640`). Changing +308 later does not change it.
- **item +556** = the "ready again" tick.
- `sub_82326238` (called by `sub_8232D320`) **treats a gun with +308 of 2 or less differently**: it sends the owner a
  message (byte 43, call +688). Of the note's table that is the AK (2) and the SMG (1), not the M4 (3). What it does was
  not read; the end of a firing sound or animation is a `[hypothesis]`. Raising +308 to 3 or more would switch it off.

## Setting a rate live

In the hook we already have on `sub_82325CA8` (vr_hand_reload.cpp), only when `item == g_item` (the player's right-hand
gun), AFTER the original: if a rate is set for this gun, **item +556 = the +556 it left + extra ticks**.

- +308, +312 and the byte-43 message stay the game's own; the enemies' guns are never touched; 0 extra = the game's rate.
- Ask only on a real shot (r4 > 0 on entry, before our own "last round" change sets it to 0; r8 set).
- Rate = 30 / (I + 1 + extra). AK: +0 = 10 a second, +1 = 7.5, +2 = 6, +3 = 5. SMG (I = 1): 15, 10, 7.5, 6.
- Rates in between: change the extra from shot to shot (AK, +1 and +2 in turn = 6.7 a second).
- It can only slow a gun down. Faster needs a smaller +308.
- Not checked: whether +308 or +556 goes into a save. +556 is rewritten at every shot, so little could stay behind.
- Not checked: whether the rifles' fire animation or sound expects the old pace. Look and listen at +2.

## The live count, once

One log line per call in the same hook, `item == g_item`, trigger held on the AK for a full magazine: **real ms, client
data +32, world +408, r4, r8, item +308, item +556 before and after, rounds (+396) before and after.**

| Seen | Means |
| --- | --- |
| 3 ticks and about 100 ms between shots, 1 round each | the game's own pace. Set the rate as above. |
| 3 ticks, well under 100 ms | our ticks run too fast; look at the game loop, not at the gun |
| 1 or 2 ticks | the gate is not what I read, or r8 was 0 and no wait was set |
| 2 or more rounds a shot, or two calls in one tick | rounds are counted twice; the rate is innocent |

The last row matters for "deplete too quickly": the rate and the rounds taken per shot are two different faults, and
nothing in the logs so far tells them apart.
