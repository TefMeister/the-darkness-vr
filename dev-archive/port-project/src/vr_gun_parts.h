// The Darkness VR: the places on the right-hand gun the left hand works (2026-11-30, DRK-004 / DRK-015). Pure logic,
// no SDK; vr_one_gun.cpp feeds it from the hand hook; tests/gun_parts/ covers it. It takes over from vr_gun_dock (the
// front grip alone) and keeps that zone's behaviour exactly.
//
// Three zones, each a spot along the right controller's X (right), Y (up, out of its top), F (pointing), in world units,
// with a reach. Their keys are the Grip Zones window's own:
//   "grip"  FRONT GRIP        the support hand under the gun: docks and rides, nothing else.
//   "part"  SLIDE             the slide: docks OPEN; the left trigger closes the hand on it and then the slide follows
//                             the hand back along the gun, up to `travel`; pulled back past kRackShare of it and let go
//                             (trigger opened, or the hand back forward) = one rack (Tefa 2026-11-09: LG docks open, LT
//                             closes; 2026-11-23: the hand rides along with the moving part).
//   "well"  MAGAZINE WELL     where a magazine goes in: docks OPEN; the left trigger closed there and the hand pushed
//                             in (up the grip, along +Y) by `push` = one "magazine in".
// The rules for what a rack or a magazine does to the gun are vr_one_gun.cpp's / a later job's; here only the hand.
#pragma once

namespace dkparts {

enum Zone { kGrip = 0, kSlide = 1, kWell = 2, kZones = 3, kNone = -1 };
const char* ZoneKey(int zone);   // "grip", "part", "well"

// Axes are rows in the game world: [0] = X (the controller's right), [1] = Y (up), [2] = F (pointing).
struct In {
  bool grip;                 // the left grip squeezed
  bool trigger;              // the left trigger past half
  bool gun;                  // a gun is in the right hand
  unsigned off;              // bit z = zone z cannot catch the hand now (2026-11-30: a magazine in hand = only the well)
  float right_pt[3];
  float right_ax[3][3];
  float left_pt[3];
  float left_ax[3][3];
};

struct Settings {
  // the front grip: port b050's numbers (vr_one_gun.cpp kSpotBuiltIn); slide and well: first guesses for the headset
  float spot[kZones][3] = {{-1.2f, -2.57f, 0.6f},    // grip: beside and under the gun
                           {0.0f, 2.8f, 0.8f},       // slide: above the right hand, at the slide's back end
                           {0.0f, -4.5f, -0.8f}};    // well: under the right hand, the bottom of the handle
  float reach[kZones] = {8.0f, 3.5f, 3.5f};          // world units (about inches)
  float travel = 1.6f;       // how far the slide goes back (about 4 cm)
  float push = 1.0f;         // how far the hand pushes a magazine in to seat it (about 2.5 cm)
};

constexpr float kRackShare = 0.8f;    // pulled back this share of the travel counts toward a rack
constexpr float kHomeShare = 0.2f;    // and back under this share (or let go) finishes it

struct Out {
  int zone;                  // the zone the hand is docked on (kNone = free)
  bool closed;               // the hand closed on it (left trigger), on the slide and the well
  float left_pt[3];          // where the left hand goes
  float left_ax[3][3];       // and its axes
  float dist[kZones];        // the left controller's distance from each spot, world units
  float slide_back;          // how far the slide is back now (0 .. travel)
  bool racked;               // a full rack ended on this sample
  bool seated;               // a magazine was pushed home on this sample
};

class Parts {
 public:
  // Docking: the grip squeezed with the left controller within reach of a spot (either order) docks on the NEAREST
  // spot in reach; it stays on that zone, whatever the controller does, until the grip is let go or the gun is gone.
  // While docked the hand rides with the gun as one piece, keeping the turn it had against the gun when it docked.
  Out Step(const In& in, const Settings& s);
  int zone() const { return zone_; }

 private:
  int zone_ = kNone;
  float rel_[3][3] = {};     // left axes = rel * right axes, taken at the dock
  bool closed_ = false;
  float grab_[3] = {};       // the left controller's point when the hand closed, in the gun's own axes
  float back_ = 0.0f;        // the slide's travel now
  bool armed_ = false;       // pulled far enough for a rack
  bool seated_once_ = false; // one "magazine in" per close of the hand
};

}  // namespace dkparts
