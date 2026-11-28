// The Darkness VR: the level-view rule's two calls (vr_bridge.cpp), 2026-11-28.
#pragma once

namespace dkctl {

// The camera hook tells the pad code how far the GAME's own camera looks up (+) or down (-), in degrees, before the
// head turns it.
void NoteGamePitch(float degrees);
// True while the drawn view must not take the game's up / down (in a level, ctl.no_pitch and ctl.flat_view on).
bool LevelViewNow();

}  // namespace dkctl
