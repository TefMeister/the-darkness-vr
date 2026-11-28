# The slow drawing method had come back in ports b033 and b034 (2026-11-28, Fable, Build PC, simulator)

Tefa wore saved build b035 (port b034) and said: "Framerate is still bad" (his whole report, verbatim: mod-ideas
`inbox/2026-11-28-darkness-vr-test-b035.md`). His order: frame rate first, goal 90 a second at max settings, then the
"subtlest warping between the eyes".

## What was found

- The settings file of ports b033 and b034 (`darknessrecomp.toml`) said `render_target_path_d3d12 = "rov"`, as the LAST
  line of the file; b025 to b032 said `"rtv"` in the video section `[measured 2026-11-28, the installed folders]`.
  No note or board row decided that. The last-line position is the signature of our own test tools: `dk_try.py`'s
  `set_toml` removes a key and appends it, `dk_place.py <map> <rtv|rov>` uses it, and neither put the file back. The
  test copy `build-test-b033` carried `"rov"` and the ports were made from it `[inferred-static]`. The source
  `port-project/darknessrecomp.toml` said `"rov"` too.
- Measured, the alley, drawn 2 x 3, simulator, nobody in a headset, test copy `build-test-b033`
  `[measured 2026-11-28, n=1 rov, n=2 rtv]`:

| Method | Game frames a second | Eye pairs a second | Card busy |
| --- | --- | --- | --- |
| `rov` (as worn today) | 106.9 | 53.4 | 98 % |
| `rtv` | 180.0, 180.0 | 90.0, 90.0 | 90-91 % |

  180.0 twice is the simulator's own cap (90 pairs a second), so what `rtv` could do above it is not known. The card
  at 90 % says there is little room left above it at this picture size.
- Both methods are faster than on 2026-11-10 (79 and 114): what changed in between was not looked for (b027's "only
  Jackie's hands", driver updates, the idle spot).

## What was done

- **Port b035** = `C:/NonSteam/the-darkness/build-home-xr-b035`: port b034 with only the settings file changed back
  to `"rtv"`. The Desktop icon starts the highest number, so it starts this. Saved in the builds store as b036
  ("port b035 the fast drawing method (rtv) back"). Not worn.
- `port-project/darknessrecomp.toml`: `"rtv"`, with a dated comment.
- `build-scripts/dk_try.py` `set_toml`: the file is put back as it was when the script ends (so `dk_place.py` too).

## NOT established

- Nothing worn. The headset's own refresh rate and Virtual Desktop's settings decide what 90 on the simulator becomes.
- One place (the alley). The other levels were 56-73 pairs under `rtv` on 2026-11-11/12; not re-run today.
- The "something" between the eyes: each eye is still its own game frame (5.5 ms apart at 180 game frames a second).
  Untouched. Next after a wear of this build.
