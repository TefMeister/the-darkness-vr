// The Darkness VR: when the hand's work on a slide, a bolt or a pump makes a sound (2026-12-28, DRK-079). No game, no SDK: tests/gun_sounds.
#pragma once

namespace dksound {

constexpr float kBackAt = 0.80f, kHomeAt = 0.15f;   // of the whole stroke

// One stroke = one "back" and one "home", however the hand trembles on the way.
struct Stroke {
  bool back = false;
  enum Said { kNothing = 0, kWentBack = 1, kWentHome = 2 };
  Said Step(float part) {
    if (!back && part >= kBackAt) { back = true; return kWentBack; }
    if (back && part <= kHomeAt) { back = false; return kWentHome; }
    return kNothing;
  }
};

}  // namespace dksound
