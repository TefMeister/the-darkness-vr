// The Darkness VR: the places on the right-hand gun the left hand works (2026-11-30, DRK-004 / DRK-015). Pure logic,
// no SDK; vr_one_gun.cpp feeds it from the hand hook; tests/gun_parts/ covers it. It takes over from vr_gun_dock (the
// front grip alone) and keeps that zone's behaviour exactly.
//
// Three zones, each a spot along the right controller's X, Y, F rows, in world units, with a reach.
// 2026-11-30 late: WHAT THE ROWS ARE ON THE GUN. F (minus the grip pose's Z) runs along the controller's HANDLE,
// little finger to thumb, and the pistol's barrel sits 89.76 degrees from it [measured 2026-11-28, simulator, note
// 2026-11-28c]: so F = the gun's UP (toward the slide), Y = along the barrel, + = BACK toward the player (OpenXR grip
// pose: Y = Z x X with -Z up the handle and +X right), X = the gun's right. Until port b055 the code took Y for up and
// F for forward: port b050's "5 cm lower" moved the hand 5 cm along the barrel, and Tefa wore it "about 6cm too high
// and 3 cm too much to left" [reported 2026-11-30, n=1 wear].
// Their keys are the Grip Zones window's own:
//   "grip"  FRONT GRIP        the support hand under the gun: docks and rides, nothing else.
//   "part"  SLIDE             the slide: docks OPEN; the left trigger closes the hand on it and then the slide follows
//                             the hand back along the barrel (+Y), up to `travel`; pulled back past kRackShare of it and let go
//                             (trigger opened, or the hand back forward) = one rack (Tefa 2026-11-09: LG docks open, LT
//                             closes; 2026-11-23: the hand rides along with the moving part).
//   "well"  MAGAZINE WELL     where a magazine goes in. 2026-12-02 (Tefa 2026-12-01, in the headset on port b061:
//                             "just holding LG and bringing the mag up to the gun will have to do ... get the mag,
//                             take it to the well and it automatically goes in half way, then needs a little push"):
//                             NO left trigger there any more. The hand docked on the well WITH a magazine holds it
//                             half way in; pushed in (up the handle, along +F) by `push` = one "magazine in". The
//                             hand rides up with the magazine (well_in 0 .. 1). Without a magazine the well only docks.
// 2026-12-02: THE SLIDE LOCKED BACK (In::slide_locked: the gun is empty, or a rack is due; the 2026-10-31 rule: the
// slide locks back only after the LAST round). The slide then sits kLockShare of its travel back: the hand docks on
// it THERE, and the rack is the rest of the travel pulled and let go.
// The rules for what a rack or a magazine does to the gun are vr_one_gun.cpp's / a later job's; here only the hand.
#pragma once

namespace dkparts {

enum Zone { kGrip = 0, kSlide = 1, kWell = 2, kZones = 3, kNone = -1 };
const char* ZoneKey(int zone);   // "grip", "part", "well"

// Axes are rows in the game world: [0] = X (the gun's right), [1] = Y (along the barrel, + = back), [2] = F (the gun's up).
constexpr int kRight = 0, kBack = 1, kUp = 2;   // which row is which on the pistol (see the top)
struct In {
  bool grip;                 // the left grip squeezed
  bool trigger;              // the left trigger past half
  bool gun;                  // a gun is in the right hand
  bool magazine;             // a magazine is in the left hand (2026-12-02: it goes into the well without the trigger)
  bool slide_locked;         // the slide is locked back (empty, or a rack due)
  unsigned off;              // bit z = zone z cannot catch the hand now (2026-11-30: a magazine in hand = only the well)
  float right_pt[3];
  float right_ax[3][3];
  float left_pt[3];
  float left_ax[3][3];
  // 2027-01-01 (DRK-039, Enhanced VR Presence step E: a zone shaped with nodes, vr_zone_shapes_logic.h). Bit z of `shaped` =
  // zone z has nodes: "is the hand inside" is then asked of `holds` (the left controller's point from the zone's middle, along
  // the gun's rows {right, back, up}, world units) instead of the reach. A zone without the bit, or no `holds`: the reach, the
  // sum it always was. Everything else about a zone (its middle, which of two is nearer, the dock on its middle) is unchanged.
  unsigned shaped;
  bool (*holds)(int zone, const float local[3], const void* ctx);
  const void* ctx;
};

struct Settings {
  // as {right, back, up} on the gun (world units, 39.37 a metre). The front grip: port b050's spot moved 6 cm down and
  // 3 cm right (Tefa 2026-11-30: "about 6cm too high and 3 cm too much to left"); slide and well: first guesses
  float spot[kZones][3] = {{-0.02f, -2.57f, -1.76f},  // grip: under the gun, ahead of the right hand
                           {0.0f, 0.8f, 2.8f},       // slide: above the right hand, at the slide's back end
                           {0.0f, 0.8f, -4.5f}};     // well: under the right hand, the bottom of the handle
  float reach[kZones] = {8.0f, 3.5f, 3.5f};          // world units (about inches)
  float travel = 1.6f;       // how far the slide goes back (about 4 cm)
  float push = 1.0f;         // how far the hand pushes a magazine in to seat it (about 2.5 cm)
  float mag_out = 2.0f;      // how far a magazine "half way in" still sticks out of the well (the pistol's is 4.3 long)
  // 2026-12-03 (DRK-025): a magazine in the well is taken away by pulling it down: this far below where the hand
  // closed on it (about 5 cm) the hand leaves the well with it. Before, the hand stayed docked until LG was let go,
  // which dropped the magazine: one ejected into the palm could never be carried off.
  float pull_out = 2.0f;
};

constexpr float kRackShare = 0.8f;    // pulled back this share of the travel counts toward a rack
constexpr float kHomeShare = 0.2f;    // and back under this share (or let go) finishes it
constexpr float kLockShare = 0.75f;   // a locked slide sits this share of its travel back

struct Out {
  int zone;                  // the zone the hand is docked on (kNone = free)
  bool closed;               // the hand closed on it (left trigger), on the slide and the well
  float left_pt[3];          // where the left hand goes
  float left_ax[3][3];       // and its axes
  float dist[kZones];        // the left controller's distance from each spot, world units
  float slide_back;          // how far the slide is back now (0 .. travel), the lock included, docked or not
  float well_in;             // a magazine in the well: 0 = half way in (just docked) .. 1 = home; -1 = none there
  bool racked;               // a full rack ended on this sample
  bool seated;               // a magazine was pushed home on this sample
  bool pulled_out;           // a magazine was pulled down out of the well on this sample (the hand left with it)
  bool inside[kZones];       // 2027-01-01: the left controller is inside the zone (its reach, or its nodes: In::shaped)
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
  float back_ = 0.0f;        // the slide's travel now, from where the hand closed on it
  float lock_ = 0.0f;        // how far back the slide sat when the hand docked on it (the hand's spot rides there)
  bool armed_ = false;       // pulled far enough for a rack
  bool seated_once_ = false; // one "magazine in" per close of the hand
  bool well_away_ = false;   // pulled out of the well: it cannot catch again until the hand is out of its reach
};

}  // namespace dkparts
