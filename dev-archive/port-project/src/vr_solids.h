// The Darkness VR: the shapes on the BODY and in the WORLD that both hands stop at, made in Enhanced VR Presence's Spheres
// tab (vr_solids.cpp), 2026-12-28, DRK-039, build 3 of engine-research/2026-12-25-spheres-tab-plan.md.
#pragma once

#include <cstdint>
#include <string>

namespace dkxr { struct HandSample; }

namespace dksolids {

void RegisterVars();

// Called by the EVP link's file thread every poll: solids.json in `dir` (with its last backslash) is read again when its
// write time changed, and the world places first seen since the last poll are written to solids_world.txt beside it.
void Poll(const std::wstring& dir);

// Called by the Hand Poser link's BodyStep, last: where the fifteen joints are drawn this frame, kept relative to the
// camera, so the next hand solve finds them in the right place while he walks. Nothing is read when no shape rides the body.
void NoteBody(uint8_t* base, uint32_t nodes, uint32_t worlds);

// Called by the hand hook's Feed after vr_body_touch.cpp's own push: the RIGHT hand first (hand 1, before the dock; the shapes
// of this frame are placed in that call, on = false too), then the free left one (hand 0). rows = the camera's rows, h = the
// sample the hands were placed from, pt = the hand's point in world units, moved out of the deepest shape it is in.
void Push(int hand, bool on, const float rows[16], const dkxr::HandSample& h, float pt[3]);

// The holsters' hook on the player's character, once a game tick: the level's name, copied out on the game's own thread.
void NoteLevel(uint8_t* base, uint32_t character);

// The state file's piece, with its last comma: "solids":{...},
std::string StateJson();

}  // namespace dksolids
