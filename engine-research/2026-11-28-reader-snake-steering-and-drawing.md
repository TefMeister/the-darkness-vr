# Reader: the snake's steering, its drawing, and why the hook loses the ride after 1.1 s (2026-11-28)

`[ID DRK-019]` Static reading of the generated code plus bytes read out of the unpacked image. Nothing was run.
`[measured]` = bytes read from the image; everything else `[inferred-static 2026-11-28]` unless tagged.
(Meant for `engine-research/inbox/`; the project guard refused the write that night, so the owner lane filed it
here directly on 2026-11-29 and folded it into the dossier, 6l.)

## 0. Priority: the long part of the ride (not solved)

- `sub_82699568` has one caller, `sub_821DC6F8`, and answers 1 on every path (states 3/4 included). It answers 0
  only when the owner lookup (snake data + 144) or the owner's client data fails. So after 1.1 s it is the CALLER
  that stops reaching it.
- In `sub_821DC6F8` the gates before it are: message size (+44) = 64; **CD + 8300 non-zero** = message 569 to that
  object, its answer is the camera, return early; then **CD + 7664 bit 0x200** and the object at **CD + 7676**, both
  read from the client data of `r22`, which is `sub_8211B688(char)` on one branch, not always Jackie.
- After the snake branch, an object number from CD + 8396 (when char + 364 bit 0x04000000) or **CD + 10302**
  gets message 32 forwarded (or 4350) and its answer replaces the view.
- The Creeping Dark's own client message handler (`sub_82698F40`, class record slot 8) answers only message 4382,
  not 32 `[measured: the record]`.
- Which gate flips at 1.1 s was not found. Cheapest settle: a per-call readout inside `sub_821DC6F8` of CD + 8300,
  + 7664, + 7676, + 10302, + 8396 and the snake's data + 345. Hook it there, not on `sub_82699568`: it is the
  message-32 handler that every one of those paths goes through `[hypothesis]`.

## 1. The steering

- The quaternions: + 8336 = now, + 8352 = the last tick. `sub_8269E648` (from `sub_821237D8`, the move step)
  copies now to last and turns now toward the surface normal (snake data + 36). `sub_8269EFC8` (from
  `sub_82699158`) turns both by the steering. They are set on start by `sub_82182388` from Jackie's body matrix
  (char + 80), flattened to level, and snapped to the surface by `sub_826971E8` via `sub_8269EF48`.
- The steering input is CD + 8316 (pitch, clamped to ±0.249 turn) and CD + 8320 (yaw, wrapped). It is filled by
  `sub_821A6928`, the look handler (CD vtable slot +48), from the control frame's LOOK record (type 2, scaled 1/65536,
  decoded in `sub_821C8420`): the right stick. `sub_826990B0` also adds -0.01 × CD + 1020 (the MOVE record's side
  axis, slot +52): the left stick sideways. Cleared every tick.
- Nothing in that chain reads the drawn view. The snake copies its built camera into data + 160 before our hook
  runs; only `sub_82696008` reads it (it places something in front of the camera). The lock-on target (data + 352)
  is chosen from the snake's own position and forward. **Levelling the drawn view cannot steer the snake; only an
  injected stick can** (`ctl.level`, held off by the switch).
- ⚠️ In a level our Quest layout sends no right-stick up / down (jump and crouch flicks), so the snake gets no pitch
  from the player.

## 2. The drawing

- Flags at + 364 are named by the table at 0x82A3ED64 `[measured]`: 0x1 INVISIBLE, 0x2 LINKINFINITE, 0x4 NOUPDATE,
  0x8 NOREFRESH, 0x10 PREDICT, 0x20 HIGHPRECISION, 0x40 HASHDIRTY, 0x80 VELOCITY. The template parser
  `sub_823943E8` stores it at + 364.
- So **flags 9 = INVISIBLE + NOREFRESH**: the entity is hidden from spawn (the bit-0x1 test skips it in the
  world-grid link `sub_8242F948` and the enumeration `sub_82498DE8`; the server refresh loop `sub_823F0010` skips
  0x8 ones).
- The entity overrides only its spawn (`sub_8269F728`). Its client functions are plain `CWObject_Model`
  (render `sub_822EF7B0`) `[measured: the record]`. No camera-near hide or owner check was found.
- What draws the snake that Tefa sees is not established. Maybe it is the Creeping Dark object itself: the
  sub-object at data + 224 is placed from the camera in `sub_82696008` `[hypothesis]`.
