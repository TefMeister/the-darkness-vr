# The Darkness heads are two snakes of bones (2026-12-02 evening, Build PC, Opus, static; the game was not launched)

Tefa, 2026-12-02, after the b063 run: *"can you work on jackies hand colliding with the darkness before i test the
reloads?"*; asked what should happen first: **"Both, pushed first"**: the head bends away from the hand and springs
back, then (next step) it hisses, changes colour, gets angry. The ideas: "Jackie's hands and the guns bump into each
other" and "The Darkness snakes react when hit" (ideas/fresh/).

## What was found `[measured 2026-12-02, static]`

- The two heads are their own models: `models\characters\darkness\hugin_01_00.xmd` (48 bones) and `munin_01_00.xmd`
  (47 bones, the same skeleton less bone 47), in every campaign level's `_Common` / `_Precache` archives (not in the
  NY3_Mansion pack itself; that one holds their cutscene animations `anim\events\darknessrebirth\cut*_hugin/munin.xsa`).
  Read by merging `NY1_Butcher_Common.XDF` + `NY1_Butcher_Precache.XDF` (+ Cemetery): hugin 210,368 of 345,495 bytes,
  munin 243,818 of 411,292, the skeleton among them.
- Their animations: `anim\demonhead\demonhead.xsa` (2.4 MB), `blinks.xsa`, `creepingdark.xsa`, `tentaclesquid.xsa`,
  `heart.xsa`, **`human_response.xsa`**, and an animation graph `anim\animgraphs\ag2demonheads.xah`. The game may
  already have a "react" animation: `human_response` is the first thing to look at for the hiss-and-anger step
  `[hypothesis]`.
- The skeleton (bind pivots, model units; the neck runs along +x toward the head):

| bones | what `[inferred-static, from the pivots and the tree]` |
| --- | --- |
| 0 | root (0, 0, 0) |
| 1 .. 10 | **the neck**, a single chain from x -12.21 to -1.75, a joint every ~1.1 units (children 35-38, 46: small side bones along it, likely spines or fins) |
| 11 | **the head** (x -0.67), parent of 19 bones |
| 12-19, 42, 43 | pairs left / right of the head (y +-1.2 .. 1.6): eyes, lids, cheeks |
| 20, 41, 44, 45 | the snout (x 1.25 .. 3.36) |
| 25 -> 26 .. 30 | **the jaw** and a 5-joint chain under it (the tongue?) |
| 25 -> 31 -> 32, 33, 34 | a lower fork (the lower jaw's tip?) |
| 39, 40, 47 | top of the head, the nose tip, (47 only on hugin) |

- So "pushed aside" can be done the slide's way: bend the neck chain (bones 1 .. 10) away from the hand, a little
  more at each joint toward the head, and let it spring back; no new model.

## Not found yet (the next step)

- **Where the game sets the heads' bones and draws them each frame.** The program itself names them only once
  (`DemonHead/Blinks`); everything else comes from data (the animation graph, the templates). Candidates: the player's
  character drawer `sub_82165D20` (it draws the body and the held items) and its attach-point models
  (`sub_821D4E18`, dossier 6p), or a separate object for the Darkness (`DemonArm`, `DARKNESS_TENTACLES` are names in
  the program). The pistol's way (a hook after the bones are set, the table the renderer reads at draw time, dossier
  6p) is the likely shape once found.
- How to tell the heads' skeleton from others at run time: 48 / 47 bones with bone 1 at (-12.21, 0, -0.14).

Scripts (no game data): `staging/the-darkness-vr/hand-skel-2026-11-15/` (`arena.py`, `nodes.py`) and
`staging/the-darkness-vr/gun-model-2026-12-02/` (`ex.py`, `strs.py`); merge the pieces of a model from several
archives by their masks.
