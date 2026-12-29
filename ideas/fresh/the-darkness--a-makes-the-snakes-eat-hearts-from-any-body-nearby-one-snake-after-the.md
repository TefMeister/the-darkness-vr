# A makes the snakes eat hearts from any body nearby, one snake after the other, also behind Jackie `[ID DRK-100]`

Order: 7008
From: the ideas repo, `games/the-darkness.md` (<https://github.com/TefMeister/mod-ideas/blob/main/games/the-darkness.md>), copied 2026-12-29

`[raw]` · `[not judged]` — *not checked in the game; two facts below come from reading the game's code*

> "pressing A when darkness snakes are out, makes them eat hearts from a certain radius, not by prompt and looking at the dead enemy. if more enemy bodies, then when one snake has the heart in it's mouth still, then pressing A again makes the other snake also eat a heart, even if the body is behind Jackie the snake has to just go and grab it form behind."

In short: with the Darkness out, A = eat the nearest heart within a set distance; no prompt and no aiming the view at the body. A second press while the first snake still chews sends the other snake to the next body. A body behind Jackie counts too: the snake reaches back for it.

**What it'd take:** (1) find how the game picks the body for its prompt, and hand it the nearest uneaten body within our distance instead (the distance a live number); (2) let a second meal start while the first one runs; (3) check how a snake's reach behaves towards the back. Known from the code, not seen running: A is already the devour button in our layout, and only one of the two snake models has the spot in its mouth where the heart is drawn, so the other snake's heart would have to be placed by us.

Verbatim record: [`inbox/2026-12-29l-darkness-hearts-ammo-counters-cutscenes.md`](../inbox/2026-12-29l-darkness-hearts-ammo-counters-cutscenes.md)
