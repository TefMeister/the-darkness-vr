# rexglue-sdk #525 is closed (/gr, 2026-12-12)

Dossier §6h ("Heap corruption on the game's own quit") says: *"It matches open rexglue-sdk issue #525 (since
2026-10-20)"*; the board's `[ID DRK-006]` rows rest on it.

Found: a maintainer asked on 2026-11-25 whether it still happens on the development branch, and the issue was
**closed as completed on 2026-12-05**, with no fix commit linked on the issue page `[reported 2026-12-12]`. The SDK
has since released v0.12.0, v0.13.0/0.13.1 and v0.14.0; our port is on v0.10.0 plus patches, so our build still has
the fault either way `[inferred-static]`.

Suggested change: in §6h, "open" becomes "closed upstream 2026-12-05 (fix not named; somewhere in v0.12-v0.14)", and
DRK-006 gains the option "or rebase onto v0.14.0", whose costs are listed in
[`external-research/topics/2026-12-12-rexglue-0-12-to-0-14-what-a-rebase-would-bring.md`](../../external-research/topics/2026-12-12-rexglue-0-12-to-0-14-what-a-rebase-would-bring.md).
