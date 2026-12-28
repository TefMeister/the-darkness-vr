# A model of our own in the hand (question M, for DRK-069 / DRK-090)

Static reading, nothing run. Every claim is `[inferred-static 2026-12-28]` unless it says otherwise; "measured" = worked out from
the game's own files by script. Follows `engine-research/2026-12-28-reader-shells-and-clips-in-the-hand.md` (question L).

## 1. Short answer

**Route A, and it is smaller than we thought: no model number, no table entry, no resource and no vertex buffer of ours.**

- The case models (`CXR_Model_MultiTriMesh`) are not drawn from stored buffers. At every draw **`sub_825DD020`** copies the
  piece's points, moved by each place's matrix, into the picture's throw-away memory. Everything after it (surface, lights)
  uses only what it filled in. One hook there, for one model pointer of ours, writes OUR points and triangles instead.
- The held-item drawer takes a model **pointer** (what `sub_821D4BC8` stores through 84(r1)), so ours needs no number.
- The texture is a loaded one of the game's, picked by our texture coordinates. `Ass_Automatic_Shell` brings plain steel AND
  brass in one picture: right for a stripper clip.
- Freed at a level change: nothing of ours.

Route B (loose triangles beside the models) is possible but comes out unlit, and needs a model's draw to hang on anyway.

## 2. Route A: the calls

### 2.1 Our object

`CXR_Model_MultiTriMesh` is 52 bytes: +0 table 0x8208EA40, +4 reference count (top bit set), +8 flags, +12 .. +20 its buffer
supplier, **+24 the inner mesh**, +28 .. +48 its box in the world (written at each draw).

1. Once: 52 bytes from the game's allocator, `sub_82215978(r3 = *(0x82A690FC), r4 = 52, r5 = 4)`. Never freed.
2. Copy the donor's 52 bytes, then set +4 = 0x80000001.
3. Copy again whenever the donor's pointer or its +24 differs from last time (a new level).

The donor is the game's own case model, i.e. the pointer `__imp__sub_821D4BC8` has just stored for record C. Take no reference
on the inner mesh: the game trusts raw pointers for the picture in flight too (AddModel `sub_825E45B8` stores the model
uncounted), and a release from a drawing worker would run the mesh's destructor there.

A number would have been harder: the list `sub_82342C00` fills is closed after loading. Not read, because not needed: opening an
.xmd of our own as a loose file, and the classes `CWRes_Model_Custom` / `_Custom_File`.

### 2.2 The hook: `sub_825DD020` (one caller, `sub_825DB030`)

| in | what |
| --- | --- |
| r3 | the multi model (compare with ours) |
| r4 | the draw's params |
| r7 | the piece; **+88 its flags: 0x1000 = no texture coordinates, 0x2000 = shadow shape** |
| r9 | address of the first place's 4x4 matrix (rows 0 .. 2 the axes, row 3 the position, in the world; 64 bytes each) |
| r10 | u16, how many places |
| returns r3 | 1 = filled, 0 = draw nothing |

r3 is not ours, or piece +88 has any of 0x3000: call `__imp__`. (Tell the piece by the flags, not by its index: these files carry
no piece list, the game makes one while loading.) Otherwise:

**Memory:** one block, `sub_8259C880(r3 = *(params + 12), r4 = bytes, r5 = 0)`: 16-aligned, locks itself, 0 = full (return 0).
It has to be this store because the graphics chip reads it. Nothing to free.
bytes = 92 + points x 56 + indexes x 2, each part rounded up to 4.

**The parts behind the 92-byte head** (any order; all big-endian): points float3, normals float3, texture float2, tangent U
float3, tangent V float3, indexes u16.

**The head** (zero it first):

| at | value |
| --- | --- |
| +0 u16 | points |
| +4 / +8 / +12 / +16 | addresses of points / texture / tangent U / tangent V |
| +40, +41, +42 u8 | 2, 3, 3 |
| +48 | address of normals |
| +68 | address of indexes |
| +72 u16 | count: **TRIANGLES, for kind 1** |
| +74 s16 | kind: **1 = a plain triangle list** (the game writes -1 here, its own strips; the laser beam uses 1) |
| +88 u16 | 0xFFFF |

**The params:** u16 at +80 `|= 0x10`; +84 = the head; +132 = normals; +136 = tangent U; +140 = tangent V. Return 1.

(The original has a second form for the indexes when bit 0x8 is set in that u16; `sub_825DB030` starts it at 0, so it is not taken.)

The caller's 84(r1) also carries one detail-level byte per place: ignore it, our shape has one level.

**The sums:** point = p.x * row0 + p.y * row1 + p.z * row2 + row3; the three directions by the rows only. The game does not
shorten them back to 1 when a place is sized; ours better do.

**Facing: triangles run CLOCKWISE seen from outside.** Measured on all seven of the game's shells: every signed volume
is negative (shotgun -0.688, automatic -0.103, tactical -0.130). That its strips keep that order is `[hypothesis]`: a box seen
inside-out = turn every triangle round.

**Which way tangent U / V run** is `[hypothesis]`: along growing u and growing v. Wrong = the light on bumps comes from the wrong
side; on a plain patch nobody would see it.

### 2.3 Texture

The surface is taken from the donor's inner mesh, so choosing the donor chooses the picture. I decoded the colour textures and
looked (measured; stored brightness 0 .. 255, the game's own shell colours are this dark too):

| donor | picture | area to use (u, v) | colour |
| --- | --- | --- | --- |
| **Ass_Automatic_Shell** | the automatic's | 0.952 .. 0.978, 0.857 .. 0.885 | **plain steel** (48 49 51) |
| same | same | 0.80 .. 0.855, 0.66 .. 0.70 | **brass** (60 58 31) |
| Shg_Combat_Shell | the shotgun's | 0.86 .. 0.98, 0.115 .. 0.185 | red shell body (56 11 12) |
| same | same | 0.86 .. 0.98, 0.065 .. 0.10 | shell brass (52 53 23) |
| Ass_Tactical_Shell | the assault rifle's | 0.288 .. 0.318, 0.58 .. 0.65 | dull brass (57 50 40) |
| Gun_50cal / Smg / Gun_1911_Shell | 32 / 16 pixels, own | whole | brown brass with dark spots: not for us |

- So for the clip: **donor Ass_Automatic_Shell for the WW1 rifle as well as the Mauser** (your table has the tactical one for the
  rifle). Keep the coordinates inside the area: outside it is another part of the gun.
- **No tint.** The heads' trick (state + 32) does not carry over: for these pieces state + 32 is the first place, and their draw
  reads no colour from the state.
- Shine and bumps come from the same gun's other two pictures at the same coordinates; I did not look at those.
- Another gun's loaded picture: a copy of the inner mesh (196 bytes) with +60 pointing at that gun's surface list `[hypothesis]`.
  A picture file of our own: not read.

## 3. Route B, and why not

It exists: inside some model's draw, `vb = sub_8259CA10(list)`, settings = `sub_8259C880(list, 160, 0)` + `sub_8275FF20(settings)`,
`sub_82299CC0(vb, list, 0)` for the head, filled as in 2.2, then `sub_8259D098(list, vb)`. The laser beam (`sub_824F3970`) and the
trails (`sub_825D7190`) do this.

- Unlit: full brightness in a dark game. That alone rules it out for something held in the hand.
- Needs its own view matrix and order number; models use 2048 + 8 and up, a thing left at 0 is drawn too early.
- Needs the picture's draw list, which only a model's draw is handed. So it hangs on route A's place anyway.
- `sub_82292D20` (box) and `sub_82292FC8` (sphere) are **wire frames**, `sub_822909D0` makes camera-facing particles: useful for
  a debug picture, not for a model.

## 4. The smallest first test: one red box in the left hand

Where: your `Placed()` path. Gun: the combat shotgun, so the donor is already asked for and its radius is generous.

1. In the `sub_821D4BC8` hook, after `Placed()` and only when r3 is still not 0: donor = the word at `out_model`; make or refresh
   ours; store ours there. Behind a switch, `rounds.own`, default 0. With it on use ONE place (n = 1).
2. The new hook on `sub_825DD020` as in 2.2, filling a box of 24 points and 12 triangles, half sizes 1.0 x 0.22 x 0.22 (just inside
   the donor's radius, see the traps), texture coordinates inside the red area.
3. Two counters: `rounds.own_asked` (r3 was ours) and `rounds.own_filled`.
4. `rounds.force 1`, a picture; then `rounds.own 0`, a picture (the shell must be back).

The box, checked by script (24 points, 12 triangles, signed volume negative as the game's):

```cpp
for (int ax = 0; ax < 3; ++ax) for (int sg = 1; sg >= -1; sg -= 2) {
  // normal = sg on axis ax; U = axis (ax+1)%3, V = axis (ax+2)%3
  // corners (cu, cv): (-1,-1) (1,-1) (1,1) (-1,1); point = (normal + cu*U + cv*V) * half; uv from cu, cv
  // b = first of the four: sg > 0: (b+2, b+1, b) (b+3, b+2, b)   sg < 0: (b, b+1, b+2) (b, b+2, b+3)
}
```

**What it proves:** a shape of ours in the hand, lit by the game, hidden by what is in front of it, the same in both eyes.

| seen | meaning |
| --- | --- |
| asked 0 | our pointer is not what gets drawn: look at step 1 |
| asked rises, filled 0 | flags or memory: count each reason apart |
| both rise, nothing seen | facing, or the box test (below) |
| seen from inside | turn the triangles round |
| black | normals or tangents (byte order first) |
| the shell instead of the box | `rounds.own` did not reach the hook, or `__imp__` ran after ours |

**Traps**

- `sub_825DD020` may run on a drawing worker, and more than once a picture (`[hypothesis]`, not read). Our shape must be read-only
  once made; the hook reads our object's address from an atomic; no logging in it.
- Ask the store for memory exactly as the game does; save and restore `ctx` round the call, keeping fpscr as in `Placed()`.
- **The view test uses the donor's radius, not our shape's**: a longer piece vanishes at the edge of the picture. `sub_825DCBA8`
  makes one box round ALL the places' positions and widens it by the radius; the radius is the distance of the piece's farthest
  point from its middle (`sub_825DC830`, at load) and the place's own size is NOT taken into it. Measured: shotgun shell 1.086,
  tactical 0.824, automatic 0.740.
  **For a longer clip: hand over three places, the clip's own first and two more at its ends, and let our hook fill from the first
  only.** The box then covers it and nothing of the game's is written to.
- The shadow piece (flag 0x2000) stays the donor's, so our clip throws a cartridge's shadow. Fine for a test; with
  three places set r10 = 1 before `__imp__` for that piece, or it throws three.
- Donors are in 32 of 35 levels: not in SUB_Canal, SUB_Fulton, NY3_End. The number is 0 there, so nothing shows, as now.
- u16: points and indexes under 65536.
- How big the picture's store is: not read. But 500 points of ours are 28 KB, and ten automatic cases at full detail are 44 KB, so
  one clip as one piece asks for less than b140 does now.

**After it passes:** a real clip from our own makers, a few hundred triangles, as a small file of ours (points, normals, texture
coordinates, triangles); the port works out the tangents. One hook then serves every later piece (the cartridge, a magazine).

## 5. Found on the way, for later (DRK-090)

Ordinary gun models DO draw from stored buffers. `sub_825CA830` fills a 448-byte build record from the piece (points +0, texture
+4, normals +36, indexes +428, count +432, kind +434), and **`sub_825F66C8(manager = *(*(0x82A69B00) + 152), id)`** marks a buffer
to be built again at the next draw. So a whole gun could be given another shape through that one function too. Read as far as
these fields only; a plan needs a reading of its own.

## 6. The model readers

In `dev-archive/tools/models/`, with a README: `mesh`, `bones`, `ext2`, `tree`, `pkq` kept, plus what they need (`xdf`, `pklist`,
`where`), `nodes` (a model's bones) and a new one, `textures` (a gun's colour texture as a picture). Cleaned, and each run
once from there. Unpacked game files go to the temp folder; the tools refuse an output folder inside a repository.

## 7. Read, measured, guessed

- **Read in the game's code:** the copy and its layout, its only caller, kind 1 as a triangle count, the lit draw using the filled
  parts (it goes back to the stored points only in a debug view), AddModel storing the pointer uncounted, the view test's radius.
- **Measured from files:** facing, texture areas, colours, radii, which levels have the donors.
- **Guessed:** strips keep the facing, tangent directions, drawing workers, the copied inner mesh for another surface.
- **Not run:** all of it.
