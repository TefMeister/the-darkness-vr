# Hands bump into Jackie's body, each other and the gun; the heads are not drawn from where we looked (2026-12-02 evening, `/lm`, Opus, simulator)

Tefa, 2026-12-02, on idea 1 ("Jackie's hands and the guns bump into each other"): *"yes please if you can make
Jackies body collide with itself and the guns that is awesome. i'm sure that it need tuning, but awesome"*.

## Port b067: the hands bump (run on the pretend headset, installed)

`vr_body_touch_logic.cpp` (rules), `vr_body_touch.cpp` (the hook side), called twice a frame from `vr_hand_ik.cpp`:
the right hand first (out of the head and the chest; the gun and the dock ride on where it is drawn), then the free
left hand (out of the body, the right hand and the gun), after the dock. A left hand docked on the gun is left alone.
Hard pushes to the surface, no spring: the hand is drawn there, the real controller stays where the player's hand is.

The shapes, world units, all live through the bridge (`touch.*`), sizes from the reader `[inferred-static 2026-12-02]`:
the body model's own collision capsules (`PHYSCAPSULES`, 19 records; Jackie is ~32 units a metre, scaled 1.23 to the
hands' 39.37) and seven logged shots for the gun:

| shape | where | size |
| --- | --- | --- |
| head | a ball 2.8 behind the eyes (the camera) | r 4.7 |
| chest | an upright capsule 4.5 behind the eyes, 11 to 22 below them (world +z is up) | r 5.5 |
| hand | a ball at its grip point | r 1.8 |
| gun | a capsule from (-0.88, -0.67, 1.22) to (1.75, -5.59, 1.24) in the right controller's rows (right, back, up) | r 1.14 |

- **The pistol sits turned 28 degrees toward +X in the hand, and its up is 35 degrees off the controller's F**
  `[measured 2026-12-02 by the reader, 7 [SHOT] barrel lines, builds b044-b056, simulator, pretend controllers with no
  roll]`: the comment in `vr_gun_parts.h` ("Y along the barrel, F the gun's up") is only roughly true. It depends on the
  saved hand pose (slot 0 R in `dk_hand_pose.txt`); a new line-up changes it.
- **World up is +z** `[measured]`: 0.12 m below the head is 4.7 units lower in z, 0.30 m is 11.8.
- The game's drawn body is NOT under the camera the way a person is (`ik.dist`: shoulders 28-41 below the camera and up
  to 35 away on the ground plan) `[measured 2026-11-28]`, so the shapes hang from the camera, not from the bones.

Run `[verified-live 2026-12-02 19:43 (b066, live-set sizes) and 19:47 (b067, built-in sizes), simulator, NY3_Mansion,
n=1 run each]` with the new `dk_touch.py` (hands put where they should bump; the left grip never squeezed):

| case | b067: pushed by | how far (units) |
| --- | --- | --- |
| both hands in the open (the control) | nothing | 0 |
| left hand on the barrel | the gun | 1.7 |
| left hand on the right hand | the other hand | 3.6 |
| left hand in the chest | the chest | 0.8 |
| left hand in the face | the head | 2.5 |
| right hand in the face | the head | 2.5 |

The whole hand reload ran unchanged with it on (the hip, the well half way, home "7 of 7", the rack, fires again); on
the way to the slide the drawn hand was pushed 0.7 off the gun, then docked.

Not established: how it feels (Tefa); whether the chest sits right for a real body in the headset (the sizes are from
the model); the gun when no gun model is held (the capsule only counts while the right-hand record holds one).
Switches: `touch.on`, `touch.body`, `touch.hands`, `touch.gun`; sizes `touch.*_r`, `touch.head_back`,
`touch.chest_*`, `touch.gun_*`.

## The heads (port b064 / b066): our edits do not reach the heads on screen

- The tentacle system's render (`sub_827357E0`, note 2026-12-02c) is reached and hands both heads to the engine:
  `heads.calls` every frame, `heads.seen0` / `seen1` 369 each in a few seconds, the 47-bone head's neck 12 units long,
  the snout 4 ahead `[verified-live 2026-12-02, b064 and b066]`. A 49-bone model is drawn by it too (likely the
  tentacles in the sky).
- **Nothing written into that skeleton instance shows** `[verified-live 2026-12-02, n=1 run each]`: `heads.test_z` 5
  and 40 at the engine call (b064), and folding every bone (`heads.test_hide` 1) right after the game's bone step
  (b066), left the heads on the picture as they were. At the bone step the table is still in the head's own space
  (root at -12.2, the file's place).
- **The skin probe's nudge does move them**: `skin.bone 11`, `skin.dz 60` (bone 11 shifted in the shader constants at
  draw time) visibly stretched a head's neck. So the heads are skinned from a copy of the bones made later, and the
  lever is the palette at draw time (the skin probe's place, dossier 6e), with a way to tell a head's draw from others
  there. MODEL: FABLE for that find.
- b067 keeps the heads hooks but **off** (`heads.on` 0, `DK_VR_HEADS=1` turns them on).

## A fault found

The bridge holds at most 256 variables; b066/b067 register more, so the last-registered of the older ones are gone
(`ik.last` answered "no var called ik.last"). On the fault list.

## The reader (this session's helper)

Answered three things: world up (+z, measured from logs), Jackie's size from the model's collision capsules, and the
gun's real angle in the hand from logged shots. All three went into b067's defaults. Its scratch scripts (`caps.py`,
`fit.py`, `shots.py`, `toctrl.py`) were in the session's scratch folder; the numbers they gave are here.
