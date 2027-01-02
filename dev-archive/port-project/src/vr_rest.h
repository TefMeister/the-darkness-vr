// The Darkness VR: a real rest in the game's own waiting loops (vr_rest.cpp, 2026-12-31, DRK-099).
#pragma once

namespace dkrest {

void RegisterVars();

// Once a second, from the watcher in vr_cores.cpp: hands rest.timer and rest.gpu_spins to the engine layer (SDK patch 31)
// and brings its counters back. Does nothing with an engine layer that lacks the patch.
void Sync();

}  // namespace dkrest
