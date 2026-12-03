# B ejects the magazine: to the floor, or into the left palm (2026-12-03, `/pd`, Opus, port b073)

`[ID DRK-025]`. Tefa 2026-12-03: *"have B eject the mag. no LG docked, it falls on the floor, hand docked on the bottom
of the mag + B ejects it into Jackies palm"*. **The game was not launched; nothing here has been run.**

## What b073 does `[compile-verified 2026-12-03]`

- **B with the pistol in the right hand (item #1) is the eject's.** The game then gets no B (its own reload never
  swapped the pistols: port b053, 2026-11-30, `[measured]`). Any other weapon: B is the game's reload as before.
  `reload.eject 0` / `DK_VR_EJECT=0` gives B back.
- **Caught in the palm** when, at the moment B is pressed, LG is held and the left hand is docked on the magazine
  well (the bottom of the handle = the bottom of the magazine), or free within 2.5 x the well's reach (Village's
  lesson of 2026-11-07: a catch decided only at the LG press dropped the magazine on the floor). The magazine then
  sits half out in the palm at the well. **Pulled down** 2 units (about 5 cm, `pull_out`) the hand leaves the well
  with it; **pushed up** 1 unit it goes back in with its own rounds (no fill from a spare, no rack unless the
  chamber was fired meanwhile).
- **Falls** otherwise: LG not held, or the hand docked on the front grip or the slide. The existing 0.35 s drop is
  drawn, then the well is empty.
- **The shared gun rules** (PREFERENCES.md, 2026-10-31): one round stays in the chamber and fires with the magazine
  out; then the slide locks back and the trigger is held; the next magazine needs a rack. An empty gun's magazine
  comes out empty. A magazine dropped to the floor leaves its rounds in the game's count (Village's "the non-spent
  bullets will still be in my inventory"): the next magazine from the hip is topped up from them first.
- **Two changes to what was there** (said so the wear can judge them):
  1. While the gun holds its magazine, the well now catches an EMPTY left hand too (before: only a hand carrying a
     magazine). The nearer spot wins, so the support hand at the front grip stays there; a hand right at the bottom
     of the handle docks on the well. Needed for "hand docked on the bottom of the mag".
  2. A hand docked in the well with a magazine can now pull it down and away (before: it stayed docked until LG was
     let go, which dropped the magazine). After a pull-out the well cannot catch again until the hand has been out
     of its reach or LG let go, so the magazine is not snatched straight back.

Rules: `tests/reload` 42 of 42, `tests/gun_parts` 34 of 34, `tests/test_quest_controls.cpp` 30 of 30
`[verified-numerically 2026-12-03]`.

Readouts: `reload.ejects`, `reload.caught`, `reload.eject_dist`, `reload.own`, `reload.chamber`, `reload.text`; log
lines `[EJECT]` (the decision, LG, the zone, the distance) and `[RELOAD]`.

## NOT established

- That the game ignores a pad without B for the pistol (it should: nothing is sent).
- The catch reach: 2.5 x 3.5 units (about 22 cm) is Village's number, not felt here.
- Whether pulling the magazine down feels right at 5 cm, or snags when the hand only wanders.
- The long guns: no eject (no magazine model known); B stays the game's reload on them.

## The run (the next `/lm`, session alone, pretend headset)

`build-test-b073` (cloned from b072, so it has the give switch too; NOT installed), NY3_Mansion, the pistol out:
1. No LG: B -> `[EJECT] ... it falls`, `reload.ejects` 1, a picture of the empty well, `reload.chamber` 1; one shot
   fires, the second is held (`reload.empty` 1).
2. A magazine from the hip (dk_reload.py), seated, racked. Then the pretend left hand at the well spot with LG
   (dk_parts.py), B -> `caught in the palm`, `reload.own` 1, the picture: half out in the hand; pull down 6 cm ->
   `pulled down out of the well`, the magazine in the left hand; back up and push -> `own magazine pushed back in`.
3. LG on the front grip, B -> it falls (not caught).
A pretend B press is needed for the tool (dk_parts.py / vb_input): add one if it is missing (the tools rule).
