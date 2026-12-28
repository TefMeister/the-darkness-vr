// The Darkness VR: the red dot on the barrel, and the Darkness orders where the gun points (2026-12-28, DRK-076). See vr_pointers.cpp.
#pragma once

namespace dkpoint {
void RegisterVars();   // dot.* / point.*
void NoteShot(const float barrel[3]);   // the shot's hook: the line a shot leaves on, held against the dot's (dot.shot_off)
}
