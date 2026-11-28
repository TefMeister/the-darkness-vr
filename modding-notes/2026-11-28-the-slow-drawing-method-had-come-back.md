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

## Port b036: the freeze on again, with the queue's second wait on the real clock (the same afternoon)

Tefa, asked whether moving makes the eyes' disagreement worse: "yes moving makes it worse, frame drops even worse. it
comes on a lot when turning with the stick." `[reported 2026-11-28, headset, n=1]`. That is what two eyes drawn at two
game moments does, so the hypothesis above stands `[hypothesis, supported by his report]`. He also said Virtual Desktop
is always at 72 and a solid 72 is what he wants ("i'll take a solid 72fps any day"): the goal is 72 pairs that never
drop, not 90.

- **Who polled the pinned clock** `[measured 2026-11-28, simulator, n=1]`: new counters (`[VP] PINWRAP1` / `PINWRAP2`:
  the caller of the clock wrapper `sub_820CB6C0`, and that caller's caller; hook on the wrapper in
  `vr_probe_frame.inc`). 324 million of 328 million pinned reads came from 0x825A434C, inside `sub_825A4278`, called
  from 0x820DE1D4: a timed wait in the packet queue (one read at 0x825A4334, then a poll loop against a deadline in
  f31 while it tries the queue's lock).
- **Fix**: `sub_825A4278` is hooked like the acquire (`vr_probe_queue.inc`): its polls stay real. After it: 4.7 million
  pinned reads a run, 3,400 at most in one pin (was 711,034), `exempt_wait_calls` 400 million.
- **The speed did not change with that fix**, so that wait was not what the freeze costs:

| Alley, 2 x 3, `rtv`, simulator | Game frames a second | Eye pairs | Eyes' frame starts apart | Card |
| --- | --- | --- | --- | --- |
| freeze off (port b035) | 180.0 (the cap) | 90.0 | mean 3.0 ms, max 12 ms | 90 % |
| freeze on, port b033's exe | 94.3 | 47.2 | 0.00 | 96 % |
| freeze on, b035's source + counters | 150.0 | 75.0 | 0.00 | 95 % |
| freeze on, + the wait on the real clock (port b036) | 151.5, 151.6 | 75.8, 75.7 | 0.00 | 95 % |

  `[measured 2026-11-28, n=1 each, n=2 the last]`. The 94.3 of the first try is not explained (another exe, one run).
  With the freeze the card is the limit at about 76 pairs where it had room for more than 90 without: why a held
  second frame costs the card more is NOT known (next: a labelled card trace of a pair with the freeze on and off).
- **Port b036** = `C:/NonSteam/the-darkness/build-home-xr-b036`: port b035 + the new exe (31a8a7a386...) +
  `DK_FREEZE = "1"` in the three start scripts. The picture in the alley looks as before (one still, simulator);
  6 log errors, the usual number. Not worn. Back to b035: start its own folder's script, or `DK_FREEZE = "0"`.

### NOT established

- That the freeze removes what Tefa sees: only his eyes can say. The hands are still read from the controllers once
  per game frame, so they can still differ a little between the eyes.
- Game speed with the freeze on in the headset (2026-10-29: "Jackie still moves at super speeds", the reason it was
  switched off; whether the freeze caused that was never written down). To ask after the wear.
- The busy places with the freeze on: expect them lower than port b035's 39-55.

## Port b036 worn: the eyes agree, and the freeze breaks the movement (the same afternoon)

Tefa, verbatim (mod-ideas `inbox/2026-11-28-darkness-vr-test-port-b036.md`): "the eye thing does seem to be gone! even
though the game is back at Jackie moving at super speeds in segments and the controls respond in a lot of lag and it is
jittery and unplayable ... the game itself seems to run well, just the movement is messed up".
`[reported 2026-11-28, headset, n=1]`

- **The cause of the eyes' disagreement is settled**: the two eyes were two game moments. With one moment for both it
  is gone `[verified-live 2026-11-28, headset, n=1 wear, with the off / on pair of the same day]`.
- **The freeze as built is not the way to ship it**: super speed in segments, laggy controls, jitter, the same as on
  2026-10-29 (so the freeze caused it then too) `[reported, n=2 wears a month apart]`. Why is not measured. Leads: the
  second frame of a pair runs with a time step of a few ticks, which a game may clamp up to a smallest step (extra
  game time each pair = faster); input is read in both frames but only one of them moves anything.
- **Port b036 is taken out of the icon's reach**: its folder is now `build-held-xr-b036` (kept, nothing deleted); the
  Desktop icon starts port b035 again, and the app folder is back on saved build b036 (port b035).
- **Hands of other characters, again** (Tefa, same message): in the dialogue with Frankie (not a film: the talk view
  where the speaker is in focus and Jackie is seen from outside) Jackie's hands followed the controllers when the
  camera was near him, Frankie's when it was near Frankie, both when near both. So the b027 pick ("the player's
  shoulders within 8 units of Jackie's distance from the camera") lets anyone through who stands where the camera
  expects Jackie, and the hands should not be driven at all when the view is not Jackie's own eyes. `[ID DRK-002]`.

### Next (MODEL: FABLE)

Both eyes need one game moment WITHOUT touching the game's clock. Two ways, in this order:
1. Measure what the freeze does to the game's time step and input (simulator: the player's position over 5 s of a held
   stick, freeze off against on; the time step the game's tick sees in each frame of a pair). If it is a clamp on the
   smallest step or one reader of the clock, pin only what needs it.
2. Else: both eyes from one game frame (the second eye drawn from the same frame's draw list with the camera moved),
   the board's parked row.
