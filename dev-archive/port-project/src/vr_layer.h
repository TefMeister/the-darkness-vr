// The Darkness VR: the drawing layer's live switches and its hand-over times (vr_layer.cpp, 2026-12-28, DRK-073).
#pragma once

namespace dklayer {

void RegisterVars();

// SDK patch 27 (DRK-103): is the outer part of the picture shaded more coarsely right now, and the bit dk_draw_ndc
// answers with for a draw of the scene.
bool Foveate();
constexpr int kSceneDraw = 2;

}  // namespace dklayer
