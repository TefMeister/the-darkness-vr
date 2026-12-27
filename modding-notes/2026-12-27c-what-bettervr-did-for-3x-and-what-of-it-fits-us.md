# 2026-12-27c: what BetterVR did for its "up to 3x", and what of it fits The Darkness [ID DRK-073]

Tefa (2026-12-27): *"we really do need to get the framerate to actually perform much better than it does now. what did BetterVR do for
Breath Of the Wild to get it running like 3 times better, and the Oblivion performance fix we tried on Silent Hill 2, is there any
knowledge we can use from that?"* Read from the project's own README and release notes (Crementif/BotW-BetterVR), no game running.

## 1. What BetterVR did `[reported]` (their release notes; the numbers are the author's own, one PC)

- **Before 1.0.0** the game ran every frame twice, once for each eye ("Previously the game had to run every frame twice, once for each eye").
  That is exactly where our port stands today: one render packet per eye, eye = parity of the game sequence.
- **1.0.0, "Up to 3x the FPS compared to 0.9.23"**: special code in their own build of the Cemu emulator "allows the VR mod to render a
  game object once for both eyes at the same time"; the rework "doesn't run the game twice per VR frame". Author's figures: Korok Forest
  36 to 125, Great Plateau 36 to 107 frames a second, uncapped.
- Smaller parts beside it: the emulator itself about 30 % faster (not theirs); foveated drawing (fewer pixels at the edge of the view),
  optional eye tracking; 0.9.11: the right eye reuses the left eye's shadow pictures; 0.9.22: one frame-rate drop from bad camera collision
  checks, and frame pacing; 0.9.21: a first new stereo way, 10 to 30 % faster.
- An exception they had to keep: on old NVIDIA cards (GTX 10 series) each eye is drawn separately again (1.0.1).
- NOT said on their pages: how the one-draw-for-both-eyes is done inside, whether game logic runs once per pair, any reprojection.

Why the gain is 3x and not 2x `[inferred]`: an emulated console game is held back by the processor (their own words: "CPU-heavy
emulation"), not the graphics card. Running the game's frame once instead of twice halves that work, and the other parts stack on top.

## 2. What of it fits us

Our port is the same kind of thing (a console game's code run on a PC, a drawing layer of our own under it), so the main lesson carries
over whole, and it is the plan Tefa already chose (stage 2 of DRK-073, "both eyes from one draw stream"):

1. **Measure first where a pair's time goes** `[not measured yet]`: the game thread filling two packets, the main thread playing them,
   the drawing layer. The ledger says the card's drawing of a pair is 6 to 10 ms at the mansion; the mirror-picture skip of b113 took
   half of the second eye's draws away and gave only about 10 %: a sign that, like BetterVR, we are held back before the card. Tool:
   `dk_threads.py` beside the ledger. FLAT, session alone.
2. **One packet, played twice with the eye's view swapped**: the game thread fills ONE packet per pair instead of two. This is their
   "doesn't run the game twice". Needs: where a packet gets its view (the static read already queued), and a list of what in a packet
   depends on the eye (view and projection constants, the culling done while filling: cull once with a view wide enough for both eyes).
3. **One draw for both eyes in the drawing layer** (their "render a game object once for both eyes"): the main thread's play and the
   drawing layer's work halve too. Bigger; after 2 has been measured.
4. Side jobs of the same family: shadow pictures once per pair (as the mirror picture in b113, as their 0.9.11); foveated drawing in the
   SDK's drawing layer (variable rate shading on D3D12).

Caution `[hypothesis]`: their 3x came on a game they call processor-bound, from 36 frames a second. We are at 56 to 72 pairs a second on
the pretend headset; the gain here is unknown until step 1 is measured.

## 3. The Oblivion performance fix

Nothing in it for this game. It is 240 fixes for one Unreal Engine 5 game; on Silent Hill 2 (also Unreal) the parts that could be carried
were measured on 2026-12-24 and 2026-12-26: no gain, one worse (that repo's notes of those dates). The Darkness is not Unreal. The one
habit worth keeping from that work is the method: every switch measured A/B/A against the noise before it is believed.

Sources: <https://github.com/Crementif/BotW-BetterVR>, <https://github.com/Crementif/BotW-BetterVR/releases>.
