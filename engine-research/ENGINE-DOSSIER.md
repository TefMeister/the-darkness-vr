# Engine dossier — The Darkness (2007)

What is actually known, and how well. Confidence tags follow the house vocabulary:
`[verified-live]`, `[measured]`, `[verified-numerically]`, `[compile-verified]`,
`[inferred-static]`, `[reported]`, `[hypothesis]`, `[disproved]`.

## 1. The game

Starbreeze Studios, published by 2K Games, 2007. Xbox 360 and PlayStation 3. **No PC release ever.**
Starbreeze's own in-house engine, the lineage that ran *The Chronicles of Riddick: Escape from
Butcher Bay* `[reported]` — not yet confirmed against the files, and the file formats below are
consistent with it but are not proof.

- Disc: **Xbox 360 XGD2**, serial `TT-2030`, xemid `TT203001W0X11`, ringcode `0F213645`, NTSC
  (`TT` = Take-Two/2K) `[verified-live 2026-09-16, n=1]`.
- Dumped with redumper b751 on a Kreon-flashed TSSTcorp SH-D162D: **7,835,492,352 bytes,
  `SCSI: 0, EDC: 0`** — a flawless read `[verified-live 2026-09-16, n=1]`.
  md5 `309885767570e6c2afa2c89d43b04dd5`, sha1 `ab0cb9a12466c31fed079f83e3c65c81c5e3b222`.
- Extracted with xdvdfs v0.8.3: **498 files, 6.8 GB** `[verified-live 2026-09-16, n=1]`.
- **Local copies (dev PC, not in this repo):** image at `E:\the-darkness\disc\`, extracted files at
  `E:\the-darkness\game-files\`. The disc itself need never go back in the drive.

## 2. File layout — what the disc actually contains

```
default.xex            11.1 MB   the game program
Content/                         main data
  User.cfg                 46 B  plain-text settings
  Registry/                      *.xcr / *.xrg config and table files
  Textures/  Anim/  Gui/  Videos/  Waves_Xenon/  Xdf/  Feedback/
Content_Eng|Fre|Ger|Ita|Spa/     per-language packs
ExtraContent/                    incl. Offline01/Textures/Extra.000.xtc (308 MB)
System/  Gl/ Sound/ Xenon/
$SystemUpdate/
```

Largest files: `Waves_Xenon/Streamed_Music.xwc` 785 MB, `Textures/AllTextures.000.xtc.xt0` 604 MB,
`Streamed_Vo.xwc` 404 MB, `Anim/All.xac` 194 MB `[measured 2026-09-16]`.

## 3. VR leads — two checked and closed, one better one found

### `User.cfg` keys cannot be listed from the binary — `[disproved 2026-09-16]`

The retail `User.cfg` is three lines (`SENSITIVITYX=0.16`, `SENSITIVITYY=0.06`, `SYNC=0`), so the
engine does read plain `KEY=VALUE` text. The hope was that the executable held a findable list of every
key it accepts. **It does not.** With the image properly unpacked, `SENSITIVITYX` appears **nowhere** in
the executable — not ASCII, not UTF-16, not any capitalisation — and the only copy on the disc is
`User.cfg` itself `[measured]`. The search method is sound (it does find `User.cfg`, `QUICKMAP`,
`Videos/` and the WMV class names), so this is a real absence, not a broken search.

**Why:** the engine loads `.cfg` files into a generic settings store and looks keys up by name at run
time. Field-of-view or camera settings, if they exist, have to be found by following the code that
*reads* that store — not by string search.

### `Registry/SvDebug.xcr` is not a debug switch — `[disproved 2026-09-16]`

A `MOS DATAFILE2.0` container holding one tiny settings file, stored twice (once per byte order). Its
entire content is `GAMEMENU=GameMenu` and `GAMECLASS=GameDebug` `[measured]` — a **game-mode template**,
not a free camera, skip or debug-start flag. It does confirm a `GameDebug` game class exists in the
engine, which may be worth tracing later.

### ⭐ The lead found instead: built-in quick-start switches

The front-end start routine `sub_82367AA0` reads the engine's **ENV** settings `[inferred-static, from
disassembly]`:

- **`QUICKMAP`** set → `campaignmap('<map>')` immediately. **`QUICKMAP=NY1_Tunnel` should drop straight
  into the first 3D level with no menus.**
- else **`QUICKMENU`** set → `cg_rootmenu('<menu>')`. `QUICKMENU=main` should skip only the logos.
- else → `cg_rootmenu('intro')`, the normal chain.

ENV comes from (`sub_827784F0`) `[inferred-static]`: **`EnvironmentXbox.cfg`** beside the executable,
falling back to **`Environment.cfg`**; **`-env <file>`** overrides the name; a `COMMANDLINE` setting in it
is appended to the command line, whose parser accepts **`-MAP <name>`**, **`-DEMO`** and **`-EXEC`**.
**Neither file ships on the disc** `[measured]`.

⚠️ **Untested.** File format is `[hypothesis]` — probably `KEY=VALUE`, since the executable keeps
`.xrg`, `.cfg` and `User.cfg` together (suggesting one loader dispatching on extension); if that does
nothing, try the `.xrg` style `*QUICKMAP "NY1_Tunnel"`. Whether ReXGlue counts `game-files/` as "the
executable's folder" is also untested. **For VR work this is worth more than any single fix** — every
test run can land directly in 3D instead of sitting through the logos.

### Where the intro comes from `[measured 2026-09-16]`

`Content/Gui/CubeWnd.xcr` chains **`logo_topcow → logo_union → logo_2k → logo_sbz → main`**. Every video
on the disc — **none is Bink**:

- **Logos (WMV):** `logo_topcow` 6.3 MB, `logo_union` 4.0 MB, `logo_2k` 4.8 MB, `sbz` 10.6 MB.
- **Other WMV:** `DarknessAttractionVideo` 27.2 MB (the trailer), `Consite_FinalRender-1s` 8.0 MB,
  `Endcredits_Logo` 8.2 MB; ExtraContent adds two unlockable WMVs.
- **Theora `.ogg`:** 7 in `IngameMisc` (in-world TV screens) and **53 files, 710 MB, in `DarknessTV`** —
  the in-game television channels (Popeye, Flash Gordon, music videos, old films).
- No `Content_<lang>` folder contains a `Videos` folder.

### ⭐⭐ A developer menu AND a free camera are in the retail data — present, not yet reachable (2026-09-18)

> **✅ OPENED 2026-10-24** with one hook on `cheat()` (`vr_devmenu_unlock.cpp`, `DK_DEVMENU=1`): X on the main menu shows DevMenu. See §6c.

A `/gr` lead (Riddick: Assault on Dark Athena enables a debug menu by editing `CubeWnd.xrg`,
`[reported]`) checked out against this game's own files, with a passing positive control.

**In the compiled `Content/Gui/CubeWnd.xcr`** (`MOS DATAFILE2.0`, one `XCR_LE` + one `XCR_BE` copy,
ASCII payload) `[measured 2026-09-18]`:

```
Z15FreezeCam On        cl_toggledebugcamera();pause(1)
Z20Toggle DebugCamera2 cl_toggledebugcamera2()
Z20Noclip              cmd_forced(noclip); cg_clearmenus()
Z20God-mode            cmd_forced(godmode); cg_clearmenus()
```

Menus present: `DevMenu`, `ZoneMenu`, `GAMEMENU2`, `INGAME_DEBUG`, `INGAME_DEBUG2`, `AIDEBUG`,
`INGAME_DEBUG_DARKLINGS`, `options_video_dev(2)`, `DemoMenu`, and `Milestone*` pages with direct
`campaignmap("NY1_Chinatown")`-style level jumps.

**In the executable**, one contiguous bindable-input-action table between `primary`/`jump`/`crouch`
and `button0..5` `[measured 2026-09-18]`: `toggledebugcamera` (0x82080434), `toggledebugcamera2`,
`dbgcam_moveforward`, `dbgcam_movebackward`, `dbgcam_moveleft`, `dbgcam_moveright`,
`dbgcam_lookvelocity_x`, `dbgcam_lookvelocity_y`, `noclip`, `noclip2`, `godmode`, `cyclecamera`
(0x8208078C) — plus `Noclip %s`, `Unable to switch to noclip.`, `NOCLIPPING`. **The free camera has
its own four movement actions and two look axes: a real one, not a stub.**

⚠️ **The Riddick *console* half is NOT confirmed here** — no `console` string, no Ctrl+Alt+~ binding.
Only the *menu* half.

**🚧 THE GATE: `cheat()` IS NOT LOCKED — IT IS EMPTY. NO CONFIG LINE CAN EVER OPEN IT.**
`[verified-numerically 2026-09-18]`

Both doorways are wrapped in it — `GUI_BUTTON2,,cheat("cg_submenu('DevMenu')")` on MainMenu and
`cheat("cg_rootmenu('GAMEMENU2')")` on the in-game pause menu. The chain is: name 0x82071894 →
handler **0x8236F300** (exactly one xref in the whole executable, so it is `cheat`-only) → a vtable
stub reading **+260** → front-end vtable 0x82071A10 (installed by constructor `sub_82367510`); the
derived front end installs 0x82075E20. **Both** have slot +260 = **`sub_8276AA20`**, which in full is
`mr r3,r4; b sub_821F8AD0` — and `sub_821F8AD0` is a **destructor**. `cheat()` takes the string,
destroys it and returns. It tests nothing.

The comparison is what settles it — every other GUI command's slot lands on a real front-end
implementation, `cheat` alone lands on a shared destructor in a different module:

| command | slot | implementation |
| --- | --- | --- |
| `cg_grabscreen` | +256 | `sub_8236D338` |
| **`cheat`** | **+260** | **`sub_8276AA20`** ← the only outsider |
| `cachecommand` | +264 | `sub_8236D420` |
| `cg_backout` | +272 | `sub_8236D4F0` |
| `cg_showdevtext` | +300 | `sub_8236D720` |

**The retail build shipped the base class's default for that one virtual.** So there is no condition
to satisfy: reaching the dev menu needs **code**, not configuration.

❌ **`SHOW_DEVELOPMENT` is a dead flag.** A complete `.text` scan of every byte access at +1027 shows
it is **written in three places and read nowhere** `[measured 2026-09-18]`; `cg_showdevtext` sets the
same dead flag. `SHOW_CONFIDENTIAL` (+1026) is read exactly once, at 0x823A757C in `sub_823A73D0`,
where it makes a GUI element named "Confidential Text" — **a cosmetic watermark**. Confirmed live:
with both set, `X` twice and `Space` on the main menu changed nothing
`[verified-live 2026-09-18, n=1]`.

✅ **The gate is only those two doorways, though.** Everything *inside* is unwrapped: DevMenu's
`Zones`, `Load Scriptlayer`, `Soakmode`, `Unlock all` and the `Milestone*` level jumps; GAMEMENU2's
`Noclip`, `God-mode`, `FreezeCam On`, `cg_rootmenu('INGAME_DEBUG')`.

**⭐ The way in, and it is surgical: hook `sub_8236F300`** — one xref, `cheat`-only — with the same
weak-symbol `REX_HOOK_RAW` route used for the stereo probe, forwarding to whichever front-end virtual
executes a command string immediately. Reading `sub_8236D420` (+264) and `sub_8236D570` (+276) is the
small static step that names it. ⚠️ **Do NOT hook `sub_8276AA20`** — it is shared, fills two vtable
slots and has four code references.

⚠️ **Until that hook exists, record the free camera as *present in the data and not reachable*,**
never as available.

Source: `external-research/topics/2026-09-17-starbreeze-dark-athena-xrg-debug-menu-and-rexglue-landscape.md`;
live results in `modding-notes/2026-09-18-quick-start-switches-guest-asserts-and-the-dev-menu.md`.

### ⭐ The quick-start switches: right file, wrong folder — and then a guest assert (2026-09-18)

Three corrections to the `QUICKMAP` / `QUICKMENU` entry above, all live.

1. **`EnvironmentXbox.cfg` goes in the GAME's disc root** (`E:\the-darkness\game-files\`, the
   `Assets\` junction, guest `D:\`) — **not** beside the host exe, where it is ignored entirely
   `[verified-live 2026-09-18, n=1 null host-side, n=1 control guest-side]`. The `.cfg` is plain
   `KEY=VALUE`, one per line; the `.xrg` `*KEY "value"` style was never needed.
2. **Both switches hit one of the game's own debug assertions** — guest 0x820DFC60 → `sub_828A7518`
   → the kernel import `DbgBreakPoint`, on a null field the normal front-end route fills in. That
   killed the host process with `0x80000003` and **no log line at all**, so it looks nothing like
   the known missing-function crash `[verified-live 2026-09-18, n=3]`. Fixed in the shared SDK:
   a guest `DbgBreakPoint` now logs and continues (`sdk-patches/06-…`), because that is what retail
   hardware does with no debugger attached.
3. **Past the assert it stops on a missing font**, not on the level:
   `d:\content\fonts\text.xfc` → `XamShowDirtyDiscErrorUI` `[verified-live 2026-09-18, n=2 —
   `QUICKMAP=NY1_Tunnel` and `QUICKMENU=DevMenu` fail identically]`. `NY1_Tunnel` is a real map, so
   the name is fine. **Every ENV quick-start route fails this way**, which rules out anything
   level-specific.

### ✅ The fonts are inside the `.XDF` archives, and the disc dump is byte-perfect (2026-09-18)

Answered by parsing the XDVDFS directory of the image directly (game partition 0x0FD90000, root
sector 14077) and diffing it against the extraction `[verified-numerically 2026-09-18]`:

| | disc | extracted |
| --- | --- | --- |
| files | **498** | 498 (+2 of ours) |
| bytes | **7,237,617,483** | 7,237,617,542 (+59 = our two `.cfg` files) |
| on disc but missing | **0** | |
| size mismatches | **0** | |

The 7.8 GB image against 6.8 GB of files is the XGD2 video partition (~266 MB) plus filesystem
padding. **Nothing is missing. There is no `Fonts/`, `Models/`, `Worlds/` or `Surfaces/` folder on
the disc at all.**

**The `.XDF` format, validated on 6 archives** `[measured 2026-09-18]`: `u32 0x101` version, `u32`
name-blob length, NUL-separated lower-case source names, `u32` source count, 24-byte source records
(name offset, first/last resource index, **file size**, FILETIME), `u32` resource count, 20-byte
resource records (id, owning source, size, offset-within-source, arena offset), then the packed
payload. The size field is trustworthy: **of every referenced file that does exist on disc, 278 of
278 matched their declared size exactly** `[verified-numerically, n=278]`.

Across all XDFs, 1,512 distinct names are referenced, and the classes with **zero** presence on disc
are whole file types folded into the payloads at build time with their original path kept only as
provenance: `.xmd` models (9,162 refs), `.xsa` (3,100), `.xah` (439), `.xw` worlds (276), **`.xfc`
fonts (185)**, most `.xtc`. `GUIPrecache.XDF` carries **11,313,452 bytes** of payload behind 33,559
bytes of tables; `Content/Xdf/` totals ~2.9 GB. **`fonts\text.xfc` is resource 308, size 175,043,
offset 82.**

Third line of evidence, from our own logs: across all 49 run logs, **127 guest paths resolved and 12
failed — and not one resolved path is a `.xfc` or `.xmd`.** What does resolve is
`d:\content\xdf\guiprecache.xdf`, and in the failing runs it is never opened at all.

**So the mechanism is** `[hypothesis]`, though it fits every observation: the ENV quick-start skips
the front-end sequence that precaches the GUI; the font is therefore not in the arena; the resource
manager falls back to opening the original source path; that path was never a real file; dirty disc.
Likely the surviving `DbgBreakPoint` and the font failure are **the same event** — a "not precached"
assertion.

❌ **`QUICKMENU` does NOT sidestep it.** Predicted to, because the front end still runs; tried, and
`QUICKMENU=DevMenu` failed at exactly the same font with the same dirty-disc error
`[disproved 2026-09-18, n=1]`.

⭐ **Therefore: prefer routes that keep the normal front end running** — the main menu's
`CHECKPOINTS` selector, or a `campaignmap(...)` issued from inside a menu. **The ENV quick-start
switches are a dead end until the precache question is solved.**

⭐ **Meanwhile the supported route exists and is untried:** the main menu offers
`CONTINUE / NEW GAME / CHECKPOINTS / MULTIPLAYER / OPTIONS / EXTRA CONTENT`
`[verified-live 2026-09-18, n=1]`. **`CHECKPOINTS` is an in-game level select** — no ENV switch, no
patch, nothing to fix first.

## 4. The executable — packing was never the real blocker

⛔→✅ **The earlier "packed executable" blocker is resolved.** `[verified-live 2026-09-16]`

The original control test was right: string-searching the raw `default.xex` found nothing, because it is
packed. But **ReXGlue unpacks it itself** during codegen, and the reader reconstructed the format
independently: **encryption=1, compression=1 (basic)** — AES-128-CBC with the retail key, then plain
`(data, zero)` blocks, no LZX `[verified-numerically]`.

⚠️ **One trap worth keeping:** the unpacked image is laid out **by RVA** (file offset = guest address −
`0x82000000`), **not** by PE raw pointer. Using raw pointers produces a plausible-looking but entirely
wrong disassembly from `.text` onward — the reader built a confident, wrong set of conclusions that way
before catching it.

### Why every run crashed on a missing function — root cause `[verified-numerically 2026-09-16]`

ReXGlue's `VTableScanner` finds virtual-function tables **only** through MSVC RTTI Complete Object
Locators. **The Darkness is a `/GR-` no-RTTI build — there are zero of them in `.rdata`.** So that
entire discovery path contributes nothing on this game, and every function reached only through a
vtable or a stored pointer went unregistered. `.pdata` gives 15,722 entries, all already registered, so
that source is fully mined.

The missed functions are not ordinary functions: **98.39% of real function starts here begin with
`mflr r12` (`0x7D8802A6`), and 0% of the missed ones do** `[verified-numerically, n=15722]`. They are
four-instruction **vtable dispatch stubs** — `lwz r12,0(r3); lwz r11,0x350(r12); mtctr r11; bctr` — so a
prologue-pattern scan is the wrong instrument.

**Fixed in bulk** by `dev-archive/tools/find_missing_functions.py`: absolute pointers in data sections
plus `lis`/`addi` address materialisation in code, filtered to addresses preceded by
`blr`/`bctr`/tail-branch/padding. Of 11,107 raw hits, **97.3% were addresses ReXGlue already knew** —
good precision. **235 candidates; 13 were bodiless import thunks (`0x829C5xxx`–`0x829C6xxx`) and had to
be removed; 226 active.** One address, `0x827686E8`, was **in the list before** a crash independently
hit it — a genuine prediction, not a retrofit.

- **No knob does this already** `[verified-numerically]`: raising `max_discovery_iterations` and the
  other caps does nothing, since those passes already converge. `functionPointerScan()` exists in the SDK
  but its call is commented out as *"causes too many false positives"* — it lacks the use-filter above.
- **Permanent fix:** the `Genesis5500/ArmyOfTwo-Recomp-rexglue` fork adds data-pointer discovery (~80
  lines, one bool cvar) to `phase_discover.cpp`. Porting it would make this self-heal for every title.
- ⚠️ **Expect more.** The generated C++ has **27,790** indirect-call sites, and unrecognised jump tables
  are a separate class needing `[[switch_tables]]`, not `[functions]` `[measured]`.

## 5. The road to VR — we no longer wait on anyone

**Our own recompilation now runs.** `[verified-live 2026-09-16, n=2]` Project at
`E:\the-darkness\src\DarknessRecomp\`, working source mirrored in `dev-archive/port-project/`.

What has actually been seen, hands-off, no input sent, captured from the game's own window:

| time | on screen | what it proves |
| --- | --- | --- |
| ~10 s | the moon over a starfield | video decode + presenter work |
| ~20 s | storm clouds, crows, **Union Entertainment** logo | the intro chain runs |
| ~50 s | black frame; memory **+180 MB**, CPU spike | a large load |
| ~70 s | **THE DARKNESS** title screen | the front end runs |
| ~95 s | **"BUTCHER JOYCE"** name card over a lit close-up | ❌ **the attract trailer** — see below |

It is **not hung**: ~2.65 cores of CPU continuously, memory 403→650 MB, threads rising `[measured]`.

✅ **REAL-TIME 3D GAMEPLAY CONFIRMED** `[verified-live 2026-09-16, n=2]`. Pressing START and A on a
**virtual Xbox 360 pad** (ViGEmBus + `vgamepad`, see `dev-archive/build-scripts/padpress.py`) walks title → menu →
new game. The verbose log then resolves **`NY1_Tunnel_00001010.XDF`** and its `_Load`, `_Common` and `_Precache`
companions, memory climbs **632 → 1,111 MB** through a loading screen, and the window shows **first-person hands
in the back of the car with the tutorial prompt "Use to look around"**, then the full opening car chase: the
driver, the gesturing passenger, the tunnel with passing lights, traffic ahead, dust particles and the opening
cast credits. **The flat bar for VR is met, and the game is first-person.**

✅ **The look stick turns the camera** `[verified-live 2026-09-16, n=1 run; 3 directions, 3 clean controls]`.
`dev-archive/build-scripts/looktest.py` — one process owns launch, virtual pad, window capture and analysis — takes
a burst of frames just before and just after each stick hold, interleaved with no-input controls, and measures the
picture's slide by phase correlation (validated on known shifts of +24/−24/+60/0 px). At full deflection for 0.8 s,
on the **lower half of the frame**:

| trial | lower-half shift | reading |
| --- | --- | --- |
| control | 0 | still |
| **right** | **dx −52** | picture slides left = camera turned right ✓ |
| control | 0 | still |
| **left** | **dx +60** | picture slides right = camera turned left ✓ |
| control | 0 | still |
| **up** | **dy +56** | vertical ✓ — and **by eye** the hands drop well down the frame |

Opposite signs on cue, zero between: the car's own motion cannot do that. The game had focus throughout, so
whether it reads the pad **without** focus is still untested.

⚠️ **Two measurement traps, both hit before getting this right:**
1. **Whole-frame correlation is pinned at zero by fixed HUD overlays.** The "Use to look around" prompt never
   moves, so it anchors the match at no shift even while the scene turns. Measure a region that excludes the HUD.
2. **A small nudge (0.55 deflection for 0.35 s) produced no visible turn at all**, not even by eye. The game very
   likely ramps look speed up over the first moments of a hold. A null result from a short nudge is not evidence
   that looking is disabled.

One oddity, not explained: the control taken straight after the up-look showed a large vertical change with a poor
match quality — most likely the camera **easing back down** after the look, which seated scripted scenes often do.
`[hypothesis]`

**How it was established that the earlier "Butcher Joyce" card was not this:** with verbose logging a normal idle run opened the **attract trailer**: with verbose logging on, a normal run opened
`Content/Videos/Wmv/DarknessAttractionVideo.wmv` at about 94 s — exactly when the card appears — and opened
**no level file at all**. An earlier lean towards "probably in-engine", including reading isolated bright
pixels as real-time artefacts, was **wrong** `[disproved 2026-09-16]`. The trailer plays because a hands-off
run sits idle at the main menu.

**`QUICKMAP` is read but traps.** `QUICKMAP=NY1_Tunnel` in `EnvironmentXbox.cfg` is resolved and does skip the
videos, but about a second later the runtime hits a deliberate debug break (`0x80000003`) with no logged
message. A control run without the switch survives, so the switch is the trigger. Two tempting explanations
were tested and **ruled out**: no `.xw` world file is ever found in *either* run (there is no `WORLDS` folder
on the disc), and the font `MONOPRO.XFC` is missing in *both* runs too — neither is the cause.

**Verbose logging** (`log_verbose = true`, `log_flush_interval = 1` in `darknessrecomp.toml`) records every
successfully resolved file and was what settled the trailer question. Leave it off by default: it slows the
game and produced 26 MB of logs in a few minutes.

Then, in order:
1. ~~Reach a level and confirm real-time 3D~~ — **DONE 2026-09-16** via the virtual pad. Look stick turning the camera: **proven**. Next: the stereo seam.
2. Find the **stereo seam** — `rex::ui::d3d12::D3D12Presenter` / `D3D12CommandProcessor::IssueSwap`,
   where the one finished frame reaches the swapchain. Shared SDK code, so the same work lands on
   Condemned 2 and every other ReXGlue title.
3. Find where the game builds its view/projection matrix, so each eye gets its own camera.

The other community port remains worth watching — its fixes may save us time — but **we are no longer
blocked on it.**

## 6. ⭐ The stereo seams — where VR attaches (found 2026-09-16)

All of this was established **by reading the ReXGlue SDK source** (`rexglue-sdk` v0.10.0, our self-built copy). How
the code *behaves* is `[inferred-static 2026-09-16]` — nothing below has been compiled or run in a modified form.
The line numbers are exact for that source tree.

**The single most important point, and it is not obvious:** the place a frame reaches the screen is **not** where 3D
depth comes from. By the time a frame gets there it is already a flat picture — doubling it only gives both eyes the
same flat image. **Real stereo needs each eye *drawn* from a slightly different camera position.** So VR has two
separate seams, and needs both.

### Seam A — OUTPUT: where finished frames can go to the headset

The full path of every presented frame:

```
game calls VdSwap (Xbox kernel)
  -> PM4 packet with kSwapSignature        graphics/command_processor.cpp  ~948
  -> IssueSwap(frontbuffer_ptr, w, h)       graphics/command_processor.cpp   961   then ++counter_
  -> D3D12CommandProcessor::IssueSwap       graphics/d3d12/command_processor.cpp 1894
       RequestSwapTexture()                                                   1919   <- THE FINISHED FRAME
       presenter->RefreshGuestOutput(...)                                     1988   (gamma, FXAA)
  -> Presenter::PaintAndPresent             ui/presenter.cpp                 1497
  -> D3D12Presenter::PaintAndPresentImpl    ui/d3d12/d3d12_presenter.cpp      557
  -> swap_chain->Present()                  ui/d3d12/d3d12_presenter.cpp     1158   <- reaches the monitor
```

- **`IssueSwap` runs exactly once per game frame**, and `++counter_` right after it is a clean frame counter — its
  even/odd parity is a natural "which eye" switch.
- **`swap_texture_resource`** (line 1919) is the game's final frame as an `ID3D12Resource`. For OpenXR, this — or the
  gamma-corrected guest output — is what gets copied into the headset's swapchain image for the current eye, with
  `xrEndFrame` submitted from the same place. The existing `Present()` can stay as a desktop mirror.
- **This is shared SDK code**, so it is the part that reaches every ReXGlue title, Condemned 2 included.
- ⭐ **Both eyes in one picture (2026-09-27):** `sdk-patches/07` makes `DK_SBS=1` present a double-width
  guest output holding this swap beside the previous one (even swaps left), so one window capture holds a
  whole pair. Off by default; only `rexgpu-xenos.dll` changes `[compile-verified 2026-09-27]`, not yet run.
  Test: `build-scripts/sbs_pair_test.py`. Full note: `modding-notes/2026-09-27-both-eyes-in-one-picture.md`.
- **The home PC builds the port too (2026-09-27):** SDK **v0.10.0 release** (c94f5eb) + patches 01/04/05/06/07;
  patch 02 is dropped (it breaks configure on the release) and the game build passes the SDK's third-party
  include folders instead. Recipe: `build-scripts/home_build_sdk.bat` + `home_build_darkness.bat`
  `[compile-verified 2026-09-27]`; that build reached the car scene `[verified-live 2026-09-27, n=1]`.
- The DXGI swapchain is created with `swap_chain_desc.Stereo = FALSE` (d3d12_presenter.cpp:394) — that is the old
  quad-buffer 3D-monitor mode, **not** relevant to OpenXR; noted only so nobody chases it.

### Seam B — RENDER: where each eye gets its own camera

- The game uploads its shader numbers — **including the camera's view and projection matrices** — by writing the
  emulated Xenos GPU's constant registers, `XE_GPU_REG_SHADER_CONSTANT_000_X + i`. **Indices 0–255 are vertex-shader
  constants, 256–511 pixel-shader** (`D3D12CommandProcessor`, the register-write handler around **line 1776**, plus a
  range writer around **line 1841**). A write marks `cbuffer_binding_float_vertex_` stale and it is re-uploaded as the
  `kFloatConstants` constant buffer.
- **So every camera matrix passes through one SDK function.** Offsetting the view matrix there per eye is possible
  *without touching the game's own code* — but **which constant slots hold the matrix is game-specific** (and can vary
  between shaders). The plumbing would be shared; the payload would not.
- **The alternative, which only a source-built port allows:** hook The Darkness's own camera function in the recompiled
  C++. No slot-guessing and more robust, but written per game.

### ✅ The camera constants, identified — no guessing needed (2026-09-16)

**c0–c3 is the full object × camera × screen matrix; c4–c6 is the object-to-view 3×4 (rotation in .xyz, translation in .w); c7 is a translation term.**
Established two independent ways:

1. **The engine's own shader template says so**, in plain words — `System/Gl/VP.xrg` lines 58–60:
   `c[0..3] Model*Projection (Model-space to clip-space)`, `c[4..6] Model rotate (3x3) (Model-space to view-space)`,
   `c[7] Model translate (Model-space to view-space)`; and lines 1070–1074 build the position as
   `ADD R4, R8, c[7]` then `DP4 oPos.xyzw, c[0..3], R4`. `[verified-live 2026-09-16 — read directly from the file]`
2. **Every shader the game actually ships agrees.** All **420** vertex shaders in `System/Xenon/ProgramCache.xpc`,
   decoded against the SDK's `ucode.h` layout, write the position from `dp4` against **c0, c1, c2, c3** after `add … c7`,
   each with one `float4 c[128]` table at register 0 `[verified-numerically 2026-09-16, n=420]`.

⚠️ **The trap this avoided — a frame-end snapshot is unsound.** Constants live in one persistent array
(`RegisterFile::values`), overwritten on every write with no per-draw history. c0–c3 is rewritten **for every object
drawn**, so at `IssueSwap` it holds whatever was drawn *last* — probably a HUD or post-processing pass. **Sample per draw
in `D3D12CommandProcessor::IssueDraw` (~line 2271), right after the vertex shader is fetched (~2290)** and before its early
returns. Reading a constant: `memcpy(&v, &regs[XE_GPU_REG_SHADER_CONSTANT_000_X + (i<<2) + c], 4)` — base `0x4000`, stored
as the host-order IEEE-754 bit pattern `[inferred-static]`.

**What it means for VR** `[hypothesis]`: because c0–c3 already has the camera baked in *per object*, the cleanest per-eye
change is not to decompose c0–c3 after the fact but to shift the **view** before the game multiplies it in. Where the game
does that multiplication is the open question now with the reader. For geometry drawn with an identity object matrix, c4–c6 would be the whole camera view matrix, position included
(`[hypothesis]` — whether world geometry is drawn that way is unconfirmed). **Correction:** an earlier version said
"pure camera rotation"; the emulation below shows c4–c6 also carries translation in `.w` `[verified-numerically]`.

### ⭐⭐ THE PER-EYE INJECTION POINT — found statically and checked numerically (2026-09-16)

**Offsetting the camera for one eye is a single change at one function.** From disassembly of the recompiled game,
with the key function emulated in Python and its algebra checked against random inputs:

- **The projection matrix P is held separately**, at **`RC+17088..17151` (0x82A6DCC0)**, where `RC = 0x82A69B00` is the
  global render context. `[inferred-static]`
- **`sub_82249580` ("apply viewport") sets it**: it copies the current viewport's projection into `RC+17088`, marks the
  matrices dirty (`[RC+8228] |= 1`), then scales column 0 by 2/width and column 1 by 2/height. It runs **once per viewport
  apply — a few times per frame, not per object.** `[inferred-static]`
- **`sub_8275EEF8` builds that projection**: FOV in **degrees at viewport `+260`** (clamped 0.1–179), aspect at `+264`,
  near/far planes at `+300`/`+304`; a D3D-style row-vector perspective, with an orthographic branch for 2D. Who *sets*
  the FOV is not traced — `vp_fov` / `vp_zoom` / `vp_frontplane` / `vp_backplane` are registered as entity keys in
  `sub_82389D18`, most likely a camera/viewport entity `[hypothesis]`.
- **A viewport is set in one of two ways (`+256`)**: 0 = by the FOV angle, 1 = by its scale at `+268` (what the angle comes to otherwise).
  Final sideways scale = `+224` × `+276` × `+268`, up and down = `+228` × `+268` × width/height. The water's 512 × 512 mirror picture is a
  copy of the main view of the second kind with 0.8 × its `+268`; the water (`sub_824C2348`) looks things up by `+268` alone, so whatever we
  put in `+224` or `+276` must be taken out of the copy again. `[measured 2026-12-24]`,
  modding-notes/2026-12-24c-the-waters-mirror-did-not-know-our-width.md
- **The side views (the water's mirror picture, and whatever else a scene registers) are all built in `sub_825E5BC8`**
  (a virtual of the scene drawer; r3 = drawer, r4 = scene) `[inferred-static 2026-12-27]`. The scene's side views:
  `scene+1488` an array of 1824-byte entries, `+1496` how many, `+1492` the list of those in sight, `+1500` how many are in
  sight, `+1512` the culler. In an entry (from entry+16): `+68` corner count, `+336` corners, `+1280` distance, `+1296` its
  own 416-byte viewport block, `+1812` its texture. Per entry in sight: the main view is copied (416 bytes), sized to the
  texture, built by `sub_8275EEF8`, stored at `+1296`, pushed into the packet (`sub_825A3298`), the scene drawn through it
  (drawer vtable+140), resolved (`sub_8259D960`), popped (`sub_825A3118`). Nothing in sight = the function leaves at once,
  so not calling it is the game's own path. The water (`sub_824C2348`) gets its views by handle (scene vtable+176) and
  reads only `+1812` and the viewport block. Port b114 leaves the call out for the second eye (`mono.game`), **built, not
  run**. A packet's 40-byte entries at `packet+56` (count `+1336`) are drawing layers, not views.
  modding-notes/2026-12-27d-drk-073-the-mirror-picture-left-out-on-the-games-side-b114.md
  **Run 2026-12-27 (b115):** it works (one skip per pair, water in both eyes) and gives +4 % over the drawing-layer rule: the
  drawing layer's thread is what a pair waits for (99 % of a core; the main thread spins 54 % in `sub_8285DEB8` / `sub_8285D568`
  waiting for it), not the game thread. `[verified-live 2026-12-27, simulator, n=1]`, note 2026-12-27e.
- **Muzzle flash, reload sounds, fire rate (the reader, static, 2026-12-27; full text in modding-notes/2026-12-27e):** a gun's flash is
  `EFFECT0 = ...FXEffect,muzzlefx_<x>` in its template, layers with plain sizes in `Content\Registry\FXEffect.xcr`, loaded by
  `sub_824DA228` -> `sub_824D8BA8` -> `sub_824DD3D8`, built by five makers (`sub_824CFFB0`, `sub_824D2828`, `sub_824D51F0`, `sub_824D6A10`,
  `sub_824D6748`); `sub_8232BD90(item, owner)` is "flash now", item +584 bit 0x20 = no flash `[inferred-static]`. Sounds: `sub_82343BA0(*(world+432),
  name)` gives a sound's number, world vtable +728 plays it; the reload sounds hang on the reload animation's sound events, which the hand
  reload never runs; ready names in `NonStreamed.xwc` (`wp_riflereload_out/_in/_cock`, `fol_wea_sgload_*`, `fol_wea_rev_*`, `fol_wea_holst_*`,
  `fol_wea_drop_*`, `wp_dryfire_*`) `[measured]` *(corrected 2026-12-28: which sound plays at which step of which gun, the exact texts that have a
  number in a level, and both play calls: `engine-research/2026-12-28-reader-reload-sounds.md`)*. Fire rate: template key `RELOADTIME` (seconds between shots: AK 0.08, M4 0.10, SMG 0.05,
  pistols 0.15), whole ticks at item +308, next shot allowed when item +556 < the tick at client data +32 (`sub_8211C540`); a tick clock, so
  not twice per drawn frame `[inferred-static]`; whether our build's ticks run 30 a real second is not measured.
- **`sub_82248A78` is the only function that writes c0–c7** — a scan of every generated function found no other writer.
  It is called only from the pre-draw commit `sub_82249488`, when the matrix-dirty bits are set. `[inferred-static]`
- **What it computes, verified against the emulation** `[verified-numerically 2026-09-16, n=50 random M and P]`:

  | output | equals | error |
  | --- | --- | --- |
  | c0–c3 | transpose(M with translation zeroed) × P | 9e-16 |
  | c4–c6 | first three columns of M, translation in `.w` | 0 |
  | c7.xyz | t·R⁻¹ (t = M's translation, R = its 3×3); c7.w = 0 | 8e-6 |
  | shader path (add c7, dp4) | reproduces v·M·P and v·M | 7e-8 |

  where **M** is the object's model-to-view matrix from the render context's matrix stack.

**⭐ The change for one eye:** at the **end of `sub_82249580`**, after the width/height scaling, replace **P** with
**T(e)·P**, where T(e) is the identity matrix with row 3 = (e, 1) — a sideways shift of `e` in view space. The emulation
gives exactly **P((v·M) + e)**, error 2e-6 `[verified-numerically, n=1 case on top of the 50-case base path]`.

- **Apply it only to perspective viewports:** `RC+17132 == 1.0` and `RC+17148 == 0`. The HUD, menus and other orthographic
  viewports go through the same function and must be left untouched, or the interface would be doubled and shifted.
- User clip planes (`sub_82249250`) read the same P, so they stay consistent. `[inferred-static]`
- ❌ *(corrected 2026-12-28)* The guess "culling uses the unshifted projection" does not hold for the port as built: the in-sight
  test (`sub_826404B8` a character, `sub_82640340` a loose box, cones made once a view by `sub_8263D028`) reads the camera matrix the
  port has already shifted (`sub_823F9B00`) and the viewport it has already widened (`sub_8275EEF8`) `[inferred-static 2026-12-28]`.
- ⚠️ **The emulation's own assumption:** that its reading of each AltiVec vector operation matches the SDK's translation
  (checked for `vmrghw`, `vmsum*`, `dp_ps` against the generated C++) and that `vupkd3d128` yields w = 1. The exact c7 match
  supports it, but **nothing here has run in the game yet.**

### ✅✅ RUN LIVE 2026-09-18 — THE MODEL HOLDS AND THE SHIFT WORKS

Everything above this line was static. It has now been observed in the running game with a read-only
weak-symbol hook (`src/vr_viewport_probe.cpp`). Full write-up:
`modding-notes/2026-09-18-the-stereo-injection-point-works.md`.

**Two viewport applies per frame during gameplay, in exact 1:1 alternation**
`[verified-live 2026-09-18, n=3 runs]`:

| | P00 | vertical FOV | near | far | where |
| --- | --- | --- | --- | --- | --- |
| **A** | 1.07111 | 55.4° | **1.80** | ~5000 | gameplay; varies slightly between runs |
| **B** | 0.75000 | 73.7° | **4.00** | ~2045 | gameplay **and** menus; never varies |

⚠️ **CORRECTION to the perspective filter above.** The plan was to shift only viewports with
`RC+17132 == 1.0 && RC+17148 == 0` so the orthographic HUD would be spared. **Every one of the 9,004
matrices logged in the longest run was perspective — not a single orthographic viewport passes
through this function** `[verified-live 2026-09-18, n=3 runs]`. That filter passes everything and
protects nothing; the HUD does not come through here at all. **Tell the viewports apart by their near
plane instead** (1.80 vs 4.00), which is what the probe does.

✅ **P does not change when the camera turns** — with the look stick at **full** deflection, right
then left, the set of applied matrices is bit-identical to a no-input control seconds earlier, while
the picture plainly changed `[verified-live 2026-09-18, n=1 run, 2 turns + 1 control]`. ⚠️ A first
attempt with a 0.55 deflection moved nothing at all and proved nothing; the control profile's
"look speed ramps" note is the reason. **So the turn lives in M, not P, exactly as assumed.**

✅ **The shift itself works.** `P' = T(e)·P` reduces to "add e × row0 to row3". With
`DK_STEREO_EYE=0.5` applied to viewport A during gameplay: `row3[0]/P00 = 0.50000` exactly, over 600
applications with **no drift** (checked, because a compounding offset looks correct for one second
and then destroys the picture), viewport B bit-identical to the control, and the game rendering
normally `[verified-live 2026-09-18, n=1 run]`. At deliberately absurd offsets (3 and 50) the 3D
content distorts violently **while the 2D overlay stays exactly put** `[verified-live, n=2]` — the
clearest demonstration that the hook reaches 3D geometry and nothing else.

⚠️ **Still open:** which viewport the player actually looks through is not confirmed by eye (A is
very probably it `[hypothesis]`); no left/right pair has been produced; the right scale for `e` in
this engine's units is unknown; nothing has been seen in a headset.

**Original static plan, kept for the record:** log `RC+17088..17151` and `RC+17132` at each return of
`sub_82249580`. Expect a few distinct values per frame, and the perspective P should **not** change
when the look stick turns — the camera turn lives in M, not P.

### ⚠️ The design choice this exposes — decide it deliberately, it is the foundation

How to produce two eyes, in rough order of effort:

| approach | what it needs | quality / cost |
| --- | --- | --- |
| **Alternate-eye rendering** — camera offset left on even frames, right on odd, each frame sent to its eye | Seam A + a view-matrix offset (Seam B) + OpenXR head pose | **least invasive**; halves each eye's framerate, can shimmer. Painful on the dev PC's CPU, fine on the home PC. The UEVR-style route. |
| **Depth reprojection** — one render plus the depth buffer, second eye synthesised | Seam A + depth buffer access | cheapest to build; visible artefacts at edges |
| **True dual render** — whole frame drawn twice per swap | the guest to issue its draws twice | best quality; **very hard**, because a recompiled console game issues each frame's draws exactly once, interleaved with state |

~~**Current recommendation, not a decision:** alternate-eye rendering…~~ — superseded by the decision below.

### 🧭 DECIDED 2026-09-18 — GEOMETRY STEREO, ONE EYE PER GUEST FRAME, THE WORLD HELD STILL FOR THE SECOND EYE

**The decision (made on Fable, with the first live pair in hand):** each eye is a **real render of the
scene from its own position**. The guest draws eye L on one frame and eye R on the next; the offset is
flipped at the proven site (end of `sub_82249580`, viewport A only); **the simulation must not advance
between the two**, so both eyes show the same instant; finished frames are routed to the headset by
frame parity at Seam A. This is "synced sequential" in UEVR's vocabulary. Depth reprojection is the
**named fallback**, not the plan.

**Why this and not the others:**

- **Depth reprojection is worst exactly where this game lives.** The Darkness keeps hands, guns and
  tentacles within arm's reach of the camera all game long. Measured on the first pair: the hands
  carry **≥ 200 px** of disparity at 1280 wide against **47 px** for the seat backs
  `[measured 2026-09-18, n=1 pair]`. A synthesised second eye has to invent everything the near
  object uncovers, and with disparities that large the smear halo would sit permanently in the middle
  of the picture. It also needs deep work in the shared render-target cache (EDRAM depth, resolves).
- **True dual render inside one guest frame** means doubling the emulated GPU's render targets,
  resolves and post chain in shared SDK code — the reason Xenia itself has no stereo. Same picture
  quality as the chosen route, an order of magnitude more work, and none of it reusable from what is
  already proved.
- **The chosen route reuses everything already verified live** — the site, the exact offset, the
  viewport selection, the untouched HUD — and its one new requirement (hold the world still on
  alternate frames) is a small, testable thing.

**What it costs, stated plainly:** the pair rate is **half the guest frame rate**. On the dev PC the opening scene runs at about **15 real frames a second** (swap to swap ~66 ms
`[measured 2026-09-18]` — an earlier "29.4 fps" counted viewport applies, not frames), so here that is
**~7 pairs a second**. The dev PC is known to be slow and is not the judge: **what the home PC
reaches, and whether the guest is capped at 30, is unmeasured.** Head rotation
is smoothed by the OpenXR runtime's reprojection regardless, but world motion at 15 Hz will look
choppy. **So raising the guest above 30 fps is now on the critical path**, not a nicety — and if it
cannot be raised and 15 Hz proves unusable in the headset, that is the trigger for the depth fallback.

**What was proved the same day, which is why this is a decision and not a hope:**

- ✅ **A true left/right pair exists.** With `DK_STEREO_EYE=0.6`, `DK_STEREO_PERIOD=4`, two window
  grabs 62 ms apart, labelled L and R from the hook's own log lines: far interior **+47 px**, hands
  **≥ +200 px** (search limit), HUD prompt **0 px** (match quality 0.98)
  `[verified-live 2026-09-18, n=1 pair measured, 2 more by eye]`. Sign is right: nearer things sit
  further right in the left eye. Evidence: `dev-archive/recon/2026-09-18-first-stereo-pair/`.
- ✅ **Only viewport A matters.** Shifting viewport B alone moved **nothing** — interior, hands and
  HUD all 0 px at match quality ≥ 0.99 across five pairs `[verified-live 2026-09-18, n=5 pairs]`.
  A draws the world **and** the first-person hands; B draws nothing visible here (its 73.7° FOV,
  near 4 / far 2045 would suit a light's shadow view `[hypothesis]`). The HUD needs no protection
  at this site.
- ⚠️ **CORRECTION, same day — a frame is a SWAP, not an apply of A.** This section first said the
  frame boundary could be "one apply of A". **Wrong:** in gameplay A is applied **three times per
  frame** (histogram over 2,400 frames: 847 frames with 3 applies, 99 with 2, menus 0)
  `[measured 2026-09-18]`, in a burst a few ms wide, then a ~66 ms gap. Flipping on applies
  therefore changed eye mid-frame. **The eye now flips only in a hook on `sub_82867620`, the one
  guest function that calls `VdSwap`** (three call sites), so every draw of a frame shares one eye.
- ✅ **With frame-true eyes the pair is repeatable:** interior **47 px**, hands **182–208 px**, HUD
  **0 px** in 7 of 7 usable pairs `[verified-live 2026-09-18, n=7 pairs]`. From
  `px = 2e·P00·640 / w`: seat backs ≈ 17.5 units away, hands ≈ 4 units. ⚠️ The measured sign came
  out inverted against the hook's labels — consistently — which fits the window showing the frame
  built one eye-span earlier (GPU queue + present) `[hypothesis]`. **Which grab is which eye cannot
  be settled from outside the process; it is exact at Seam A**, one more reason the next step
  lives there.
- ❌ **RETRACTED: "the shift does not disturb lighting".** That was concluded from 50 frames whose
  eye labels were scrambled by the mid-frame flipping, so the test could not have found the effect
  `[disproved 2026-09-18]`. With frame-true labels, **the two front-seat heads render red-lit in one
  eye and as dark silhouettes in the other, in lock-step with the eye for 12 consecutive
  alternations** `[verified-live 2026-09-18, n=12 alternations]`; a fixed `+0.5` run shows the red
  too, the unshifted control does not. So **something in the frame reads P and does not get a
  consistent answer per eye** — a light, a projected texture, a clip plane, or one of the three
  passes. **Open defect, cause unknown.** It does not change the decision (every geometry route has
  to make the eyes consistent), but it is the first real cost of it, and the depth-reprojection
  fallback would not have this class of problem.

**The parity rule for Seam A** `[hypothesis]`: flip the eye at the **guest's `VdSwap` call**, on the
guest thread, not at the viewport apply. The command processor executes swaps in order, so
`IssueSwap` number N then carries the same parity as the hook by construction, with no cross-thread
signalling — provided both sides count from the same swap.

**Build order from here:** (1) hold the world still on the second eye's frame; (2) side-by-side
composition of consecutive frames in the presenter, so a pair can be seen on the monitor and in the
OpenXR simulator with no headset; (3) OpenXR submission per eye, replacing P wholesale with the
headset's own per-eye projection at the same site; (4) head pose into M (the debug-camera matrix at
`client+8880` is the candidate); (5) get the guest above 30 fps.

### ✅ Who sets the FOV — answered: set once, not per frame (2026-09-18)

An exhaustive scan of `.text` for every D-form store to viewport displacement 260 or 264 with base
≠ r1, mapped to owning functions `[measured 2026-09-18]`. Only four functions write +260:

- `sub_82273760` — constructor, clears 256…316.
- **`sub_8275EE08` — the defaults, and they confirm the field map outright: +260 = 90.0 (FOV
  degrees), +264 = 1.3333334 (4:3), +300 = 4.0 near, +304 = 2048.0 far** `[measured, read from
  `.rdata`]`.
- `sub_8275EEF8` — the projection builder, clamping +260 in place (0.1–179).
- `sub_8271FE08` — field-by-field copy-assignment (0…285); carries a value, does not originate one.

⚠️ **Gap, stated rather than glossed:** indexed stores (`stfsx`/`stwx`, 2,528 in `.text`) are outside
that scan's reach, and the copy path could deliver a zoom/cutscene FOV as a whole-struct assignment.
Treat "set once" as the **working assumption**; the live log settles it.

Separately, `sub_82389A18` reads level keys **`VP_FOV` → camera entity +276**, `VP_ASPECTRATIO` →
+288 (and 1/aspect → +292), `VP_FRONTPLANE` → +316. The lower-case `vp_*` keys are referenced only
from `sub_82389D18`. **There are two FOV homes** — camera entity +276 and render viewport +260 — and
the hand-off between them was not found statically `[inferred-static]`.

**What it means for VR, and it is good news:** a headset's per-eye FOV and asymmetric frustum need
**no** per-frame interception. The injection point above (end of `sub_82249580`) is downstream of
FOV, aspect and the clamp, so replacing P there overrides all of it in one place.

### ✅ How to attach the probe: the weak-symbol hook, not `midasm_hook` (2026-09-18)

`sub_82249580` is generated in `generated/default/darknessrecomp_recomp.160.cpp`, body lines
**5423–5780**, with **exactly one `return;` at 5779** — no early exits, no tail calls
`[verified-numerically 2026-09-18]`. Guest range 0x82249580…0x822497DF; epilogue `addi r1,r1,176` at
0x822497D8. The 2/width and 2/height column scaling is the last work it does (lines 5699–5774), so
the injection point is after 5774. `RC` is confirmed inside the function itself
(`lis r11,-32089; addi r31,r11,-25856` → 0x82A69B00).

⚠️ **`[[midasm_hook]]` is real but the wrong tool here.** The emitted call passes only the named
registers — **no `ctx`, no `base`** — so it cannot read guest memory, which is exactly what logging P
requires. It also forces a codegen re-run. `[inferred-static 2026-09-18]`

✅ **Use the weak-symbol hook.** `DEFINE_REX_FUNC(name)` emits `name` as a weak alias of
`__imp__name` precisely so hooks can replace it, and all **nine** generated call sites call
`sub_82249580`, never `__imp__`. A strong definition in `src/` wins at link and sees every call — no
generated code edited, no codegen re-run. `REX_HOOK_RAW(sub_82249580)` expands to
`extern "C" void sub_82249580(PPCContext& __restrict ctx, uint8_t* base)`, so `REX_LOAD_U32` works
inside it; call `__imp__sub_82249580(ctx, base)` first, then read the 16 floats at `RC+17088`.

**Read them as `p[0..15]`: `RC+17132` is `p[11]` and `RC+17148` is `p[15]`** — the perspective test
is `p[11] == 1.0 && p[15] == 0.0`. **Log only when P changes**, with a repeat counter: the function
runs a few times per frame and unfiltered that is hundreds of lines a second through a spdlog lock
on the render thread.

### ⭐⭐ The debug camera is a full second camera, seeded from the player camera (2026-09-18)

`[verified-numerically 2026-09-18]` for the layout, `[inferred-static]` for the substitution.

Client vtable base **0x820807E0** (two constructors install it; it holds `sub_823FF1D0` at +32 and
`sub_823FB188` at **+1236**, the exact slot `toggledebugcamera`'s stub reads).

**State, offsets from the client object:**

| offset | what |
| --- | --- |
| **+2032** | the live **player** camera matrix |
| **+8816** | mode byte; code reads `(b>>1)&3` → 0 = off, **1 and 3 = active** (three states cycled, which is why the menu's "Off" calls the toggle twice) |
| **+8880…+8943** | the **debug camera's own 4×4 matrix**, 16-byte rows: +8880 forward axis, +8896 right axis, +8912, **+8928 = position** |
| +8944…+8964 | the six `dbgcam_*` inputs (one-line setters: `stfs f1,N(this); blr`) |
| +8968 | movement speed |

- **`sub_823FAD28` (set mode)** — when the mode leaves 0 it copies **64 bytes (4× `lvx128`/`stvx128`)
  from `client+2032` into `client+8880`**, then re-orthogonalises. **The debug camera starts as a
  copy of the player camera, in the same space and the same layout** — the strongest single piece of
  evidence that the two are interchangeable.
- **`sub_823FABC0` (per-frame update)** — textbook free-fly:
  `pos += forward*(fwd-back)*speed*dt; pos += right*(left-right)*speed*dt; rotate(lookvel_x*dt, lookvel_y*dt)`.
- **`sub_823F9B00` (client view build, vtable slot +428)** — calls `sub_82499C88(this, buf)` to fetch
  the player camera from `+2032`, then immediately
  `if ((client[8816] & 6) != 0) { m = client+8880; …rebuild basis… }`. **That branch is the
  substitution point.**

**Why it matters for VR** `[hypothesis]`: if that function's output reaches the render context's
matrix stack, the debug camera moves the view **without moving the player, entirely inside M** —
upstream of the `P` this section replaces at the end of `sub_82249580`. That makes it both a test
instrument and a plausible 6DoF path: write the headset pose into `client+8880` rows 0–3 and leave
the stereo split to the P injection.

✅ **The last link IS proved (2026-09-18).** At `DK_CAM_EYE=40` the camera plainly moves — the view
ends up inside the scenery `[verified-live 2026-09-18, n=1]`. So `sub_823F9B00`'s output does drive the
render matrices, which makes this function the place for both the eye offset and, later, head tracking.

### 🔓 THE EXECUTABLE UNPACKS IN 80 LINES — every guest address is now readable (2026-09-18)

`default.xex` is **encrypted but not LZX-compressed**, so it decrypts with plain Python: retail XEX2
key, AES-ECB unwrap of the file key, AES-CBC the body, copy the two "basic" blocks. The result is a
real PE image at `ImageBase 0x82000000`, verified by reproducing this dossier's own `.rdata` viewport
defaults exactly `[verified-numerically 2026-09-18]`. **45,101 strings are readable** and every
`lis`/`addi` pair resolves to a real constant. The engine names itself: Starbreeze's **"XReality"**
(`CXRealityApp`, `CSystemXenon`).

Tools in `dev-archive/tools/`: `xex_unpack.py`, `img.py` (VA to file offset; ⚠️ the sections are
**not** flat — `.text` VA 0x820C0000 sits at file offset 0xBE400), `idx.py` (21,414-function index),
`callers.py`, `fn.py` (annotated disassembly with constants read out), `xref.py`, `g.py`, `xcr.py`
(reads the shipped `.xcr` registries). The large derived indexes live in the private `staging` repo.

### ⏱️ THE GUEST CLOCK, FRAME PACING, AND HOLDING THE WORLD STILL (2026-09-18)

**There is no fixed time step.** Everything time-dependent reads one wall clock and differences it
itself: `sub_820C86A8` ("now, in seconds", 37 callers) then **`sub_828A7DB8`** =
`QueryPerformanceCounter` then `mftb` — **the only engine-visible timer, 47 callers**
`[measured 2026-09-18]`. In ReXGlue that is `rex::chrono::Clock::QueryGuestTickCount()`, pinned to the
console's real **50 MHz**, so one tick is 20 ns.

✅ **So the world is held still by hooking that one function** — the same weak-symbol mechanism used
for the viewport. Built and running:

- The pin is switched on for the **second eye's frame**, from the existing `sub_82867620` swap hook.
- It **advances by one tick per call rather than freezing dead**, so a guest loop polling for a
  timeout can still expire instead of hanging.
- It **never goes backwards** — the held value starts from the latest real reading. A negative step
  would throw geometry across the level.
- ✅ **Verified engaging:** exactly half of all frames pinned (900 of 1800, 1050 of 2100, 1350 of
  2700), with the clock held back by up to **~82 ms**, about one frame, on each pinned frame
  `[verified-live 2026-09-18, n=1 run]`. ⚠️ That the **clock** is held is measured; that the **world
  visibly holds still** is inferred from it being the only engine timer, and is not yet separately
  confirmed.
- ⚠️ The engine polls it **~40,000 times per frame** (72.7 M calls across 1,800 frames), so the hook
  sits on a hot path. No stutter was observed, but it is worth knowing.

❌ **Do NOT use the SDK's `Clock::set_guest_time_scalar()`** — the vblank worker reads the same scaled
clock, so slowing guest time also stops vblanks and the swap queue never drains. It cannot be set to
0 either (`10.0 / scalar`). There is no freeze or step-on-command API in the SDK clock.

**What a pinned clock costs** `[inferred-static 2026-09-18]`: animation, physics and camera stop
(wanted); input is still polled, but time-based ramps advance at half rate, so the look-speed ramp
will feel different; **audio is the likeliest visible casualty**, since engine-side sound scheduling
reads the same clock; streaming budgets see zero elapsed.

**The 30 fps lock is real, named, and currently not biting.** `sub_8223E268` (the game's D3D device
create) sets `D3DPRESENT_PARAMETERS.PresentationInterval` to **`D3DPRESENT_INTERVAL_TWO`** when the
vsync bit (0x80000000 of `renderer+308`) is on — from config key **`VID_VSYNC`, which defaults to 1
when absent**, or the console command `r_vsync`. **But `darknessrecomp.toml` already sets
`vsync = false`**, which makes the SDK's vblank worker run at `guest_tick_frequency/1000` ≈ **1,000
vblanks a second**, a ~500 fps ceiling. **So the dev PC's ~15 fps is the dev PC, and there is no cap
to raise right now.** If one ever appears, cheapest first: keep `vsync = false`; or
`video_mode_refresh_rate = 120` with `vsync = true`; or one line in the swap hook we already have
(`REX_STORE_U32(ctx.r3.u32 + 13572, 1)`, whose `r3` *is* the device); or `VID_VSYNC = 0` guest-side.

**Byproduct:** the simulation tick is **30 Hz**, and the registry's `SPEED_*` values are per tick
`[inferred-static 2026-09-18]`.

### 📏 ONE WORLD UNIT IS ABOUT ONE INCH — half an IPD is 1.26 units (2026-09-18)

`[inferred-static 2026-09-18]`, honest band 2.5–3.2 cm per unit. **So the eye offset should be about
1.25 units**, roughly twice the 0.6 used in the first experiments.

Seventeen shipped constants from `Content/Registry/Sv.xcr` only make sense at that scale
`[measured 2026-09-18]`: `CAMERA_STAND_HEAD_OFFSET = 0,0,58`, `CAMERA_CROUCH_HEAD_OFFSET = 0,0,50`,
`AI_HEIGHT = 56`, `AI_BASESIZE = 24` (a 61 cm navmesh footprint), `AI_STEP_HEIGHT = 14` (36 cm),
`PHYS_STEPSIZE = 23.5`, `AI_RUN_STEPLENGTH = 64` (a 1.63 m stride), `AI_MELEE_MAXRANGE = 50` (1.27 m),
`AI_SIGHTRANGE = 750` (19 m). The live cross-check holds: the measured 17.5 units to the car's seat
backs is **44 cm**, right for sitting behind a front seat, and viewport A's 1.80 near plane is
**4.6 cm** — what you would choose to just clear the hands. **There is no conversion constant anywhere
in the binary** — no 0.0254, no metres, no physics middleware.

⚠️ **Tell Tefa before the first headset test:** at true separation the hands and gun sit some 10–20 cm
from the eye and **will be hard to fuse**. That is the known VR first-person-arms problem, not a bug;
the fix is to push the arm and weapon model out, or give it a smaller separation of its own.

**To turn this into a measurement:** stand in a doorway, step to the far jamb, and read the two
positions from `client+2032` row 3. A standard interior door is 2.03 m by 0.81 m.

### 🎞️ THE FOUR VIEWPORTS, DECODED — and V and B are both already cleared (2026-09-18)

Inverting the builder `sub_8275EEF8` recovers the FOV numbers the designers actually typed, and they
come out **round**, which is the check that the inversion is right `[measured 2026-09-18, logs
040-050]`:

| | P00 | near | far | FOV as authored | what it is |
| --- | --- | --- | --- | --- | --- |
| **A** | 1.07111 | 1.80 | 5002 | **70.0°** | the player's view — the only tuned near plane |
| **A2** | 1.07371 | 0.80 then 2.10 | ~2045 | ≈69.9° | the same camera in an earlier scene, not a second pass |
| **V** | 0.68725 | 4.00 | 2045 | **95.0°** | differs from the defaults in FOV alone |
| **B** | 0.75000 | 4.00 | 2045 | **90.0°** | **exactly the constructor defaults** — nobody configured it |

All four are 16:9, so none is a cube face or a square shadow map.

✅ **V and B are both already cleared.** The run that shifted "far" selected by the larger near plane —
and **V and B both have near 4.00, so that run shifted both** (B at ±0.45, V at ±0.412, A at 0.000
throughout). Nothing moved: five pairs, match quality ≥ 0.99. So **neither carries anything that has
to match the player's eye**, at least in the car `[verified-live 2026-09-18, n=5 pairs]`. Neither
could be bound to a named render target statically; the best remaining guess is full-screen post or
deferred-light work whose projection is irrelevant `[hypothesis]`.

### 🩻 THE STENCIL DECISION — a winding flip, which the eye offset cannot touch (2026-09-18)

`sub_825D31E8` (shadow-volume driver) calls `sub_825CBDB0` / `sub_825CC150`. The only runtime choice
in either is a flag that swaps which face gets `INCR` and which gets `DECR`; every other stencil field
is hard-coded. The flag is bit 0x80000000 of `[view_context + 2180]`, computed in `sub_825DF8D0` as
`dot(row1, cross(row0, v)) < 0` — **a handedness test of the view basis, using the rotation rows
only** `[inferred-static 2026-09-18]`. A pure sideways translation leaves the basis untouched, so the
flag is identical in both eyes. There is no near-plane capping either: extrusion happens in the
**vertex shader, in model space**, by a fixed per-light distance, with no CPU per-caster test.

⚠️ **Which is a real constraint on the camera route: add the offset to the POSITION ROW ONLY.** If a
hook ever leaves the basis non-orthonormal, that handedness flag flips and **every stencil shadow in
the frame inverts**. (`sub_823FAD28` re-orthogonalises after copying the player camera, which says the
engine expects a clean basis.)

✅ **And it narrows the lighting defect:** with z-pass/z-fail and near-plane capping both ruled out,
**`sub_825C3918`'s per-light scissor rectangles are the only camera-dependent CPU decision left in
the lighting path.**

### ⭐⭐ THE EYE OFFSET MOVED OUT OF P AND INTO THE CAMERA (2026-09-18)

**Putting the offset in P is geometrically exact but invisible to the host.** Only `sub_82248A78`
(vertex constants) and the clip-plane path read the shifted P; **per-light scissor rectangles, culling
and the world-space eye position given to the lighting shaders are all computed host-side from the
unshifted viewport and camera** `[measured 2026-09-18]`. `sub_825C3918` builds each light's screen
rectangle from sphere tangents with the eye at the view-space origin — the centre eye — so with
geometry displaced 47–190 px a light or its shadow is cut in the wrong place, in opposite directions
for +e and −e `[hypothesis]`. That is the red/dark heads.

**So the offset now goes in the camera:** `REX_HOOK_RAW(sub_823F9B00)` adds `e × right` to the
position row of the view buffer in `r4` (rows +0 forward, +16 right, +32 up, +48 position; the layout
was a guess and the one-shot log confirms it — `|right| = 1.0000` exactly, plausible world position
`[verified-live 2026-09-18, n=1]`). `DK_CAM_EYE` selects this route, `DK_STEREO_EYE` the old one, so
they can be compared without a rebuild. **P is left for the projection alone**, which is also what
OpenXR will want to replace wholesale per eye.

- ✅ Real per-eye geometry: hands **133–134 px**, HUD **0 px**, six pairs at `DK_CAM_EYE=4`
  `[verified-live 2026-09-18, n=6 pairs]`.
- ✅ **The lighting defect did not reappear** — 21 eye-labelled frames, redness negative in both eyes,
  nothing above +2, against +6.8 locked to the eye on the P route `[verified-live 2026-09-18, n=21]`.
  ⚠️ **Not the same scene moment**, so suggestive, not settled; re-confirm once the world can be held
  still. (The earlier "lighting is fine" was retracted for exactly this kind of gap.)
- ⚠️ **Camera units ≠ P-offset units.** 0.6 in P gave 47–190 px; 0.6 at the camera gave nothing
  measurable. 4 units ≈ a metre apart, 40 puts the camera through the scenery. The usable value is
  under 1 and the world-unit question is still open.
- 🚧 **Measuring the pair is BLOCKED until the world can be held still.** With the simulation running
  the two eyes are ~130 ms apart in a moving car, so a disparity measurement cannot separate "the eye
  moved" from "the car moved". Holding the world still is now a prerequisite, not a polish step.

⚠️ And none of it is reachable yet: see §3, `cheat()` is an empty stub.

### Next concrete step — connects the look test to Seam B

**Find which vertex-constant slots hold The Darkness's view matrix, by measurement.** Log every vertex float-constant
write around the Seam B handler while `looktest.py` pushes the right stick. **The constants that change in lock-step
with the stick are the camera.** This needs the game running (`[FLAT]`), but no design decision — and its answer decides
whether Seam B is usable game-agnostically.

### ⏱️✅ THE FREEZE REACHES THE SCREEN — AND THE CAMERA RUNS ON ITS OWN THREAD (2026-09-28)

Full account: `modding-notes/2026-09-28-the-freeze-works-and-the-eye-slips.md`.

- ✅ **The side-by-side build works** (`sdk-patches/07`, `DK_SBS=1`): 2:1 picture, letterboxed in the
  16:9 window `[verified-live 2026-09-28]`.
- ✅ **The freeze holds what reaches the screen.** Eye offset 0, eye flipping every frame, moving 3D
  menu background: pairs with matching halves 0/200 and 0/200 with the freeze OFF, 97/200 and 74/200
  with it ON `[measured 2026-09-28, n=2 runs each way]`. Held pairs keep a small leftover difference
  (grain, embers), so something runs on a clock we do not hold `[hypothesis]`.
- ✅ **At the real eye separation (`DK_CAM_EYE=1.25`) the hands sit ~42 px apart between the eyes** at
  full resolution, matching the 133 px at offset 4 from 2026-09-18 `[measured 2026-09-28, n=20 pictures]`.
- ⚠️ **The camera (`sub_823F9B00`) is built on a DIFFERENT guest thread from the frame end
  (`sub_82867620`), and not one-to-one:** camera builds per frame 0 ×125, 1 ×350, 2 ×125 over 600
  frames in the car scene `[measured 2026-09-28, n=1]`. So one frame in five is drawn with the
  previous camera, which carries the previous eye: 30-50% of pairs showed one eye on both halves.
  **This breaks the "one eye per guest frame" design as built.** The eye has to follow the frame the
  render thread actually draws. Options: lock the threads one-to-one, apply the offset on the render
  thread where it reads the camera, or flip per camera build and hold the swap. Undecided.
- ❌ **Ruled out:** frames ended without a swap. `sub_82867620` skips VdSwap when `device+21508` is
  set `[inferred-static 2026-09-28, background reader]`, but the live count was 0 of ~38,700 frames
  `[measured 2026-09-28, n=1]`. The probe still guards and counts it (`no_swap_calls` on the
  `[VP] FREEZE` line).
- **Host presents are not one per guest swap** `[inferred-static 2026-09-28, background reader]`. The
  SDK's always-present ImGui dialog keeps the presenter in UI-thread paint mode. There, swaps replace
  a 3-slot mailbox (unshown swaps dropped), each swap forces a paint, and ImGui adds vblank-paced
  repaints of the same image. That explains PresentMon's ~315/s against the log's rate, and **PresentMon
  is not a swap counter for this build.** The SBS pair is composed per swap inside `IssueSwap`, so a
  repeated present shows the same complete pair.
- **SBS parity** `[inferred-static 2026-09-28, background reader]`: one VdSwap gives one `IssueSwap`,
  and both counters start at 0, so left-eye frames land on the LEFT half. Slips happen if `IssueSwap`
  bails before composing (it logs `IssueSwap: ...`) or VdSwap rejects the front buffer
  (`VdSwap: Invalid front buffer`). Hardening: key the pair on `counter_`, and log `[SBS] swaps=N`
  periodically next to `[VP] FREEZE frames=N`.
- 🧭 **How the camera reaches the screen: a packet queue between two threads** `[inferred-static 2026-09-28, background reader]`.
  A GAME thread (`sub_820E2058`, app vtable 0x82055428) builds a frame packet; the MAIN thread
  (`sub_820E2E50`) plays packets to D3D and swaps. Queue `Q = app+108`: lock Q+44, events Q+64 (free) /
  Q+68 (ready), free count Q+32. Acquire `sub_825A3FD8` stamps a global serial (0x82A6910C) into
  `packet+5560`; submit `sub_825A45A8`; take-ready `sub_825A43B0`; release `sub_825A46A0` after the GPU
  fence (serial copied to 0x82A69110); **drain `sub_825A4510` releases packets undrawn**, which breaks
  any parity counted by swaps. `packet+5568` points at the 416-byte viewport block.
  - **The per-object matrices are multiplied on the GAME thread**, so the eye is fixed when the packet
    is built. Moving the camera on the main thread does nothing; only P can still change there (the
    lighting-defect route). The 0/1/2 builds-per-swap spread averages exactly 1.0, which fits one
    packet per swap with phase jitter rather than lost work.
  - **Recommended design:** keep the offset in the camera, but pick the eye (and the freeze pin) per
    PACKET: hook `sub_825A3FD8` on the game thread and set the eye from the parity of `packet+5560`;
    hook `sub_8259E050` (plays a packet, r3 = packet) on the main thread and record its serial, so each
    swap knows its eye by serial instead of by counting. Lockstep (pool of one packet) would also work
    but costs frame rate; its creation site is not found.
  - Caveat: on a ready-wait timeout the main loop draws a filler packet of its own, which also uses a
    serial (`packet+6748` = thread that took it). Unknown what it draws.
  - Check on a run: log LR once in the `sub_823F9B00` hook (expect 0x8249B588; another value = a second
    caller); log thread/packet/serial in the two new hooks and the last drawn serial at the frame end.
- **Window grabs include the ~8 px invisible borders** (`winshot.grab` uses the window rect, not the
  client rect). Any half-split or pixel measurement must crop to `client_box` first `[verified-numerically 2026-09-28]`.

- **SDK nightlies after 0.10.0 change guest atomics and fences** (`/gr` 2026-10-04, from the release notes `[reported 2026-10-04]`): `7f7c92e` (2026-09-30) makes `stwcx.` a `std::atomic` compare-and-swap; `ea222e9` (2026-10-01) requires SSE4.1 (both PCs have it); `bd833a2` (2026-10-02) adds real fences for `sync`/`lwsync`/`eieio`. The note suggested an A/B against the 60-90 ms "holds", but those holds are OUR freeze (`DK_FREEZE`), not a stall, so that test would measure nothing. Still worth knowing if a cross-thread race shows up (the packet queue is exactly such a place) `[hypothesis]`.

### 6b. Eye by packet, live on the dev PC (2026-10-12, `/lm`)

- **The eye bookkeeping works.** With `DK_EYE_BY_PACKET=1` (probe + SDK patch 08) every swap knows its eye from the packet it drew: `SWAPS L=R, same_eye_twice=0, gpu_lookup_miss=0` on the menu and in the car scene `[verified-live 2026-10-12, n=3 runs]`.
- **The camera is always built inside a packet's acquire..submit window:** `cam_in_packet=491, cam_outside=0` in the car scene `[verified-live 2026-10-12, n=1]`. No camera is built on the main menu at all (both 0), so the menu cannot test the eye offset.
- **Patch 08b (`DK_SBS_HOLD=1`) pairs cleanly:** `pairs_shown=1200, orphan_left=0, orphan_right=0, forced_right=0` `[verified-live 2026-10-12, n=1]`.
- ⚠️ **But a pair's two halves show different MOMENTS:** the hands sit in clearly different animation poses between halves, in B and in H, so the per-packet freeze is not holding the simulation between the two packets of a pair `[verified-live 2026-10-12, n=2 runs, by eye]`. `max_hold` reached 15.5 s once, so the pin may also stick. Open; the reader is diagnosing. Evidence: `dev-archive/recon/2026-10-12-eye-by-packet-dev-pc/`.
- **Menu route on the dev PC:** a fixed-time A on CONTINUE often lands while the menu is still fading in and is ignored; press, check the screen changed, retry `[verified-live 2026-10-12, n=3]`. The game **pauses when the virtual pad disappears** (pad process exits) `[verified-live 2026-10-12, n=1]`.
- **Music muted:** `SND_VOLUMEMUSIC` 0.7 → 0.0 in the save profile (`set_music_zero.py`, CRC kept valid, backup beside it) `[verified-numerically 2026-10-12]`; not yet heard.
- **Dev PC build environment rebuilt after the E: → D: move:** fresh configure of SDK and game (old build folders set aside as `*.old-E-paths-2026-10-12`); Condemned patch 02 reverted (it breaks configure on v0.10.0), include folders passed to the game build instead, as on the home PC. Scripts: `recon/2026-10-12-eye-by-packet-dev-pc/dk_*_build.bat`.

#### From the reader: 2026-10-12-lm-reader-eye-by-packet

Code: `staging/the-darkness-vr/eye-by-packet-2026-10-12/` (new `vr_viewport_probe.cpp` and SDK
patch `08-sbs-eye-from-the-game.patch`, on top of 07). Not built or run yet.

### 6c. Home PC: the bridge build, the developer menu, and two eyes that look different ways (2026-10-24, `/lm`)

- **The home PC's build now equals the dev PC's** (SDK v0.10.0 release + 01/04/05/06/07 + **08/08b/08c**, port = repo `port-project` with the fx2 probe) **plus the MCP Game Bridge³ and the dev-menu unlock** `[compile-verified 2026-10-24]`. Installed separately in the home PC's `build-home-bridge` folder (older builds untouched). Patch 09 (OpenXR per eye) is not on the home PC.
- **The bridge drives the game on this PC with no pad driver and no focus:** title → main menu → car scene, pictures from the engine's own frames `[verified-live 2026-10-24, n=6 runs]`. In the side-by-side build a bridge picture is **2560 x 720: both eyes at full size**, no letterbox.
- **Route that works unattended (home PC):** title ~48-51 s after launch (matched against a saved title picture; a colour count is fooled by the intro films), START once, then A every 4.5 s until the probe's log shows `cam_in_packet>0`; the level camera appears at ~75 s `[verified-live 2026-10-24, n=3]`. ⚠️ Matching the save notice and the main menu by picture did NOT work: the background drifts and glows (mean grey difference 9-22 on the right screen) `[measured 2026-10-24]`. ⚠️ The bridge's in-memory `log` is swamped by `[VP] PERSP` lines: read the log FILES for probe counters. Script: `staging/the-darkness-vr/bridge-2026-10-23/run_pair_test_bridge.py`.
- ⭐⭐ **The developer menu opens.** With `DK_DEVMENU=1`, **X on the main menu** reaches `cheat("cg_submenu('DevMenu')")` and DevMenu draws: Load Scriptlayer / Zones / Soakmode / Unlock all / CUSTOMIZE CONTROLS / CCTest `[verified-live 2026-10-24, n=3]`. Y does nothing. **Unlock all** opens EXTRA CONTENT with every item available (videos, comics); the save files were not rewritten by it `[verified-live 2026-10-24, n=1]`. **Zones** opens an empty list `[verified-live 2026-10-24, n=1]`. Not tried yet: the pause-menu doorway (`GAMEMENU2`: god mode, noclip, FreezeCam) and a `DK_DEVMENU_MAP` level jump.
- ⚠️ **The stereo pair is NOT one view from two eyes on the home PC.** In the car scene each half is steady, but the two halves look in clearly different directions (hands up near the face in the left half, low at the bottom in the right), far more than a 1.25-unit sideways step could do. **The same with the freeze off (O) as on (H)**, while the log says the bookkeeping is perfect (`same_eye_twice=0`, orphans 0, `frame_start_dt` 0.00 ms, `cam_in_packet` > 0; camera builds per frame 0:35k 1:5.6k 2:2k) `[verified-live 2026-10-24, n=1 run each, by eye]`. The shift measure reads 0 for 90% of pictures, which only means the halves do not line up at any small shift. The left half is also much brighter (washed out). So the freeze is not the cause. Candidates: the two packets render different viewports or cameras, or one eye's camera comes from a different camera build `[hypothesis]`. Pictures stay on the home PC (game content).

#### From the reader: 2026-10-24-reader-devmenu-unlock (folded from its report; the inbox file itself was lost in the drain)

- **Command executor:** `sub_8277B388(r3 = guest CStr*, passed by value and destroyed; r4 = const char* tag; r5 = 0)`. Finds `SYSTEM.CONSOLE` (0x82060ECC), runs the text through `sub_82782E28`, returns r3 = 1 if a console was found. ~170 callers `[inferred-static 2026-10-24]`.
- **`cheat()` calling convention:** r3 = front end, r4 = a CStr by value that the callee must destroy. Read from `sub_8236D420` (`cachecommand`, slot +264, same binder `sub_8236EB50`: copies r4 into this+43292 under the lock at this+468, then destroys r4) and from the retail stub `sub_8276AA20` (destroys r4). Registration table: `sub_8236D738` `[inferred-static 2026-10-24]`.
- Slot +268 (`docachedcommand`, `sub_8236D478`, via the shared thunk `sub_8277B980`) and +272 (`cg_backout`) both call `sub_8277B388` from inside a running script command, so calling it from inside `cheat()` is something the game already does. Slot +276 (`sub_8236D570`) runs no commands: it walks a list on this+24 and sets the byte at +4961 `[inferred-static 2026-10-24]`.
- **CStr is 8 bytes:** +0 vtable (0x82065568), +4 pointer to a data block (u16 header, characters from +2). Constructor from a C string `sub_821F86A8` (copies to the heap), copy constructor `sub_821F8918`, destructor `sub_821F8AD0`. Literals run with the tag "ConExecute" (0x82051210) `[inferred-static 2026-10-24]`.
- The front-end and console locks are recursive on the same thread (`sub_820C85A8`), so a nested run cannot deadlock `[inferred-static 2026-10-24]`.
- **Doorways** `[measured 2026-10-24, CubeWnd.xcr]`: main menu `space` / `GUI_BUTTON2` / `JOY_BUTTON_02` call `cheat("cg_submenu('DevMenu')")` (live: the pad's X); pause menu (`GAMEMENU_real`) the same keys call `cheat("cg_rootmenu('GAMEMENU2')")`. GAMEMENU2's God-mode entry runs `cmd_forced(godmode); cg_clearmenus()`; noclip and FreezeCam (`cl_toggledebugcamera();pause(1)`) likewise. DevMenu's Milestone pages run `cachecommand("cg_blackloading(); campaignmap(\"NY1_Chinatown\")"); cg_rootmenu("begin_loadtransform")`.
- **Switches** in `vr_devmenu_unlock.cpp`: `DK_DEVMENU=1`; `DK_DEVMENU_MAP=<map>` (main-menu doorway jumps to that level with the Milestone line); `DK_DEVMENU_MAIN_CMD=<text>`; `DK_DEVMENU_GAME_CMD=<text>` (e.g. `cmd_forced(godmode); cg_clearmenus()`). Every `cheat()` call logs a `[DEVMENU]` line (first 60).

## Facts read from the generated code

- `sub_825A3FD8` (acquire) loads the global serial at `0x82A6910C` (`lis r9,-32089; lwz r8,-28404(r9)`),
  adds 1, stores it back and into `packet+5560`, and returns the packet in r3, or **r3 = 0 when its
  wait times out** `[inferred-static 2026-10-12]`.
- Its three call sites: **0x820E21A4 and 0x820E21E0** in the game-thread function `sub_820E2058`
  (the second is a retry loop that spins until it gets a packet), and **0x820E3358** in the main loop
  `sub_820E2E50`: the filler, taken after the ready-wait (`sub_825A43B0`) returns nothing and enough
  time has passed `[inferred-static 2026-10-12]`. The filler is built on the main thread and played at
  once through the same path as a normal packet.
- Submit `sub_825A45A8(r3 = queue, r4 = packet)` has one call site, 0x820E2834, in `sub_820E2058`
  `[inferred-static 2026-10-12]`.
- **`sub_8259E050` (play, r3 = packet) is called up to twice per frame for the SAME packet**:
  0x820E37E8 or 0x820E3828 (r5 = 0 or 4), then 0x820E38D4 (r5 = 2) when flag bit 1 of `main+2752`
  is set. A per-call count is not a packet count `[inferred-static 2026-10-12]`.
- Drain `sub_825A4510` loops take-ready and calls release `sub_825A46A0(queue, packet)` from
  **0x825A4578**; the main loop calls the drain from 0x820E2F00 (start-up) and 0x820E323C (a mode
  change) `[inferred-static 2026-10-12]`.
- The camera build `sub_823F9B00` has no direct callers; its one known call is an indirect call at
  0x8249B584 (lr 0x8249B588) in `sub_8249B238`, called from `sub_823F8AF0`, which is itself only
  reached indirectly. **Whether the camera is built before or after the game thread's acquire is not
  established** `[hypothesis]`; the new probe counts `cam_in_packet` / `cam_outside` to settle it.
- The XE_SWAP ring packet carries only signature, front buffer, width, height
  (`xboxkrnl_video.cpp` VdSwap), so the eye cannot ride in the swap itself without a kernel change;
  hence the numbered table plus exported lookup `[inferred-static 2026-10-12]`.
- `d3d12_api.h` includes `<windows.h>`, so `GetModuleHandleW`/`GetProcAddress` are available in
  `command_processor.cpp` without a new include `[compile-verified 2026-10-12]` (syntax only, see below).

## The design as written

- Eye = parity of the packet serial (`DK_STEREO_PERIOD` packets per eye; even = left).
- The camera build takes the eye of the packet its thread holds (acquire..submit, thread-local);
  outside that window it takes global serial + 1.
- Freeze: pinned iff the packet being filled (after acquire) or the next one (after submit) is a
  second eye.
- The main thread records the serial it plays; the frame end enters `{swap number, eye, serial}`
  before VdSwap; patch 08's `IssueSwap` asks `dk_sbs_swap_eye(n)` before any early return, and the
  compose keeps the latest picture of each eye per half.
- Filler and drain need no special case: the filler is labelled by its own serial, drained packets
  never reach a swap. Both are counted.

## Checks done

- `vr_viewport_probe.cpp`: `clang++ -fsyntax-only -Wall -Wextra -std=gnu++23` (llvm-mingw 20260616,
  mingw target, the Darkness build's include list with D: paths): no errors, no warnings in the probe
  `[compile-verified 2026-10-12]`. Not an MSVC-target build and not linked.
- Patched `command_processor.cpp`: the same compiler, syntax only, with a stub
  `DXProgrammableCapture.h` (mingw lacks it): no errors; the unpatched file passes the same way
  `[compile-verified 2026-10-12]`.
- Patch 08 applies cleanly to the current post-07 SDK files and reproduces the edited files exactly
  `[verified-numerically 2026-10-12, n=1]`.

#### From the reader: 2026-10-12-lm-reader-dev-runner-and-hold-design

Runner: `staging/the-darkness-vr/eye-by-packet-2026-10-12/run_pair_test_dev.py`. Not run.

## Dev-PC facts found

- Hard-coded paths in `dev-archive/build-scripts`: `stereo_probe_run.py` and `looktest.py` point at
  `E:\the-darkness\build-local` (the old drive), `sbs_pair_test.py` defaults to the home PC's
  `C:\NonSteam\the-darkness\build-home-sbs`, `framerate_run.py` names the home path in its usage text.
  `winshot.py` and `padpress.py` have no paths. The runner uses `D:\the-darkness\build-local` and
  leaves those scripts untouched `[inferred-static 2026-10-12]`.
- **A save exists on the dev PC**: `Documents\darknessrecomp\B13EBABEBABEBABE\545407EE\00000001\DEFAULT`
  (Chapter1, Checkpoint, _profile), folder dated 2026-09-16. The SDK's default user-data root is
  Documents\<app name> (`rex_app.cpp`, `GetUserFolder()` = FOLDERID_Documents) `[measured 2026-10-12]`.
  So the dev route is the save route: title -> START -> A (save notice) -> START -> main menu
  (the 2026-09-18 dev chain), and an extra START on the menu does nothing `[reported]` (stereo_probe_run notes).
- `D:\the-darkness\build-local\darknessrecomp.toml` is windowed 1280x720, vsync off `[measured 2026-10-12]`.
- The runner's sideways-shift measure (best alignment of the two halves, +-40 px) recovered planted
  shifts of 10, -21 and 0 px exactly on synthetic pictures, reported with the opposite sign (it is the
  shift that lines the halves up) `[verified-numerically 2026-10-12, n=3]`.
- Open: whether `DK_CAM_EYE` shows on the main-menu 3D background at all; the 42 px was measured in the
  car scene `[hypothesis]`. The runner has `--scene car` for that.

## Hold design (same-moment pairs), text only

In patch 08's compose (GPU thread), using the eye and serial each swap already carries: keep
`shown_L`, `shown_R` and `pending_L`. A left swap goes to `pending_L` and the old pair is shown again.
A right swap whose pair number (serial / (2 x period)) matches `pending_L` commits both and shows the
new pair; a right swap without a match keeps the old pair (counted `orphan_R`); a second left replaces
the pending one (counted `orphan_L`); a no-eye swap shows mono and clears the pending one. With the
freeze, every shown picture is then L(s) + R(s+1) at one instant. Cost: one more texture, one more copy,
pairs refresh at half the swap rate. Switch `DK_SBS_HOLD=1`. Not written `[hypothesis]`.

#### From the reader: 2026-10-12-lm-reader-08b-hold-pairs

Patch: `staging/the-darkness-vr/eye-by-packet-2026-10-12/08b-sbs-hold-pairs.patch`, on top of 07 + 08.
Switch `DK_SBS_HOLD=1` (GPU side; needs `DK_EYE_BY_PACKET=1` in the game, else it is ignored).
Runner mode `H` in `run_pair_test_dev.py`. Not built or run.

- Pair number = packet serial / (2 x `DK_STEREO_PERIOD`); the DLL reads the same environment
  variable as the game. A left swap waits in a third texture; the right swap with the same pair number
  commits both; a right with no match keeps the old pair (`orphan_right`), and after 8 in a row
  commits the right alone (`forced_right`); a second left replaces the waiting one (`orphan_left`);
  a no-eye swap clears the waiting left. Logged as `[SBS] HOLD ...` every 600 swaps `[hypothesis]`
  until a run shows it.
- `git apply --check` passes against copies of the current SDK files (07 + 08 applied, which matched
  the 08 output byte for byte apart from line endings), and applying it reproduces the edited files
  exactly `[verified-numerically 2026-10-12, n=1]`.
- Syntax-only clang check (llvm-mingw 20260616, mingw target, stub `DXProgrammableCapture.h`): no
  errors, no new warnings in the patched lines `[compile-verified 2026-10-12]`.

#### From the reader: 2026-10-12-lm-reader-music-and-screen-effects

Static only: the decrypted image (`dev-archive/tools/xex_unpack.py` on `game-files/default.xex`,
scratch copy), the generated code, and the dev-PC profile file. Nothing launched.

## 1. Music: the save profile, `SND_VOLUMEMUSIC`, 0.7 -> 0.0

- **Place:** `Documents\darknessrecomp\B13EBABEBABEBABE\545407EE\00000001\DEFAULT\_profile` (3242
  bytes on the dev PC). It is a flat list of named options: entry = u16 0x0040, u16 type (0x0C float,
  0x0A int, 0x02 string), u32 name length, the name padded to 4 bytes, then the value. **Floats are
  little-endian. The first 4 bytes are a CRC-32 (zlib) of everything after them, stored big-endian.**
  A parser built on that layout reads all 98 entries and ends exactly at the end of the file
  `[verified-numerically 2026-10-12, n=1]`.
- **Value:** `SND_VOLUMEMUSIC` = 0.7 at file offset 0x6A. `SND_VOLUMESFX` = 1.0 stays (it is the only
  other volume; speech has no key of its own and is assumed to sit under SFX `[hypothesis]`).
- **Tool:** `staging/the-darkness-vr/eye-by-packet-2026-10-12/set_music_zero.py` (game closed; finds the
  key by name, sets 0.0, recomputes the CRC, keeps a timestamped backup). On a scratch copy it changed
  exactly the 4 CRC bytes and the 4 value bytes, and the CRC checks afterwards
  `[verified-numerically 2026-10-12, n=1]`. The real profile was NOT changed.
- **The game consumes it:** `sub_820E5730` (the settings-apply function, which also formats
  `r_anisotropy(%f)`, `r_vsync(%d)`... and runs them through `sub_8277B388`) looks up `SND_VOLUMESFX`
  then `SND_VOLUMEMUSIC` with `sub_8275CD80`, reads the float through vtable+444, and passes the music
  value to the object at app+2764 through vtable+236 `[inferred-static 2026-10-12]`.
- Not the SDK toml: its only audio switch, `audio_mute` (sdl_audio_driver.cpp), mutes everything
  `[inferred-static 2026-10-12]`.
- Unknowns: whether a bad CRC makes the game reset the profile (the script keeps it valid, so it does
  not matter), and whether level music objects (`CWObject_MusicVolume`, `CWObject_MusicFader`) can raise
  music above the master setting `[hypothesis]`. Proof is a run with music silent and effects audible.
- Fallback if the profile route fails: hook `sub_820E5730`'s call through app+2764 vtable+236 and pass
  0.0 `[hypothesis]`, not written.

## 2. Screen effects (VR rule): what exists and the switch for each

The engine is Starbreeze's XR engine. Its post-process (`sub_825E91D8`, named by the profiler string
`CXR_Engine::Engine_PostProcess`, r3 = the engine object) reads fields that the `xr_*` script commands
write. The commands are registered in `sub_825EC690` (r3 = the same engine object), handler per name
`[inferred-static 2026-10-12]`. `cheat()` is empty and there is no console, so the commands cannot be typed;
**the practical switch is a probe hook on `sub_825E91D8` that writes the field on r3 before the
original runs.**

| Effect | Evidence | Switch | Confidence |
| --- | --- | --- | --- |
| **Motion blur** | `MotionMapBlur` (used beside `PostProcess` in `sub_825E1D50`); `xr_ppmbmaxradius` -> float at engine+1212 (`sub_825EC5E0`); `xr_ppmbdebugflags` -> engine+1192, value<<6 (`sub_825EC5E8`). In `sub_825E91D8` a pass is enabled only if engine+1460 has 0x8 set AND engine+1192 has **0x40 clear**; engine+1212 later scales a blur vector. | Probe: on entry to `sub_825E91D8`, OR 0x40 into u32 engine+1192 and store 0.0 at engine+1212. | Fields and gating `[inferred-static]`; that this gate IS motion blur `[hypothesis]` |
| **Glow / bloom** | `xr_ppglowexp` -> engine+668, `xr_ppglowscale` -> engine+684..692 (RGB), plus bias/gamma/zone/center handlers. | Probe: glow scale 0,0,0 at engine+684. Bloom is not on the rule's list; leave on unless it smears. | `[inferred-static]` |
| **Auto exposure** | `XREngine_Histogram`; `xr_pptoggledynamicexposure` toggles bit 0 of engine+656 (`sub_825EC5C8`); `xr_ppdebugflags` writes value<<2 into engine+656. | Not a screen-painted effect; leave. | `[inferred-static]` |
| **Colour table and tone curve** (not an effect to switch off: it is the level's own look) | Final pass, pixel shader C57519CE18756580: scene and glow squared, `1 - exp(-k*x)`, square root, then two lookups in a 324 x 18 table = 18 slices of 16 x 16 with a one-texel border. The table is made with FDC5E32EC6045BE1, 37AC93F53126ABB7 and 54D655FC471D594A (`pow(abs(x + c255.x), cc_gamma) + cc_blacklevel`). Fields, written by the `xr_cc_*` / `xr_ppexposure*` / `xr_pplevelsmoderate` handlers: gamma +608, black level +624, cable profile +640, exposure flags +656, exposure exp +724, scale +736, contrast +748, saturation +752, exposure black level +756, levels moderate +768. In NY3_Mansion: 1, 0, 1, 2, (1.05 1.05 1.2), 0.75, 1, 1, 0, 0.4. | None needed. Drawn larger than the console's size the table must be read texel for texel, or its border tints the blacks: SDK patch 21, `modding-notes/2026-12-24b-the-wrong-blacks-were-the-colour-tables-border.md`. | Fields `[inferred-static 2026-12-24]`, values and shaders `[measured 2026-12-24]` |
| **Lens flares** | `xr_flares` -> bit 0x40000000 of engine+228 (`sub_825EC000`); `XR_FLARES`, `CXR_Model_Flare`, `SPECIAL_DEFAULTLENS`. | Probe: clear 0x40000000 at engine+228. | Field `[inferred-static]`; effect on screen `[hypothesis]` |
| **Hurt / low-health screen** | Shaders `XREngine_RadialBlurHurt`, `XREngine_GaussClampedHurt`, `XREngine_RadialBlurInvert`; colour-correction `CC_Hurt`, `CC_Hurt_Tunnel`; `DamageBreath1-3`. Picked in `sub_821570E8` (the client screen pass, 5349 lines) when an amount lerped from field +1712 of the struct in r24 exceeds 0.0001. Script command `hurteffect(n)` (handler 0x824016B0 -> client vtable+1156 -> `sub_823FDFD0`, which stores registry int `CL_HURTEFFECT`). | **BUILT in b016 (2026-11-06):** hook on `sub_82125088`, the per-tick update that eases clientdata+1712 toward a health-driven target (prev kept at +1716; client data = player object +396). The only readers of +1712 are `sub_821570E8` (3 sites) and `sub_821C5C00`, each drawing only above 0.0001 (float 0x8209DDDC); the respawn reset `sub_821A38C0` writes 0.0 (0x8209DCBC), `sub_821A4820` only copies. Zeroing +1712/+1716 after the update = no hurt pass. `CL_HURTEFFECT` is written by `sub_823FDFD0` and read by nothing found (the string has no other reference). Switch: `DK_VR_SCREEN_FX_OFF=1`, live `fx.hurt_off`. | Readers, writers and gate `[inferred-static 2026-11-06]`; `[compile-verified 2026-11-06]`; that it removes what Tefa sees `[hypothesis]` |
| **The Darkness speaking** | Shader `XREngine_RadialBlurInvert`, colour table `CC_DarknessVoice` (template keys `DARKNESSVOICE_CC`, `DARKNESSVOICEMIN`). An amount at clientdata+4376 (0..1) and flags at +7264 (bit 1 rising, bit 0 holding), eased once a tick by `sub_821A65D8`, set from the voice's level in `sub_821CED18`; read by the client screen pass `sub_821570E8` at two sites. Three more full-screen passes and two more picture copies: 1.0 ms of the card per eye, street 72 -> 63 eye pairs a second. | **BUILT in b157 (2027-01-01, DRK-105):** `vr_voice_fx.cpp` wraps `sub_821570E8`: amount and flag bits read 0 while it runs, put back after (`fx.voice_off`, on by default). In its place a head-fixed dark frame of our own (`veil.*`, SDK patch 29). Note `modding-notes/2027-01-01d-drk-105-...`. | Fields `[inferred-static 2027-01-01]`; the cost and the switch `[measured 2027-01-01, pretend headset]`; not worn |
| **Blood** | Profile option `GAME_BLOOD` = 1.0; `CXR_Model_BloodEffect`, `CWObject_BloodEffect`, `hitEffect_blood01`. | These look like blood IN the world (gore), which the rule keeps. No on-screen blood-splat texture name found. | `[hypothesis]` |
| **"Focus frame"** | Profile option `FOCUSFRAME_ENABLED` = 1.0; `CXR_Model_FocusFrame`; GUI `GUI_Focus_Bar/ArrowUp/ArrowDown/Dropshadow`. | Profile value 0.0, same CRC rule as the music. What it draws is not known: a HUD frame is the guess. | `[hypothesis]` |
| **Darkness vision** | Script commands `cl_darknessvision(0)` / `(1)`, referenced from 7 functions (`sub_82114C70`, `sub_8214D938`, `sub_82193428`, `sub_822A7F00`, `sub_822AC800`, `sub_822B3510`, `sub_822B6D30`). | It is a gameplay ability (seeing in the dark), not a pure filter; switching it off changes play. Its tint and edge distortion need a look in the game before deciding. Tefa's call. | `[inferred-static]` that the toggle exists |
| **Distortion** | `CXR_VBOperator_FP20_Distort` ("Distortion magnitude."): a per-surface vertex operator, so in the world (heat haze, Darkness tendrils), not on the screen. | Keep. | `[hypothesis]` |
| **Depth of field** | Only `DOFA`/`DOFB`, which are keywords of the effects-model parser (`sub_824DD3D8`, beside WIDTHNOISE, VELOCITY, SHADER...). No DoF post pass found. | Probably none. | `[inferred-static]` |
| **Film grain** (the leftover difference in held pairs) | No grain/noise post-process name found; `SPECIAL_RAND_02..04` textures and particle noise exist. | Not located. Next step: a GPU dump of the final pass. | `[hypothesis]` |
| **Camera shake** | `CameraShake` string at 0x82093490, no direct reference found (probably a table entry). | Not located. | — |
| **Vignette / chromatic / fisheye** | No names found. | Probably none. | `[hypothesis]` |

## What to build next (not written)

A probe hook on `sub_825E91D8` with switch `DK_VR_SCREEN_FX_OFF=1`: before the original, set engine+1192
|= 0x40, engine+1212 = 0.0, and clear 0x40000000 at engine+228, logging the old values once. Proof is a
side-by-side picture with and without it while turning (motion blur shows as smearing on a turn).

#### From the reader: 2026-10-12-lm-reader-b-run-read-and-fx-hook

## The B run (eye by packet), as relayed by the live session

Main menu, `DK_EYE_BY_PACKET=1`: `[VP] SWAPS L=900 R=900 same_eye_twice=0 gpu_lookup_miss=0`;
`cam_in_packet=0 cam_outside=0`; `[VP] FREEZE pinned_frames=0` with `[VP] PACKETS pinned_packets=883`
`[reported]` (numbers from the coordinator, not read by me).

- **Swap eyes are exact on the menu:** every swap was labelled by its packet, the eyes alternate
  perfectly, and the GPU side found every swap in the table `[reported]`.
- **No camera builds on the menu** (`sub_823F9B00` never ran), so `DK_CAM_EYE` cannot move anything
  there. **The menu cannot test the eye offset; the car scene (CONTINUE) or gameplay must.**
  `[reported]` counts; the conclusion `[inferred-static]`.
- **`pinned_frames=0` is expected in B.** `pinned_frames` is the step-5 counter. It only counts in
  the per-frame freeze at the frame end, which is skipped when `DK_EYE_BY_PACKET=1`
  (`if (!ByPacket() && stereo.freeze ...)`). In B the freeze is counted by `pinned_packets` (883,
  about one per pair) `[inferred-static 2026-10-12]`. Whether the clock was actually HELD shows in the
  same `[VP] FREEZE` line's `pinned_calls` (clock reads answered while pinned) and `max_hold`. In B
  both should be well above 0. If `pinned_calls` is 0, the pin is set but nobody reads the clock while it is.

## Screen-effects hook (`DK_VR_SCREEN_FX_OFF=1`)

`staging/the-darkness-vr/eye-by-packet-2026-10-12/vr_viewport_probe_fx.cpp` = the installed probe
(byte-identical copy) plus a hook on `sub_825E91D8` (engine post-process, reached only through the
function table, as the camera-build hook is). Before the original it ORs 0x40 into engine+1192,
writes 0.0 to engine+1212 and clears 0x40000000 at engine+228. It logs the values it found, up to
5 times, including whether the motion-blur gate (engine+1460 & 0x8) was on
`[compile-verified 2026-10-12]` (syntax only, see the probe notes). Whether it removes visible motion
blur and flares: `[hypothesis]`.

Runner: `run_pair_test_dev.py NF --scene car --turn` (N = flat, no switches; F = flat +
`DK_VR_SCREEN_FX_OFF=1`). It takes pictures in bursts with the right stick held and centred, and reports
median sharpness (mean horizontal gradient) for each. The metric drops from 48.4 to 5.4 on a synthetic
9-px horizontal blur `[verified-numerically 2026-10-12, n=1]`.

- ⭐ **With the corrected freeze (probe fx2 + SDK 08c), a pair is ONE moment from two viewpoints.** H run in the car scene: `[VP] PAIRS frame_start_dt mean=0.00ms max=0.00ms`, pairs=1291, fillers repeated (418), no orphans; by eye the characters hold the same pose in both halves and only the viewpoint shifts `[verified-live 2026-10-12, n=1 run, by eye + log]`. `capped=31` pins hit the 250 ms cap; `PINCALLERS` is dominated by 0x820CB6F0 (43.9 M, the free-packet wait the reader expected). The sideways-shift measure still scores 57% "one eye" on these bright, washed-out pictures, so it under-reads here `[hypothesis]`. The B and O runs never left the menu (route still flaky). Evidence: `recon/2026-10-12-eye-by-packet-dev-pc/fx2-*`.

#### From the reader: why pairs were two moments

## What the live run showed `[reported]` (coordinator, dev PC, 08+08b+fx probe, car scene)

B: swaps L = R, `same_eye_twice=0`, `gpu_lookup_miss=0`, `cam_in_packet=491 cam_outside=0`; camera
builds per frame end 0:1609 1:190 2:1 over 1800 frames; `pinned_calls=59.5M`, `max_hold` up to
15473 ms. H: `pairs_shown=1200`, no orphans. **By eye, the two halves show the hands in different
animation poses: two moments, not two eyes at one moment.**

## Causes read from the code

1. **The pin stalled the queue waits, and fed the stall to the second eye.** `sub_825A3FD8` (acquire)
   waits for a free packet in a loop that polls the clock through `sub_820CB6C0` (a caller of the
   clock `sub_828A7DB8`) until a deadline (`loc_825A40C0`) `[inferred-static 2026-10-12]`. The step-6
   pin was GLOBAL and ran from the first eye's submit through the second eye's acquire. Under it
   every poll advanced one 20 ns tick, so the wait spun until a packet freed up, and every poll moved
   the fake time forward. 59.5M pinned reads = 1.19 s of fake time. Holds of 15 s fit
   `[reported]` numbers; the mechanism is `[inferred-static]`. The spin also slowed the game thread,
   which is why most frame ends had no new camera.
2. **The hold value was the LAST reading of the first eye's frame, not its first.** Even without the
   spin, the second eye simulated a step as long as the first eye's whole frame took to build (tens
   of ms on the dev PC) `[inferred-static]`.
3. **Filler packets share the serial counter.** With 1609 of 1800 frame ends having no camera build,
   most swaps were probably the main loop's own FILLER packets (`sub_820E2E50`, acquire at lr
   0x820E3358), drawn on the main thread at another moment. Pairing by serial parity paired game
   packets with fillers `[hypothesis]`. Check: `[VP] PACKETS ... filler L= R=` in the B log.
4. Not excluded: animation that advances by a minimum step per frame even at dt = 0, or that reads a
   frame counter. The dossier has one engine clock (`sub_828A7DB8`, 47 callers, measured 2026-09-18),
   but a dt clamp would not show in a clock count `[hypothesis]`.

## fx2 (`staging/.../eye-by-packet-2026-10-12/vr_viewport_probe_fx2.cpp`, 1089 lines)

Only with `DK_EYE_BY_PACKET=1`:
- **Eyes and pairs count game packets only** (`g_game_seq`, incremented at the game thread's acquire).
  A swap that shows a filler is labelled **-4 = repeat the last pair**. That label needs the new SDK
  patch `08c-sbs-repeat-on-filler.patch`; with `DK_SBS_SKIP_FILLERS=0` a filler takes the last game
  eye instead. The swap table now carries the GAME sequence number, so 08b pairs game packets only.
  Tag encoding is eye + 8 (was + 2) so -4 fits; both ends are in the probe.
- **The freeze touches the game thread's clock only**, from the submit of a first-eye packet to the
  submit of its second-eye packet. It is never applied inside the acquire wait (`t_in_queue_wait`), and
  it lets go after `DK_FREEZE_CAP_MS` (default 250).
- **It hands back the first eye's FRAME START** (the first game-thread clock read after the previous
  submit) +1 tick per read. With `DK_FREEZE_EXACT=0` it keeps the old "latest reading" rule. ⚠️ Exact
  mode lets the game thread's clock step BACK by up to one frame at the start of a second eye. Timers
  that stored a later reading from the first eye's frame will see that `[hypothesis]`; watch for
  stalls or glitches.
- **New log lines every 300 swaps:**
  - `[VP] PAIRS game_swaps= filler_swaps= pairs= frame_start_dt mean= max= | pins= capped= pinned_calls= exempt_wait_calls= max_calls_in_one_pin=`.
  - `[VP] PINCALLERS 0xLR:n ...` (which callers read a pinned clock; a frame limiter spinning would dominate).
  - `[SBS] filler swaps repeated=` (08c).
- **What proves the fix:** `frame_start_dt` mean and max near 0 ms (a few 20 ns ticks) with
  `DK_FREEZE=1`, against roughly one frame (tens of ms on the dev PC) with `DK_FREEZE=0`. `capped`
  should be 0 and `max_calls_in_one_pin` should be small (thousands, not millions). Then the picture:
  hands in the same pose in both halves, shifted sideways only. If `frame_start_dt` is ~0 and the
  poses still differ, cause 4 is real.
- Syntax-only clang check (llvm-mingw, mingw target, `-Wall -Wextra`): no errors, no warnings
  `[compile-verified 2026-10-12]`. 08c applies to copies of the current SDK files (07 + 08 + 08b)
  and reproduces the edit exactly `[verified-numerically 2026-10-12, n=1]`; it passes the same syntax
  check `[compile-verified 2026-10-12]`.
- ⚠️ 1089 lines is past the 800-line soft limit: before the next addition, split the queue/eye/freeze
  code (steps 6 and 8) into its own file, move-only.

## The game pauses when the virtual pad disconnects `[reported]`

When the process that owns the virtual pad (vgamepad) exits, the game sees the controller
disconnect and pauses. Any driver must keep one pad alive for the game's whole life: create it before
the launch and only release it after the game has closed. `run_pair_test_dev.py` does this within one
run (its pad lives until the script exits, after `close_game`). Separate scripts that each make their
own pad and exit mid-session will pause the game.

## 6c. Seeing and driving the running game from outside, and OpenXR per eye from the SDK (2026-10-23)

A private remote-control layer for sessions (pictures, log, a virtual pad) is now compiled into our dev-PC build;
its code and notes live in the private `staging` repo until the tool is public. The engine facts it rests on, read
from the SDK source `[inferred-static 2026-10-23]`, belong here:

- **Frame pictures without the window:** the SDK has `D3D12Presenter::CaptureGuestOutput(RawImage&)` (the xenia
  screenshot path). It reads back the guest's latest finished frame through its own command list and fence, from any
  thread, reached by `runtime()->graphics_system()->presenter()`. Pixels are R8 G8 B8 X8. It never touches the
  window, so it avoids the stale screen copies met on 2026-09-21.
- **An extra pad, from the port:** `RuntimeConfig::input_factory` can be replaced in `OnPreSetup` (ReXApp sets the
  default first, then calls the hook), so the port can build `CreateDefaultInputSystem()` and `AddDriver()` one more
  `InputDriver`. A device marked `synthetic` feeds guest user 0 without taking an ordinal
  (`InputSystem::RefreshDevices`), so a real pad stays player one; states are merged (buttons OR, larger stick).
  Menus that read `XInputGetKeystroke` need the driver to queue key events too.
- **Focus:** nothing in the SDK pauses on focus loss (`OnLostFocus` only calls an empty hook); only the real-pad
  drivers care (SDL needs `input_background_events`, patch 04). A driver living inside the port is read whatever
  window is in front, and it exists from start-up to shutdown, so it cannot cause the disconnect pause above.
- **Log:** `rex::AddSink` (from `OnPostInitLogging`) takes an extra spdlog sink.
- ⚠️ **Building the game rebuilds the shared SDK** in `D:/condemned-2-vr/src/rexglue-sdk` when its tree changed. The
  2026-10-23 dev-PC build therefore also carries **SDK patch 09 (OpenXR per eye, off unless `DK_XR=1`)** and the
  **LLVM-MinGW 23.1.1** compiler (2026-10-15), neither ever run in The Darkness. If its first run misbehaves, those
  two are suspects too; the previous four files are in `build-local/_backup-2026-10-23-before-bridge/`.

**SDK patch 09 (from `/pd condemned-2-vr`, 2026-10-15, folded in from the inbox):** `condemned-2-vr/patches/
09-rexglue-sdk-openxr-per-eye.patch`, on top of 07-08c. `DK_XR=1` (with `DK_SBS=1`, best `DK_SBS_HOLD=1`) sends each
committed pair to OpenXR as one frame; simulator test 1,500 frames, no draw errors, each eye on its own side
`[verified-live 2026-10-15, n=2]` (a test program, not a game). For full use the game exports two optional
functions, `dk_xr_pair_sample(pair, &id)` and `dk_xr_eye_fov(float[4])` (Condemned 2's: its `vr_head_pose.cpp`);
without them the picture stays fixed to the face with the headset's own field of view. This covers the output half
of the `[PD] OpenXR submission per eye` row; replacing P with the headset's per-eye projection is still open.
**2026-10-25: patches 09 / 09b applied on the home PC (cleanly on top of 08c) and RUN in the real headset** with the game side `vr_xr_head.cpp` (the head turns the camera rows in `sub_823F9B00` before the eye shift; `dk_xr_eye_fov` exports 0.9336 x 0.5252): in VR, 42,300 headset frames, 0 draw errors `[verified-live 2026-10-25, n=1]`, but the head turn curves, the eyes are off sideways and up-down, and the controls lag (modding-notes 2026-10-25-first-headset-run).

## 6d. ⭐⭐ The view buffer's rows, measured: right, DOWN, forward, position (2026-10-28, `/lm`, OpenXR simulator)

**Supersedes** every "+0 forward, +16 right, +32 up" in §6 above (2026-09-18 to 2026-10-25). `sub_823F9B00`'s output
buffer (r4) is **+0 right, +16 screen-DOWN (minus up), +32 forward, +48 position**, 16-byte rows, xyz in the first three
floats `[verified-live 2026-10-28, simulator, n=1 run per head pose, three runs]`. Full note:
`modding-notes/2026-10-28-the-camera-rows-were-named-wrong.md`.

- **How:** the 2026-10-25 headset build run on the OpenXR simulator, driven to the opening car scene by the bridge; the
  simulated head set to straight / yaw 30° / pitch 20° / roll 20°, one engine frame each through the bridge. With the old
  names a yaw ROLLED the picture, a nod PANNED it and a tilt NODDED it (each rotation one axis off: that is the "pans in a
  curve" of the first headset run). With rows renamed right/up/forward the yaw was right but the nod and the tilt went
  the wrong way, which only a flipped up axis does (a mirror would flip two of three, and the turn is about that axis).
  With minus the +16 row as up, all three go the right way (the tilt measured as a 20° turn of the picture, the right way).
- **The eye shift follows:** `DK_CAM_EYE` along +16 had moved the eyes apart VERTICALLY, not sideways: that is the
  2026-10-24 "two eyes look different ways" pictures `[hypothesis]`, consistent, not re-run at the same moment. Along +0
  the halves are a sideways pair, and the first eye of a pair (sign +1, even serial, the LEFT half) must be shifted
  MINUS e along right, or the left half is the right eye's view (it was) `[verified-live 2026-10-28]`.
- **Why 2026-09-18 got it wrong:** the one-shot log printed one unit row and called the layout confirmed; a unit vector
  proves the row is an axis, not which. That day's value (−0.03, 0.95, −0.32) for +16 reads as the DOWN vector of a camera
  pitched at the hands in a Y-down world (or the up vector in a Y-up world: the sign is what the live test settled).
  The free-camera reading in §6 ("+8880 forward, +8896 right", from `sub_823FABC0`'s inputs) is most likely the same
  mistake with the input names; not re-checked.
- **The simulator is the instrument for this class of fault:** a known head pose in, an engine frame out, no headset, no
  Tefa; `staging/the-darkness-vr/xr-sim-2026-10-28/` (launch, shot, compare scripts).
- Not established: whether the car scene's camera is genuinely on its side at the moment `into_level` lands (all three
  runs' first pictures were rolled 90° with the head straight, and the first build's rows say the camera's down vector was
  horizontal `[inferred-static 2026-10-28]`); a `DK_XR_HEAD=0` control would settle it.

## 6e. Motion-controlled hands: what the program and the shader template say (2026-10-28, static, first look)

Tefa's ask: hands (and later arms, body) that follow the motion controllers. First static pass, all `[inferred-static
2026-10-28]` unless marked; nothing run.

- **The game has hand IK of its own, with a switch.** The strings `DISABLE_HAND_IK`, `DISABLE_CHAR_PLAYER_IK` and
  `DISABLE_CHAR_DARKLING_IK` (0x82064F1C / 0x82064EE8 / 0x82064F00) are read by exactly one function, **`sub_821B22E0`**
  (xref n=1 each). It is a big initialiser (fills a run of 4x4 identity-shaped matrices at `this+32..`, then looks the
  keys up through the registry reader `sub_8275CE18`, the same one the camera build uses) and packs the answers as bits
  into a flags word at **`this+1856`** (player IK into the top bit, hand IK into bit 2 from the top, `rlwimi`), then calls
  `sub_821B3258`. Whatever reads `this+1856` is the IK code; the solver and its target (where the hand is told to go)
  are not found yet. A working game IK that already aims a hand at a target is the cheapest lever there is for "hand
  follows controller": give it the controller pose as the target.
- **Skeleton classes:** `CXR_Skeleton`, `CXR_SkeletonInstance` (RTTI name at 0x82062E4C, referenced by seven functions:
  `sub_8212B238 sub_82143BD8 sub_821CED18 sub_821D4BC8 sub_822EF998 sub_8268FF08 sub_826D4BA8`), `CXR_Anim_Base /
  _Sequence / _SequenceTracks / _Keyframe`, `ANIMGRAPH2` (`AnimGraphs/AG2DarklingPlayer`), `LAYER_BONEBIND`,
  `SKELETONSCALE`. Models attach things to bones through **`ATTACHPOINTS`** (read by `sub_82422978`, with `NODES`,
  `NODEINDICES`, `CLOTH`): the weapon-in-hand attachment lives there.
- **How bones reach the vertex shader** (`System/Gl/VP.xrg`, read directly `[verified-live 2026-10-28, from the file]`):
  a **matrix palette** at dynamic constant base `$MP`, **three constants per bone** (rows of a 4x3 model-to-animated-model
  transform, `c[A0.x+$MP+0..2]`, up to four weights per vertex, `MWComp1..4`), or a **quaternion form** (`MPQuat`, one
  constant per bone, unpacked to a matrix in the shader). The bone index comes from the vertex (`@V_MI`) times
  `c[$BASE+8].w = 2*255.0001`. The numeric `$MP` base is not in the template (the Xenon shaders are precompiled in
  `ProgramCache.xpc`; the 2026-09-16 decode can read it off a skinned shader). `sub_82248A78` writes only c0-c7; the
  palette writer (variable index, a loop) is a different function, not found yet.
- **So two levers exist, cheapest first:** (a) the game's own hand IK target; (b) the skeleton instance's bone transforms
  just before the palette is built. Either needs the controllers: SDK patch 09 samples only the head
  (`rex_xr_sample_head`); a `rex_xr_sample_hands` is SDK work shared with Condemned 2.
- **Second pass (Fable, later the same day), the constant side mapped a little further** `[inferred-static 2026-10-28]`:
  the vertex constants' host shadow is at **`RC+1920`** (16 bytes per constant; a dirty mask word sits just before it,
  `sub_82248A78` sets bits 62-63 of it for c0-c7). The pre-draw commit `sub_82249488` calls `sub_82248A78` (c0-c7),
  `sub_82248C80` (the shader program choice: reads eight per-stage flag bytes at `RC+16944..16951`, loads the bone-index
  multiplier 510.0002 from `0x8209DE9C`, calls `sub_8224DC70` twice for a program key) and `sub_82249250` (clip planes).
  `sub_82248C80` → `sub_8224A2E8` fills **eight 3-constant slots** from per-slot pointers (a 48-byte 4x3 each, `memcpy` =
  `sub_82899BF0`, or zeros): texture matrices and the like, **not** the bone palette. No function in the generated code
  scales a count by 48 bytes, so the palette is not copied with one `memcpy` per table: it is either copied bone by bone
  from somewhere not yet read, or handed to the GPU as a vertex-constant block through a command packet rather than the
  shadow. **Next, and probably faster than more static reading:** hook `sub_82249488` (the pre-draw commit) in a flat
  run, and on a draw whose program key is a skinned one dump the shadow above c7 and the packet stream; where the hand's
  matrices land will be visible, and the writer can be found from the dirty bits it set. The IK side: `sub_821B22E0`
  is called only from `sub_821A3228`; the flags word `this+1856` is the thread to pull for the solver.
  The unpacked program for this PC is at `D:/the-darkness-build/unpacked/default.bin` (game content, off git).
- ⭐⭐ **FOUND LIVE (2026-10-28 evening, simulator, Tefa's post-crash checkpoint): the bone palette is at c96, three
  constants per bone, a 4x3 each (rows = the three rotation rows with the translation in .w).** `vr_skin_probe.cpp`
  (`DK_SKIN_PROBE=1`, hooks the pre-draw commit `sub_82249488` BEFORE the original, reads the shadow at
  `*(RC+15748) + 1920 + 16*i`) dumped c8..c135 at twelve commits in the level: in every one the orthonormal 3-constant
  groups start at **c96** and run on in steps of three (96, 99, 102, 105, 108, ... to the window's end at c135, so the
  table is at least 13 bones long and most likely runs to c255 = 53 bones); the values change between dumps the way
  animated bones do (one bone's first row swung from (0.75, −0.63, 0.21) to (0.42, −0.90, 0.07) across the dumps)
  `[verified-live 2026-10-28, n=12 dumps, one run]`. Before the level, c8..c10 hold only the `$BASE+8/+9` constants
  (0, 1, 0.5, 510 and 2, 0, 0, 0): a dump trigger of "anything non-zero" fires in the menus, "16 or more non-zero
  constants" does not. ⚠️ The 64-bit word at the shadow's +0 is NOT a per-constant dirty mask: it reads all-zeros or
  all-ones only `[measured 2026-10-28, 1.5 M commits]`, so "find the writer by its dirty bits" is dead; the writer is
  still unknown and, for the hands, no longer needed.
  **The lever for milestone 3 (hand follows controller):** in the same hook, before the original commit, overwrite bone
  b's three constants (c96+3b .. c96+3b+2) with the controller's pose expressed in the arms' model space. **Which b is
  the hand:** not known; find it live by perturbing one bone per run (`DK_SKIN_BONE=<b>`, e.g. zero its rotation rows)
  and looking at the picture through the bridge, no headset needed. Which draws are the arms: also not yet told apart
  (every dump with a table was in the level; a per-draw program key from `sub_82248C80` would do it).
  Analysis script: `staging/the-darkness-vr/xr-sim-2026-10-28/skin_dump_analyse.py`.
- ⭐⭐⭐ **FOURTH PASS, LIVE (2026-10-28 evening, simulator): THE GAME'S OWN HAND IK TAKES A POINT OF OURS, AND THE
  FIRST-PERSON HAND REACHES FOR IT.** Note: `modding-notes/2026-10-28-the-hand-goes-where-we-point.md`. The reader's
  static passes (verbatim: `dev-archive/recon/2026-10-28-hand-ik-sim/2026-10-28-reader-hand-ik-solver*.md`) found:
  - **Correction to the switch bits above:** in the flags word at `IK+0` the top bit `0x80000000` is the DARKLING IK,
    `0x40000000` the PLAYER IK, `0x20000000` the HAND IK `[inferred-static 2026-10-28, reader]`. The IK object is
    `ClientData+4384` (`ClientData = *(CWObject+396)`; `sub_821B22E0` builds it from the `CWO_Character_ClientData`
    constructor `sub_821A3228`); the earlier "r7 of `sub_821CED18`" reading was wrong.
  - **The solver:** `sub_821EE4E0(solver block IK+32, skeleton, skel instance, target 4x4*, ..., sway vec3*)`, one generic
    two-bone routine; the byte at `IK+40` picks the chain: 0 = bones 18-19-21 (+23, the grip) = hand chain A, 1 = bones
    13-14-16 (+22) = hand chain B, 4-7 legs, 8/9 the arms for the character IK `[inferred-static 2026-10-28]`.
  - **The explicit-target path:** `sub_821BF988(ik, skeleton, skel instance, world, character)`: when `IK+0` has
    `0x00100000` (A) / `0x00200000` (B) it solves the arm so the grip bone lands on the vec3 at `IK+1864` / `IK+1892`
    (floats `+1876/+1880` = a blend time, `+1884` = 0.75; B: `+1904/+1908`, `+1912`), rotation from the animated bone 21/16
    at `SI+36`; it returns 1 and the normal animation-driven hand IK (`sub_821B8300`) is skipped. The game sets the
    points with `sub_821BF880(ik, pointA, ?, pointB)` (flags `|= 0x100000|0x400000`, and `0x200000|0x800000`), from a
    game object that answers message `0x34F4` with two world points. The blend (`sub_821BC360`) runs at 5 x frame time
    with per-hand state bytes at `IK+1448/1450` (0 off, 1 in, 2 out, 3 held) and weights at `+1452/+1456`.
  - **The palette writer, found at last:** `sub_8224AB18`, called from `sub_82248C80` in the pre-draw commit; reads a
    per-draw descriptor `*(attr+640)` (+0 = array of 64-byte 4x4 bone matrices, +4 = u16 remap or null, +8 = bone count,
    capped at 52), writes c96..c251 (the byte at `RC+26` = 96, shadow offset +3456 = 1920 + 16*96) as three constants per
    bone, each a COLUMN of the 4x4 (so the translation lands in .w), verbatim, no multiply: the palette is in the source
    matrices' space, bone-to-world by the live numbers. **It re-uploads only when the descriptor pointer differs from the
    one cached at `RC+17192`** `[inferred-static 2026-10-28]`, which is the likely reason the shadow nudge below worked
    for three minutes and then not at all `[hypothesis]`.
  - **Live, build b004 (`vr_hand_ik.cpp`, hook on `sub_821BF988`'s entry, bridge vars `ik.*`):** writing a camera-relative
    point into `IK+1864` with the flags set makes the first-person hand swing into view and reach for that point, and it
    follows the point wherever it is put (four places tried); off, it blends back. Only one of the six IK objects seen
    moves the player's hand (0xD9CD95B0 in that run; the durable test is the ClientData vtable at `*(u32*)(ik-4384)`:
    `0x82062190` most likely the playable player, `0x82064FD0`/`0x82065040` NPCs, per the reader, not checked live)
    `[verified-live 2026-10-28, simulator, n=1 per point/object]`. **Milestone 3 of the plan, by the game's own IK: no
    bone index needed.** Hand B is the other hand (mostly out of view in the car pose). Left/right not yet told apart.
  - **The shadow nudge (build b003, `skin.bone` through the bridge):** worked once (bone 48 moved the sleeve-and-hand
    most; bones 1-14, 30-36, 43-52 all did something) and then stopped for every bone; slots above the drawn object's
    bone count hold stale values (my own accumulated shifts). Parked; the IK route replaces it.
  - ⭐⭐⭐ **FIFTH PASS, LIVE (same evening, simulator): THE MOTION CONTROLLERS DRIVE BOTH HANDS.** SDK patch 10
    (`dev-archive/sdk-patches/10-xr-hands.patch`: an OpenXR action set, `rex_xr_sample_hands`, grips located with the head
    sample) + `ik.src=1` in `vr_hand_ik.cpp` (grip relative to the head, into head axes, along the head-turned camera rows,
    39.37 units per metre). A controller at the test point's place lands on the same world point to 0.1 unit; moving the
    right controller moves the right hand the same way; the left controller drives the left arm
    `[verified-live 2026-10-28, simulator, n=1 per pose]`. **Chain A (bones 18-19-21) is the RIGHT hand, chain B the
    LEFT** `[verified-live 2026-10-28, n=1]`. The hand keeps the animation's rotation (position only). ClientData vtables
    seen: 0x82061FE0 ×4, 0x82064FD0 ×2 (0x82062190 not seen). ⚠️ The simulator's controller command measures posY from
    head height (control profiles `routes/the-darkness/KNOWN.md`). Note: `modding-notes/2026-10-28-the-hand-goes-where-we-point.md`.
  - ⭐⭐ **SIXTH PASS, LIVE (same evening, simulator): THE HANDS TURN WITH THE CONTROLLERS.** The target is built on
    `sub_821BF988`'s stack (rows from the animated hand bone at `*(SI+36)+1344` (bone 21) / `+1024` (bone 16), position
    from IK+1864/1892) and passed to the solver `sub_821EE4E0(r3 = IK+32, ..., r6 = &target)`, whose rows become the hand
    bone's world rotation (it stores target × inverse(parent) as the hand's local matrix) `[inferred-static 2026-10-28,
    reader]`. Matrices are row-major, rows = axes, row 3 = position (`sub_82114670`). A hook on the solver's entry rewrites
    the rows as O × (controller axes in the world), O calibrated once per hand as H × Cᵀ: the hand then turns with the
    controller (yaw and pitch, both ways) and comes back `[verified-live 2026-10-28, simulator, n=1 per pose]`.
    det[camera right, up, forward] = −1: the game's camera axes are a mirror-image set relative to OpenXR's
    `[measured 2026-10-28, n=4]`. `DK_HANDS=1` / `DK_HANDS_ROT=1` switch it all on at launch; `dk_vr_headset_hands.ps1`.
  - **Next:** the real controllers in the headset (calibrate with `ik.calib=1` while Tefa holds them like the game's
    hands); `ik.only`/`ik.vtable` to feed only the player; `ik.snap`; which way round each turn goes, by eye.
## 6f. One frame on the graphics card, by pass (2026-11-10, `/lm`, Nsight GPU trace, simulator)

Full account: `modding-notes/2026-11-10h-where-the-cards-time-goes.md`. Reader files folded in here: the static read of
what `rov` and `rtv` add (`render_target_cache.cpp`, `dxbc_translator_om.cpp`), the marker patch, the shadow and pre-pass names.

- **How to see a frame:** sdk-patch 16 + `DK_GPU_MARKERS=1` + Nsight GPU Trace with `auto_export`, then
  `build-scripts/gputrace_passes.py`. The GPU counters must be allowed in the NVIDIA Control Panel (done on the home PC).
- **One eye, alley, 2 x 3, `rov`** `[measured 2026-11-10, n=1]`: 2,731 draws, 430 k triangles, ~155 M pixels rasterised
  (28 layers), no hardware depth. Depth-only passes 43 % of card time, lit colour passes 36 %, ~560 small memory uploads
  an eye ~10 %, the 640 x 4-sample clears 5 %, resolves and our swap steps under 5 %.
- **About 2-3 microseconds of card time per draw on either path** (the 979-draw pre-pass: ~3 ms `rov`, ~2 ms `rtv`
  with no pixel shader) `[hypothesis on measured]`: the size-independent ~7 ms.
- **`rtv` loses to `rov` (59-60 against 73) because of ownership transfers**: whole-surface redraws whenever the game
  re-views the same EDRAM (seen as 3,100 M pixels a pair against 250 M) `[measured n=1; cause inferred-static]`. On this
  card a depth transfer is 9 passes (no shader-set stencil reference). No setting removes them.
- **The engine** `[inferred-static 2026-11-10, names in default.bin]`: depth pre-pass (`sv_wlod_range_model_*prez`),
  deferred G-buffer (`XRShader_DeferredMRT`), stencil shadow volumes per light (`xr_stencilshadows`, `SV*` chunks) and
  shadow maps (`XRShadowMapManager`); the console culled with Hi-Stencil (`Render_SetHiStencil`), the port has none.
- **b025: `sub_828621D0` (the console library's fast clear; it clears the aligned middle as a 4-sample surface of half the pitch) hooked to always clear plainly (`vr_plain_clear.cpp`, `DK_VR_PLAIN_CLEAR`), and `rtv`: alley 112-114 game frames a second against 79 for `rov` in the same exe** `[measured 2026-11-10, simulator, n=3]`; the picture the same in one still `[verified-live, n=1]`. That clear was the only costly re-view: FLOAT and FLOAT_AS_16_16_16_16 at one base share a host surface, colour writes off/on is no change `[inferred-static]`.
- **Five places timed by The Optimizer** (port b086, test copy, pretend headset at 90, target 72) `[measured 2026-12-12,
  simulator, n=1 tour]`: at 2 x 3 every place missed 72 on its slowest frames (average / slowest 1%: Chinatown 76.8 / 43.6,
  Pier 19 75.9 / 46.9, the otherworld 73.7 / 55.8, the cemetery 89.7 / 62.9, NY3_Mansion 60.6 / 34.7 with 22% late). At
  2 x 2 the card fell to 69-86% and all but the cemetery improved (the otherworld 89.4), the mansion only to 64.7 / 36.3:
  its stutter is on the processor's side. The installed build is still 2 x 3; 2 x 2 is Tefa's call.
- **The game asks for 2x MSAA and the backend emulates it with 4x**, using two of the four samples (`2x MSAA is not
  supported, emulated via top-left and bottom-right samples of 4x MSAA`, every start `[measured 2026-12-21, n=31]`).
  **2026-12-23 (/gr): "not supported" = switched off by our own settings file** (`native_2x_msaa = false`, checked in b095's), and
  our start scripts set `DK_VR_NO_AA = 1`, so there is nothing to win while the smoothing is off. If it is ever turned on
  again, set `native_2x_msaa = true` with it. That
  this doubles the sample work is a `[hypothesis]`: time one scene with it off.
- **Settings with no effect** `[measured n=1 each]`: `anisotropic_override = -1`; under `rtv`
  `gamma_render_target_as_unorm16 = false` + `depth_float24_convert_in_pixel_shader = true`.
- **Dead weight found and removed:** patch 13's per-eye brightness log copied both eye pictures off the card every
  pair: 73 -> 81-83 game frames a second with it off (now the default; `DK_XR_EYE_LIGHT=1` turns it on).
- **The graphics library is built in the game's build tree** (`--target rexgpu-xenos`); `home_build_sdk.bat`'s own tree
  was stale (old compiler's precompiled headers) until 2026-11-10 evening: both build scripts now clear a tree's
  precompiled headers themselves when the compiler has changed (`home_stale_pch.bat`), so either tree builds
  `[verified-live 2026-11-10, n=1]`.
- **Ending a run on the OpenXR Simulator:** the process has two windows there and the simulator's preview comes
  first; a close message to it leaves the game running. The game's own window closes in under a second, in a level
  too. `build-scripts/dk_close.py` asks the right one and waits until no copy is left `[verified-live 2026-11-10, n=3]`.

## 7. Not yet looked at

Renderer, camera maths, input, the `.xcr`/`.xrg`/`.xtc`/`.xac` formats, and whether the PS3 version
offers anything easier. None of it is blocked by anything except §4.

**Public PC ports to read beside ours (from `/gr` 2026-10-26, folded 2026-10-28; read online only, nothing copied)**
`[reported 2026-10-26]`: **portingpete/The-Darkness-Recomp** (GPL-3.0, v0.1.7) draws through the engine's own D3D11
backend instead of interpreting the console GPU packets, uses one display size for both the projection and the CPU
visibility checks, and has F5 dev tools (mission select, all Darkness abilities, noclip); **invinceble55-wq/Estacado**
(MIT, ReXGlue + XenonRecomp, v0.9.8) jitters the scene at the title's final composite with depth and camera motion kept
and the HUD separated, and documents the guest threading and the runtime wait graph. Estacado's projection-jitter point
is an independent second location to compare with our set-view hook `[hypothesis]`. Topic file:
`external-research/topics/2026-10-26-two-public-pc-ports-of-the-darkness.md`.

## 6g. Other levels, the level jump, and the velocity pass (2026-11-11, `/lm`, simulator)

- **Level jump, unattended:** `DK_DEVMENU=1` + `DK_DEVMENU_MAP=<map>`, the pad's X on the main menu `[verified-live 2026-11-11, n=30]`. Load: `NY1_Chinatown`, `NY1_Pier19`, `NY1_Cemetery`, `OW1_Cannon`, `NY1_Tunnel`. Tool: `dev-archive/build-scripts/dk_place.py`.
- **Three maps stop on the "dirty disc" call:** `NY1_Orphanage`, `NY2_Turkish`, `NY2_Church` fail to open `content\textures\alltextures.000.xtc` `[verified-live 2026-11-11, n=2 each]`; the copy holds only `AllTextures.00N.xtc.xt0` / `.xt1`. Missing from the disc copy, or written by the game on first use: not established.
- **`rtv` against `rov` in four more places** (b025's exe): the stills agree (mean difference 0.3-1.2 of 255) and `rtv` is 37-68 % faster: Chinatown 115 / 75, Pier 19 149 / 109, Cemetery 180 (capped) / 111, the otherworld 153 / 91 game frames a second `[measured 2026-11-11, simulator]`. Not seen under `rtv`: powers, water, enemies, decals, the pause menu.
- **The simulator's preview window is black in about half of all grabs** while the picture sent to the headset is steady (the eye-light log read 0.118 for 3,600 pairs running) `[verified-live 2026-11-11, n=1]`. Never read a black grab as a black picture.
- **The velocity ("MotionMap") pass** (from `/gr`, 2026-11-11, the other port's `RENDERING.md` `[reported]`): emitter `sub_82276148`, tag pointer 0x8206764C = "XRShader_MotionMap", callers `sub_825CF178` and `sub_825BD270`, empty-list exit = the epilogue only `[inferred-static 2026-11-11]`. It IS drawn with motion blur off: about 1,200 batches a second, one list entry each, in standing scenes. Skipping it (`vr_no_velocity.cpp`, `DK_VR_NO_VELOCITY=1`, off by default) changed neither the picture nor the frame rate there (116.2 / 115.7, 151.2 / 149.1) `[measured 2026-11-11, n=1 each]`. A busy scene is not measured.
- **The story state is the game key `DEFAULTSPAWNFLAGS`, and a load set's number is that state as bits** (evening of 2026-11-11): the DevMenu lines set it before the jump (`setgamekey("DEFAULTSPAWNFLAGS","ny1+layer2")` for `ny1_grinder`) `[measured, CubeWnd.xcr]`; name table at 0x82A3EF40 (easy, medium, hard, commentary, ny1-ny3, global4-8, layer1-8, custom1-10, resettable, once; ow1 / ow2 share ny1 / ny2's places); ny1 0x10, ny2 0x20, ny3 0x40, layer1-4 0x1000-0x8000, so `<map>_00002010_Load.XDF` = ny1+layer2 `[inferred-static]`. With the key set the jump reaches `NY2_Church`, `NY1_Orphanage` (ny2+layer1) and `NY3_Mansion` (ny3+layer1), no "dirty disc" call `[verified-live 2026-11-11, simulator, n=1 each]`. `dk_place.py` picks the state by itself (`DK_DEVMENU_MAIN_CMD`, no rebuild). The mansion's daylight beach is near white with the auto exposure off `[measured, one grab; cause hypothesis]`.


## 6h. Heap corruption on the game's own quit (inbox drained 2026-11-15, the /gd and /gr notes of 2026-11-14)

- Four dumps of the b027 test build (2026-11-12 16:40-17:32) all end `0xC0000374` (heap corruption) in
  `ntdll.dll+0x112FC5` `[measured 2026-11-12, the dumps, n=4]`; a different code from the 2026-11-06 crash after a quit
  (`0xC0000409`, Control Flow Guard).
- It matches rexglue-sdk issue #525 (opened 2026-10-20; closed as completed 2026-12-05 with no fix commit named, so somewhere in v0.12 to v0.14; our port is on v0.10.0 plus patches and still has the fault either way `[reported 2026-12-12]`; what a rebase would bring: `external-research/topics/2026-12-12-rexglue-0-12-to-0-14-what-a-rebase-would-bring.md`): every exit where the title ends ITSELF frees the window
  before the runtime, and the keyboard-and-mouse input driver later unhooks itself from the freed window during the
  input system's shutdown `[reported]`. b027's QUIT line runs the game's own `quit()`, the same trigger `[inferred-static]`.
- Check and cure (board row): one dump's stack for the input driver's destructor under the runtime's shutdown; if so,
  shut the input system down in our app's shutdown hook before the window goes, then quit through the menu a few times.
- **A second heap fault, at every START** (Gold Digger 2026-12-21): about 0.5 s after the first file-system lines the
  runtime logs `BaseHeap::Release failed because address is not a region start`, then `PhysicalHeap::Release failed
  due to parent heap failure` `[measured 2026-12-21, n=31 runs]`. That the unreleased block is freed wrongly again at
  shutdown is a `[hypothesis]`; the line names no caller (a breakpoint on that error path would).

## 6i. The hand skeleton: finger bones, parents, and where the local turns live (2026-11-15, /lm reader, static)

> ⚠️ **Live correction, the same day:** in the table below read **L and R swapped**: bone 16 and fingers 38-52 are the
> RIGHT hand (the one the right controller drives, `ik.right_chain = 1` since 2026-10-29), bone 21 and 53-67 the LEFT
> `[verified-live 2026-11-15, simulator, n=1]`. Holding a finger or wrist after the IK step turns the drawn hand; the
> curl is about X (`modding-notes/2026-11-15b-fingers-posed-live.md`).

### How it was read

- The models are not loose on the disc: they sit inside the `.XDF` archives (dossier §"The `.XDF` format"). New fact
  `[measured 2026-11-15]`: the XDF payload after the tables is **one zlib stream**; the resource records' "arena
  offset" is an offset into the decompressed arena, and "offset-within-source" places each piece back in the
  original file. Only the parts the engine reads are stored (the player model: 178,448 of 1,068,534 bytes), and the
  skeleton is among them.
- The player model is **`models\characters\j_e\j_e_noguns.xmd`** ("J_E" = Jackie Estacado), in
  `GameContext_Create.XDF` and `GUIPrecache.XDF` only (loaded once, kept for the whole game; no level XDF names
  another Jackie model) `[measured]` that it is there; that it is the first-person body `[inferred-static]`.
- An `.xmd` is a `MOS DATAFILE2.0` (48-byte directory entries: 24-byte name, next, child, data offset, data size,
  two user words), **little-endian** inside the archive. `SKELETON` → `NODES` (293 records of 34 bytes; count in
  the first user word) and `NODEINDICES` (276 u16, the child lists) `[measured]`.
- NODES record (34 bytes) `[measured]` as far as used here: +0 u16 flags (0x0100), +2 vec3 the joint's pivot in the
  model's bind space, +14 u16 0, +16 u16 first child in NODEINDICES, +18 u16 child count, +20 u16 **parent**,
  +22/+26 two floats (1.0), +30 u16 rotation track (= own index, or 0xFFFF for empty slots), +32 u16 a second track
  or attach slot (0xFFFF for most). **No node names anywhere in the file** `[measured]`: the bones have numbers only.
- Bind space `[inferred-static]`: +X forward (the toes 68/69 sit at +3.6 in front of the ankles), +Z up, Y across the
  body. The hands are at Y = ±18.67 (a T-pose). The IK chains read from the code (dossier §6e: A = 18-19-21 + grip
  23, B = 13-14-16 + grip 22) match this file's parent links exactly, and the swat body (`swat_b01.xmd`,
  70 nodes) has the **identical bones 0-67** (same pivots, same parents): bones 0-67 are the engine's shared human
  skeleton, which is why the IK code can hard-code 16/21 `[measured: the two files agree; inferred-static: shared]`.
- Scripts (kept out of the repo): `staging/the-darkness-vr/hand-skel-2026-11-15/` (`xdf.py`, `arena.py`,
  `nodes.py`; run `python -I arena.py <XDF> 'models\characters\j_e\j_e_noguns.xmd' <out>` then
  `python -I nodes.py <out>`).

### The bone table (player body, `j_e_noguns.xmd`)

LEFT = +Y side = chain A (bones 17-18-19-21, leg 5-6-7), RIGHT = -Y side = chain B (12-13-14-16, leg 2-3-4). **Every side in this
table was the other way round until 2026-12-28** (it rested on one reading of 2026-10-28): the hand on the RIGHT controller is bone 16
`[verified-live 2026-11-11, simulator, n=1]`, and shapes put on bones 5, 6, 7, 17, 18 stand on his LEFT in the room `[verified-live
2026-12-28, simulator, n=3 runs, dk_solids.py]`. A model's row 1 points to its left.

Finger identity `[inferred-static, from the bind pivots]`: every hand bone has exactly five 3-joint chains plus the
grip. The thumb is the chain whose first joint is closest to the wrist (1.6 units, others 3.3) and that runs
forward (+X); the other four sit in a row from front to back, index → little, and their lengths fit a hand
(middle longest: 3.33+1.58+0.81; little shortest: 3.26+1.29+0.57). Joint 1 = the knuckle next to the hand (direct
child of the hand bone), joint 3 = the outermost, a leaf (there is no separate fingertip node). For the thumb, joint
1 is the thumb's base near the wrist. Hand Poser names in Village's style suggested in the last column.

| bone | parent | what | bind pivot (x, y, z) | Hand Poser name |
| --- | --- | --- | --- | --- |
| 16 | 14 | RIGHT hand (wrist) | (-0.92, -18.67, 34.63) | `R_Hand` |
| 38 | 16 | right thumb 1 | (0.17, -19.40, 33.66) | `R_ThumbF1` |
| 39 | 38 | right thumb 2 | (0.63, -19.98, 32.69) | `R_ThumbF2` |
| 40 | 39 | right thumb 3 | (1.02, -20.48, 31.85) | `R_ThumbF3` |
| 41 | 16 | right index 1 | (0.05, -21.48, 33.06) | `R_IndexF1` |
| 42 | 41 | right index 2 | (0.08, -22.64, 32.15) | `R_IndexF2` |
| 43 | 42 | right index 3 | (0.09, -23.14, 31.65) | `R_IndexF3` |
| 44 | 16 | right middle 1 | (-0.63, -21.60, 33.08) | `R_MiddleF1` |
| 45 | 44 | right middle 2 | (-0.60, -22.86, 32.12) | `R_MiddleF2` |
| 46 | 45 | right middle 3 | (-0.59, -23.44, 31.55) | `R_MiddleF3` |
| 47 | 16 | right ring 1 | (-1.36, -21.53, 33.08) | `R_RingF1` |
| 48 | 47 | right ring 2 | (-1.34, -22.72, 32.19) | `R_RingF2` |
| 49 | 48 | right ring 3 | (-1.32, -23.29, 31.66) | `R_RingF3` |
| 50 | 16 | right little 1 | (-2.02, -21.29, 33.04) | `R_PinkyF1` |
| 51 | 50 | right little 2 | (-2.04, -22.34, 32.29) | `R_PinkyF2` |
| 52 | 51 | right little 3 | (-2.05, -22.79, 31.94) | `R_PinkyF3` |
| 22 | 16 | right grip point (IK end, no mesh) | (-0.79, -20.19, 32.46) | (hide) |
| 21 | 19 | LEFT hand (wrist) | (-0.92, 18.67, 34.63) | `L_Hand` |
| 53 | 21 | left thumb 1 | (0.17, 19.40, 33.66) | `L_ThumbF1` |
| 54 | 53 | left thumb 2 | (0.63, 19.98, 32.69) | `L_ThumbF2` |
| 55 | 54 | left thumb 3 | (1.02, 20.48, 31.85) | `L_ThumbF3` |
| 56 | 21 | left index 1 | (0.05, 21.48, 33.06) | `L_IndexF1` |
| 57 | 56 | left index 2 | (0.08, 22.64, 32.15) | `L_IndexF2` |
| 58 | 57 | left index 3 | (0.09, 23.14, 31.65) | `L_IndexF3` |
| 59 | 21 | left middle 1 | (-0.63, 21.60, 33.08) | `L_MiddleF1` |
| 60 | 59 | left middle 2 | (-0.60, 22.86, 32.12) | `L_MiddleF2` |
| 61 | 60 | left middle 3 | (-0.59, 23.44, 31.55) | `L_MiddleF3` |
| 62 | 21 | left ring 1 | (-1.36, 21.53, 33.08) | `L_RingF1` |
| 63 | 62 | left ring 2 | (-1.34, 22.72, 32.19) | `L_RingF2` |
| 64 | 63 | left ring 3 | (-1.32, 23.29, 31.66) | `L_RingF3` |
| 65 | 21 | left little 1 | (-2.02, 21.29, 33.04) | `L_PinkyF1` |
| 66 | 65 | left little 2 | (-2.04, 22.34, 32.29) | `L_PinkyF2` |
| 67 | 66 | left little 3 | (-2.05, 22.79, 31.94) | `L_PinkyF3` |
| 23 | 21 | left grip point (IK end, no mesh) | (-0.79, 20.19, 32.46) | (hide) |

Every parent, child list and pivot above is `[measured]` from the file; the finger/joint labels are
`[inferred-static]`; L/R as said above.

The rest of the body, for `state.json`'s whole-skeleton list (parents `[measured]`, labels `[hypothesis]`):
0 root (parent itself) · 1 pelvis (0) · 2-3-4 right thigh, shin, foot (1) · 68 right toe (4) · 5-6-7 left leg (1) ·
69 left toe (7) · 8 spine 1 (1) · 9 spine 2 (8) · 15 chest (9) · 10 neck (15) · 11 head (10) · 12 right collar (15)
· 13 right upper arm (12) · 14 right forearm (13) · 17 left collar (15) · 18 left upper arm (17) · 19 left forearm
(18) · 20 (11; children 25, 26, 28: face/jaw?) · 24, 30-32, 34, 36, 70-71, 73-84, 86-90 face bones (11) ·
**100-219**: fifteen 8-joint chains hanging from bone 9 at the waist down to the knees (the coat's tails, cloth) ·
**220-292**: twelve 3-5-joint chains from the head (11) down to the neck (hair) · 27, 29, 33, 35, 37, 72, 85, 91-99
empty slots (parent 0, no track). No twist bones in the arms (nothing between 14 and 16 or 19 and 21).

### Where the LOCAL turns are, and the function that composes them

From the generated code, `[inferred-static 2026-11-15]` unless tagged:

- **`CXR_SkeletonInstance` holds two arrays of 64-byte 4x4 matrices, one per bone, indexed by the node numbers
  above:** `*(SI+32)` = the **local** matrix of each bone (relative to its parent), `*(SI+36)` = the **composed**
  bone-to-world matrix (what the IK reads at `*(SI+36)+1344` = bone 21, and what the palette is built from).
  Row-major, rows = axes, row 3 = translation, vectors multiply as rows (dossier §6e, `sub_82114670`).
- **The composer is `sub_82420678(r3 = skeleton, r4 = start bone, r5 = &parent's world 4x4, r6 = SI)`.** It walks
  the skeleton from the start bone down through every descendant (its own small stack of up to (bone, parent
  world) pairs, children taken from the skeleton's child lists), and for each bone:
  1. copies the local matrix `*(SI+32) + 64*b` to the stack;
  2. replaces its row 3 with a pivot term built from the bone's bind pivot (`*(skel+12) + 16 + 48*b`, a vec4):
     `row3 = p - (p·R + p.w·t)` (R = the local 3x3, t = the local row 3); so the local rotation turns the bone
     **about its own bind pivot**. With p.w = 0 the local translation is ignored (pure rotation about the
     joint) `[hypothesis: the runtime p.w is not read]`;
  3. multiplies by the parent's world matrix and stores the result at `*(SI+36) + 64*b`;
  4. pushes its children with this bone's new world matrix as their parent.
  Runtime skeleton node records `[inferred-static]`: 48 bytes from `*(skel+12)+16` (`*(skel+12)+0` = node count):
  +0 pivot vec4, +26 u16 first child (index into the u16 list at `*(skel+8)+4`), +28 u16 parent (the "+44 from
  `*(skel+12)`" of the 2026-10-28 reader), +34 u8 child count.
- **The game itself re-composes a sub-tree this way after editing one local:** the hand-IK solver `sub_821EE4E0`
  stores the hand's new local in `*(SI+32)` and then calls `sub_82420678` from the hand down (2026-10-28 reader);
  `sub_821CEC18` calls it with start bone 1 and `r5 = *(SI+36)` (bone 0's world); `sub_826D4BA8`, `sub_822D3370`
  and `sub_827357E0` call it with start bone 0 (the whole skeleton). Other callers: `sub_8212B238` (start 1),
  `sub_821BD498`, `sub_821C5308`, `sub_82165D20`, `sub_821CED18`.

**So the fork in the plan resolves to the cheap side** `[inferred-static]`: the local turns are reachable. A poser
hook can, after the game's last IK write for the frame (at the exit of `sub_821BF988` / of the solver
`sub_821EE4E0` for the player, i.e. after the hand's own world matrix is final), overwrite the 3x3 of
`*(SI+32) + 64*f` for each held finger joint f and call `sub_82420678(skel, firstJointOfThatFinger,
*(SI+36) + 64*hand, SI)` (or once per hand from bone 16/21 with its parent's world), and the children follow by
themselves. No parent table is needed in the port for the carrying; the table above is still wanted for
`state.json`.

### What is NOT established

- That `j_e_noguns.xmd` is the model drawn in first person, rather than a menu or third-person copy. Strong but
  indirect: it is the only Jackie body in the always-loaded set, and bones 0-67 are the shared human layout the IK
  code hard-codes. The finger indices hold for any body on that shared layout.
- Which way each local axis points for a finger (which local turn is "curl"): not in the data; the bind pivots
  give the bone's length direction only (roughly +Y on the right hand, -Y on the left, tipping down in Z).
- The runtime pivot's `.w` (does the local translation count?), and whether the runtime pivot equals the file's
  pivot or is scaled (`SKELETONSCALE`).
  **Answered 2026-12-28 (section 6x):** `.w` is 1.0 for every bone, so a local's row 3 counts, and it is subtracted.
- That nothing re-composes or overwrites `*(SI+36)` for the fingers between the IK step and the palette copy (e.g.
  a later full-skeleton pass from bone 0 would undo a pose only if it ran AFTER our write; if it reruns from the
  locals, our local writes survive it anyway).
- That the palette source `*(attr+640)+0` is the player's `*(SI+36)` itself (still the one pointer comparison
  owed from the 2026-10-28 reader, part 2 §1).

### What a live run should measure (cheapest first)

1. One log line at `sub_821BF988` exit for the player's SI: bone 21's and bone 56's parent from the runtime records
   (`*(skel+12)+16+48*56+28` should read 21), and `*(skel+12)+16+48*56` (the pivot, compare with
   (0.05, 21.48, 33.06), and its `.w`).
2. Nudge one local: multiply `*(SI+32)+64*56` by a 30° turn about each local axis in turn, call
   `sub_82420678(skel, 56, *(SI+36)+64*21, SI)`, and look: the right index finger should bend at its knuckle with
   57 and 58 carried along. The axis that curls it is the poser's "bend" axis. Repeat once on 41 for the left hand.
3. If step 2's bend snaps back or flickers, something re-composes after the hook: log which caller of
   `sub_82420678` runs after it in the frame and move the hook there.

## 6j. The fire path: where a shot gets its start and direction (2026-11-28, `/lm`, static read + simulator)

Live results first (modding note `2026-11-28c-the-shot-already-follows-the-barrel.md`):

- Every shot of every character goes through `sub_82325770`(item, r4 = matrix, r5 root, r6 = owner's object number)
  `[verified-live 2026-11-28, n=3 runs]`. For the player the matrix handed in is the camera's (start = the camera's
  place, row 0 = the view's forward) `[measured, n=8 shots]`.
- The pistols are `CRPG_Object_Gun` (vtable 0x8206F578); their item + 580 holds flag 0x10000000 and their shots took
  BOTH start and direction from the gun model's muzzle matrix (`sub_822C3778`), never the camera's direction
  `[measured 2026-11-28, simulator, n=7 shots]`. Row 0 of that matrix is the barrel.
- Replacing rows 0..2 of the muzzle matrix (and of the handed-down one) inside the shot decides the projectile's
  direction: the final matrix at `sub_82325530` (r6) followed to 0.03 degrees `[measured, n=1]`.
- `ControllerAxes`' third row (what `dkctl::NoteGunDir` gets) is the controller's HANDLE axis (OpenXR grip, minus Z),
  89.76 degrees from the barrel `[measured, 4 angles]`: not a gun direction.
- Dead end kept: any design that writes the player's view angles to aim (note 2026-11-28b) `[disproved]`.
- Tool fault found by the reader, OPEN: `dev-archive/tools/img.py` maps `.text` and `.data` through the section
  table and reads the wrong bytes there (the image is flat); `fn.py`'s `@0x82A... = value` notes for `.data` are
  wrong until it is fixed. `.rdata` is right.

The static read, as the reader handed it over (inbox file `2026-11-28-pd-fire-path-static.md`, folded in whole):

### The Darkness: the player's fire path, read statically (2026-11-28)

From: the background reader of the live session of 2026-11-28. Static analysis only (no game run).
Tools: `dev-archive/tools` (`fn.py`, `callers.py`, `xref.py`, `g.py`) plus flat reads of the decrypted image.
Every claim below is `[inferred-static]` unless tagged otherwise.

#### 0. Tool fault found on the way (affects earlier reads)

`img.py` maps guest addresses through the PE section table. For `.rdata` and `.pdata` that is right; for
`.text` and `.data` it is WRONG: the image file is flat (file offset = address - 0x82000000). `[measured]`
(the prologue of `sub_82181A00` sits at file offset 0x181A00; `img.u32(0x82181A00)` returns other bytes;
the identity matrix at 0x82A47240 and the constant 0x82A48A80 = 0.25 read correctly only flat).
Consequences:
- `fn.py` annotations `@0x82Axxxxx = ...` for `.data` constants are garbage (e.g. it prints -9.86e-38 for
  0x82A48A80, the real value is 0.25; 0x82A2CAD4 is 6.2831855 = 2 pi).
- Jump tables inside `.text` must be read flat.
- `va_of_off()` results for hits in `.data` are 0x8400 too high.
- The "third vtable ending near 0x820A6CD0" is not a vtable: it is the `.pdata` function table.

#### 1. Classes and vtables

Class registry records in `.data` are `{name ptr, create function, parent record}`. Create function ->
constructor -> vtable:

| Class | create | vtable | +60 Activate | +68 per-tick | +272 Summon |
| --- | --- | --- | --- | --- | --- |
| CRPG_Object_Summon | sub_82327920 | 0x8206BD28 | sub_82325E70 | sub_82325A30 | sub_82325530 |
| CRPG_Object_Weapon (also Drill) | sub_8232DAA0 | 0x8206BE48 | sub_8232D030 | sub_8232D4D8 | sub_8232C670 |
| CRPG_Object_Gun (pistols) | sub_82327D80 | 0x8206F578 | sub_8232D030 | sub_82327A68 | sub_8232C670 |
| CRPG_Object_ShotGun | sub_82303558 | 0x8206DFF0 | sub_8232D030 | sub_822DD1C8 | sub_8232C670 |
| CRPG_Object_ShotGun_Pit | sub_823035D8 | 0x8206E110 | sub_8232D030 | sub_82303250 | sub_8232C670 |
| CRPG_Object_Rifle | sub_822DD9E8 | 0x8206C490 | sub_822DD230 | sub_822DD1C8 | sub_8232C670 |
| CRPG_Object_Ancient | sub_822DDA70 | 0x8206C5B0 | sub_822DD700 | sub_822DD1C8 | sub_8232C670 |
| CRPG_Object_MiniGun | sub_822DBC70 | 0x8206BF68 | sub_822DAC98 | sub_82327A68 | sub_8232C670 |
| CRPG_Object_PhysControl | sub_822F9C08 | 0x8206D9A8 | sub_822F92A0 | sub_822F9758 | sub_8232C670 |
| CRPG_Object_Flashbang | sub_823285A8 | 0x8206F6B0 | sub_82328510 | sub_8232D4D8 | sub_8232C670 |
| CRPG_Object_AngelusChain | sub_82336368 | 0x820701C8 | sub_8232D030 | sub_82336098 | sub_8232C670 |
| CRPG_Object_Throw | sub_82327988 | 0x8206F448 | sub_82327490 | sub_82327820 | sub_82325530 |

So the "derived class at 0x8206F448" is **CRPG_Object_Throw** (thrown items), not a gun. Pistols are
CRPG_Object_Gun; which class a given in-game weapon's template names was NOT checked (templates are data
files). Vtable slot +32 = OnEvalKey, +100 = deactivate (called by `sub_82323EA8`), +280 = `sub_823264D8`
(line trace, shared by all).

#### 2. The call chain for the player

1. `sub_8211C540` = the character's button handling (r3 = character object, r24 = [char+396] = its client
   data "CD"; CD+1064 = buttons now, CD+1068 = buttons before). Fire bit = bit 0. On press it calls
   `sub_82181A00(char, out matrix, 0, 0)` and then `sub_82323DB8(rpgchar, slot 0, matrix, object index
   = s16 at char+368, input 1, force 1)`. Release of bit 0 -> `sub_82323EA8` slot 0; release of bit 1
   (mask 2) -> `sub_82323EA8` slot 2.
2. `sub_82323DB8` = CRPG_Object_Char::ActivateItem(this, slot, matrix, object index, input, force):
   `sub_82324460(this, slot)` gives the equipped item of that slot; sets item+572 = object index,
   item+580 |= 0x2000; calls the item's vtable +60 with the SAME matrix.
3. Gun/ShotGun: `sub_8232D030` (Weapon activate; r7 = input). Input 1 = "trigger pulled": ammo check, starts
   the fire animation through `sub_822C26C8` (item+308 = animation) and returns WITHOUT shooting.
4. The fire animation's event comes back through `sub_8215DE18` (animation-event handler of the
   character), which sends message **4152** to the character with slot at msg+4 (0 or 2) and input at
   msg+8 (0, 2, 3 or 5 seen). Message 4152 is handled in the character message handler `sub_8214D938`
   -> `sub_82162060(char, msg, CD)`: builds the matrix AGAIN with `sub_82181A00`, then
   `sub_82323DB8(rpgchar, slot = msg+4, matrix, index, input = msg+8 (0 becomes 4 when CD+10240 & 0x200),
   force = (s16 msg+14 != 0))`. Message 4334 = deactivate (slot msg+4, input msg+8).
5. `sub_8232D030` with input 0/2/4 -> `sub_82325E70(item, matrix, root, index, input)` ->
   `sub_82325770(item, r4 = matrix, r5 = root, r6 = owner object index, r7 = ammo use (item+552; 0 for
   input 4), r8 = 1, r9 = delay ticks item+800)` -> item vtable +272.
   - `sub_82325770`: if item+804 > 0 it returns (a delayed shot is pending); if r9 > 0 it stores the
     delay in item+804 and returns; the per-tick function `sub_82325A30` (+68 chain) later asks the owner
     for a fresh matrix with message 26113 (64 bytes) and calls `sub_82325770` again.
   - It picks the projectile class: item+760 (SUMMON_PROJECTILECLASS) or, when the owner has flag 0x10 at
     +328 (player) and [item+772] does not forbid it, item+768 (SUMMON_PROJECTILECLASS_PLAYER).
6. `sub_8232C670` (Weapon summon; r4 = class, r5 = owner index, r6 = matrix, r10 = "use matrix as is"
   flag, always 0 from `sub_82325770`) -> `sub_82325530` (base summon).

**Slot 0 vs slot 2**: slot 0 is the primary item, slot 2 the secondary (left-hand gun) `[hypothesis]` for
which hand; that there are exactly two slots, 0 and 2, with their own CD state (CD+9996/9998 for slot 0,
CD+10012/10014 for slot 2) is read from code. Where the LEFT trigger's first press (input 1 for slot 2) is
raised was NOT found; only slot 0 is pressed directly in `sub_8211C540`.

#### 3. Who builds the matrix: `sub_82181A00` = the character's "activate position"

- Cache: the result is kept at **char+992 (64 bytes)**, stamped with the tick at char+1056; if the stamp
  equals CD+32 and char+1064 == 0 and char+1060 == 0 the cached copy is returned.
- AI (s16 CD+10386 == -1, or char+696 & 0x10): the matrix comes from [char+1472] vtable +344.
- Player: start from the character's own matrix (char+80), or from the object in u16 CD+10346 when set
  (messages 573/569 to it); then `sub_821DC078(server, matrix, char, 0)` = the engine CAMERA function (it
  is also called by the render camera path `sub_821DC6F8`); then two axis turns of a quarter turn
  (`sub_8211A968(m, -0.25)`, `sub_8211A8A0(m, 0.25)`) that convert the camera's axes to "row 0 = forward".
- So the matrix handed down the whole chain is **the camera matrix: camera position, camera direction**.
  Aim assist changes the view angles before this, so it is already inside.
- Seven callers share this function (use/interaction traces too): changing its output or the cache moves
  more than the shot.

#### 4. What `sub_822C3778` returns

`sub_822C3778(out, item, owner index, r6 = byte item+483, r7 = byte item+474, r8 = item+392)`:
a pure MODEL matrix, nothing from the camera.
- Gets the owner object; sends it message 37 (88-byte answer; +64 of the answer = skeleton instance); gets
  the owner's model (u16 owner+440) and its skeleton.
- No owner -> identity. No skeleton instance -> the owner's own matrix (owner+80).
- r8 == -1: `sub_822C3058`: attach point number r7 of the CHARACTER model (`sub_82422580(skeleton, r7)`;
  record: u16 bone at +0, local matrix at +16) times that bone's matrix ([skelinst+36] + bone*64). If the
  attach point names bone 0, bone r6 is used instead. Special case r6 == 22 with attach bone 0: rotation
  of bone 22, position from the attach's vector through bone 16.
- r8 != -1: `sub_822C3508`: the same hand matrix, then the ITEM model's attach point number r8 (item model
  = u16 item+466) on top of it: the muzzle.
- So: item+483 = hand bone, item+474 = hand attach point on the body, item+392 = muzzle attach point on the
  gun model. These three are per item, so they also tell a left-hand gun from a right-hand gun
  `[hypothesis]` (values not read; needs one live read of both pistols).

#### 5. What the Weapon summon does with the two matrices (`sub_8232C670`)

- M = `sub_822C3778(...)` (muzzle). The muzzle position is also stored at owner+1068..1076 with the tick
  at owner+1080 (effects).
- Default: **rotation from the incoming (camera) matrix, position from the muzzle** (loc_8232C854).
- Exception, the whole muzzle matrix (direction too) is used when item+580 & 0x10000000 is set AND
  (player: CD vtable +60 returns 0) or (the animation object at CD+64, vtable +48, returns a record with
  u16 +44 != 0 and u16 +46 < 0x8000). Who sets 0x10000000 and what those states mean: NOT established
  (`sub_822DF300`, `sub_822DFAA8` set that bit somewhere in the 0x822Dxxxx item code).
- Player only (owner+328 & 0x10): **spread**. Row 0 += row 1 * a + row 2 * b with a, b = products of two
  centred random numbers * item+860 (current spread, grows by item+856 per shot, decays with time since
  item+848, clamped 0..1) * item+844; then row 0 is normalised and rows 1, 2 rebuilt by cross products.
  If item+692 > 0 it also sends message 4122 to the owner with a random entry of item+668[] (recoil kick
  `[hypothesis]`).
- AI with the 0x10000000 flag: a fixed random spread of 0.1.
- Then `sub_82325530(item, class, owner index, final matrix, ...)`.

#### 6. After the summon: a projectile object, no re-aim seen

- `sub_82325530`: position += row 0 * item+796; if the item already owns a projectile object (item+792)
  it sends it message 28684 with the matrix; otherwise the server creates the object (server vtable +588)
  at that matrix and the handle is kept in item+792.
- The class in the exe is `CWObject_ProjectileCluster` (vtable 0x8206B6A0; keys `PCLU_...`,
  `DAMAGERANGE_...`). Message 28684 -> `sub_8231D930` -> `sub_8231CAC8(cluster, matrix)`: for each of
  (s8 cluster+732) projectiles `sub_8231C5A8` copies the matrix into a 112-byte instance and sets velocity
  = row 0 * speed (cluster+1024, random part cluster+1028), plus pellet spread along rows 1 and 2
  (cluster+724, cluster+728). Nothing in these three functions reads the owner's camera, view angles or a
  target.
- The per-tick flight and hit code (`sub_8231DF38`, `sub_8231D348`) was NOT read; "no homing" is
  established only for the set-up, not for the flight.
- So the shot is a projectile instance travelling along row 0 of the final matrix, not an instant trace
  in the weapon code.

#### 7. What this means for a hook

- A hook on `sub_82325770` (r3 = item, r4 = matrix, r5 = root, r6 = owner index) that rewrites rows 0..2
  decides the shot's DIRECTION for guns (before the game's own spread). It does NOT decide the position:
  `sub_8232C670` overwrites it with the muzzle attach point. Keep rows 1 and 2 square to row 0, the
  spread uses them.
- To own position as well: hook `sub_82325530` (r6 = the final matrix, after spread; r3 = item, r5 =
  owner index), or hook `sub_822C3778`'s result for the position.
- Player test: object from the owner index, u16 at +328 & 0x10.
- Which gun: compare r3 with `sub_82324460(rpgchar, 0)` and `sub_82324460(rpgchar, 2)` (rpgchar =
  [char+656]), or read item+474 / item+483.
- If the flag 0x10000000 case is live for a weapon, direction comes from the gun model already and the
  camera matrix is ignored.

#### 8. Not done

- Crosshair / aim point source (question 5): not looked at.
- The left trigger's press path; the meaning of inputs 2, 3, 5; the 0x10000000 flag's source; the
  projectile flight code; which template uses which class.

## 6k. The projectile's flight and hit, the `weapontargeting` flag, the aim assist's target (2026-11-28, `/pd`, static; the game was not launched)

What matters for aiming, in short (all `[inferred-static 2026-11-28]` unless said; nothing here has been run):

- **Correction to 6j:** `sub_8231DF38` is the projectile's HIT handler, not its flight. The flight step is
  `sub_8231CD90`, once per projectile per tick: a straight line trace from the old to the new position. **No homing,
  no aim correction**: nothing in the flight reads a target, the owner, the camera or the view angles. So the matrix
  the projectile is started with decides where it lands (plus gravity where a class has it, and a random ricochet).
- **The hit point** is in r5 (3 floats) at the entry of `sub_8231DF38`; the shooter is u16 [cluster + 626] >> 3.
  `vr_shot_aim.cpp` now hooks it, read only: `shot.hits`, `shot.hit_off` (degrees between the hit, seen from the
  muzzle, and the line the shot was started on), `shot.hit_dist` `[compile-verified 2026-11-28, not run]`.
- **Item flag 0x10000000 (item + 580, bit 28) is `weapontargeting`**, template data. For the PLAYER the test beside
  it in `sub_8232C670` always passes (the character data's vtable + 60 is `return 0` in all five vtables
  `[measured: the bytes]`), so with the flag set the player's shot ALWAYS takes its direction from the gun model's
  muzzle matrix. That agrees with the 7 simulator shots of 6j. Only an AI's shot can fall back to the handed-in
  direction (when no animation is playing).
- The two fire buttons: bit 0 of the buttons word (CD + 1064) drives item slot 0, bit 1 drives slot 2
  (`sub_8211C540`: the releases call `sub_82323EA8` with slot 0 and slot 2) `[inferred-static]`; slot 2 = the left
  gun `[hypothesis]`.
- The aim assist keeps a target OBJECT (CD + 8302), picked inside a cone around the view; it only nudges the yaw
  while the turn stick moves. It does not touch a shot. The crosshair's own source was not found.
- Tool: `dev-archive/tools/img.py` fixed the same day (the image is flat); `.data` constants printed by `fn.py`
  before 2026-11-28 may be wrong, `.rdata` ones were right.

The static read as handed over (inbox file `2026-11-28-pd-projectile-flight-and-crosshair.md`, folded in whole):

#### The Darkness: projectile flight and hit, the "weapontargeting" flag, the aim-assist target (2026-11-28)

From: a static reader working for the `/pd` session of 2026-11-28. Code reading only, no game run.
Tools: `dev-archive/tools` (`fn.py`, `callers.py`, `xref.py`, `g.py`, `img.py` after today's flat-mapping fix).
Follows dossier section 6j. Every claim is `[inferred-static]` unless tagged otherwise; `[measured]` is used only
for bytes read out of the image.

##### 0. Corrections to section 6j

- `sub_8231DF38` is NOT the flight. It is the cluster's "a projectile hit something" handler (vtable 0x8206B6A0
  slot +144 `[measured]`). The flight step is `sub_8231CD90`, called once per projectile per tick from
  `sub_8231D348` (slot +92 `[measured]`, the cluster's per-tick refresh).
- `sub_822DF300` and `sub_822DFAA8` do NOT set the item flag: their `oris ...,4096` is on field +364 of another
  object type. No code that sets bit 0x10000000 in item+580 at run time was found; it comes from the template.

##### 1. Flight and hit

### The instance record
`E = [cluster+1044] + 16 + index*112` (count of records at `[cluster+1044]+0`).

| Field | Meaning |
| --- | --- |
| E+0..63 | the start matrix (copied by `sub_8231C5A8`) |
| E+48..56 | current position (the matrix position, moved each tick) |
| E+64..72 | velocity, in units PER TICK |
| E+76 | life: -1 = flying, 0 = finished, >0 = ticks left before removal |
| E+88 | distance travelled so far, in units of 100 (adds speed * 0.01 per tick) |
| E+92 | flags (bit 0x100 = in use; 0x20 = does damage; 0x08, 0x1000, 0x200 take part in the ricochet test) |
| E+96 (u16) | object number of what it hit |

### Per tick: `sub_8231D348(cluster)`
For every record in use with life == -1: `sub_8231CD90(cluster, index)`, then `E+72 -= [cluster+1036]`
(gravity on the Z part of the velocity; the default is 0, set in `sub_8231AB60`). Records with life > 0 count
down. Then it rebuilds the cluster's bounding box from the positions. Nothing else touches the velocity.

### One step: `sub_8231CD90(cluster, index)`
- start = E+48, end = start + velocity (E+64). If the cluster flag `[cluster+1002] & 0x40` is set, end = start +
  normalised velocity * 32000 instead, and the projectile is ended after this one step: that flag makes the class an
  instant-hit ("hitscan") shot.
- One line trace start -> end: `sub_8231F200(cluster, start, end, r8 = result record)` which calls the server trace
  `sub_824329D0(server = [cluster+636], &start, &end, 64, 3, 75, result, ignore = u16[cluster+626] >> 3)`. A hit is
  `result+80 & 0x40000000`.
- No hit: position = end; `E+88 += speed * 0.01`; when `E+88 >= 200` the projectile ends (range limit, about
  20000 units).
- Hit: position = the hit point; message 4310 goes to the hit object; then the cluster's vtable +144
  (`sub_8231DF38`) is called.
- It reads only the record, the cluster's constants and a random table. **No target object, no owner, no camera,
  no view angles, no steering term anywhere in `sub_8231CD90`, `sub_8231D348`, `sub_8231F200`.**

**Verdict: a straight line from the start matrix along row 0 at a fixed speed per tick, one line trace per tick
from the old to the new position, optional gravity (Z only), optional instant-hit flag. No homing, no magnetism,
no correction toward the camera's aim point.** Whether the pistols' projectile class has the instant-hit flag or
gravity set is template data and was NOT read (one live read of `[cluster+1002]`, `[cluster+1024]` speed,
`[cluster+1036]` gravity would say).

Speed and gravity keys (`sub_8231BA30`, the cluster's key reader): value * 32 * tick length (`[server+412]`), so
they are stored per tick. Key name hashes: speed 0x9D2A1AF3, gravity 0xDDB90B8A, instant-hit 0xEE04EC39; the
readable names were not recovered.

### Where the hit point is known (the log point)
**Hook the entry of `sub_8231DF38` (guest 0x8231DF38).** Registers on entry:
- r3 = cluster object, r4 = projectile index,
- **r5 = pointer to three floats: the hit position X Y Z** (it is `result+96`),
- r6 = object number of what was hit (low 16 bits of `result+80`; 0 for the world `[hypothesis]`),
- r7 = pointer to the trace result record: +96 hit position again, +64 three floats used as the surface normal for
  the ricochet `[hypothesis: normal]`, +88 fraction along the segment, +140 / +144 surface and material,
- r8 = 1 when the hit object answered message 4310 with bit 0x08000000 (a special "deflect and spawn" case).
The two derived classes go through the same function (`sub_822D0510` and `sub_82320AD0` are thin wrappers that
call it), so one hook sees every projectile hit. The shooter: `u16[cluster+626] >> 3` is the object number passed
as "ignore" to the trace and as the attacker to the damage call.
A miss (nothing hit before the range limit) never reaches this function. To log every flight segment instead,
hook `sub_8231F200`: r4 = start X,Y packed as two floats in one 64-bit register, r5 = start Z in the high half,
r6 / r7 = the end the same way, r8 = result record (filled on return).

### What the hit handler does (`sub_8231DF38`)
Damage through `sub_823364D8` (damage record at cluster+672, falloff by distance from `sub_8231F290` fed with
E+88, force = velocity / 30), impact effects `sub_8231EB78`, impact sounds, and a random RICOCHET: with certain
record flags and a random number under a constant, it builds a new direction from the old velocity mirrored on the
surface plus a random part and starts a new projectile there with `sub_8231C5A8`. So a second "hit" log line from
the same shot is a ricochet, not a bent bullet.

### One trace at set-up (`sub_8231C5A8`)
When pellet spread is on (cluster+724 or +728 > 0) it traces from the start along row 0 for `[cluster+720]` units
(default 512); if the first thing hit is an object of one particular class (class hash 0x70EF3870) the pellet
spread is skipped. It does not change the aim.

##### 2. The item flag 0x10000000 = "weapontargeting"

- Item+580 is filled by `sub_822BF848` (the item's key reader): key hash 0x0F7191CD (the same hash is the flags key
  of about twenty other classes, so the key is the common flags key; the readable name, likely `FLAGS`, is
  `[hypothesis]`). Value text is translated by `sub_821F5660` -> `sub_821F5438` against the name table at
  0x82A3FCB0 and OR-ed into item+580. Item+584 is a second flag word, key `flags2`, table at 0x82A3FD48.
- Bit order = table order `[inferred-static]`, cross-checked: bit 13 is `__activated__` and `sub_82323DB8` sets
  0x2000 on activation.

Table at 0x82A3FCB0 (item+580) `[measured]`:

| Bit | Name | Bit | Name | Bit | Name | Bit | Name |
| --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | wallcollision | 8 | unselectable | 16 | needequippedlink | 24 | consume |
| 1 | noviewmodel | 9 | autoaim | 17 | keepaftermission | 25 | `__usable__` |
| 2 | playerlaserbeam | 10 | autoequip | 18 | droponunequip | 26 | nopickup |
| 3 | `__equipped__` | 11 | autoactivate | 19 | `__removed__` | 27 | mergeonly |
| 4 | rpgmodelflags | 12 | useless | 20 | renderquantity | 28 | **weapontargeting** |
| 5 | aiming | 13 | `__activated__` | 21 | questitem | 29 | singleshot |
| 6 | playerflashlight | 14 | needammo | 22 | forceselected | 30 | removeinstant |
| 7 | forcewalk | 15 | needlink | 23 | twohanded | 31 | nomerge |

Table at 0x82A3FD48 (item+584, `flags2`) `[measured]`, bits 0..21: unique, throwawayonempty, nolastthrowaway,
notselectable, cloneattachitem, nomuzzle, noammodraw, `__internal_use_0x80__`, forceshellemit, grabbableobject,
forceequipright, forceequipleft, permanent, drainsdarkness, autofjuff, transcendinventory, autopickup,
nopickupflash, nocivzone, forcesave, collectible_numbers, collectible_letters.

The live value 0xB2202629 decodes to: wallcollision, `__equipped__`, aiming, autoaim, autoequip, `__activated__`,
questitem, `__usable__`, weapontargeting, singleshot, nomerge. (`needammo` is not in it, and `questitem` on a
pistol looks odd: the decode follows the table mechanically, the meaning of those two was not checked.)

### The test beside it in `sub_8232C670` (at loc_8232C76C)
The whole muzzle matrix (direction too) is used when ALL of these hold:
1. r10 ("use the matrix as it is") is 0;
2. item+580 has weapontargeting;
3. the owner object has bit 0x20 in the u16 at owner+328 (otherwise the default: camera rotation, muzzle position);
4. and then, by who the owner is:
   - **player-controlled** (s16 at CD+10386 is not -1): the code calls the character data's vtable +60. In all five
     character-data classes that slot is `sub_825B75B8`, which is `return 0` `[measured: five vtables read]`, and 0
     means "use the muzzle matrix". **So for the player there is no animation test at all: with the flag set, the
     shot always takes the gun model's direction.**
   - **not player-controlled (AI)**: the object at CD+64, vtable +48 (`sub_821B0860`), returns the record at
     `[CD+452]`. The muzzle matrix is used only when u16 record+44 is not 0 AND u16 record+46 is below 0x8000.
     The reset code (`sub_8243A8C0`, `sub_821A0538`) writes +44 = 0, +46 = 0xFFFF and a start time of -1 at +72, and
     the network reader (`sub_82439B48`) fills the three together: it is an animation reference (resource number,
     sequence number, start time). So for AI the test is "an animation of that slot is playing"; when none is, the
     AI's shot uses the handed-in matrix's rotation with the muzzle position. Which animation slot it is (the
     overlay animation of the animation graph is the likely one) is `[hypothesis]`.
- The second use of the flag in the same function: AI owners with it get a fixed random spread of 0.1.

##### 3. Aim assist and its target (crosshair not established)

- There is no "trace from the camera to an aim point" in the aim assist. It works on a TARGET OBJECT kept in
  **CD+8302 (s16 object number, 0 = none)**.
- `sub_82198138(char, server)` (called from `sub_8211EAE0` every tick) keeps it: validates the current target with
  `sub_82197790`, drops it after a short timeout (CD+8308 tick, CD+8312 "lost" flag), or picks a new one with
  `sub_82197F68`.
- `sub_82197F68` (chooser): all objects with flag 0x8020 at +328 inside a sphere of 768 units around the
  character's position + 54 up (`sub_8242D690`); each is scored by `sub_82197790`; the highest score wins,
  characters (0x20) before the other kind.
- `sub_82197790(char, server, object, out score)` (the test): eye point = **CD+5760** (three floats), view
  direction = **CD+5712** (three floats); score = the dot product of the view direction with the direction to the
  target's aim point. It passes when the distance is within range (768, or 384 for a new target of some kinds), the
  dot is above a limit that slides from 0.977 (near) to 0.998 (far) and is tightened by the float at CD+9700, and a
  line trace `sub_824329D0` from eye + 10 * direction to the target's point hits nothing. So the "aim point" is a
  cone around the VIEW direction, not a traced point. When CD+10300 & 2 and CD+10302 is set, the eye and direction
  come from another object (message 32 to it) instead `[hypothesis: a controlled creature]`.
- `sub_82126568(char, server, f1)` (the assist): only for the player, only while the turn input CD+1020 is above
  0.01 and turning toward the target. It nudges the yaw CD+1048 (and CD+1036) toward the target's direction by
  ((range - distance) / range)^2 * |turn input| * 0.2; range 768 for a character target, 384 otherwise. Yaw only,
  no pitch. With no stick turning it does nothing.
- Also in `sub_82198138`: when the byte at CD+10096 is 1 the yaw (CD+1048) and pitch (CD+1044) are SET outright
  to face a point (from CD+5760 toward a point at CD+5796 or CD+5820). What turns that mode on was not read.
- In VR terms: the assist steers the view angles toward a target chosen by the view direction (CD+5712), so it
  follows the head or camera, never the gun; the projectile itself is never steered.

##### 4. Not established

- The crosshair: where it is drawn and whether it reads CD+8302 or makes its own trace. Not read
  (`sub_821570E8` and `sub_8211FC10` read CD+8302 and are the places to start; `sub_821570E8` also calls the trace
  and the camera function).
- Who writes CD+5712 / CD+5760 (assumed the camera's direction and position; not traced).
- The projectile class values of the pistols (instant-hit flag, speed, gravity, spread): template data.
- The readable names of the hashed keys; the name of the item flags key.
- Whether object number 0 in r6 of `sub_8231DF38` always means the world.
- What the special class with hash 0x70EF3870 is (it is also treated specially by the target test).

## 6l. The Creeping Dark's view: where it is made, and the level switch (2026-11-28, `/pd`, static; the game was not launched)

Full note: `modding-notes/2026-11-28e-the-snake-ride-reaches-our-camera-hook.md`. All `[inferred-static 2026-11-28]`
unless said.

- **Classes:** `CWObject_CreepingDark` (create `sub_8269F9F0`, 800 bytes, vtable 0x82092628, parent `CWObject`) and
  `CWObject_CreepingDarkEntity` (create `sub_8269FA88`, 640 bytes, vtable 0x820926C8, parent `CWObject_Model`: the
  snake's visible model).
- **The chain:** our hook `sub_823F9B00` -> message 32 to the player -> `sub_821570E8` (jump table 0x82157158, index 30
  `[measured: table read]`) -> `sub_821DC6F8`, the character's camera (its only caller). There: CD + 8300 set = a
  scripted camera object (message 569); else, when CD + 7664 bit 0x200 is set and the object in CD + 7676 exists,
  **`sub_82699568`, the snake's camera**, rotation from a quaternion pair in the owner's CD (+8336, +8352) blended by
  the tick fraction: it rolls with walls and ceilings. For 5 ticks in and out it is blended with Jackie's camera
  `sub_821DC078` (quaternion blend, t = ticks * 0.2); after that the snake's matrix is used as it is. **`sub_821DC078`
  does not build the ride.**
- **Our level view already applies to it** (`ctl.flat_view`, port b038+), with two holes: forward near vertical (level
  part under 0.2, a wall) is left unlevelled, and a ceiling stays upside down. `ctl.level`'s stick push would read the
  wall's slope as pitch.
- **`ctl.snake_level` (DK_VR_SNAKE_LEVEL, default 0), port b045, `vr_snake_view.cpp`:** a watch-only hook on
  `sub_82699568`; with the switch on, during a ride the view is rebuilt level at every pitch and right side up, and the
  level push is held off. `[compile-verified 2026-11-28]`, the levelling `[verified-numerically 2026-11-28]` on the
  shipped file (`port-project/tests/snake_level/`, 24 poses + a pitch sweep). Not run in the game.
- **Not established:** whether the snake's head and body are drawn in front of the ride camera; who writes the
  quaternions; whether the right stick steers the snake. Side find: messages 4257 / 4258 set and clear the object a
  character's camera follows (CD + 10302), sent on message 4111 by the mounted turret, not the snake.
- **Run 2026-11-28 (`/lm`, simulator, port b045; note `modding-notes/2026-11-28f-the-ride-camera-leaves-our-hook.md`):
  the hook sees only the ride's first second.** `snake.views` 84 / 162 over two rides = the right function
  `[verified-live 2026-11-28, n=2]`, but each answered for ~1.1 s while the second ride went on ~45 s, the camera
  ~1,000 units from Jackie `[measured from the log, n=1 long ride]`. Pictures of the long part: low over the ground,
  Jackie's two arms at the bottom, no snake head or body. After a level restart the power did not fire again (n=5,
  cause unknown). Reaching it: NY3_Mansion by the level jump, wait ~90 s for the scripted darkening, Y, left trigger.
- **The reader (static, `engine-research/2026-11-28-reader-snake-steering-and-drawing.md`):** `sub_82699568` answers 1
  on every ride state; it is `sub_821DC6F8` that stops asking. Before the snake branch every path needs r22's client
  data (r22 = the character, or `sub_8211B688(char)`, a getter walking + 584, on the 0x821DCB1C branch), then r22 CD +
  7664 bit 0x200 and the object numbered + 7676. **Steering:** CD + 8316 / + 8320 (pitch / yaw, the right stick's LOOK
  record, `sub_821A6928`) plus the left stick's side axis (CD + 1020, `sub_826990B0`); nothing reads the drawn view, so
  levelling the view cannot steer the snake; ⚠️ our Quest layout and `ctl.no_pitch` give the snake no pitch.
  **Drawing:** + 364 flag names at 0x82A3ED64 `[measured]` (0x1 INVISIBLE, 0x2 LINKINFINITE, 0x4 NOUPDATE, 0x8
  NOREFRESH, 0x10 PREDICT, 0x20 HIGHPRECISION, 0x40 HASHDIRTY, 0x80 VELOCITY); `CWObject_CreepingDarkEntity` spawns with
  9 = INVISIBLE + NOREFRESH. The snake's data = *(snake + 396) (`sub_82697E80`), its + 345 the ride state, + 144 the
  owner's number. All `[inferred-static 2026-11-28]` unless tagged.
- **Port b047 (2026-11-29, `/pd`; note `modding-notes/2026-11-29-a-watch-on-the-characters-camera.md`):** a watch on
  `sub_821DC6F8` (`vr_snake_watch.cpp`, `ctl.snake_watch`, default 1), one `[SNAKEW]` line per call while the Creeping
  Dark is out with every gate above, r22, the snake data + 345 and both answers; `snake.*` registered at the bridge's
  start. `[compile-verified 2026-11-29]`, not run.

## 6m. Where the held guns are drawn, and one gun (2026-11-29, `/pd`, static; the game was not launched)

Full note: `modding-notes/2026-11-29b-one-gun-and-the-left-hand-docks.md`. All `[inferred-static 2026-11-29]` unless said.

- **The held items are "attach model" records in the character's ClientData:** record A at CD + 9760, record B at
  CD + 9872, a third at CD + 10128. In a record: + 42 the model number (u16), + 50 the attach point on the body, + 59
  the bone (the item's + 474 / + 483, 6j). Per record the renderers test a flags byte (CD + 10064 / + 10104: bit 0x02
  clear, bit 0x08 set), a hide mask (CD + 388 | 404 | 408: bit 0x80000000 for A, 0x20 for B) and take a fade byte
  (CD + 8232 / + 8233).
- **The renderers:** `sub_82165D20` (from `sub_8210F698` / `sub_82117530`) and `sub_82129D90` (a vtable entry). For
  each record: `sub_821D4BC8`(record, ...) -> 0 = nothing held (skip), else `sub_821D4E18` draws it. `sub_821D4BC8`
  looks the model up (`sub_821046F8`), stores it through the pointer its caller left at 84(r1), and returns 0 when
  there is none; 11 callers. `sub_821D4660` places the item (attach point `sub_82422580` through the record's bone);
  bone 22 is special-cased through bone 16 = the right hand ("R_"), so 22 is expected to be the right hand's weapon
  bone.
- **The dual-wield flag is a dead end** `[disproved 2026-11-14, live]`: the pair comes out with it cleared.
- **Port b048, `gun.one` (default 1), `vr_one_gun.cpp`:** `sub_821D4BC8` answered "nothing held" for record B of the
  player's ClientData while record A holds a model; no game data changed. B = the left-hand gun is inferred (drawn
  second, second hide bit; slot 2 in 6j), the run's `[GUN]` line settles it (`gun.entry 0` = the other record).
  **`dock.on` (default 1), `vr_gun_dock.cpp`:** the left grip docks the left hand's IK target on a spot beside the
  right hand, riding with the gun; maths `[verified-numerically 2026-11-29]` (`port-project/tests/gun_dock/`), spot
  and reach are first guesses. `[compile-verified 2026-11-29]`, not run.

## 6n. One gun, run: the drawn body is a second ClientData (2026-11-29, `/lm`, simulator)

Full note: `modding-notes/2026-11-29c-one-gun-runs-the-drawn-body-is-a-second-copy.md`.

- **Record A (CD + 9760) = the right-hand gun, bone 22; record B (CD + 9872) = the left-hand gun, bone 23**; the
  pistols are model 124 in both `[verified-live 2026-11-29, simulator, n=5 runs]`.
- **The picture is made from another ClientData than the one the hand IK solve runs on.** The character drawer
  `sub_82165D20` asks `sub_821D4BC8` about records A / B of a second object of the player's kind (vtable 0x82061FE0),
  from 0x821680D0 (A) and 0x82168284 (B); `sub_82164A88` (0x82164BB0) asks about the hand hook's object every frame
  and draws nothing `[measured 2026-11-29, one run's caller table]`. Answering "empty" at 0x82168284 takes the left
  pistol off the screen `[verified-live, n=3 runs]`. Port b049 does that for the player's kind (`vr_one_gun.cpp`).
- `[disproved 2026-11-29, live, n=1]` skipping the `sub_821D4E18` calls after them does not remove the pistols.
- **DEAD END for "is a gun out":** ClientData + 0x1BE8 (the pose number, 6 with the pistols on 2026-11-10) read 0 with
  the pistols out in NY3_Mansion `[measured 2026-11-29, n=3]`. Use record A's model (CD + 9802, u16) instead.
- **The left-hand dock runs** (left grip near the gun; 4 of 5 squeezes; rides with the gun; lets go)
  `[verified-live 2026-11-29, simulator]`. Not worn.

- **2026-11-30, port b050:** the dock spot is the Grip Zones window's "grip" zone: `vr_zones_link.cpp` keeps
  `zones.json` / `zones_state.json` in `reframework/data/grip_zones` beside the program; built-in spot 5 cm lower after
  Tefa's wear of b049 `[verified-live 2026-11-30, simulator, n=1]`. Note `modding-notes/2026-11-30-the-dock-spot-is-a-grip-zones-zone.md`.

## 6o. Ammunition and the reload, read from the code (2026-11-29, the `/lm` reader, static)

Full text: `engine-research/2026-11-29-reload-and-ammo-static.md`. All `[inferred-static 2026-11-29]`; nothing run.

- The rounds live in the weapon ITEM (`sub_82324460`([char + 656], slot) gets it): + 396 rounds (s16), + 398 magazine
  size, + 400 shots since reload, + 872 spare magazines, + 876 their cap, + 868 bit 0x40 "reload asked". The
  ClientData numbers are per-tick copies (`sub_82193C90`): **CD + 0x1BC4 = slot 0 = the RIGHT magazine, CD + 0x1BC6 =
  slot 2 = the left** (corrects 6j / note 2026-11-29b), CD + 7146 the reserve shown. Writing the copies does nothing.
- A shot takes rounds in `sub_82325CA8`(item, rounds, .., owner) (item + 396 -= r4); `sub_82325E70` refuses at 0.
- Two kinds of reload, by template flags: the magazine kind (button = bit 0x80 of CD + 1064, pad "button3", in
  `sub_8211C540`; automatic in `sub_82193C90` when the magazine is 0 and a spare exists; the animation's message 4333
  ends in `sub_8232C140` = magazine full, spares - 1) and the swap kind (`throwawayonempty`: the empty gun is thrown
  away and a spare gun drawn; `sub_8218C4E0`, `sub_82329ED8`). **Which kind the pistols are: the SWAP kind** (2026-11-30: flags2 0x49017 = throwawayonempty + nolastthrowaway, class 3, read live in NY3_Mansion `[measured 2026-11-30, simulator]`; before that: not settled)
  `[hypothesis: the swap]`; one live read of both items settles it (+ 584, + 328, + 320, + 396, + 398, + 872, + 876).
- For a hand reload: hold the game off 0 by hooking `sub_82325CA8` (the last round is not taken, our own "empty" flag,
  the trigger held back), and on the gesture write item + 396 = 0 once so the game's own reload or swap runs with its
  own bookkeeping. Never write the hidden left gun to 0 (a spare gun would be drawn into the hidden hand).
- Seen in passing: console names `giveall` / `nextweapon` / `prevweapon` (0x8208065C, 0x82080720, 0x8208072C): a lead
  for the unlock-everything job.
- 2026-11-30: **equip a weapon by its number:** `sub_8217FF98(character, item + 320)` `[verified-live 2026-11-30, simulator, n=4]` (the holsters, `vr_holsters.cpp`; #0 = the empty hands puts the gun away). The inventory walk and inventory 0 in NY3_Mansion: `modding-notes/2026-11-30b-holsters-slide-and-magazine-well.md`.

## 6p. The pistol's own slide and magazine, and where a held item's bones are set (2026-12-02, `/pd`, static; the game was not launched)

Full note: `modding-notes/2026-12-02-the-pistol-has-a-slide-and-a-magazine-of-its-own.md`.

- **`models\weapons\gun_1911.xmd` has 5 bones, every point tied to one** `[measured 2026-12-02, static, the file's
  SKELETON / NODES and BONEDEFORM blocks]`: 0 the frame (1,012 points), 1 a parent with no points, **2 the slide**
  (532 points, pivot 1.89, 0, 1.06), 3 the hammer (98), **4 the magazine** (74 points, pivot 0.33, 0, 0.77, 4.3 long,
  leaning 0.18, 0, 0.98). Which part is which is read from each bone's box `[inferred-static]`. Model space: +x the
  barrel, +z up.
- **File format** `[measured]`: `VERTEXFRAMES` = 52-byte head (box min + 8, box max + 20, count + 48), count x 6 bytes
  positions (3 x u16 over the box), count x 9 bytes more; `BONEDEFORM` = count, count x 4, count, count x 2 (bone,
  weight). A model's pieces can be split over archives: the pistol needed `GUIPrecache.XDF` + `GameContext_Create.XDF`.
- **No magazine model exists**; `models\pickups\ammo.xmd` is in the multiplayer maps only. Every gun has a `_shell`.
- **A held item's bones** `[inferred-static 2026-12-02]`: `sub_821D4BC8` -> animation state (r9, 88 bytes) + 64 = a
  skeleton instance (made per frame by `sub_8228E4C0` when the caller passes r5, else kept at record + 108), then
  `sub_821D3DA0(record, skeleton, animation state, item world 4x4, r7, &now)` (its only caller) -> layers from
  `sub_82428238` -> `sub_824220E8` fills `*(instance + 36) + 64 * bone`. **No layer playing: animation state + 64 is
  set to 0 and the item is drawn stiff.**
- `sub_821D4E18` draws up to three extra models on the item's attach points (record + 44 / 46 / 48), `sub_821D5360`
  timed effect models (record + 80); neither draws the item itself (why the 2026-11-29 skip removed nothing).
- **Port b063** (`vr_gun_model.cpp`, hook on `sub_821D3DA0`): bone 2 moved back with the hand's pull and locked 75 %
  back while empty; bone 4 dropped, folded away, or part of the way in; the left-hand record drawn with all but bone 4
  folded away = a magazine in the left hand. `[compile-verified 2026-12-02]`, rules `[verified-numerically]`.
- **Run** `[verified-live 2026-12-02, b063, simulator, NY3_Mansion, n=1 run, 3 reload cycles over 2 launches]`: the
  running pistol has the file's 5 bones and pivots (1.887, 1.056 / 0.328, 0.771); `gunmodel.other` 0. The slide is
  seen back with the pull and locked back while empty (pictures from the side: the bare barrel out in front); the
  magazine is seen in the left hand, half way out of the grip along the handle at the well with no left trigger
  (`well.in` 0), flush after a 3 cm push ("7 of 7"), and the rack from the locked spot fires again. The held pistol
  **always played an animation** (`gunmodel.stiff_made` 0 all run): the "instance put back" path never ran.
- **The renderer takes the bone table as the whole transform to world** `[inferred-static 2026-12-02, the reader]`:
  `sub_825C4C50` (`CXR_Model_TriangleMesh` + 104) uses an identity model matrix when animation state + 64 is set and
  the model has bit 0x20000000 at + 80, and hands the table to the palette by pointer at render time (after our hook).
  The held item is queued by the engine's vtable + 100 (`sub_825E45B8`) as a 240-byte entry with a shallow copy of
  the 88-byte state. Consistent with the run (the moved bones show).
- **Seen from outside, the pistol's well looks the same full or empty**: the magazine sits inside the grip (its lowest
  point 0.04 units below the frame's); only its way in (and the 0.35 s drop, not caught on a picture) shows.

## 6q. The Darkness heads: two models, drawn by the tentacle system (2026-12-02, `/pd`, static; the game was not launched)

Full note: `modding-notes/2026-12-02c-the-darkness-heads-are-two-snakes-of-bones.md`.

- **The heads are `models\characters\darkness\hugin_01_00.xmd` (48 bones) and `munin_01_00.xmd` (47)** `[measured
  2026-12-02, static]`, in every campaign level's `_Common` / `_Precache` archives: bone 0 the root, **1..10 the neck**
  (one chain, x -12.21 .. -1.75), **11 the head**, 20 / 41 the snout, 25.. the jaw, 35-38 and 46 side bones on the neck,
  47 (hugin only) in the mouth. Animations `anim\demonhead\*.xsa` (incl. `human_response.xsa`), graph
  `anim\animgraphs\ag2demonheads.xah`.
- **They are drawn by `CWObject_TentacleSystem`'s client render `sub_827357E0`** `[inferred-static 2026-12-02]` (name at
  0x820951D0, function table 0x820952B8; called only from `sub_82716C28`): instance by `sub_8228E4C0` into the state at
  r1 + 448 (+ 64), layers `sub_82428238`, bones `sub_824220E8`, then `engine->vtbl[+100]` (`sub_825E45B8`) four times
  with that state; the eaten heart is drawn at the instance's bone 47 when it has more than 47 bones.
- **Port b064** (`vr_heads.cpp`, hooks on `sub_827357E0` and `sub_825E45B8`): the neck joints are pushed away from the
  hands and spring back; `[compile-verified 2026-12-02]`, rules `[verified-numerically]` (30 tests), **not run**.
- Tool: a who-calls-whom index of the generated code made the find quick (scratch scripts `idx.py`, `q.py`, `vtd.py`,
  `strs_of.py`, kept in `staging/the-darkness-vr/heads-2026-12-02/`).

## 6r. Hands bump into the body and the gun; the heads are skinned from a later copy (2026-12-02, `/lm`, simulator)

Full note: `modding-notes/2026-12-02d-hands-bump-into-the-body-and-the-gun.md`.

- **World up is +z** `[measured 2026-12-02]` (0.12 m below the head = 4.7 units lower z). Camera rows: + 0 right,
  + 16 screen-down, + 32 forward, + 48 position (6d); the down row is world -z only with the head level.
- **Jackie's own collision capsules** (`PHYSCAPSULES` in `j_e_noguns.xmd`, 19 x 36 bytes: radius, end A, end B, bone,
  flag) `[measured, the reader]`; the model is ~32 units a metre, the hands 39.37.
- **The pistol in the right controller's rows** `[measured, 7 shots]`: barrel (0.472, -0.882, 0.004), gun up
  (-0.502, -0.264, 0.823): turned 28 degrees from -Y; muzzle ~(1.98, -6.74, 1.74). Depends on the saved hand pose.
- **Port b067** (`vr_body_touch*.cpp`): hands pushed out of a head ball, a chest capsule, each other and the gun
  capsule `[verified-live 2026-12-02, simulator, n=1]`; installed as `build-home-xr-b067`.
- **The heads** (6q): edits to the tentacle render's skeleton instance do not show, at the engine call or after the
  bone step; the skin probe's palette nudge of bone 11 does `[verified-live 2026-12-02, n=1]`. Next: the palette.

## 6s. From the engine's queue to the shader: the palette descriptor, and the heads pushed there (2026-12-02, `/pd`, static; the game was not launched)

Full note: `modding-notes/2026-12-02e-the-heads-are-pushed-at-the-palette.md`. All `[inferred-static 2026-12-02]`
unless marked.

- **The engine's "draw this model"** (`sub_825E45B8`, engine table + 100), r7 = 0: a 240-byte queue entry (+ 0 world
  matrix, + 64 identity, **+ 128 the 88-byte animation state**, + 216 / + 220 the model's answers, + 224 flags). The
  state is copied by the model's + 44 (`sub_821386E8` -> `sub_8212EC20`), field by field: **the skeleton instance at
  + 64 goes over as an address, the bones are not copied.** r7 = 1 draws at once (`sub_825DFCC8`).
- **`CXR_Model_TriangleMesh`'s function table: `0x8208DE20`** (+ 100 `sub_825C4B88` -> + 104 `sub_825C4C50`, the mesh
  draw; a model with levels of detail passes the same arguments to the chosen level).
- **The mesh draw makes the palette descriptor per skinned mesh part** (16 bytes from the frame's heap): **+ 0 the
  table `*(instance + 36)` by address, + 4 the part's u16 bone list or 0, + 8 the bone count** (the part's with a
  list, else the instance's u16 + 60), + 14 the instance's u16 + 68. Its address goes to the draw's attribute + 640.
- **The palette writer `sub_8224AB18`** (6e) copies slot i = bone `list[i]` (or i), at most 52, as it is, to c96
  onward in the shadow `*(RC + 15748) + 3456`; it runs only when the descriptor's address differs from `RC + 17192`.
- **The skeleton instance** (`sub_8228E4C0`): + 32 and + 36 two 64-byte-a-bone tables, + 40 a float a bone,
  + 58 / 60 / 62 the count, + 68 a u16 (0xFFFF).
- **The tentacle draw writes the + 36 table again after its bone step** (loop at `0x82738120`), then queues the head
  and has `sub_82739CE0` draw the same model up to five more times (layers) with a copy of the state.
- **Not explained:** why a write into that table at the engine's call (b064) did not show; by this reading it is the
  table the palette is copied from.
- **Port b068** (`vr_heads.cpp` rewritten): the push is added to the shader's bone numbers right after the game's
  copy (hook on `sub_8224AB18`); a head's palette is told by its table's address noted at the engine's call inside
  the tentacle draw, or, while none ever matched, by 47 / 48 bones with no list. `[compile-verified 2026-12-02]`,
  rules `[verified-numerically]` (30 tests), **not run**; `build-test-b068`, saved `heads/v0.1.0-b061`.
- Tool: `dev-archive/tools/vt.py` (where a function's address sits in the image; the functions at a table's offsets).

**The run (2026-12-02 ~20:40-21:05, `/lm`, pretend headset; note `modding-notes/2026-12-02f-the-heads-bend-away-on-the-picture.md`).**
The drawn head palettes are the tables noted at the engine's call (`heads.pal_hit0` / `pal_hit1` ~12,200 each over
2,175 tentacle frames, about 5.6 palettes a head a frame, every one with a bone list), and nothing rewrites the table
between the engine's call and the copy (`heads.changed` 0) `[verified-live 2026-12-02, simulator, n=1 run]`. The push
onto the shader's numbers after the game's copy SHOWS: `heads.test_z` 20 lifts both heads to the top of the view in
both eyes, the necks stretched from their roots; 0 puts them back `[verified-live 2026-12-02, simulator, n=1 run]`.
The table is in world units like the hands (heads 19-23 units from a hand at rest, 3 at the closest of a pretend-hand
sweep) `[measured 2026-12-02]`. No frame cost: 111.8 on / 111.1 off `[measured 2026-12-02, 3 x 10 s each]`.
⚠️ `heads.near*`, `depth`, `joint` are read from the table BEFORE the push: they read the same on and off.
**Dead end kept:** why the b064 write into the very same table at the engine's call did not show is still NOT
explained (the table is the drawn one and is not rewritten); not needed since b068.
**The heads' own reaction (the reader, static, `engine-research/2026-12-02-mod-heads-hiss-colour-anger.md`, corrected
by `engine-research/2026-12-17-reader-heads-colour-hiss-recipes.md`: read the later one first):** `human_response.xsa` and `hitEffect_tentacle` are not it (enemy responses; tentacle blood); the heads
have their own hiss / snarl / growl sounds, growls in `demonhead.xsa`, an impulse sender `sub_82728B20`, and tattoo glow
layers in `sub_82739CE0` `[inferred-static 2026-12-02]`. From the later read: the heads are tentacle slots 1 and 2 (token
bytes `cd + 1649`, `cd + 2289`); animation state + 32 is an ARGB every surface layer's colour is multiplied by, and the
game itself tints the heads through it; impulses 20 / 22 / 25 are the three `hrt` animations on an idle timer, not growls.
Built on it: port b087 (`modding-notes/2026-12-17-fingers-give-way-and-the-heads-answer-a-touch.md`).

### The held gun's learned place, and the touch push while a hand is held on a move (2026-12-23, `/lm`, simulator, port b092)

- A hand docked on a gun part is never pushed off the gun. The `[TOUCH] the left hand met the gun (moved 0.7 units)` line
  during a move is the one solve in which the hand changes rows and is not docked `[measured 2026-12-23, n=4 of 4]`.
- The 1911's learned place is 0.22 right / -0.70 back / 1.36 up with the barrel on the controller's line when the robot's
  hands start after the level is live `[verified-live, simulator, n=2 launches]`; one launch with the hands started earlier gave
  another place, 7 degrees off `[measured 2026-12-22, n=1]`; why is a `[hypothesis]` (note 2026-12-23).
- The game makes held items anew, with new uids, when its two-gun hands shuffle `[measured 2026-12-23, n=1]`.

### Every gun's moving bones, and the reserve proved (2026-12-23, `/lm`, simulator, ports b093 to b095)

Note: `modding-notes/2026-12-23b-every-guns-parts-and-the-dead-gun.md`. Reader's text: `2026-12-23-reader-long-gun-reserve-and-reload.md`.

- Rack / magazine bone per gun: 1911 2 / 4, .50 3 / 4, SO2 2 / 3, SMG 2 / 3, combat shotgun 3 (the pump) / none, riot shotgun
  1 / 2, assault rifle 3 / 2, tactical rifle 3 / 2, WW1 rifle 2 / none. Drawn moved on all but the WW1 rifle
  `[verified-live 2026-12-23, simulator, n=1 each]`; seen as the right piece on the 1911, .50, SO2 and SMG only.
- **A gun's reserve is item + 872 = spare MAGAZINES** `[verified-live 2026-12-23, simulator, n=2]`: the assault rifle at 0 filled
  itself to 20 and the field went 2, 1, 0. One given gun = one full magazine, 0 spare.
- Two kinds `[measured, Sv.xcr]`: MAGAZINE (assault 13, tactical 14, WW1 rifle 9, riot 20, combat 21: guns of one number
  merge) and SWAP (`throwawayonempty`: SMG 4 and all number 1 pistols: the reserve is the other guns of that number).
- The game's reload is `sub_8232C140(item, owner number)`: rounds = size, + 872 - 1, all at once, the shotguns too; the rounds left in
  the old magazine are lost. Called by message 4333 from inside the animation. `[inferred-static 2026-12-23]`; never called by us.
- Dead end: holding back the last round on a gun our reload does not cover kills that gun (ports up to b093).

## 6t. The game's own "give an item by name", and the cheats' fixed no (2026-12-03, `/pd`, static; the game was not launched)

Full note: `modding-notes/2026-12-03b-the-games-own-give-item.md`. All `[inferred-static 2026-12-03]`; nothing run.

- **`sub_8218B4C0(character, a, b, template name (char*), sender's object number, 0, 0)`** = the character's
  pick-up-by-name; it hands the name to the RPG character's pickup `sub_82323198([character + 656], ..)`. Called by
  the world pickup object (`sub_822BCD28`, a = b = 1), by the character's message handler `sub_8214D938` (the level
  scripts' way; the name is the message's text at msg + 40) and by the cheat `giveall`. `b != 0` also selects the item.
- **The character's network-command handler is `sub_82126828`**: 24 kinds (table 0x82126A38); the control commands
  32..61 through a second table at 0x821273D4. 35 `giveall` = 0x82127854: every name of the character's comma list at
  character + 1432, then weapon_Ancient_1 / _2, the Darkness power flags, the 15 `ai_darkling_*` names (table
  0x82A472C0, `sub_82187A20`). 55..59 = givedarknesslevel1..5 (`sub_821A8CF0(ClientData + 7668, n - 55)`), 60 / 61
  the demon arm, 42 `summon` (the server's table slot + 588 makes an object by name, 96 units ahead).
- **Every one of those cheats first asks the character's table slot + 324 and that is `sub_825B75B8` = "return 0"** in
  all 11 character tables: the shipped game's cheats are switched off at that one place. (A shared stub: not hooked.)
- **`cl_additem` is a stub** (note 2026-12-03, section 5).
- **Port b072** (`vr_give.cpp`, called from the holsters' hook on `sub_8211C540`): giveall's own call made by us,
  the name on borrowed guest stack; `DK_GIVE`, `give.item`, `give.set`, `give.select`. `[compile-verified 2026-12-03]`,
  rules 21 of 21 `[verified-numerically]`. NOT RUN. This is the game's unlock-everything route.
- NOT established: the answer on a name the level does not hold; what `a` does; which class the long guns are.

## 6u. B ejects the magazine (2026-12-03, `/pd`, port b073; the game was not launched)

Note: `modding-notes/2026-12-03c-b-ejects-the-magazine.md`. Built on 6o / 6p (the magazine is the pistol's bone 4;
the rounds live in item + 396). No new engine facts: the eject is ours, the game's count is not split (a magazine out
of the gun is our state only), and B is withheld from the pad while the pistol (item #1) is in hand. `[compile-verified 2026-12-03]`, NOT RUN.

## 6v. Long guns in hand, their classes, the eject run, the give switch per Jackie (2026-12-03, `/lm`, simulator)

Note: `modding-notes/2026-12-03d-long-guns-in-hand-and-the-eject-run.md`. The reader's two static reads:
`engine-research/2026-12-03-reader-pickup-refusal.md`, `engine-research/2026-12-03-reader-give-all-templates.md`.

- **The pickup works** `[verified-live 2026-12-03, simulator, n=1 each]`: `sub_8218B4C0` with giveall's arguments adds
  the item; a new gun goes into the right hand by itself when the hands were empty or held a long gun. All 14 table
  names given in NY3_Mansion with no crash (the three whose models are not in the level's archives too).
- **Gun classes by vtable** (live, the reader's names from the type chains `[measured static]`): **ShotGun 8206DFF0**
  (ShgCombat #21, ShgRiot #20), **Rifle 8206C490** (Automatic #13, Tactical #14, OW_Rifle_1 #9, OW_Rifle_2 #10),
  **Gun 8206F578** (the pistols #1, SMG #4, revolvers, nailgun). Class 6 = the long guns. **The SMG is dual-wielded by
  the game** (a second one in inv2), so it stays a one-hand gun. Weapon base 0x8206BE48; MiniGun, PhysControl,
  Flashbang, AngelusChain also derive from Weapon.
- **The pickup's refusals** `[inferred-static]`: no template (a clean 0, a plain CRPG_Object stand-in, no crash), not
  an item, the item's accept says 0, no inventory for its number. No "full" check. The same number already carried:
  a = 0 merges (rounds and spare magazines move across; no new entry), a != 0 replaces. **Its answer does not prove
  a give: count `holster.inv`.**
- **Two player-kind characters tick at the holsters' hook** `[measured 2026-12-03, n=2 runs]`: each with its own RPG
  object and inventory (the log's alternating `[HOLSTER]` lists). Port b075 gives each its own list (DK_GIVE once per
  RPG object, a name waits for its Jackie's tick). Only one of them follows `holster.want`.
- **The two-hand aim on real long guns** (b071's rule): the shotgun on the line = one-handed to 0.1 deg; the assault
  rifle about 2 deg low; 15 cm aside = about 20 deg for both `[verified-live, n=1 each]`.
- **DRK-025 b073 run:** falls with no LG, caught in the palm at the well with LG, pulled down, pushed back with its own
  rounds, falls with LG on the front grip; one chamber round then held `[verified-live, simulator, n=1-2]`.
- Bones of the held gun (`gunmodel.nodes`): pistol 5, ShgCombat 5, Automatic 4, SMG 4, ShgRiot 3 `[measured, n=1]`.

## 6w. The left gun is a second item: how the game pairs guns, and the same-kind rule (2026-12-26, `/lm` and its reader; simulator)

- **Every pistol is paired.** When a gun with the flag `cloneattachitem` (flags2 0x10: every number 1 pistol, the SMG, the Darkness guns) comes into the right hand, `sub_8232D4E0(r3 = &right item + 896, r4 = owner number, r5 = the RPG object, r7 = the right item)` puts a LEFT gun into inventory 2: (2) the item whose uid is remembered at right + 896, whatever kind; else (3) the first other item of the same NUMBER (`sub_8232A2A8`, + 320); else (4) a copy of the right gun. The left item's number gets + 512 (#513 = a pistol on the left). The way back is `sub_8232D880` (the item returns to inventory 0 with a NEW uid). `[inferred-static 2026-12-26]`; the arguments, step 2 and step 4 `[verified-live 2026-12-26, port b102 to b105, n=4 runs]`.
- **All pistols are number 1**, so the left gun of a .50 was the SO2 or the 1911 by carrying order `[measured 2026-12-26, port b101, n=3]`: a mixed pair is the game's own behaviour (the start of DRK-065), and with `gun.one` it took a pistol off our wheel.
- **Other characters pair through the same routine** (calls with an SMG, number 4 magazine 30, were seen at the level's start) `[measured, n=3 runs]`.
- **Port b105 (DRK-066):** for the player's pistols and SMG the partner is a carried gun of the same kind (its uid written to r3), or the game's copy (the other kinds of that number out of sight for the call). The hidden left gun of the same kind counts as the reload's spare and keeps one round. One copy per lone kind, then reused: the item count stops growing (most of DRK-015).
- Dead end kept: the `permanent` branch in the way back is a refill, not a copy (the reader's own correction).
- Full reading: `engine-research/2026-12-26-reader-two-different-guns.md`, `2026-12-26-reader-hidden-left-partner.md`; the run: `modding-notes/2026-12-26-b101-runs-the-hidden-left-partner-b105.md`.
- **The uploads between draws (DRK-011, SDK patch 22, port b100):** about 340 buffer requests and 290 state changes a submission in NY3_Mansion; with `DK_HOIST_UPLOADS=1` every page moves in front of the draws and the state changes are 0, and the frame rate does not rise `[measured 2026-12-26, n=1 each]`. The per-draw cost is not there.

## 6x. The arm solve's lengths, scaled bones, and a shot on the held gun (2026-12-28, `/lm` and its reader; simulator)

- **The composer takes a scaled bone** `[verified-live 2026-12-28, simulator, n=2 puts]`: a hand's local scaled 1.25 is drawn at 1.250 (read back
  from the composed matrices). Both composers (`sub_82420678`, `sub_824208D8`) are plain matrix products, nothing is normalised
  `[inferred-static 2026-12-28]`.
- **The arm's lengths are stored nowhere** `[inferred-static 2026-12-28]`: `sub_821EE4E0` measures them at every solve; a joint's place = its
  bind pivot (shared skeleton record) x its PARENT's composed matrix (`*(SI+36)`). It never reads a local's row 3 for a joint's place and
  writes the hand's row 3 as 0. It also reads character+10396, which must be 0.
- **A local's row 3 counts, with a MINUS sign** (write -d to move by +d); the pivot's `.w` is 1.0 for every bone `[inferred-static 2026-12-28]`.
  Arm bones have no movement track, so row 3 there is free.
- **Skeleton records are shared by every object of one model file: never write them.** Locals and composed matrices belong to the instance.
- **The recipe for longer arms** (move two composed matrices for the solve only, then stretch): the reader's note, checked by running the
  game's own generated instructions offline (grip within 0.0002 units) `[verified-numerically 2026-12-28]`, not built or run live.
- **The game's own fire animation moves the gun's slide / bolt / handle** on the drawn gun: 1911 1.53, SMG 2.24, assault rifle 2.11 units,
  combat shotgun 0 `[measured 2026-12-28, n=1 each]` (rack bone against frame bone, `kick.game_slide_max`).
- **The muzzle matrix (`sub_822C3778`) follows the drawn gun in the same frame**: a kick laid on the hand is in it exactly, so it can be taken
  out exactly (18 burst rounds, 0.00 degrees left) `[measured 2026-12-28]`.
- **The bridge's table** (`src/bridge/bridge.c`, not in the repo): 1024 values since b119; `info` says `vars_refused`.
- Full reading: `engine-research/2026-12-28-reader-body-lengths-where-from.md`; the runs: `modding-notes/2026-12-28b-*`.

## 6y. A shot in the game's own time, the time scale, the level's name, stairs, fire rate (2026-12-28, `/lm` and its reader; simulator)

- **`&now` everywhere:** the last argument of `sub_821D3DA0` is the game second it is drawn at, NOT the item's animation time (6p said that
  until today). A state's place in its sequence = (now - entered) x speeds + offset `[inferred-static 2026-12-28]`.
- **Each gun's slide on a shot, as a curve {frame, units back}**: `src/vr_gun_table.cpp` (`kFire`), read from the graph and sequence files
  `[measured 2026-12-28]`; the live peaks agree (.50 2.29 of 2.29, assault rifle 1.82 of 2.13 seen, tactical 2.11 of 2.13, SMG 2.22 of 2.25)
  `[measured 2026-12-28, simulator]`. The Mauser's files were not read; the revolver has no slide.
- **The three do not start together.** Against the frame the port hears the shot on (`sub_82325770`), the slide is already ahead by .50 3.1,
  SO2 4.1, SMG 1.0, assault rifle 3.8, tactical 4.2, riot shotgun 2.5 frames of 1/60 s, and the wisps' clock 2 to 4 behind (real time: the picture's own lag, so it is nothing when the game is slowed) `[verified-live
  2026-12-28, simulator, 4 to 8 shots a gun; .50, SO2, SMG n=2]`. Why is not known.
- **The thin wisps of a shot** are drawn by `sub_821D4E18(r3 = record, .., r9 = &now)`; their age = now - the double at record+24. Lending it
  another "now" for the one call holds THEM on a frame `[verified-live 2026-12-28, simulator, pictures at 20 held frames]`.
- **The bright burst at the muzzle is something else**: with the game slowed to 5 % it stands at the port's frame 1.2 and is gone by 2.6
  (.50 pistol), as big as the gun; no held age of the hook above shows it `[measured 2026-12-28, simulator, n=1]`. What draws it: open.
- **One time scale for the whole game**: server world (`character+636`) +424, the tick count at +408. Set as `sub_821A0468` does (the 0.75
  on some kills): settings object by vtable +504, `sub_8275D4F8(settings, "TIMESCALE" = 0x82064908, f1, r6 = 6)`, then vtable +144. 0.2 =
  6.6 ticks a second instead of 30, and 1.0 brings 30 back `[verified-live 2026-12-28, simulator, n=2]`. Never write 0.
- **The level's name**: string object at server world +456, its text's address at +4: two bytes of head (0x8000 wide, 0x2000 empty), then
  one byte a letter. Read "ny3_mansion" in NY3_Mansion `[verified-live 2026-12-28, simulator, one level]`.
- **Leaning, the plan (DRK-095):** one addition to the camera's place in the `sub_823F9B00` hook, before the hands read it; the shot test (8
  units), the player pick and the body turn need the camera without it. Whole plan: `engine-research/2026-12-28-reader-leaning.md`
  `[inferred-static]`.
- **The real head's PLACE is not in the picture**: a ball fixed in the world goes along with the head one for one (5 cm = 5.2, 10 cm = 10.4)
  `[measured 2026-12-28, simulator]`; leaning and ducking do nothing yet (`DRK-095`). After a 25 cm step to the side he slid 80 cm
  BACKWARDS in about 10 s with no stick touched, then stopped `[measured 2026-12-28, n=1]`; cause not known.
- **Stairs, enemies' legs (F-723):** the in-sight test answers for a whole character, never for the legs alone. Left as candidates: the foot
  placing `sub_821BD498` (lowers the drawn body up to 15 units), the light's cutting frame `sub_8263FA30` -> `sub_825C3918` `[hypothesis]`.
  Live checks: `engine-research/2026-12-28-reader-stairs-lower-bodies.md`.
- **Stairs, the gun jumping (F-722), found and fixed in b127:** the player has two copies, the drawn one (bit 0x00020000 in the IK object's
  first word) and one stepped 30 times a second that is never drawn. Climbing, the second runs up to 11 units ahead, comes nearer to the
  camera and won the port's "nearest copy" pick; past 8 units the drawn arms got no hands: 26, 22 and 34 of about 200 solves on three climbs
  of 117 units, none going down. With the drawn copy picked first and the other allowed 25 units: none in three climbs
  `[verified-live 2026-12-28, simulator, NY1_Chinatown, n=3, both rules in one build: dk_stairs.py]`.
- **Fire rate:** the wait between shots is whole game ticks (item +308; the next shot's tick at item +556), about 30 ticks a real second at
  any frame rate, so two eyes cannot speed a gun up `[inferred-static 2026-12-28]`; no shot timed yet.
  `engine-research/2026-12-28-reader-fire-rate.md`.

## 6z. The muzzle flash, leaning, the red dot (2026-12-28 evening, `/lm` and its reader; simulator)

- **The flash's clock is the effect's own start**, a double at `*(record+84)+8+8i` (models at record+96, instances at record+92, the count
  at record+80), 4.00 frames (two game ticks) before the shot's time at record+24 on the .50, 5.4 on the SMG, 8.0 on the assault rifle
  `[measured 2026-12-28, simulator, n=1 a gun]`. A held frame counted from that start shows the burst standing still; counted from
  record+24 it never does (what 6y calls "something else" was only that).
- **Its layers:** CONE `sub_824D53C8`, BEAM `sub_824D0490`, QUAD `sub_824D3EA8` read their sizes from small tables in the layer; a layer's
  life at +16 tells flash (under 0.5 s) from smoke. SPARKS are drawn by `sub_824EFA78` from a model of their own (floats: +92 speed, +96 its
  spread, +300 to +312 sizes): their LENGTH is speed, so speed and size are scaled together, under a lock, as two threads may draw one
  model. Whose layer: the queue carries the instance (state+84); for sparks it is a child of it, `u32[u32[instance+12]+24]` + 4i. Port b128
  and b130 (`vr_muzzle_flash.cpp`): at size 0 nothing is left at the muzzle `[verified-live 2026-12-28, simulator, .50, SMG; n=1 to 2]`.
- **Leaning = one addition to the camera's place in the `sub_823F9B00` hook**, along the level rows before the head's turn, plus the same on
  the client's kept copy (client+2032+48), or the sound hears a speed `[the last part inferred-static]`. Port b129 (`vr_lean.cpp`, off by
  default): a ball fixed in the world stays within 0.21 cm in the room for the head 10 cm aside, 20 forward, 40 down, turned; the control
  slides the full 10 cm; shots at 25 cm of lean are re-aimed; he does not walk `[verified-live 2026-12-28, simulator, 2 runs]`. The shot's
  own-player test, the player pick and the body's turn read the camera BEFORE the lean (`dkxr::LastGameView`).
- **His drawn body goes along (port b134, `vr_lean_body.cpp`):** at the hand step's hook `sub_821BF988`, drawn copy only, the lean is added to row 3
  of every matrix at `*(SI+36)` (count u16 at SI+60 = 293) and to IK+1376; arms, gun and coat are worked out from those afterwards. The feet: the
  game's own two-bone solver `sub_821EE4E0` once more with IK+40 = 5 (right, bones 2, 3, 4) and 4 (left, 5, 6, 7), r7 = world, r8 = CD, target = the
  foot joint before the move plus the level part of the lean, at most 15 units of knee. Hips to 0.03 units, feet to 0.02 `[verified-live
  2026-12-28, simulator, n=1]`. Full reading: `engine-research/2026-12-28-reader-body-follows-lean.md`.
- **The red dot** is a sprite in the world drawn by `sub_82164A88` once a hand and picture; the darkling orders trace along the body's
  forward, level. Every address: `engine-research/2026-12-28-reader-pointers.md` `[inferred-static]`; port b131 (`vr_pointers.cpp`):
  shots leave 0.00 degrees off the dot's line, it does not move during the kick `[verified-live 2026-12-28, simulator, .50, n=2]`; orders not run.
- **The idle gun play is the game's own GUNPLAY** (template keys; pistols only): move list at the server character +1640, last time +1652, the wait
  +1656 (60 ticks), spread +1660, pause +1664. Keeping +1656 far away stops it: 0 turns in 60 s, 2 in 45 s with it back `[verified-live
  2026-12-28, simulator, n=1 each]`; port b133 (`vr_gunplay.cpp`), `engine-research/2026-12-28-reader-idle-gun-move.md`.
- **Fire rate:** the wait between shots is whole game ticks at item +308; `sub_82325CA8` sets item +556, the tick it is ready again (gap = wait + 1).
  Measured: assault 10.3, tactical 7.6, SMG 15.7 a second, 30.0 ticks a second, so the port keeps the game's own pace `[measured 2026-12-28,
  simulator, n=1 a gun]`. Port b135 (`vr_fire_rate.cpp`) adds ticks to +556 after the original: 7.2 / 6.0 / 10.0.
- **Sounds by name:** number from `sub_82343BA0`; play = server world's table +728 (`sub_824132D0`): r4 = u16 at the object +368, r5 = number, stack +84 =
  pointer to an offset from the object, f1 = loudness. **The list is closed after loading; a name opened later gets a number and stays silent**
  `[verified-live 2026-12-28, simulator, 2 names, 10 plays each]`. The live world's table is not the address the file suggests: check the
  entry, not the table. `wp_dryfire_01` has no place of its own. Port b137 (`vr_gun_sounds.cpp`).
- **The journal** is three pages (`Mission_Item`, `Map`, `Darklings`), opened by `deferredscriptgrabscreen("cg_cubeseq('fromgame'); cg_rootmenu('X')")`
  through `sub_8277B388`; X is picked in `sub_8211C540` from player data +7052 / +7054 / +7056 / +7660. Left stick press = crouch, right = aim (a toggle)
  in the game's own layout; Tefa's layout passes neither. `[inferred-static]`, `engine-research/2026-12-28-reader-journal-and-stick-presses.md`.

- **A third held item (2026-12-28, port b143)** `[verified-live 2026-12-28, simulator, n=2]`: record C at ClientData + 10128 (model + 42, attach + 50, bone + 59) is empty in ordinary play and drawn
  whenever its model number is not 0; asked from 0x821683FC (`sub_82165D20`) and 0x8212B040 (`sub_82129D90`). A `multitrimesh:` model needs its places: block = `sub_8228E4C0(engine->vtable[+164](), n, 0, 0)`,
  matrices at `*(block + 36)`, state + 64 / + 32 / + 36 = block / 0 / n; without them nothing is drawn. Model number by name: `sub_82342F50(*(world + 432), name, 1)`, per level.
- **Pieces of a model can be left out** `[inferred-static 2026-12-28]`: each piece's low byte at + 4 is a number, state + 48 a mask of the numbers skipped (`sub_825BE2E0`, `sub_825BEBD0`), filled from the
  held record's + 38. The revolver's rounds are number 1, are not drawn, and the mask is 0 `[measured]`: something else skips them.
- **What is hung in the headset's room** (the wheel, any later picture) must use `dkxr::LastHandsInRoom()`: the port's head and hand samples are turned back by the body's own turn (DRK-071, DRK-074).

### The drawing thread and the game's memory (2026-12-28, b144 to b150)

- The SDK's `clear_memory_page_state` (default on) calls all of the game's memory stale after every frame: 21 MB copied up per eye pair, 95 % unchanged, a fifth of the drawing thread. SDK patch 25 keeps pages until they are written: street 46 -> 65 pairs a second `[measured 2026-12-28, n=2 starts, simulator]`.
- Dead: exact-page invalidation (3 % slower, n=2); raising the priority of the game or of the drawing thread (0 to -6 %, n=4). The game's typed `sv_wlod_*` settings changed 37 of 5,782 draws (n=1).
- With that in, the street is held by the card (95 to 97 % at 66 pairs a second), not by a processor thread; a second thread for the Direct3D hand-over (3.2 to 3.9 ms a pair there) was therefore not built `[measured 2026-12-28, n=1]`.
- The library the game loads is built by the game's build, not by the separate SDK build.

## 6za. What the graphics card spends its time on (2027-01-01, `/pd` and a run on the simulator; test copy b154)

- A street frame (NY1_Chinatown, the open street) on the card, per eye, at the 2x3 inner picture: 6.2 ms of work. Lit passes 3.64 ms (39 passes, 2,321 draws), shadow passes 0.89 (16), the glow's four full-screen draws 0.87, ten resolves 0.48, the depth pre-pass 0.15 `[measured 2027-01-01, n=1 start, 24 frames]`.
- The frame's shape: depth pre-pass; a first lit pass of about 730 draws; then about fifteen times a depth-only pass over the whole target followed by a lit pass (one light each) `[inferred from draw counts, targets and reads]`; small one- and two-draw passes; the glow (copy, bright pass, the same blur shader twice, a last draw that reads the picture, the blur and a 324 x 18 strip).
- The cost is pixel count: at a 1x1 inner picture the card's work is 1.8 ms and the processor stops the street at 86 eye pairs a second `[measured, n=1 start]`. As a line: about 0.9 ms fixed plus 0.9 ms per "1x" of pixels `[inferred from two points]`.
- The mansion in daylight leaves the card idle for about 3 ms of a 7.8 ms frame at the simulator's 90 `[measured, n=1, 16 frames, during the level's opening]`.
- Tool: SDK patch 26 (`dev-archive/sdk-patches/26-card-times-per-pass`), `dk_card.py`, `dk_card_run.py`. Note: `modding-notes/2027-01-01-drk-073-what-the-card-spends-its-time-on.md`.
- Dead end: looking for one fat pass to fix in the street. There is none.

## 6zb. Shading the outer picture more coarsely: the card's time is filling, not shading (2027-01-01, `/pd` and a run on the simulator; test copy b155)

- Direct3D 12 variable rate shading works in the drawing layer (SDK patch 27, `layer.foveate`, off): the card (RTX 5080) answers tier 2, tile 16, the rates beyond 2x2 too; every scene draw used the rate picture; with everything at 4x4 the picture is visibly smeared `[verified-live 2027-01-01, n=1 start, simulator]`.
- What it saves in the Chinatown street, at one spot with the same 1,702 draws in every reading: lit passes 3.15 / 3.05 ms off, 2.80 with a full middle to 0.75 half-heights and 2x2 beyond, 2.40 with everything at 4x4; the glow's four draws 0.94 / 0.98 off, 0.85, 0.96; the shadow passes unchanged `[measured 2027-01-01, n=1 reading each, 8 frames]`. Eye pairs a second 80, 86, 88.5.
- So at most a quarter of a lit pass is the pixel shader. The rest follows the number of pixels filled (depth tests, blending, writing the target) and does not care about the shading rate, which leaves depth and coverage at full size by design. A full-screen draw there costs what writing the picture costs `[inferred from the numbers above]`.
- The card's work drops about 6 % with the ring and 13 % with everything at 4x4: under the sixth that was the bar. The switch stays off.
- The port's eye picture is built the same to both sides of straight ahead and wide enough for both eyes together (`rex_xr_headset_tangents` takes the larger angle of the two eyes on each side, `xr_output.cpp` about line 754) `[inferred-static 2027-01-01]`: on a real headset each eye's picture holds a strip toward the nose that is never shown. Not measured; board row DRK-104.
- On the simulator the picture is 1280 x 720 game pixels over a view as tall as it is wide (`view.tan_x` = `view.tan_y` = 1.2349) `[measured 2027-01-01]`: a circle in pixels is an upright oval in the view.
- Tool: SDK patch 27 (`dev-archive/sdk-patches/27-outer-picture-shaded-coarsely`), `dk_foveate_run.py`, `dk_street.py`. Note: `modding-notes/2027-01-01b-drk-103-the-outer-picture-shaded-coarsely-gains-too-little.md`.
- Dead end: a coarser shading rate as a way to make the street cheaper. It cannot reach a sixth in any shape.

## 6zc. The port's threads and the processor's heat: who places them, and what a program may ask of Windows (2027-01-02, `/pd`; the game was not launched; test copy b160)

- The engine layer places no thread: it ignores the game's own core and priority choices by default (`ignore_thread_affinities`, `ignore_thread_priorities`, SDK `src/system/xthread.cpp`), so Windows spreads the game over the first threads of the fast cores `[inferred-static 2027-01-02]`.
- Every game thread and every drawing-layer thread starts through one routine of the engine layer (`ThreadStartRoutine`, SDK `src/core/threading_win.cpp`, built into `rexruntime.dll`) and gets a Windows thread description ("Main XThread", "GPU Commands", "GPU VSync", "Audio Worker", "XMA Decoder", "Kernel Dispatch", "XThreadNNNN" or the game's own name) `[inferred-static 2027-01-02]`. Our own helper threads are C++ threads and start inside the C runtime, with no description.
- The presenter's screen-tick thread (`Presenter::DXGIUITickThread`, SDK `src/ui/presenter.cpp`) loops on the vertical-blank wait with no pause of its own; upstream found it takes a whole core when that wait returns at once (a sleeping or virtual screen) and fixed it in v0.16.0 `[reported]`; the loop is in our v0.10.0 tree `[inferred-static 2027-01-02]`. SDK patch 30 gives it a pause (`DK_TICK_PACE=1`, off). Not measured in our runs.
- What a program may ask of Windows for itself `[reported, Microsoft's pages read 2027-01-02]`: a thread marked as efficiency work (`SetThreadInformation`, `ThreadPowerThrottling`), and a soft choice of cores per thread (CPU sets). No call sets a program's own top clock. What Windows does with a marked thread held on the fast cores is not written down.
- Built on that: `vr_cores.cpp` / `vr_cores_logic.h`, four switches (`cores.light`, `cores.mid`, `cores.pack`, `cores.eco_fast`), all off, never run. Note: `modding-notes/2027-01-02b-f-758-the-heat-switches-inside-the-mod-built-not-run-b160.md`.
- What heated the run of 2027-01-01 20:59 in its first seven minutes was other work on the PC (a Lanes release test run and a clip being cut into pictures), not the game `[measured 2027-01-02, the other windows' own logs]`.
- **Two waits of the engine layer that spin** (SDK patch 31, both switches off, test copy b161): the timer queue (`src/core/timer_queue.cpp`) waits with disruptorplus' spinning strategy and the kernel's 1 ms clock timer sends it there a thousand times a second (12 to 22 % of a core; 1.6 % asleep) `[measured 2027-01-02, n=1]`; the library's `blocking_wait_strategy` does not compile (arguments of `wait_until` swapped) `[compile-verified 2027-01-02]`. "GPU Commands" looks up to 500 times before it rests, but runs out of work only 2 to 24 times a second `[measured 2027-01-02, n=1]`.
- Dead end: cooling the processor through where the threads run, how they are marked, or how they wait. Seven ways measured, none saves a watt; only the chip's top speed does (28 to 31 W). Note: `modding-notes/2027-01-02d-f-758-two-waits-fixed-no-watts-saved-and-the-street-at-72-is-just-as-hot.md`.
