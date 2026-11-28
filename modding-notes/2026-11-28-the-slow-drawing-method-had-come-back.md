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

## Worn the same afternoon (port b035), and what the eyes' disagreement most likely is

Tefa, verbatim (mod-ideas `inbox/2026-11-28-darkness-vr-test-port-b035.md`): "frame rate better - but the almost shiny
little shaky, like the eyes disagree on the picture in both headset screens just the tiniwst bit to be noticable and
uncomfortable ... frame rate still drops in busier areas very noticably. quit worked very well."
`[reported 2026-11-28, headset, n=1]`

- **His run, from the game's own log** (`build-home-xr-b035/logs/darknessrecomp_002.log`, 120 readings of 300 pairs
  each) `[measured 2026-11-28, headset, n=1 run]`: eye pairs a second: most 72 (the headset runs at 72), median 70,
  the slowest tenth 55 and below, the lowest 39. So the headset is at 72, not 90: 90 needs the Virtual Desktop setting
  as well as the speed.
- **QUIT then YES closed the game for him, and the crash on the way out is still there**: Windows' record at 13:42:18,
  `0xc0000374` in ntdll (heap corruption) `[verified-live 2026-11-28, n=1; DRK-006]`. He saw nothing of it.
- **The controls were dead on his first start**: `dk_try.py` had switched VR Bench on and never off. Fixed in the tool
  (it switches it off when it ends); FAULTS.md.

### What was ruled out `[measured 2026-11-28]`

- The eye pictures DO go out with the head sample they were drawn with: his run 33,911 hits of 36,000 pairs (the
  misses are the menus). Not "the newest pose on an old picture".
- The view angles handed to the headset are the ones the game drew with (`game fov export yes`; one symmetric
  left / right angle for both eyes, tangents 1.1918 / 1.1918 / 0.6745 up / 1.0355 down, eyes 0.0622 m apart).

### What is left, and fits what he describes `[hypothesis on measured]`

Each eye is its own game frame, and since 2026-10-29 the world is NOT held still between them (`DK_FREEZE = "0"` in
the start scripts, switched off for a speed test and never back). Measured in the alley on the simulator, the two
eyes' frames start 3.0 ms apart on average, up to 12 ms; at the headset's 72 pairs it is about 7 ms, and in the
slow places more. In that time the game moves: his own walking and stick turning (at walking pace about 2-3 cm, which
is close to half the distance between the eyes; a stick turn about a degree), the hands (read from the controllers
once per game frame), flickering lights, anything animated. One eye then sees a slightly later world than the other,
always the same eye. That is the known fault of drawing the eyes one after the other, and it matches "the eyes
disagree", "shaky" and "tiring".

### The freeze, tried today `[measured 2026-11-28, simulator, alley, n=1]`

| | Game frames a second | Eye pairs | Eyes' frame starts apart | Card |
| --- | --- | --- | --- | --- |
| freeze off (as installed) | 180.0 | 90.0 (the simulator's cap) | mean 3.0 ms, max 12 ms | 90 % |
| freeze on (`DK_FREEZE=1`) | 94.3 | 47.2 | 0.00 ms | 96 % |

The freeze does what it says (both eyes the same game moment) and costs half the speed. Why is not known:
273 million clock reads under the pin came from 0x820CB6F0 (the game's wait loop, `sub_820CB6C0`), the "never
inside the queue waits" exemption counted 0 (`exempt_wait_calls=0`), 1 pin ran into the 250 ms cap. On 2026-09-27
the freeze "cost nothing" (at a tenth of today's frame rate).

### Next (MODEL: FABLE)

1. Why the freeze halves the speed: sample the threads with it on (`dk_threads.py --map`), read what the wait at
   0x820CB6F0 is waiting for, and why the exemption no longer counts. If that is fixable, both eyes show one moment at
   full speed and the cheapest fix for the disagreement is done.
2. If not: both eyes from one game frame (the board's parked row; the card now has room: 90 % at 90 pairs in the
   alley).
3. The busy places: the same per-level runs as 2026-11-11, now under `rtv`, and a labelled card trace of the worst.

The simulator's own stereo check said "excessive parallax, -60 px against 2-30 expected" in Pier 19
`[measured, n=1]`: with the hands and guns close in the middle of the view that reading says nothing by itself.
