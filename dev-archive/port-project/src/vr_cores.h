// The Darkness VR: the game's threads told which cores to use (vr_cores.cpp, 2027-01-02, DRK-099 / F-758; switches DRK-115 to DRK-118).
#pragma once

namespace dkcores {

void RegisterVars();

// Called once by each of our own small threads (file watchers and the like): it is then always treated as a light thread.
void ThisThreadIsAHelper();

}  // namespace dkcores
