# The Darkness (2007) — working toward VR

Notes and tooling for getting **The Darkness** (Starbreeze, 2007) playable on PC and then into a
VR headset.

The Darkness never had a PC release — it shipped on Xbox 360 and PlayStation 3 and stayed there.
A community **static recompilation** to native PC is in progress elsewhere. This repository is not that
port: we built our own, with the open ReXGlue toolkit and files from a disc we own, as the base for VR.

**This is the project we most want in VR.** Everything here is aimed at that.

## Where it stands

<!-- where it stands: copied by Lanes from the front page's row; change the row, not this line -->
**Newest (2026-12-23):** The Enhanced VR Presence window reaches The Darkness: gun aim and size, finger poses per gun, holster spots and a left hand on a grip zone (pretend headset, not yet worn); the pistol's slide and magazine now play frame by frame from the window with the hand keyed along them, proven on the pretend headset (19 of 19 checks, port b088). Every campaign gun can now be put in the hand and passes its checks on the pretend headset: all six long guns, the SMG included, aim from both hands, and each gun's handle and magazine take the hand. Every gun's own slide, handle or pump now moves when it is pulled, and a rifle shot empty reloads again (port b095). Jackie's body follows you the Village way.
<!-- /where it stands -->

## What is here

| Folder | What it holds |
| --- | --- |
| [`engine-research/`](engine-research/) | [`ENGINE-DOSSIER.md`](engine-research/ENGINE-DOSSIER.md) — what is actually known about the game's files and engine, with confidence tags |
| [`dev-archive/`](dev-archive/) | Working source, scripts and reverse-engineering evidence |
| [`modding-notes/`](modding-notes/) | Dated field notes from each working session, including what did **not** work |

## Status

**Our own PC build plays in a real headset with your own hands (first played in VR on 2026-10-30).**

Our build first reached live gameplay on 2026-09-16 and made its first left/right stereo pair on
2026-09-18. Since then: the full headset view, walking with the head, the menu as a screen in the room,
about 72 eye pairs a second in the headset and guns held in the hands; built after that and seen so far
mostly on the pretend headset: two hands on the long guns, the pistol's slide and magazine worked by hand,
and Jackie's body following you the way it does in our Village mod. In December the Enhanced VR Presence window was brought over from Village, so the gun
aim, finger poses and holster spots can be tuned live (2026-12-11, on the pretend headset, not yet worn). Since then
every gun of the campaign can be taken in the hand, all six long guns aim from both hands, and each gun's own slide,
handle or pump moves when it is pulled (2026-12-23, on the pretend headset, not yet worn). There is no download yet.

Like the community ports, it ships no game content: every user supplies the files from their own copy.

## Why VR is realistic here, eventually

The route runs through the recompilation, not around it. A static recompilation turns the original
Xbox 360 code into **readable, buildable C++**, which means stereo rendering can be added *at the
source* rather than injected into a sealed binary from outside.

We have already done exactly that groundwork on a closely-related project —
[**condemned-2-vr**](https://github.com/TefMeister/condemned-2-vr), another 2007-08 Xbox 360 title
now running on PC from a self-built recompilation. The build knowledge, the fixes and the renderer
notes there apply directly here.

## What this is not

- **Not the PC port**, not a fork of it, and not affiliated with whoever is building it.
- **No game content.** No assets, executables or disc images — nothing from the game. You need your
  own legitimate copy.
- **Unfinished.** Nothing here is a supported product.

## Caution

Experimental and unfinished. Any VR build that comes out of this may cause **severe motion sickness
and discomfort**. That warning will only be removed for a build once it has been played through and
confirmed comfortable.

## Credits

- **Starbreeze Studios**, who made the game, and **2K Games**, who published it.
- **Whoever is building the PC recompilation** — the hard part is theirs. Credit will be named here
  properly once the project is public.
- **The [ReXGlue](https://github.com/rexglue/rexglue-sdk) project**, for the Xbox 360 recompilation
  toolkit this class of port is built on.
- **[Redump](http://redump.org/)**, whose drive and firmware documentation made reading the disc
  possible, and the **Kreon** firmware authors.
- **[redumper](https://github.com/superg/redumper)** (superg) and **[xdvdfs](https://github.com/antangelo/xdvdfs)**
  (antangelo), the tools used to copy the disc and read it.

If you should be credited here and are not, or want something changed or removed, please get in
touch and it will be put right as fast as we can.

## Legal

A non-commercial fan project. It requires you to own a legitimate copy of the game and redistributes
no original assets.

## Licence

**BSD 3-Clause** — see [`LICENSE`](LICENSE). Deliberately the same licence as the
[ReXGlue SDK](https://github.com/rexglue/rexglue-sdk) and the recompilation projects it supports, so
that fixes can move freely in either direction without a licensing conversation.

It covers the code and notes in this repository only. It grants **no rights in any game or asset** —
none are included here, and you need your own legitimate copy of the game.
