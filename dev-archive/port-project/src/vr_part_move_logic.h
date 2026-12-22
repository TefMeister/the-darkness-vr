// The Darkness VR: a gun's moving part played frame by frame with the hand keyed along it (2026-12-22, DRK-039,
// "Moves"). Pure logic, no SDK; vr_evp_link.cpp reads the file with it, vr_one_gun.cpp lays the result on the hand;
// tests/part_move/ covers it.
//
// The same words as Visceral RE8's partmove.h / puppet.cpp (2026-12-14, RE8-140), so Enhanced VR Presence needs no change:
//   - the game names, per Grip zones row, the move its part has (evp_state.json "partmoves");
//   - the app holds the hand on that row and names the move with a step (evp.json "zone" + "move" + "step");
//   - how far the part is pulled = step / steps, 0 = at rest, 1 = fully pulled;
//   - tracks.json (written by the app), per gun number, per move:
//       { "steps": 60, "keys": [ {"at": 0, "pos": [x, y, z], "rot": [x, y, z]}, ... ] }
//     "pos" = where the HAND sits on the part, metres from its place there, in the gun's own axes (+x the gun's LEFT,
//     +y UP, +z FORWARD along the barrel: a right-handed set); "rot" = its turn there, degrees about those axes.
//     Straight between neighbouring keys. The keys sit on how far the part is pulled, not on time, so a real pull in
//     the headset reads the same keys as the app's slider.
// A gun with no entry, or a move with no keys: nothing is added anywhere (the hand exactly as before this file).
#pragma once

#include <string>

namespace dkmove {

constexpr int kMaxKeys = 32;
constexpr int kDefaultSteps = 60;
constexpr int kMaxSteps = 600;      // Village's own clamp

struct Key {
  float at;
  float pos[3];
  float rot[3];
};

struct Track {
  bool ok = false;                  // two keys or more were read
  int steps = kDefaultSteps;
  int n = 0;
  Key keys[kMaxKeys];
};

// tracks.json's text -> the track of that gun's that move. False (and *out cleared) = none there, or not usable.
// A move with "start" / "end" and no "keys" (the app's first form) is read as keys at 0 and at "steps".
bool Read(const std::string& text, const std::string& gun, const std::string& move, Track* out);

// The engine's angle order Village measured (handpose.cpp, 2026-12-09): q = qy * qx * qz, degrees in, x y z w out.
void EulerDeg(float x_deg, float y_deg, float z_deg, float q[4]);

// The hand's place and turn at a step: straight between the two keys either side (the turn: each key's own turn,
// blended and made a unit again, Village's rule). No track: zeros and no turn.
void At(const Track& t, float step, float pos_m[3], float q[4]);

// A place in the gun's own axes (metres; x left, y up, z forward) as the port's rows {right, back, up} in world units.
void ToRows(const float pos_m[3], float units_per_metre, float rows[3]);

// A hand's axes (three rows in the world) turned by q about the gun's own lines, the gun given by the right
// controller's rows {right, back, up} (vr_gun_parts.h). q = no turn leaves them as they are.
void TurnRows(const float q[4], const float right_ax[3][3], const float in[3][3], float out[3][3]);

}  // namespace dkmove
