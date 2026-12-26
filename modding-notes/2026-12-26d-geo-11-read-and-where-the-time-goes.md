# 2026-12-26d: the Geo-11 read, and where the port's time goes today (DRK-073)

Tefa 2026-12-26: "performance still bad - can you look at this geo 11 something that LukasBlaster suggested some time ago".
A read and one measurement; nothing built.

## What Geo-11 is `[reported]`

- A stereo driver for **DirectX 11 games**, by davegl1234, announced by bo3b on the HelixMod blog (June 2022). It took the
  place of NVIDIA's 3D Vision Automatic: it makes two real eye views ("geometric 3D") inside one game frame, and it is built
  on 3Dmigoto's hooking and shader patching. Each game still needs its own fix (Helifax's for Dark Souls III, and so on).
- The announcement does not say how it makes the two views. Asked about DX12 it says: "No, sorry, DX12 is a completely
  different ballgame." The source is not published (only binaries; `ThreeDeeJay/geo-11` is a binaries repo).
- Its speed claim: "doesn't suffer from the so-called 3-core bug ... much better performance in previously CPU limited games."
- DS3-VR (scubasteve2365) is the VR pattern on top of it: Helifax's Geo-11 fix does the stereo, the mod adds OpenXR output,
  head tracking, the HUD panel, DLSS. "Both eyes are rendered from the same game frame."

## Can we use it? No `[inferred-static]`

Our port is not a DX11 game. The game's drawing is an Xbox 360 command stream that the SDK's command processor
(`rexgpu-xenos.dll`) turns into Direct3D 12. Geo-11 hooks a game's own DX11 calls; there are none here, its source is
closed, and it does not do DX12. Nothing of it can be dropped in.

## Its idea, and what we already have of it

The idea is "one game frame, both eyes". We have had the first half since port b037 (2026-11-28): the game STEP runs once
and its draw step runs twice, once per eye, so both eyes show one game moment. What Geo-11 does beyond that is make the
second eye inside the drawing layer, so the game also builds its drawing commands only once.

For us that would be: the command processor plays each draw twice (or once with two instances), the second with the
other eye's camera. What stands in the way `[hypothesis, from how such stereo drivers and this renderer work]`:

1. **The camera is baked into each draw.** A 360 game uploads finished matrices per object. The second eye needs a
   correction applied to every vertex shader's output position (a fixed 4 x 4, the same for the whole frame). We translate
   the shaders ourselves, so that can be added in one place. This is exactly the 3D Vision trick.
2. **Everything that works from the screen picture breaks for the second eye** unless it is fixed per effect: lighting
   and shadows worked out from the depth picture, reflections, the exposure read-back, blur, the velocity pass. This is
   why every Geo-11 game needs its own hand-made fix. Which of these The Darkness has was not read.
3. **Every picture the game draws into needs a second copy** (the 360's video memory emulation, its copies to textures,
   and the textures read back later). Running the frame twice gets this for free; doubling draws does not. This is the
   big part of the work, inside the SDK.
4. Passes that do not depend on the eye (shadow maps) would be drawn once instead of twice: a real saving.

## Where the time goes today `[measured 2026-12-26, simulator, n=1, NY3_Mansion standing still, port b108, 2 x 3]`

`dk_threads.py --top 4 --samples 600`, about 62 eye pairs a second (124 game draws a second):

| Thread | Load | What it is doing |
| --- | --- | --- |
| the SDK's drawing thread (command processor) | 98 % of a core | rexgpu-xenos 40 %, the NVIDIA driver 17 %, memory copies 15 %, Windows 12 % |
| the game's own render thread | 92 % | **53 % of it inside `sub_8285DEB8` / `sub_8285D568`: a spin wait** (a pause loop that watches the command ring's read position): it is waiting for the drawing thread, not working |
| the game thread | 93 % | 33 % in `sub_820C87F8` / `sub_820C88B0`, the game's own lock (take / give back); the rest spread thin |
| the graphics card | 86 to 92 % | |

So in this place the limit is the SDK's drawing thread, with the card close behind. The game's render thread only looks
busy; it spins while it waits. `[inferred-static]` for what the two functions are (read from their code: a pause loop on
the ring's read pointer; a recursive lock on a counter).

## What that says about a Geo-11-style rebuild

- It would save the part of the drawing thread's work that is the same for both eyes: reading the 360's commands, state,
  uploads (some of the 40 % and of the 15 %). The driver's and Windows' share (about 30 %) is per Direct3D draw and stays.
  A fair guess is a quarter to a third less work per eye pair on that thread `[hypothesis]`, and nothing at all wherever
  the card is the limit, which at 2 x 3 it nearly is.
- Cost: weeks inside the SDK (point 3), plus a fix per screen effect (point 2), each a place where one eye can look wrong.
- Verdict: **not the next step.** The gain is uncertain and smaller than it sounds, the work is the largest we could pick.

## Cheaper leads the same measurement points at, in order

1. **The card is at about 90 % at 2 x 3.** The drawing size is ours to choose (2 x 2 gave 82 % and a few more frames on
   2026-11-10). In the heavy places Tefa means, which of the two limits is hit there is NOT measured: measure in a heavy
   place first (`dk_threads.py` in the level Tefa names).
2. **Fewer draws per eye** (already the board's next lead, note 2026-12-25b): the velocity pass and the depth pre-pass, and
   the shadow passes drawn for the second eye although they are the same (the one piece of the Geo-11 idea that is cheap:
   skip eye-independent passes in the second draw step).
3. **The drawing thread's own 40 % + 15 %**: a profile inside `rexgpu-xenos.dll` by function (the tool takes a map file) to
   see what it is; never done.
4. The game thread's lock traffic (33 %): it does not limit the frame rate here, the drawing thread does.

## NOT established

- How Geo-11 makes its views (not published). What the heavy places are limited by. Which screen effects The Darkness has.
- Whether the simulator's load matches the headset's (the headset's picture is larger).

Sources: helixmod.blogspot.com/2022/06/announcing-new-geo-11-3d-driver.html; github.com/scubasteve2365/DS3-VR (README);
github.com/ThreeDeeJay/geo-11.
