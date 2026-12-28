# Stairs: why the gun jumps on the way up and not on the way down (DRK-088, F-722)

2026-12-28, the static reader beside a live session. The game was not touched and nothing was run. Read from the
recompiled code, the port's source and the KEPT LOGS of earlier runs. Tags: `[inferred-static 2026-12-28]` = read in the
code, `[measured, kept logs]` = counted in logs that already existed, `[hypothesis]` = a guess to test.

## The answer

1. **On the way up the port stops feeding the hands for moments; on the way down and on level ground it does not.**
   `[measured, kept logs]`, table below. A hand that is not fed goes to the game's own animation and comes back: a jump.
2. **The pair that differs: the height of the player's SECOND copy (the game's own, not drawn; stepped, 30 a second)
   against the camera's height (smoothed, per eye).** Climbing, the copy is ahead of the camera, so its shoulders come
   NEARER to the camera; going down they get further away. `[inferred-static 2026-12-28]`
3. The port picks "the player" as the copy whose shoulders are nearest. Two of its tests go wrong only when that copy
   comes nearer (below). `[inferred-static 2026-12-28]` Which of the two makes the jump Tefa saw is NOT settled:
   the logs name the undrawn copy as refused, and only one log row shows the drawn one unfed.
4. **Cheapest check, no build: `ik.vtable` = 0x82061FE0, then `ik.pick` = 0** (both copies always fed), the same stairs.
   Jump gone = it is the pick. This same pair of switches stopped the hands' teleporting on 2026-11-06 (comment in
   vr_hand_ik.cpp, `[verified-live 2026-11-06, headset, n=1]`).

## What the logs say `[measured, kept logs]`

The `[IK] calls= set=` lines give the feeds between two lines. On level ground, standing, 985 stretches in 90 runs fit
**feeds = 2.000 per head sample + 30.40 per second** (rest spread 2.3), at any rate from 30 to 90 head samples a second.
So the drawn copy is fed twice a picture pair, the other copy about 30 times a second. Feeds LOST against that:

| Stretch between two log lines | n | Lost feeds, median | Middle half | Worst |
| --- | --- | --- | --- | --- |
| climbed 40 units or more | 36 | **46** | 19 to 79 | 1257 |
| climbed 100 or more | 21 | **64** (5.4 a second) | 44 to 81 | 198 |
| level, walked 200 or more | 20 | -1 | -5 to 0 | 2 |
| went down 40 or more | 19 | 0 | -2 to 5 | 15 |

- All height rows come from the same 4 log files (2026-12-26 and -27). Left out: stretches with a lost controller, with "nobody
  near the camera", with an outside camera (ground plan over 45), under 30 head samples a second, or over 25 s.
- The count cannot say WHICH copy lost them. In all but one stretch the loss is smaller than what the undrawn copy gets
  in all, so it could be that copy alone. The one exception (1257 lost, 657 possible) rose only 41 units in 22 s; its
  cause is not known and it proves nothing about stairs.
- Tefa's evening wear of 2026-12-27: refusals logged at 22:47:50, 22:48:13 and 22:48:42, all in the climb, all naming
  0xDB05EE00, "below" 18.7 / 19.7 / 19.4 against the limit of 20. That line is written once per 4000 calls at most.
- The drawn copy unfed, once: 22:24:07.97, `[GUNWHO]` row 9, the game's own hand solve (`sub_821B8300`, 0x821B93B8)
  asks about record D6494C40 = the copy the character drawer asks about. It runs only when nothing placed the hand.
  It fell at the end of a stretch that climbed 35 units, just before one that climbed 85.
- An earlier, coarser look (refusal lines against the nearest height readings, all runs) found refusals beside falling
  heights too: 6 up, 14 down, 5 level. It mixes in level jumps and test runs; the table replaces it, but it is why
  "never on the way down" is not claimed.

**Which copy is which:** IK word +0 has bit 0x00020000 at first meeting on the drawn copy, 0 on the other. Every one of
508 first meetings on the worker threads had it; the ones with 0 were all met on the camera's thread (or in logs that do
not name it). `[measured, kept logs]` The drawer's helper `sub_82164A88` asks about a copy that has the bit
`[measured + inferred-static]`. Whether the bit stays set later was not read.

## The heights the port uses

| What | Read where | Thread, how often | Smoothed or stepped |
| --- | --- | --- | --- |
| **Eye camera** | hook `sub_823F9B00`; the game makes it in `sub_821DD7F8` from head bone 24 of a pose of its own | the game's drawing thread, once per eye | **Smoothed**: 0.2 of the way per tick; held within 5 units up / down of the raw head (times a 0 to 1 factor). Its pose skips the foot placing. |
| **Hand targets** | `ControllerPoint` in vr_hand_ik.cpp: `dkxr::LastView` + 39.37 x (controller minus head) | at each feed: 2 per pair (worker threads) + about 30 a second | **As the camera** (newest build). Absolute world places. |
| **Room map of spheres and shapes** | vr_spheres.cpp `InRoom`, vr_solids.cpp: the same `LastView` | with the hands | As the camera |
| **Drawn body and gun** | `sub_82165D20` adds the camera's own smoothing offset (+1876..+1884) to the body, then `sub_821CED18` | worker threads, once per eye | **Smoothed the same way**; the foot placing (up to 15 units) comes BEFORE the hand solve |
| **The undrawn copy** | the same hook, bit 0x00020000 clear | the game's main thread, about 30 a second | **Stepped**, no smoothing offset |

`[inferred-static 2026-12-28]`, the rates `[measured, kept logs]`. Three things follow:

- **Neither the body's lowering nor the camera's smoothing moves the gun by itself.** The hand is put on its absolute
  place after both. My first guess was wrong there.
- `LastView` is copied without a lock while other threads read it: a half-new camera is possible, rare, and not tied
  to going up.
- The smoothing factor is steered by the GUN: the port writes the gun's up-down angle into client data +1032, and the
  game reads it there (above -0.08 turns at least 0.2 of the smoothing; below -0.17 turns, 61 degrees down, none).

## The two tests that fail going up `[inferred-static 2026-12-28]`

**A. "Nearest copy, and nobody more than 8 units further" (`UpdatePick`, `Fed`, `kSameCharacter` = 8).** When the undrawn
copy is nearer, IT becomes the player:
- Any amount nearer: the finger poses, the Body tab's lengths and widths and (b123 on) the body's shapes follow
  `g_player_si`, so they go to the undrawn copy and the drawn body misses them.
- **More than 8 units nearer: the drawn copy is no longer fed at all**, and nothing counts or logs it (`ik.own_refused`
  is only test B). With the shoulders 41.5 below and 9.7 behind (simulator, 2026-11-28) that takes about 8.3 units of
  height; from about 21.5 on test B throws the undrawn copy out and the drawn one is picked again.
- Going down the undrawn copy is further away, the drawn one is nearest, the picture is right.
- The limit was raised from 1 to 8 on 2026-11-06 for this very fault, when the two differed by 1 to 4 units.
- Against it: a step plus the camera's 5 units must add up to over 8. Plausible for a stair, not measured. With the
  shoulders 35 away on the ground plan (measured in the headset 2026-11-28) the distance changes less, and A may never
  reach 8.

**B. "Own view" (`ik.own_flat` = 45, `ik.own_drop` = 20): shoulders at least 20 below the camera.** Measured normal
"below" is 28 to 41, so 8 units can be enough. This is what the log shows. It hits the undrawn copy first, which costs
nothing in the picture; the drawn copy moves with the camera and should pass. It could fail if the body leans back when
the gun is aimed up the stairs (`[hypothesis]`; I found no reader that proves +1032 bends the body).

## The live check, cheapest first

1. **No build.** On the stairs, up and down three times each, read `ik.set`, `ik.own_refused`, `ik.player` and `ik.dist`
   (both copies: distance, plan, below; renewed every 64 calls). `dk_own.py` already prints most of them. Lost feeds =
   2 x head samples + 30.4 x seconds - `ik.set`. Expected: lost only going up, `ik.player` changing between two addresses.
2. **Control 1:** `ik.vtable` = 0x82061FE0, then `ik.pick` = 0. Lost feeds must fall to about 0 and the jump must go.
   Still jumping = neither test; look at the camera's own place instead. (The fingers may still flicker: they follow
   `g_player_si`, not this switch.) Put both back to 0 and 1.
3. **Control 2:** `ik.pick` = 1, `ik.own_view` = 0. Jump gone = test B. Still there = test A.
4. If a per-frame log is wanted: per hook call the copy's bit, fed or not, its "below", `ik.player`, camera z and
   sample number. One counter would do: feeds missed by the copy that HAS the bit.

## The smallest fix

1. `kSameCharacter` 8 -> 25. One number. The kind of character and test B still keep strangers out; 25 covers every
   difference that test B lets through.
2. In `UpdatePick`, prefer the DRAWN copy (bit 0x00020000) whenever it passes, whatever the distances. This also gives
   the fingers and lengths to the right body. Today a tie goes to the copy met first; after a level change with a full
   table that can be the undrawn one (22:49:18: drawn = slot 13, undrawn = slot 1), a possible cause of fingers that
   stop posing `[hypothesis]`. Check first that the bit stays set.
3. Only if control 2 blames test B for the drawn copy: refuse after 0.25 s of failing, not on one reading. Do not drop
   the test: it keeps hands off in the talk view and the car ride.

## Not settled

- Which test makes the jump Tefa saw; whether the drawn copy is unfed often or that one logged time only.
- How far the undrawn copy really gets ahead on a stair. `ik.dist` answers it.
- That the wear was b115 is Tefa's word; I did not find the build number in the log.
