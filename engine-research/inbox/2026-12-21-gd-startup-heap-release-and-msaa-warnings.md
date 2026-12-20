# Gold Digger, 2026-12-21: two start-up warnings the notes do not mention

Read from the `logs` shelf (31 unread copies of `logs__darknessrecomp#.log`, runs 2026-12-11 to 2026-12-17, Build PC).
The first copy is `PC1-2026-12-11_16-12-49-745d4b`; the other 30 repeat these lines, so they come on every start
`[measured 2026-12-21, n=31 runs]`. Neither line is in the dossier, the modding notes or the board (searched).

1. **The runtime's heap refuses a release at start-up, every run:**

       [error] [sys] BaseHeap::Release failed because address is not a region start
       [error] [sys] PhysicalHeap::Release failed due to parent heap failure

   About 0.5 s after the first file-system lines, before the main loop's first FILLER packet. The quit crash
   (DRK-006, heap corruption 0xC0000374 in ntdll at QUIT -> YES) is a heap fault too. `[hypothesis]`: a block the
   runtime could not release at start may be freed again (or freed wrongly) at shutdown. Worth one look when DRK-006
   is next worked: which guest call asks for the release (the line has no address; a breakpoint on the runtime's
   BaseHeap::Release error path would name the caller).

2. **2x MSAA is emulated with 4x MSAA:**

       [warning] [gpu] 2x MSAA is not supported, emulated via top-left and bottom-right samples of 4x MSAA

   The game asks for 2x; the GPU backend draws 4x and uses two of the samples. `[hypothesis]`: that is twice the
   sample work the game asked for, on every frame, in both eyes, which bears on the frame-rate work (DRK-011, "the
   card's cost per draw"). A test: force the game's MSAA off (or to 4x/none in the backend) and time the same scene.

Proposed board row (for the modding lane to decide): `[PD] [ID DRK-011]` time one scene with the 2x-as-4x MSAA
emulation switched off, and `[PD] [ID DRK-006]` find the caller of the start-up heap release failure.

Also seen, nothing new: 5 unread crash dumps are repeats of known ones; 123 run cards, 369 performance tables, 142
hand and 111 jitter reports (2026-11-28 to 2026-12-17) held nothing the board does not already say (the low GPU in
every first minute is the loading screen).
