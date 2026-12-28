# Fresh ideas for the frame rate (DRK-073, DRK-011): what one draw costs the drawing thread, and what we have not tried

2026-12-28, the static reader, for question N. Nothing of the game was started or changed, nothing built in the shared tree.
Tags: `[measured]` = a number (whose, and when), `[inferred-static 2026-12-28]` = read in the source or the game's code, not
seen running, `[reported]` = somebody else's page, `[hypothesis]` = a guess.

## 0. The short answer

- **Target:** 72 pairs a second = 13.9 ms a pair. Quiet PC, mansion in the first daylight: about 56 pairs = 17.9 ms, the dark about 72 `[measured 12-27, b113]`. So the
  drawing thread must lose about 4 ms a pair, a fifth to a quarter. No single small fix does that; two or three together can.
- **Tefa's 32.8 is not the port's own figure.** While I read, all 20 processor lanes stood at 78 to 95 %, the game used 3.4 to 3.6
  cores and Windows Defender alone 3.3 `[measured 2026-12-28, 19:20 to 19:25, n=3 short looks, build-test-b143 running]`. The same build read 65 / 72 on a quiet PC and 43 / 48 on a
  busy one `[measured 12-27e]`. Measure again quiet before judging any change.
- **Two finds need no build at all:** the drawing thread runs at normal priority with no core of its own (idea 1), and **the game
  still carries its own quality settings for distance, light count and the depth pre-pass**, which our port can already type (idea 2).
- **The biggest safe code job** is a second thread that plays the finished list into Direct3D (idea 6): the seam is clean.
- **The biggest job of all** is a cheaper form of stage 2: play the first eye's FINISHED list a second time (idea 9).
- **The build** is a full release build with no debug leftovers, but has no link-time or profile-guided optimisation, no AVX2, and strict float maths (idea 5).

## 1. What was tried or measured

| what | result |
| --- | --- |
| three strips a frame made one pass (b023) | alley ~40 -> 72 game frames a second |
| the port-wide lock in every atomic step removed (b024) | 72 -> 76 at 2x3, 99 -> 124 at 1x1 |
| our per-eye brightness log off | 73 -> 81-83 |
| the console's fast clear done plainly + `rtv` (b025) | 79 -> 112-114 |
| occlusion queries off; memory read-back off; one submit a frame | 72, 72, 72: nothing |
| `anisotropic_override -1`; two `rtv` format settings | nothing |
| velocity pass skipped | nothing standing still; a busy scene never measured |
| 2x2 instead of 2x3 | card 69-86 %, mansion only 60.6 -> 64.7 |
| uploads moved in front of the draws (b100) | all moved, about 10 % SLOWER; closed |
| mirror picture once per pair (b113) | dark +11 %, daylight +17-20 % |
| mirror picture every second pair (`mono.every 2`, built, not installed) | dark +5 %, daylight +12 %; look not judged |
| mirror picture left out on the game's side (b114) | +4 % |
| skipping passes that are the same for both eyes | empty: 2 % of a pair |
| both eyes frozen on one moment | unplayable; replaced by b037 |
| native 2x MSAA; Geo-11; the Oblivion fix | nothing for us |
| one draw stream for two eyes (stage 2) | planned, maths proven, NOT built |
| hot pages (#549), a rebase to a newer SDK | read only |

What a pair costs that thread `[measured 12-27, ledger]`: daylight first eye 8,811 draws, 11.5-13.5 ms; second eye 4.4 ms. Of the
daylight draws 4,961 are the mirror picture. That is 1.3 to 1.7 microseconds a draw. Each object is drawn about six times per view.

## 2. Where the time goes, per draw

**Measured, by program part only** `[measured 12-26 / 12-27e]`: own code 40-46 %, memory copies 15-16 %, NVIDIA driver 13-17 %, Windows 12 %; the
rest (about a sixth) was not listed, probably Direct3D's own library `[hypothesis]`. **The split by function inside the drawing library was never measured**, so the table below says what is repeated, not what it costs.

| step (`D3D12CommandProcessor::IssueDraw` calls it) | repeated although nothing changed `[inferred-static 2026-12-28]` |
| --- | --- |
| state read: `ExecutePacketType0` -> `WriteRegister` | one virtual call per register, each with a table look-up; no "same value?" test, so a rewrite of the same number marks constants, textures and vertex buffers dirty |
| index handling: `PrimitiveProcessor::Process` | the whole decision tree every draw; a lock for converted index lists |
| memory: `SharedMemory::RequestRanges` (index buffer, each vertex buffer) | **a heap allocation, a sort and the emulator-wide lock per request, even when every page is already there** |
| targets: `RenderTargetCache::Update` | sorts the targets, looks each up, checks ownership; no early way out for "same as last draw" |
| shaders and pipeline: `ConfigurePipeline` | builds the full description every draw, then compares it with the last one (cheap when equal, a hash and a map look-up when not) |
| textures: `RequestTextures` | walks the used textures every draw; one outdated texture makes it re-check ALL bindings |
| constants: `UpdateSystemConstantValues` | about 60 values worked out and compared every draw; uploaded only if different |
| bindings: `UpdateBindings` | sampler settings read for every sampler every draw; one fetch constant written = all 768 bytes uploaded again |
| recording: `DeferredCommandList::WriteCommand` | grows a vector per command and zero-fills what is then overwritten |
| submission: `EndSubmission` | **the whole recorded list is played into Direct3D on this same thread**, then closed, sent, signalled |

Already skipped when unchanged: pipeline set, root signature, viewport, scissor, blend, stencil, constant buffers.

**Uploads.** ~2,650 pages, 340 requests a submission `[measured 12-26]`; pages are 4 KB (`page_size_log2_` = Windows' page), so 10.4 MB each time.
- After each upload the page is write-protected; the game's next write is caught, and then **up to 64 pages around it (256 KB) are thrown
  away, not one** (`MemoryInvalidationCallback`, `exact_range` false) `[inferred-static 2026-12-28]`. How many of the 2,650 are such bystanders is not known.
- My own small test program on this PC, busy at the time `[measured 2026-12-28, n=2]`: protecting a page 0.3 us; a caught write 1.8-2.0 us;
  copying 2,650 pages 0.95-1.8 ms; COMPARING them with a kept copy 2.1-2.2 ms; one memory request of today's shape 46-48 ns, without the list and the lock 1.2 ns.

**Single long frames** (Tefa's 57.8 ms): `PipelineCache::EndSubmission` makes the thread wait until every new pipeline is finished, and pipelines without a
pixel shader (depth, shadow) are always made on the thread itself `[inferred-static 2026-12-28]`. That this was that frame is `[hypothesis]`.

## 3. The build, checked for real `[measured 2026-12-28, build.ninja and CMakeCache.txt]`

- Good: `-O3 -DNDEBUG`, clang 23, asserts out. Tracy and the counters read ON in the cache but are added only outside Release: not in our build. Log level default `info`.
- Missing: link-time optimisation, profile-guided optimisation, anything above `x86-64-v2` (no AVX2, BMI2). The drawing library is compiled with `-ffp-model=strict`.
- `rexgpu-xenos.dll` is linked without a map, so nobody can see inside it. `dk_threads.py --map` also only looks inside the exe: it needs the DLL's name and base (0x180000000).

## 4. New ideas, ranked by gain per hour

Hours are for you, counted as build-and-run rounds of about half an hour (b114 and b115: two starts in 50 minutes, 12-27e). Gains are pairs a second in the mansion.

| # | idea | gain, and what it rests on | hours | risk to the picture | needs the game |
| --- | --- | --- | --- | --- | --- |
| 1 | the drawing thread first: high priority, fast cores | quiet PC 0-10 % (guess); busy PC up to 40 % (65/72 against 43/48 measured) | 0.5 | none | yes, no build |
| 2 | the game's own distance, light and pre-pass settings | +15-40 % (another port: 9,681 -> 6,873 draws `[reported]`) | 0.5-1 | pre-pass: none expected; distance and lights: visible, Tefa judges | yes, no build |
| 3 | memory requests without list and lock | +5-10 % (48 against 1.2 ns measured, times 2-3 requests a draw, which is a guess) | 1 | none | yes |
| 4 | throw away only the page that was written | +3-8 % (half of the 15-16 % copies, a guess) | 0.5-1 | none | yes |
| 5 | LTO, AVX2, then PGO; normal float maths where safe | +2-7 % (5-15 % of the own-code share, a guess) | 1-2 | none; float maths: compare pictures | speed yes, build no |
| 6 | a second thread plays the list into Direct3D | +25-40 % (driver 13-17 % measured + part of Windows and of the unlisted sixth) | 3-4 | none by design | yes |
| 7 | the waiting main thread sleeps instead of spinning | 0-10 % (54 % of a core spun, measured; what that costs the drawing thread is a guess) | 1 | none; watch for uneven frames | yes |
| 8 | "nothing changed" short cut per draw | +5-15 % (guess; idea 13 decides) | 2-3 | low; wrong mask = wrong state, easy to see | yes |
| 9 | the first eye's finished list played again for the second eye | +20 % alone, +60 % or more with 6, until the card or the game thread is full (second eye 4.4 ms measured) | 10-20 | real: lighting that uses the eye's place, screen effects, things at the edge | yes |
| 10 | the mirror picture cheaper: every second pair, or fewer objects in it | +5-12 % measured; fewer objects +15 % (guess) | 0.25 / 1-2 | ripples hide much; Tefa judges | yes |
| 11 | game memory shared with the card, no copies | up to +15 % (the copies, measured) | 4-8 | real: the card may read while the game writes | yes |
| 12 | no waiting for new pipelines | average 0; removes single long frames (guess) | 1-2 | an object may appear a frame late | yes |
| 13 | a profile by function inside the drawing library | none itself; puts 3, 5 and 8 in order | 0.5-1 | none | yes |
| 14 | 36 drawn, 72 shown (OFXR-Bridge) | steady 72 SHOWN as soon as every pair stays under 27.8 ms (Silent Hill 2: 35 drawn, 71-72 shown `[measured]`) | 0.5 + a wear | smear on hands likely worse than in SH2; about 60 ms delay | yes, no build |

**The ceiling.** When the drawing thread gets lighter, the card (86-92 % at 2x3 in the mansion, b108) and the game thread (93 %, a third of it in the
game's own lock) are next `[measured]`. So ideas do not simply add up, and 2x2 may be wanted again beside them.

### The smallest test for each

1. **Priority.** `XHostThread` makes the drawing thread with normal priority; nothing in the SDK or our code sets a priority or a core `[inferred-static]`. The
   processor (i5-14600K) has 6 fast and 8 slow cores. Test, game standing still: `(Get-Process darknessrecomp).PriorityClass = 'High'`, then back, four rounds.
   Then from the thread handle `dk_threads.py` already opens: `SetThreadPriority` highest, and `SetThreadSelectedCpuSets` to the fast cores (read which from
   `GetSystemCpuSetInformation`, do not assume the numbers). Proof: more pairs with other work running. No change even when busy kills it.
2. **The game's settings.** `sub_8237A1D0` still registers 23 lines, each sending message 598 with a number, and `sub_822ED1D0` still receives and stores them `[inferred-static 2026-12-28]`:
   `sv_wlod_range_model_bspprez`, `_trimeshprez` (the depth pre-pass only inside this distance), `_bsp`, `_trimesh`, `_bspdecal`, `_trimeshdecal`,
   `sv_wlod_range_onclientrender` (+ `_char`, `_enginepath`, `_object`, `_pickup`), `sv_wlod_maxlights_bsp0/1`, `_trimesh0/1`, `sv_wlod_maxshadows_...`, and four light fade distances.
   For ranges 0 means "no rule" (one of the unnamed ones differs); for light and shadow counts 255 does.
   - **Try the pre-pass first**, because it should not change the look: `DK_DEVMENU=1`, `DK_DEVMENU_GAME_CMD=sv_wlod_range_model_trimeshprez(1); sv_wlod_range_model_bspprez(1)`,
     then X in the pause menu. In the alley the pre-pass was 979 of 2,731 draws `[measured 11-10]`. Read the draws with `dk_passes.py`. It costs the card some overdraw, so watch its load.
   - Then the object distance (1500, then 1000), then `sv_wlod_maxlights_trimesh0(2)`.
   - Unknown: whether the message finds a receiver in this level (it goes to an object by name), and whether the line runs from the pause menu. If draws do not move, hook
     `sub_82498C48` instead: once per frame it squares the five `onclientrender` ranges (view data + 2136 to + 2152) into the render context (+ 88 to + 104) and sets an "on" bit for each (+ 80) that is not the largest float number, which there means "no limit". That is the place the other port changed.
   - Also there by name only `[hypothesis]`: `xr_maxrecursion`, `xr_maxportals`, `xr_portaltexturesize` for side views.
3. **Requests.** Upstream did exactly this: `e3ad982a` (one range without a vector) and #757 (no lock when all pages are valid; 195 -> 4.4 ns under write faults on
   their machine `[reported]`). Port both by hand to our v0.10.0. Beside them #763 and `33b6c1c2` (registers written in runs) and #762 (only used textures re-checked).
4. **Exact pages.** One switch round the `if (!exact_range)` block in `shared_memory.cpp` (upstream #761, `exact_write_invalidation`). Read pages a submission with
   `DK_UPLOAD_STATS`: far fewer than 2,650 = it works. The price is more caught writes (2 us each) on the game's thread: if pairs drop, it is dead.
5. **Build.** A separate tree, drawing library only: `-march=x86-64-v3` and `-flto=thin` first; PGO after (a training run in the mansion). Keep strict floats at first, then compare stills with `dk_picdiff.py`.
6. **Second thread.** `command_list_` is touched only in `EndSubmission`; everything else writes to our own buffer `[inferred-static]`. Hand the full buffer to one worker that does
   Reset, Execute, Close, ExecuteCommandLists, Signal in order, and record the next into a second buffer. To watch: the swap and the headset hand-over must wait for the
   worker; allocators and the fence number belong to the worker; `GetD3D12PipelineByHandle` must be ready by then. **Kill test before building it:** time the
   `Execute` to `Signal` block with the clock, one number per pair. Under 2.5 ms a pair in daylight = not worth it.
7. **Sleep.** In the hooks on `sub_8285DEB8` / `sub_8285D568`: after a short spin, wait on the read position (`WaitOnAddress` with a short limit). Judge the slowest 1 %, not only the average: another port got long gaps from a plain wait `[reported]`.
8. **Short cut.** One dirty mask per group (targets, pipeline, system constants), set by register writes that really change a value; if clean, keep the last result. First count how often each group is unchanged: under half = skip it.
9. **Replay.** Today the second eye is a whole second frame after the first. Instead keep the first eye's recorded list and play it again with only the eye matrix
   (`dk_eye_clip.h`) different, one after the other into the SAME pictures. Because copies and side pictures are then simply redone in order, the plan's stage 3 (every picture twice) falls away
   `[inferred-static]`. The game and the main thread also lose their second packet. This is 12-27c's "one packet played twice", one step later, after the expensive translation.
   To solve: resource states and picture ownership must be the same at the end as at the start; the uploads are not replayed; one cull wide enough for both eyes; the
   HUD, hands and overlay hooks that count two draw steps. **Kill test:** replay the list with the SAME eye and compare both pictures: they must be equal.
10. **Mirror.** `mono.every 2` is built: install it for a look. Fewer objects needs the place where a side view picks its objects (`sub_825E5BC8` builds the view); not read yet.
11. **Shared memory.** Upstream #792, `zero_copy_shared_memory`, both drivers, off by default. Only after 3, 4 and 6. Kill test: torn or flickering geometry in five minutes of walking.
12. **Pipelines.** First log every wait in `PipelineCache::EndSubmission` over 2 ms. No such line at a long frame = the cause is elsewhere. Cure: upstream #788.
13. **Profile.** Link the DLL with `/MAP`, let `dk_threads.py` take a module name, 2,000 samples in daylight.
14. **Frame generation.** It is an OpenXR layer started from the tray; nothing of ours changes, and it ran on the pretend headset with SH2. Its best mode uses a game's DLSS motion data, which we do not have, so it falls back to
    the picture alone `[reported, the maker's page]`. Virtual Desktop's own smoothing must be off. Tefa's choice only; offered as the safety net while the rest is built.

### Not worth it
- **Hot pages (#549) for the copies:** comparing is slower than copying on this PC (2.1 against 0.95-1.8 ms). It would only save caught writes.
- **A full rebase now** (v0.16.1 is out): breaking changes against our 20-odd patches; take single commits instead.
- **Leaving out small objects in the drawing layer:** it does not know an object's size without reading its vertices. The game's own distances (idea 2) do it properly.

## 5. The order I would take

Quiet PC, a fresh base figure, then 1 and 2 in the same start (no build). Then 13 with the timer of 6 in one build. Then 3 and 4, then 6. If daylight still misses 72: 9, which replaces stages 2 and 3 of the plan.

## 6. Not established

Which functions cost most; how many uploaded pages really changed; memory requests per draw; submissions per pair; whether the `sv_wlod` lines reach the level;
the card's load since b113; whether any of the upstream commits fits our older source without more around it.

Sources: rexglue-sdk pull requests #549, #757, #761 to #763, #788, #792, commits `e3ad982a`, `33b6c1c2`, releases v0.15.0 to v0.16.1; the OFXR-Bridge page (tig3rmast3r);
topic `2026-11-11-portingpete-v019-fewer-draws-from-the-engine.md`. Our `sdk-patches/`, ledger and notes as named. All read online, nothing downloaded.
