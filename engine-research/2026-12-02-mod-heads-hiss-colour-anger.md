# DRK-022 half 2: the heads' hiss, colour and anger, read from the data and the code (2026-12-02, the reader, static)

Speaks to dossier 6q / 6s. The game was not launched; nothing here has run. Tools: scratch scripts (the who-calls-whom
index of `staging/the-darkness-vr/heads-2026-12-02/`, `hand-skel-2026-11-15/arena.py` to pull files out of the XDFs).

## The two leads were wrong turns

- **`human_response.xsa` is NOT the heads' reaction** `[measured 2026-12-02, static]`. Its sequences are
  `crouch_attack_response`, `high_attack_response`, `Rfl_Idl_ReacToDrk_..._CrpDrk_PE`, `Un_Idl_ReacToDrk_..._CrpDrk_PE`:
  the *enemies'* reaction to a Darkness attack. The heads' graph `ag2demonheads.xah` does not list it among its
  animation containers (it lists DEMONHEAD, CREEPINGDARK, GUI_TENTAKLE, TENTACLESQUID, the cutscenes,
  ENDOFTHELINEEVENT, HEART).
- **`hitEffect_tentacle` is the blood a tentacle leaves on what it hits**, not the head's reaction `[measured]`:
  template `HITEFFECT_TENTACLE(2)` in `Registry/Sv.xcr` = BloodSpat decals + blood particles. In the code it is
  precached by `sub_82713FD0` (the class's include function) and passed by name as the hit effect of the tentacle's
  damage in `sub_8272ACD0`, `sub_8272B300`, `sub_8272CAC0` `[inferred-static]`.

## What the game really has `[measured, static]`

- **Sounds** (`NonStreamed.xwc`): `gam_drk_dhead_hiss_01/02` (+ `l` / `r`), `shorthiss`, `hissnap`, `snarl`,
  `growl1`, `growl2`, `growlsh`, `pain_01/02` (+ `l` / `r`), `whisper_01..10`, breaths. `r` = DemonHead1 = hugin,
  `l` = DemonHead2 = munin (the template `DARKNESSEFFECT_TENTACLES_01` in `Sv.xcr`: `SOUND_BRTH_HRD_DH1` =
  `..._01r`) `[inferred-static]`.
- **Growl animations** in `anim\demonhead\demonhead.xsa`: `IntoGrowl_Rgh/Lft`, `MHGrowl_Rgh/Lft`, `EndGrowl_*`,
  `Growl_3D_Pose_*`, `growl_var2_hugin/munin_in/mh/out`; the file's data keys name the hiss, snarl and growl sounds,
  so a growl brings its own sound `[hypothesis: that these keys play by themselves]`.

## How the game starts a head's growl `[inferred-static 2026-12-02]`

- Heads' graph holder = `clientdata + 80` (clientdata = `*(object + 396)`); graph instance at holder + 272. Each head
  has a token byte: **`clientdata + 1649` (first head) and `+ 2289` (second)** (`+ 3569` a third, not a head).
- `sub_82728850(holder, ctx, token, value)` = impulse **(3, value)** to that one head (`sub_8242BD30`).
- **`sub_82728B20(holder, ctx, token, on)`**: on = 1 picks one of three variants at random (impulse 20, 22 or 25,
  never twice running), sets a per-head timer, and on 25 also plays `SOUND_WHISPER`; on = 0 sends 21. It refuses
  (returns 0) while that head's flags `holder[75 + token] & 0x101` are set. The game calls it from the heads' own
  update `sub_8272AE58`. That 20/22/25 are the growls (and 21 the end) is `[hypothesis]` (three variants, three growl
  families in the file).
- ctx (24 bytes, guest memory) as `sub_82719900` builds it: + 0 double `*(world + 400)`, + 8 object, + 12 world
  (`*(object + 636)`), + 16 `*(world + 428)`, + 20 float `*(world + 412)`.
- Other sends seen: (3,17) and (3,18) to both heads from the character (`sub_82719900`, `sub_82719A20`), (3,23) at 2 %
  chance, (3,24), (3,29) (`sub_82728E30`), (6,201..207) (`sub_827289A0`). Message **4211** to the object (OnMessage
  `sub_82715900`, msg + 40 = text "token,type,value") sends any impulse.
- Sound by hand: world vtable + 728 (`Sound_On`-like: r4 = u16 object + 368, r5 = sound number, f1 = 1.0, two zero
  vectors, r9 = -1). The heads' own sound numbers: u16 at `clientdata + 460 + 2*i` (i: 7/8 soft breath DH1/DH2, 9/10
  hard breath, 11 whisper, from the name table at 0x82A48DA4). A name to number: `sub_82343BA0(mapdata, name)`,
  mapdata = `*(world + 432)` (may load at run time: `[hypothesis]`).

## Colour `[inferred-static]`

- `sub_82739CE0` (called once per head from the tentacle draw) draws the power-tattoo glow layers: 4 intensities
  (floats + 0..+ 12 of its r4, a stack copy of `clientdata + 424..436`) become state + 32 colour (255, v, v, v) and
  state + 28 the surface (`PowerTatto1..4`), then a fifth (`LevelTatto`). Raising one float in a hook on
  `sub_82739CE0`, for the touched head only (its r8 state's skeleton: 48 / 47 bones), lights that head's tattoos.
- Cheaper still: the state + 32 colour of the head's own draw (our `sub_825E45B8` hook, r6) as a tint
  `[hypothesis: the base surface uses it]`.

## Risks

- Impulses, the random pick and sounds: **game thread only**. Hook the server refresh **`sub_82716A58`** (r3 =
  object) and act on a flag set by the touch test; never from the draw hooks (they see the client copy; the client's
  graph is overwritten by the server's next update).
- Send the end (21 / on = 0) ourselves after ~1.5 s; the game's own end runs only in its attack states.
- The colour hooks are draw-thread and touch only a stack copy: safe.
