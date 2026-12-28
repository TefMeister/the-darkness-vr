// The Darkness VR: the journal opens on the tab it was closed on (2026-12-28, DRK-087). See vr_journal.cpp.
#pragma once

#include <cstdint>
#include <string>

namespace dkjournal {

void NotePlayer(uint8_t* base, uint32_t character);    // the player's own tick: which powers he owns
// The console's text on its way in: what to run in its place, "" = leave it.
std::string Instead(const std::string& text);
void RegisterVars();

}  // namespace dkjournal
