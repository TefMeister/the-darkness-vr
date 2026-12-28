// The Darkness VR: the zone spheres Enhanced VR Presence's Spheres tab makes, placed on the port's own bones
// (2026-12-28, DRK-039, build 1 of engine-research/2026-12-25-spheres-tab-plan.md: the HAND spheres, handzones.json).
// Pure logic, no SDK; vr_spheres.cpp reads the file and feeds the joints, tests/spheres/ covers this.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// WHAT A NUMBER MEANS. In Village a sphere sits in its bone joint's OWN axes. Village's hand joints: x runs along the
// bone, y stands off the back of the hand, z is the bending line [visceral-re8-vr modding-notes
// 2026-11-08-slider-directions-measured.md: "+X twists, +Y swings sideways, +Z bends"]. The Darkness's bones have other
// axes, so a frame with THAT meaning is built here from the hand's shape, never from the engine's bone axes:
//   origin = the shape's first joint;  x = along the shape's line;  z = the finger's bending line, made square to x;
//   y = z cross x.
// Which END of each axis is "+" on each hand is not known from reading (Village's hands are mirror images): the three
// signs a hand are live values (spheres.l_x ... spheres.r_z), first guess +1, set once Tefa has looked at a slider.
// TURN and TILT turn the line off the bone: turn about y (sideways), tilt about z (up / down).
// Everything in METRES, as fingermath.h is.
#pragma once

#include <string>
#include <vector>

#include "fingermath.h"

namespace dkspheres {

namespace fm = vr8::fingermath;

constexpr int kNodesMax = 12;        // Village's HZ_NODES_MAX
constexpr float kLenMax = 0.5f, kRMin = 0.001f, kRMax = 0.2f, kNodeRMax = 0.1f;   // Village's limits, metres

struct Node { fm::V off{0, 0, 0}; float r = 0.004f; };
struct Zone {
  int side = 0;                      // 0 = the left arm, 1 = the right
  int shape = 0;                     // 0..16, fingermath's shape it rides
  fm::V off{0, 0, 0};
  float len = 0.0f, r = 0.01f;
  float yaw = 0.0f, pitch = 0.0f;    // radians
  int nodes = 0;
  Node node[kNodesMax];
};
struct HandFile {
  bool show = false;
  int sel = -1, node_sel = -1;
  std::vector<Zone> zones;
};
// handzones.json's text. False = not a whole object (caught half-written): keep what was read before.
bool ParseHandZones(const std::string& text, HandFile* out);

struct Frame { fm::V o, x, y, z; };  // unit axes, square to each other, right-handed
struct Signs { float x = 1.0f, y = 1.0f, z = 1.0f; };

// The frame of one of an arm's 17 shapes. axis = each finger's bending line in the world (dkfingers::Hand::axis).
Frame FrameOfShape(const fm::Arm& arm, const fm::V axis[fm::FINGERS], int shape);
// The sphere (first) and its nodes as tubes; returns how many were written (at most `room`).
int PlaceZone(const Zone& z, const Frame& f, const Signs& s, fm::Tube* out, int room);
// The frame as a quaternion x y z w (its axes are the turned x, y, z).
void QuatOf(const Frame& f, float q[4]);

struct Sel { bool ok = false; fm::V at{0, 0, 0}; Frame frame{}; };
// Every sphere of `file` that rides arm `side`, in the file's order. src[i] = the file's zone number of tube i.
// sel is filled when the file's picked sphere rides this arm.
int PlaceHand(const HandFile& file, int side, const fm::Arm& arm, const fm::V axis[fm::FINGERS], const Signs& s,
              fm::Tube* out, int* src, int room, Sel* sel);

// A world point (metres) as a ROOM point (OpenXR local, metres): the inverse of the sum the hands are placed with
// (vr_hand_ik.cpp ControllerPoint). rows = the view buffer's 16 floats (+0 right, +4 screen-down, +8 forward,
// +12 the place, in world UNITS), head = the head sample the view was built with.
void WorldToRoom(const float rows[16], const float head_p[3], const float head_q[4], float units_per_metre,
                 fm::V world_m, float out[3]);
// ... a world direction as a room direction (no place, no scale)
fm::V DirToRoom(const float rows[16], const float head_q[4], fm::V world);

// The state file's piece: "handzones":{...}, (with the comma after it). sel_at / sel_q are the ROOM's, as every
// place this port gives the app is.
std::string HandZonesJson(int n, int sel, const Sel& sel_room);

}  // namespace dkspheres
