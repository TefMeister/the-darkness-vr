# The Optimizer's first tour of the port: frame rates at five places, and the drawing size (2026-12-12)

From The Optimizer's session (its repo `the-optimizer`, `docs/tours/the-darkness.md`; board `[ID OPT-004]`). Pretend
headset (OpenXR Simulator, 90 a second, 1280 x 720 per eye), port b086 in a TEST copy (`build-test-b086`), target 72,
a 30 s look-around at each place `[measured 2026-12-12, simulator, n=1 tour]`.

- At 2 x 3 (today's `draw_resolution_scale_x/y`) every place failed 72 on its slowest frames: Chinatown stairs 76.8 a
  second average / slowest 1% 43.6 / 3.9% late (card 92%), Pier 19 75.9 / 46.9, the otherworld 73.7 / 55.8 (card 97%),
  the cemetery 89.7 / 62.9, NY3_Mansion 60.6 / 34.7 / 22% late. Matches Tefa's "in busy areas the darkness runs less
  than 72 fps" (said for the real headset with Virtual Desktop at Ultra).
- At 2 x 2 the card dropped to 69-86% and every place but the cemetery got better (the otherworld 73.7 -> 89.4); what
  is left is the processor: the slowest frames, not the average (the mansion still 64.7 / 36.3 / 19% late).
- The installed build is untouched (still 2 x 3). Carrying 2 x 2 to it is Tefa's call (sharpness against frames).
- For the board: the mansion's stutter is processor-side (the port), not a picture setting.
