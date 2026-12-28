# b140 to b143: the shells and cartridges are seen in the left hand (DRK-069)

/lm, Opus 5.6, pretend headset, NY3_Mansion. Tefa 2026-12-27: "Mags need to appear in hand for all guns". The magazine guns have it since
b109; this is the guns loaded with loose ammunition. Not worn by Tefa yet.

## What it does (b143)

| gun | seen in the palm | how many |
| --- | --- | --- |
| combat shotgun | the game's own red shells | what still goes in, four at most, two side by side |
| revolver | a rifle's brass case at 0.7 of its size | what still goes in, six at most |
| WW1 rifle | five brass cases in a column, standing in for a clip | always five; not run (its model is only in the Otherworld levels) |
| Mauser | ten small cases in a column | always ten; not run (the same) |

From the hip until they are in the gun or let go. Live: `rounds.x / y / z` (moved), `rounds.size`, `rounds.on 0` = off, `rounds.force N` = shown whatever is
held. New: `vr_left_rounds.cpp`, `vr_left_rounds_logic.h`, `tests/left_rounds/` (14 checks), `dk_rounds.py` (a picture and a check a gun).

## How

The drawn player has a third held-item record (ClientData + 10128), empty in ordinary play. At the drawer's question about the right gun it is
lent the piece's model; after the game's own answer the pieces' places are given the way its flying cases get theirs (state + 64 a block with a
matrix each, + 32 the first, + 36 how many). Reading: `engine-research/2026-12-28-reader-shells-and-clips-in-the-hand.md`.

Run on b143 `[verified-live 2026-12-28, simulator, n=2 a gun]`: shotgun and revolver, 0 fails: 3 shots fired = 3 pieces drawn, 12 or 6 go in on empty, nothing drawn after
they are in the gun or dropped; both guns' whole reload passes as before. Pictures looked at: right for both.

## What did not work: the revolver's own six rounds

They are bones 6 to 11 of its own model, so b140 lent the left hand the revolver, folded everything else away and moved those six into the palm.
The counter rose, and **nothing was to be seen**: moved in six directions, not one round, while the cylinder and the ejector rod, shown the same way, were there
`[verified-live 2026-12-28, simulator, b140 to b142]`. The six are a piece of their own in the model file with a number 1 where every other piece has 0.
The held records carry a mask of numbers to leave out (record + 38, copied to state + 48; read by `sub_825BE2E0` and `sub_825BEBD0`), but it is 0 for the
revolver `[measured]`, so clearing it (b142) changed nothing. Why the piece is skipped is not read out. Taken out again in b143.

**A counter of draws is not proof that something is seen.** b140's test passed on the counter alone; only the picture showed it was wrong.

## Next

A small model of our own in place of the stand-ins (a clip, a cartridge with its bullet): the way in is read,
`engine-research/2026-12-28-reader-a-model-of-our-own-in-the-hand.md` (one hook on `sub_825DD020`, texture from the game's shells).
