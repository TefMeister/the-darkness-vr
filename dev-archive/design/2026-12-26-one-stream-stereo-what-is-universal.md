# One-stream stereo: what of this job can serve other games

2026-12-26. Tefa, starting the preparations for DRK-073: "document it, so that maybe a more universal tool can grow
out of all this". And the question behind it, the same day: "is there such a thing as geo 12 for dx 12?" There is not
(`modding-notes/2026-12-26d-geo-11-read-and-where-the-time-goes.md`; Geo-11's makers call Direct3D 12 "a completely
different ballgame" and have no plans; one open project, Stereopticon / wiz3D, says Direct3D 12 is in development,
nothing released, made for 3D screens).

This page keeps the job sorted into three shelves from day one, so that what is universal is written universal and
never has to be dug out of Darkness code later. Rule for the whole job: **a new piece goes on the lowest shelf it can
live on**, and the shelf is said in the file's head comment.

## The three shelves

| Shelf | Knows about | Can serve | What is on it today |
| --- | --- | --- | --- |
| **A. Game-free** | numbers only | any game, any engine, any graphics API | `dk_eye_clip.h` (the eye matrix), `dk_pass_ledger.h` (the record of a frame), `dk_passes.py` (reading it), `dk_picdiff.py` (pictures compared), the method below |
| **B. The drawing layer** | the SDK (ReXGlue: Xbox 360 drawing turned into Direct3D 12) | every game ported with this SDK: The Darkness, Condemned 2, any later one | SDK patch 16 (pass markers), patch 23 (the ledger's hooks); later the eye matrix in the shader translator, pictures with a left and a right |
| **C. The game** | The Darkness | this game | which passes to skip, which draws are not in the world (HUD), the game's camera for both eyes, the port's own hooks |

Shelf A's files carry `dk_` names only because they were born here; they include nothing of the SDK or the game, and
each has its own number test that runs with no game and no graphics card.

## The method, which is the real universal part

Geo-11 and its kin work because of one fact: a game hands the graphics card positions that are already finished for
one camera, and a second camera a few centimetres away needs only a small, exact correction of those positions. What
makes it hard is everything that is NOT a position in the world: shadows, screen effects, the HUD. The method that
this job follows, and that any such tool must follow:

1. **Take a frame apart** into passes (the ledger). For each: where the time goes, what it draws into, what it reads.
2. **Sort the passes by what the eye does to them**, by measurement, not by guessing: draw the same moment for two
   eyes the slow way once and compare the constants each pass was given (`dk_passes.py eyes`):
   - the same for both eyes (shadow maps, cube maps): draw once, use twice;
   - the eye moves the shapes (the world): the eye matrix;
   - screen rectangles that read a picture (lighting from depth, blur, exposure): each needs its own look;
   - not in the world at all (HUD): placed by hand.
3. **Change one pass at a time**, each behind a switch, each proved by a picture of the same still frame drawn the
   old way and the new way (`dk_picdiff.py`), with the old way kept as the fallback for that pass.
4. **Keep the slow way as the truth** until the last pass is over. A pass that cannot be fixed stays on the slow way
   and the job still ends.

Steps 1 to 3 need three things from whatever sits between the game and the card: to see each draw's constants and
targets, to change a vertex shader's last step, and to give pictures a left and a right. Shelf B is that for 360
ports. For a native Direct3D 12 game the same three things would have to be done by a layer that sits in front of
Direct3D 12 and rewrites the game's compiled shaders: that is the "Geo-12" nobody has built, and it is a different
project from ours (the shaders arrive compiled, not as 360 code we already translate; the game owns its own render
targets). What we would bring to it is shelf A whole, the method, and the proof tools; what would be new is its
shelf B.

## What a universal tool could be, smallest first

| Tool | Needs | Worth it when |
| --- | --- | --- |
| **Frame ledger for every SDK game** (shelf B, exists as patch 23) | nothing more; Condemned 2 is built on the same SDK | now: it answers "where does a frame go" for any of our 360 ports, VR or flat |
| **Picture proof** (`dk_picdiff.py`, shelf A, exists) | two pictures | now: any mod of ours that claims "looks the same, runs faster" |
| **One-stream stereo for every SDK game** (shelf B) | stages 2 and 3 done in the SDK, not in the port | when The Darkness has it working: Condemned 2 VR gets both eyes from one stream by a switch plus its own shelf C list |
| **A ledger for games we do not translate** (UEVR games, RE Engine) | a different front end writing the same file (a capture read out of PIX or Nsight, both installed here with their connectors) | when a performance job on one of those games needs passes sorted by eye; the reader and the method carry over unchanged |
| **"Geo-12"** | a Direct3D 12 layer that rewrites compiled shaders | not planned; a separate decision for Tefa, after this job shows what the gain really is |

The ledger's file is the joint between the shelves: a plain tab-separated text with a version line
(`# dk pass ledger v1`). Anything that can write that file (our SDK hooks today; a converter from a PIX or Nsight
capture later) gets `dk_passes.py` and the method for free. A change to the file's columns raises the version number
and `dk_passes.py` keeps reading the old ones.

## What stays game-specific however far this goes

- The list of passes that are safe to draw once (the ledger proposes, a picture proof decides, per game).
- Draws that are not in the world: HUD, menus, the gun if it is drawn in its own space.
- The camera the game must use so that nothing either eye sees is culled away.
- Screen effects that look wrong in stereo even when computed right (most are already switched off in our VR builds).

## Housekeeping for this page

Every new piece of DRK-073 adds one line to the table of shelves above, in the session that makes it. When shelf B's
stereo part works in The Darkness, the SDK patches for it are written so Condemned 2 can take them as they are, and
this page gets a section "taking it to another SDK game" with the exact steps. A copy of the method goes to the
cross-engine research library through its inbox, so the other lanes find it.
