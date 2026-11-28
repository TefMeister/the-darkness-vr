// The Darkness VR: the left hand docks on the gun in the right hand while the left grip is held (2026-11-29, DRK-004).
// Pure logic, no SDK: one sample in, the left hand's place and axes out. vr_one_gun.cpp feeds it from the hand hook;
// tests/gun_dock/ covers it.
#pragma once

namespace dkdock {

// Axes are rows in the game world: [0] = X (the controller's right), [1] = Y (up, out of its top), [2] = F (pointing).
struct In {
  bool grip;                 // the left grip is squeezed
  bool gun;                  // a gun is in the right hand
  float right_pt[3];         // the right controller's grip point, world units
  float right_ax[3][3];
  float left_pt[3];          // the left controller's grip point
  float left_ax[3][3];
};

struct Settings {
  float spot[3] = {-1.2f, -0.6f, 0.6f};   // the dock spot from the right grip point, along the right controller's X, Y, F (world units, about inches)
  float reach = 8.0f;                     // the left controller must be this near the spot to dock (world units)
};

struct Out {
  bool docked;
  float left_pt[3];          // where the left hand goes: the spot while docked, else the controller's own point
  float left_ax[3][3];       // the axes the left hand takes: riding with the gun while docked, else the controller's own
  float dist;                // the left controller's distance from the spot, world units
};

class Dock {
 public:
  // The grip squeezed with the left controller within reach of the spot docks the hand (either order: squeeze then
  // come near, or come near then squeeze). It stays docked, whatever the left controller does, until the grip is let
  // go or the gun is gone. While docked the hand sits on the spot and keeps the turn it had, against the gun, at the
  // moment it docked: it rides with the gun as one piece.
  Out Step(const In& in, const Settings& s);
  bool docked() const { return docked_; }

 private:
  bool docked_ = false;
  float rel_[3][3] = {};     // left axes = rel * right axes, taken at the dock
};

}  // namespace dkdock
