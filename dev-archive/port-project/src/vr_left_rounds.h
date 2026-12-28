// The Darkness VR: loose ammunition seen in the left hand (2026-12-28, DRK-069). See vr_left_rounds.cpp.
#pragma once

#include <cstdint>

struct PPCContext;

namespace dkrounds {

void RegisterVars();
void GameTick(PPCContext& ctx, uint8_t* base, uint32_t character);   // the player's own tick: the piece's number in this level
// The held-item hook (vr_one_gun.cpp): at the question about record A of the drawn player the third record is lent the
// piece; IsOurs = this question is about that record; Placed = after the game's own answer, the pieces' places given.
void AtAsk(uint8_t* base, uint32_t cd);
bool IsOurs(uint8_t* base, uint32_t record, uint32_t from);
void Placed(PPCContext& ctx, uint8_t* base, uint32_t engine, uint32_t state, uint32_t item);

}  // namespace dkrounds
