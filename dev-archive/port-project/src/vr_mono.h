// The Darkness VR: a side picture drawn once per eye pair (vr_mono.cpp, 2026-12-27, DRK-073 stage 1).
#pragma once

#include <cstdint>

namespace dkmono {

void RegisterVars();
// The main thread, when a packet starts to play: the number of swaps issued so far, the packet's eye (0, 1, < 0 = none)
// and its game sequence number.
void NotePlay(uint64_t swap_index, int eye, uint32_t seq);
// The game thread, around the game's side-view builder (sub_825E5BC8, hooked in vr_probe_queue.inc): SkipBuild before
// it (true = do not call it for this packet), NoteBuilt after it ran (any = it built at least one side view).
bool SkipBuild(int eye, uint32_t seq);
void NoteBuilt(uint32_t seq, bool any);

}  // namespace dkmono
