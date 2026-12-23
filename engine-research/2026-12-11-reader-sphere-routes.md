# 2026-12-11 reader: the zone and holster spheres, two routes compared (PORTING.md "Next steps" 2)

From: the /lm session's background reader (read only, nothing built, nothing run).
Read at: hand-freeze-vr 8cb4bd4, window-view-vr 5f9175a, the-darkness-vr 254841f, enhanced-vr-presence de66172,
visceral-re8-vr 245b690.

## The short of it

- **Hand Freeze's layer can't draw anything** `[read]`. It hooks only spaces, actions and input
  (`layer/hand_freeze_layer.cpp` 727-746): no `xrCreateSession`, no `xrEndFrame`, no swapchains, no graphics device.
  Its shared block `Local\FlatToVR_HandFreeze_v4` is a fixed 208-byte layout that two other programs read by offset
  (the EVP app's Freeze tab, Village's `sleephands.cpp`), so it must not grow.
  - What could be reused from it: the layer's frame (loader negotiation, the hook table, a LOCAL and a VIEW space
    per session, the shared-memory pattern, sorting the game's controller spaces into hands). The drawing would
    still have to be written.
- **Window View's layer already draws everything route A needs** `[read]`
  (`window-view-vr/layer/window_view_layer.cpp`, 726 lines, + `lasers.inl`, `keys.inl`, `controllers.inl`):
  - it takes the session's D3D11 or D3D12 device at `xrCreateSession` (about 560-606);
  - it makes swapchains of its own (`ensure_swapchain` 234);
  - it draws small pictures once, e.g. the round laser dot `ensure_dot` in `lasers.inl` and the arrow `ensure_cursor` 424;
  - every headset frame it adds quad layers after the game's own (`wv_xrEndFrame` 619-633) in LOCAL (room) or VIEW
    space;
  - it has its own controller pose actions (`controllers.inl` 174/180) placed at the headset's rate.
  - A ring at a room point is the laser dot with a hole in it.
  - Limits: no Vulkan or OpenGL (606, README 255); never run in The Darkness yet (modding-notes 2026-11-30 "Window
    View with The Darkness: not tried").
- **The port's patch 19 works** `[verified-live 2026-12-01, simulator, n=1: the wheel showed in the room]`. It is
  ONE picture and ONE quad layer: `xr_overlay.cpp` keeps a single `Overlay`, and `apply.py` makes `layers[2]` in
  `xr_output.cpp` `SubmitPair`.
- **Both routes are always on top and have no depth** `[read]`. The port sends only its projection layer (no depth
  attached) and quads after it, and Window View adds its quads after the game's layers.
  - A quad layer can't be hidden by the world on these runtimes `[inferred: quad layers carry no depth; per-layer
    depth testing (XR_FB_composition_layer_depth_test) is a Quest-native extension, not expected through Virtual
    Desktop / SteamVR on PC, not checked]`.
  - Real hiding behind the gun means drawing inside the game's own renderer, as Village does (below).
- **Village doesn't need either route.** Its mod draws its own spheres inside the game, so the world can hide them
  (`rebuild2/native/src/leftgrip.cpp` 62-160, `spheres.txt`, the open row's sphere). Its state file's zone `w` is in
  the GAME world, not the room `[read: Link.cs ZoneSeen "its middle in the world"]`. So the spheres job is The
  Darkness's, and later any game without spheres of its own.

## What the player sees (both routes alike)

- A flat disc at each zone's middle (and each holster spot), turned to face the eyes, its diameter = the zone's
  reach. A sphere's outline is a circle from every side, so a ring with a soft rim reads as the ball's outline.
  - Seen at the right distance in both eyes, but never hidden: it shows through the gun, the hand and walls.
  - For tuning that's arguably useful (the zone inside the gun stays visible). In play it would look stuck on.
- The open row: bright. The others: dim or hidden (the app's `zones_open.json` choice).

## Route A: rings in Window View's layer, fed by the EVP app (serves every D3D11/D3D12 OpenXR game)

1. **window-view-vr `shared.h`**: a NEW block, e.g. `Local\FlatToVR_WindowView_rings_v1`, written by the EVP app.
   - It holds a heartbeat and up to ~12 rings, each with: where (room metres, or an offset in the right grip
     pose's frame), radius, colour index and lit flag.
   - About 30 lines. Its own block, so Window View's v2 / keys / turns layouts stay as they are.
2. **window-view-vr `layer/rings.inl`** (new, about 150-200 lines, beside `lasers.inl`):
   - `ensure_ring(kind)` = `ensure_dot` with an inner hole, one small swapchain per colour, drawn once.
   - `add_rings(...)` builds one `XrCompositionLayerQuad` per ring in LOCAL space, facing the head located at the
     frame's display time, size = 2r.
   - Called from `build_quads` (+3 lines). `quads.reserve` grows by the ring count.
   - It must not depend on a Window View window being open: `build_quads` / `wv_xrEndFrame` add quads whenever the
     rings block is fresh.
   - A ring on the GUN is best placed from a right-hand GRIP pose action of the layer's own (`controllers.inl`
     already makes aim poses: add a grip pose, +20 lines). The ring then follows the hand at headset rate.
3. **EVP app**:
   - a `Rings.cs` writer (MemoryMappedFile, about 120 lines);
   - `Link.Read` (195-239) parses the port's `"spots"` (it doesn't today; about 15 lines);
   - `Refresh2` / the Zones and Holsters tabs fill it from `state.Zones` (`W`, `R`) and the spots, lighting the
     open row;
   - stale = no rings (the same 2 s rule).
4. **The port** (optional, about 15 lines in `vr_evp_link.cpp` `WriteState` 162-218): either write the state every
   poll (50 ms, `kStateEvery` 46) while the app has a row open, or add each zone's offset in the right grip frame
   (`"g"`, already worked out inside `ZoneRoom` 148-160).
   - Today the state file comes 4 times a second, so a ring fed only by `w` would trail a moving hand in steps.
5. **Size**: about 350-400 lines across the three repos, one to one and a half sessions. No SDK rebuild.
6. **Risks**:
   - (a) Window View has never loaded in the port. It needs the port's `xrCreateSession` to carry a D3D12 binding
     with a queue (the port's XR output is D3D12: `sdk-patches/19.../xr_overlay.h` includes it), and its action set
     to attach beside the port's (Hand Freeze's layer is known to load into the port, PORTING step 3, so implicit
     layers do load).
   - (b) Window View's uploads go on the game's own D3D12 queue from the port's GPU thread (fine for D3D12, not yet
     run here).
   - (c) A ring on the live controller leads the drawn gun by the game's lag (millimetres when still; visible only
     when swinging).
   - (d) The fly camera: rings sit in the real room, while the port's picture moves by `fly.scale` (39.37 world units
     a metre, `vr_xr_head.cpp` 169). They agree only while `fly.scale` = `ik.scale`; a changed `fly.scale` would make
     rings and gun part while flying.
   - (e) Vulkan / OpenGL games: nothing (same as Window View today).

## Route B: the port's patch 19 made into many quads (serves The Darkness only)

1. **SDK patch 20** (`dev-archive/sdk-patches/20-.../`, on `xr_overlay.cpp/.h` + an `apply.py` edit of
   `xr_output.cpp` `SubmitPair`):
   - a ring picture uploaded once into its own swapchain, one per colour (quads can share one swapchain image);
   - a new export, e.g. `rex_xr_rings(n, poses7[], sizes[], colours[])`;
   - `OverlayFrame` returns a list, `layers[2]` -> `layers[2 + kMaxRings]` (rings before the wheel, so the wheel
     stays on top).
   - About 150-200 lines, then an SDK rebuild and the patch chain re-applied (patches 04-19 before it).
2. **The port**: a new `vr_zone_rings.cpp` (about 150 lines).
   - Each pair works out the ring places from the SAME sample the gun was drawn from: `ZoneRoom` (`vr_evp_link.cpp`
     148-160) and `dkhol::SpotsRoom` (used at 210) already give room points; the facing comes from the sample's head.
   - It reads `zones_open.json` (the port doesn't read it today: no hit in `src/`).
   - Plus a ring picture drawn like `vr_wheel_draw.cpp` (about 40 lines).
   - The app: nothing new (it already writes `zones_open.json`).
3. **Size**: about 350 lines, one to one and a half sessions, plus the SDK rebuild.
4. **What it does better**: the rings come from the drawn gun's own sample, so ring and gun never swim apart, and
   nothing outside the port is involved. Patch 19's quad is already seen working in the port.
5. **Risks**:
   - (a) The SDK chain grows again; every later SDK update re-applies 20 patches.
   - (b) Helps no other game; the next port repeats the work.
   - (c) The same fly-scale caveat as A.
   - (d) A body turn is NOT a problem `[inferred-static]`: the samples are in OpenXR local space (`vr_xr_head.h`
     25-27) and the zones ride the controller in the room. PORTING.md's "take the body turn out" caution only
     applies if a place were given in the turned body's frame, which `ZoneRoom` / `SpotsRoom` don't do.

## Recommendation

**Route A, inside Window View's layer (not Hand Freeze's), behind one cheap gate first.**
- The gate: one simulator run with Window View showing any window in The Darkness.
  - If it shows, A's remaining risk is small. It reuses the exact dot and headset-rate placement code already worn
    in Village, needs no SDK rebuild, and every later D3D11/D3D12 game gets spheres for free (PORTING.md's universal
    list: "anything done in an OpenXR layer is free for every game").
  - If Window View won't load or draw in the port, take route B. Its base (patch 19) is already proven there.
- Either way: rings, always on top, no depth; real hiding is a separate, bigger job (drawing in the game's renderer).
- MODEL: OPUS for both (wiring proven pieces). The gate run is a FLAT (simulator) step.

## Measured vs inferred

- Read from source: Hand Freeze's hooks and block; Window View's swapchains, quads, D3D11/D3D12 only, own action
  set; patch 19's single quad and its layer array; the port's samples being in OpenXR local space; `ZoneRoom` /
  `SpotsRoom`; the port not reading `zones_open.json`; Village drawing its own spheres; patch 19's wheel seen on the
  simulator (board row DRK-021, `[verified-live 2026-12-01, n=1]`).
- Inferred, not run: Window View loading and drawing in the port; the runtimes giving no depth test for quads; the
  4 Hz trailing; the fly-scale disagreement; the line counts.
