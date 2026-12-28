// The Darkness VR: how many game ticks a gun waits longer for a wanted rate of fire (2026-12-28, DRK-081). No game, no SDK:
// tests/fire_rate. The game waits in whole ticks (30 a second), so a rate between two whole gaps is made by waiting one
// tick longer every so many shots; what is owed is carried from shot to shot.
#pragma once

#include <cmath>

namespace dkrate {

constexpr float kTicksASecond = 30.0f;

struct Pace {
  float owed = 0.0f;
  // wanted = shots a second (0 = the game's own), gap = the game's own ticks from shot to shot. Never makes a gun faster.
  int Extra(float wanted, int gap) {
    const float more = wanted > 0.0f ? kTicksASecond / wanted - static_cast<float>(gap) : 0.0f;
    if (!(more > 0.0f)) { owed = 0.0f; return 0; }
    owed += more;
    const int ticks = static_cast<int>(std::floor(owed + 1e-3f));
    owed -= static_cast<float>(ticks);
    return ticks;
  }
};

}  // namespace dkrate
