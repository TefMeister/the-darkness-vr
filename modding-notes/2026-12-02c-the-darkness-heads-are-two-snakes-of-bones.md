# The Darkness heads are two snakes of bones (2026-12-02 evening, Build PC, Opus then Fable, static; the game was not launched)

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

## Where the game draws them (found the same evening, `/pd`, Fable, static) `[inferred-static 2026-12-02, generated code]`

- The heads belong to the game object **`CWObject_TentacleSystem`**: its name sits in the program at 0x820951D0, with
  `hitEffect_tentacle`, `Tentacle_PhysLink`, `DemonHead/Blinks`, `fx_devourflare`, `Items/heart_01` right beside it;
  its table of functions is at 0x820952B8 (26 entries; + 36 = `sub_827148A8`, which looks the `DemonHead/Blinks`
  animation up and keeps its number at object + 3712).
- **Its client render is `sub_827357E0`** (9,825 generated lines, `darknessrecomp_recomp.106.cpp:23098`), called only
  from `sub_82716C28`. It is one of only two functions in the game that ask for animation layers (`sub_82428238`; the
  other is the held item's `sub_821D3DA0`, dossier 6p). In it:
  - a skeleton instance is made for the head's skeleton (`sub_8228E4C0`, kept in the animation state at r1 + 448,
    instance at + 64), the layers are asked, the bones worked out (`sub_824220E8`);
  - the head is handed to the engine: `engine->vtbl[+100](engine, model, world, state r1 + 448, 0, flags)` (line 6802
    of the function), and three more times later with the same state (lines 8822, 9220, 9818: further passes);
  - afterwards a second model is drawn at **bone 47 of that instance, only when it has more than 47 bones**
    (`cmpwi r30,47`; `instance table + 3008`): the heart a head eats, in hugin's mouth (hugin has bone 47, munin has
    not). That is what ties this function to the two head models.
- The engine's vtbl + 100 is `sub_825E45B8` (dossier 6p, the reader's find): r6 = the animation state; the bone table
  is read by pointer when the queue is rendered. `[inferred-static]` that the tentacle system's engine object is that
  same class: the first run shows it (`heads.renders`).

## Port b064: the heads bend away from the hands (compiled, NOT RUN)

- `vr_heads.cpp`: while `sub_827357E0` runs on a thread, every `sub_825E45B8` call whose instance has 47 or 48 bones
  is a head; its joints' world places are worked out (the file's pivots through the bone table), the push is added to
  the bones' positions, and a table already pushed (a further pass of the same frame) is left alone.
- `vr_heads_logic.cpp` (the rules): each hand is a ball of 2 units (5 cm), each neck joint 1.6, the head 2.8 (at the
  head bone and at the snout). An overlap pushes that joint straight away from the hand by the overlap; the joints
  toward the root follow less and less (the root stays), everything beyond follows whole (eyes, jaw, snout, the heart
  bone); never more than 7 units. A spring (stiff 220, damp 16) eases it in and swings it back, a little past the
  middle. Positions only: the bones are shifted, not turned.
- The hands are where `vr_hand_ik.cpp` puts them (a docked left hand counts where it is drawn). The held gun is not
  a ball yet.
- A touch is counted (`heads.touches`, a `[HEADS]` log line with the joint and the depth): the hook for the next
  step, the hiss and the colour (`anim\demonhead\human_response.xsa`, `hitEffect_tentacle` are the leads).
- Tests `[verified-numerically 2026-12-02]`: `tests/heads` 30 of 30. The port compiles and links
  `[compile-verified 2026-12-02]`. `build-test-b064` (a test copy, **not installed**: the Desktop icon still starts
  b063), saved `heads/v0.1.0-b059`. Switch: `heads.on` / `DK_VR_HEADS=0`.

## What is NOT established (the first run decides each)

| question | how the run shows it | if it is the other way |
| --- | --- | --- |
| Does the tentacle system's render run, and hand its models to `sub_825E45B8`? | with the Darkness out: `heads.calls` and `heads.renders` rise | `renders` 0: its engine object is another class; read which function sits at + 100 of ITS table (r21 in `sub_827357E0`) and hook that |
| Do the heads have 47 / 48 bones at run time? | `heads.seen` rises, `heads.other_count` names what else it draws | take the count seen; check the pivots |
| Is the table bone-to-world with the file's pivots? | `heads.where`: root, head and snout within arm's reach of the camera (`ik.last` cam), the head ~12 units from the root, the snout ~4 from the head | the pivots are scaled or the table is another space: compare with the pistol's (dossier 6p) |
| Does a moved table show? | `heads.test_z` 5: both heads jump up on the picture | the instance is copied before our hook: move the write to after `sub_824220E8` (the caller's frame, r1 + 512) |
| Are the heads seen in the player's own view these, or the HUD's (`gui_tentacle_test`)? | the same test picture | the HUD's tentacles are a separate model drawn elsewhere |
| Do the heads sit where a hand can reach in VR? | `heads.near0` / `near1` while the pretend hand goes to the shoulders | then the radii grow, or the heads are brought nearer (a design question for Tefa) |
| Does it feel right (how far, how springy)? | Tefa in the headset | `heads.hand_r`, `neck_r`, `head_r`, `stiff`, `damp`, live |

**The diagnostic that would show the derivation is wrong, not a number:** `heads.moved` rising with `heads.test_z` 5
and no change on the picture.

## The run, in order (pretend headset, session alone, NY3_Mansion, after the scripted darkening, Y = the Darkness out)

1. read `heads.calls`, `renders`, `seen`, `other_count`, `heads.where` against `ik.last`;
2. `heads.test_z` 5, a picture (the bridge's `shot`), back to 0;
3. the pretend left hand moved to the head's place from `heads.where` (a small script: the hand's world place is the
   controller's, `ik.last` gives both): `heads.near*` falling, `heads.touches`, a picture with the head pushed aside;
   the hand away: a picture, the head back.

Scripts (no game data): `staging/the-darkness-vr/hand-skel-2026-11-15/` (`arena.py`, `nodes.py`) and
`staging/the-darkness-vr/gun-model-2026-12-02/` (`ex.py`, `strs.py`); merge the pieces of a model from several
archives by their masks.
