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

#include <map>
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

// ---- 2026-12-28, build 2 (DRK-039): THE GUN'S OWN SHAPES (gunshapes.json) ----
// What a number means is Village's: metres from the joint it is made on, in that joint's axes: z along the barrel, y up,
// x across the gun; turn 0 / tilt 0 = the line along z, turn 90 = along x, tilt 90 = along y (visceral-re8-vr
// gunshapes.cpp, sum for sum). The Darkness's guns have the barrel on x, the side on y and up on z, so the frame is
// laid the other way round here once (GunFrame), and a number means the same in both games.
constexpr int kGunShapesMax = 64;    // Village's room: shapes and their nodes, a gun
constexpr float kGunLenMax = 0.6f, kGunRMax = 0.1f;
struct GunShape {
  std::string on;                    // the part it rides: "Slide" / "Bolt" / "Handle" / "Pump", "Magazine"; anything else = the gun itself
  Zone z;                            // place, length, size, turn, tilt, nodes (side and shape are not used)
};
struct GunFile {
  int sel = -1;                      // the picked one, in the list of the gun in hand
  std::map<std::string, std::vector<GunShape>> guns;
};
bool ParseGunShapes(const std::string& text, GunFile* out);

// The gun in the hand: the right controller the hand was placed from (its point and its axes as rows right, back, up; world
// units), where the gun's model sits in it (dkgt::Rel) and the size it is drawn at.
struct GunPlace {
  float pt[3], ax[3][3];
  float rot[3][3], t[3];
  float size;
};
// The frame of a part whose joint is at `at` in the gun's own space, turned by `part_ax` (rows x, y, z; dkgm::PartPose).
Frame GunFrame(const GunPlace& g, const float at[3], const float part_ax[3][3], float units_per_metre);
// The shape (first) and its nodes as tubes; size = the gun's drawn size. Returns how many were written.
int PlaceGunShape(const GunShape& s, const Frame& f, float size, fm::Tube* out, int room);
// "gunshapes":{...}, : with every finger's gap to them (gaps = left then right, nullptr = not measured)
std::string GunShapesJson(const std::string& gun, const std::string& joints, int n, int sel, const Sel& sel_room, const fm::Gaps* gaps);

// ---- 2026-12-28, build 3 (DRK-039): THE BODY AND THE WORLD (solids.json), which BOTH hands stop at ----
// Village's solids.cpp: each hand is one ball, and the DEEPEST shape it is in decides the push, so two shapes side by side
// never add up to a jump. What a number means here is what the app's sliders SAY, on every part and in the world: x = left /
// right (+ = right), y = up / down (+ = up), z = back / front (+ = front). Every bone of Jackie's carries the model's own
// forward, left and up, so that holds for each part as he stands and turns with the bone. A world sphere's axes are the
// room's at the moment it was first seen, kept with its place.
constexpr int kSolidTubes = 96, kSolidShapes = 96;           // Village's room: tubes at once, nodes counted
constexpr float kSolidLenMax = 3.0f, kSolidRMin = 0.002f, kSolidRMax = 1.0f;
constexpr float kSolidHandR = 0.035f, kSolidNear = 8.0f;     // a hand's ball; a world shape counts this near (metres)
enum BodyJoint : int { kHead, kNeck, kChest, kStomach, kHips, kLShoulder, kRShoulder, kLUpper, kRUpper, kLThigh, kRThigh, kLShin, kRShin, kLFoot, kRFoot, kBodyJoints };
int JointOf(const std::string& village_name);                // -1 = not one of the fifteen
struct Solid {
  bool world = false;
  int joint = -1;
  fm::V made{0, 0, 0};               // a world shape: the ROOM place it was made at ("wx" "wy" "wz")
  Zone z;
  std::string Key() const;           // names that place, for the file that remembers it
};
struct SolidFile { int sel = -1; std::vector<Solid> shapes; };
bool ParseSolids(const std::string& text, SolidFile* out);
// the shape (first) and its nodes, metres; the line 0 / 0 is along the frame's z, turn 90 along x, tilt 90 along y
int PlaceSolid(const Zone& z, const Frame& f, fm::Tube* out, int room);
// how far a ball there has to move to be outside every tube (the deepest one decides); *deep = how deep it was
fm::V PushOut(const fm::Tube* tube, int n, fm::V centre, float r, float* deep);
// a room point (metres) in the world (metres): WorldToRoom backwards, the hands' own sum
fm::V RoomToWorld(const float rows[16], const float head_p[3], const float head_q[4], float units_per_metre, const float room[3]);
// the room's right, up and front as world directions
Frame RoomFrame(const float rows[16], const float head_q[4], fm::V at_world);
// the world places kept between runs: one line a place, "level<tab>key<tab>12 numbers" (place, x, y, z; metres)
struct Kept { std::string level, key; Frame f; };
std::string WriteKept(const std::vector<Kept>& all);
std::vector<Kept> ReadKept(const std::string& text);
std::string SolidsJson(int n, int shapes, int world_near, int sel, const Sel& sel_room, const float push_mm[2]);

// The state file's piece: "handzones":{...}, (with the comma after it). sel_at / sel_q are the ROOM's, as every
// place this port gives the app is.
std::string HandZonesJson(int n, int sel, const Sel& sel_room);

}  // namespace dkspheres
