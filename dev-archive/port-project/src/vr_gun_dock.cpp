// vr_gun_dock.cpp -- the left hand docks on the right-hand gun while the left grip is held (2026-11-29, DRK-004,
// Tefa: "one gun to be held in hand, and the left hand to dock on it with LG"). Pure logic; see vr_gun_dock.h.
// [verified-numerically 2026-11-29, tests/gun_dock, the shipped file]; not run in the game.

#include "vr_gun_dock.h"

#include <cmath>

namespace dkdock {

Out Dock::Step(const In& in, const Settings& s) {
  Out o{};
  float spot[3];
  for (int i = 0; i < 3; ++i)
    spot[i] = in.right_pt[i] + s.spot[0] * in.right_ax[0][i] + s.spot[1] * in.right_ax[1][i] + s.spot[2] * in.right_ax[2][i];
  const float dx = in.left_pt[0] - spot[0], dy = in.left_pt[1] - spot[1], dz = in.left_pt[2] - spot[2];
  o.dist = std::sqrt(dx * dx + dy * dy + dz * dz);

  if (!in.grip || !in.gun) {
    docked_ = false;
  } else if (!docked_ && o.dist <= s.reach) {
    docked_ = true;
    // rel = L * R^T (the rows are unit and square to each other, so R^T is R's inverse)
    for (int k = 0; k < 3; ++k)
      for (int j = 0; j < 3; ++j)
        rel_[k][j] = in.left_ax[k][0] * in.right_ax[j][0] + in.left_ax[k][1] * in.right_ax[j][1] +
                     in.left_ax[k][2] * in.right_ax[j][2];
  }

  o.docked = docked_;
  for (int k = 0; k < 3; ++k) {
    o.left_pt[k] = docked_ ? spot[k] : in.left_pt[k];
    for (int i = 0; i < 3; ++i)
      o.left_ax[k][i] = docked_ ? rel_[k][0] * in.right_ax[0][i] + rel_[k][1] * in.right_ax[1][i] + rel_[k][2] * in.right_ax[2][i]
                                : in.left_ax[k][i];
  }
  return o;
}

}  // namespace dkdock
