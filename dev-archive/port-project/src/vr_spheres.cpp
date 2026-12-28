// The Darkness VR: the zone spheres made in Enhanced VR Presence's Spheres tab (2026-12-28, DRK-039; the plan:
// engine-research/2026-12-25-spheres-tab-plan.md). BUILD 1: the hand spheres. The app writes handzones.json into the
// link's folder; each sphere rides one of an arm's 17 shapes and is one more shape of that arm, so the OTHER hand's
// fingers bend out of it as out of the 17 (vr_fingers_logic.cpp). The rules are vr_spheres_logic.cpp.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// WHICH STEP RUNS LAST. The spheres are placed inside vr_fingers.cpp's Measure, from the joints as they are drawn this
// frame (after the Hand Poser link's re-compose, the last writer of a finger joint), and are measured in the same
// call: nothing moves a joint between the two. The file is read on the EVP link's file thread, never in the frame.
//
// BUILD 2 (the same day): THE GUN'S OWN SHAPES. gunshapes.json has a list a gun (its name here = its model file's:
// "gun_1911"); each shape rides the gun, or its slide / bolt / handle / pump, or its magazine. Where the gun is: the right
// controller this very solve placed the hand from (dkgun::HandFrameNow, the kick and the aim in it) and where the drawn
// model sits in that hand (dkgt::Rel, learned from the draw). Where its parts are: the bones at its last draw
// (dkgunmodel::HeldParts), so a racked slide or one the game's own animation moves takes its shapes along, one picture
// late. A magazine that is out of the gun has no shapes.
//
// NOT DRAWN. The port cannot draw a shape at a world place yet (the open spheres route), so the file's "show" does
// nothing here: the app's own 3D view shows the picked sphere on its bone, and "sel_at" (the ROOM's, like every place
// this port gives the app) lets its camera helper look at it.
#include "vr_spheres.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include <windows.h>

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include "vr_gun_aim.h"
#include "vr_gun_model.h"
#include "vr_one_gun.h"
#include "vr_spheres_logic.h"
#include "vr_xr_head.h"

namespace {

namespace fm = vr8::fingermath;

constexpr size_t kFileMax = 1u << 20;         // a megabyte: far more than 256 spheres
constexpr float kUnitsPerMetre = 39.37f;      // the hands' world units (vr_body_touch.cpp)
constexpr int kLogMax = 40;

std::mutex g_mu;
dkspheres::HandFile g_file;                   // as last read
bool g_have = false;
FILETIME g_wrote = {};
dkspheres::Signs g_signs[2];                  // FIRST GUESSES: which end of each axis is "+" on the left / right hand
int32_t g_on = 1, g_hands = 1;
uint32_t g_reads = 0, g_bad = 0;
int32_t g_n = 0, g_placed[2] = {0, 0}, g_sel = -1, g_sel_ok = 0;
dkspheres::Sel g_sel_room;                    // the picked sphere in the ROOM, for the state file
char g_text[160] = "no handzones.json yet";
std::atomic<int> g_log{0};

// ---- the gun's own shapes ----
dkspheres::GunFile g_gun_file;
bool g_gun_have = false;
FILETIME g_gun_wrote = {};
int32_t g_gun_on = 1, g_gun_right = 1;
uint32_t g_gun_reads = 0;
int32_t g_gun_n = 0, g_gun_sel_ok = 0;
float g_gun_sel_world[3] = {};                // the picked shape's middle in the world (units), for a check against the game's muzzle
float g_gun_sel_model[3] = {};                // the picked shape's joint in the gun's own space (world units)
std::string g_gun_id, g_gun_joints;           // the gun in hand and the parts a shape may ride
dkspheres::Sel g_gun_sel_room;
fm::Gaps g_gun_gaps[2];
bool g_gun_measured = false;
char g_gun_text[160] = "no gunshapes.json yet";

// the names of the parts a shape may ride, as Village names its joints
const char* RackName(int kind) {
  switch (kind) {
    case dkgt::kPistol: return "Slide";
    case dkgt::kPumpShotgun: return "Pump";
    case dkgt::kDrumShotgun:
    case dkgt::kRifle: return "Handle";
    default: return "Bolt";
  }
}
constexpr const char* kMagazineName = "Magazine";
std::string GunId(int gun) {
  const std::string file = dkgt::At(gun).file;
  return file.substr(0, file.find('.'));
}

bool ReadWhole(const std::wstring& file, std::string* out) {
  FILE* f = _wfopen(file.c_str(), L"rb");
  if (!f) return false;
  out->clear();
  char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0 && out->size() < kFileMax) out->append(buf, n);
  std::fclose(f);
  return true;
}

}  // namespace

namespace dkspheres {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_SPHERES")) g_on = std::atoi(e);
  bridge_var("spheres.on", BRIDGE_I32, &g_on, 1, "1 = the zone spheres made in the app's Spheres tab count (0 = none of them)");
  bridge_var("spheres.hands", BRIDGE_I32, &g_hands, 1, "1 = the spheres added on the hands (handzones.json)");
  bridge_var("spheres.l_x", BRIDGE_F32, &g_signs[0].x, 1, "left hand: -1 turns a sphere's back / front round (along the bone)");
  bridge_var("spheres.l_y", BRIDGE_F32, &g_signs[0].y, 1, "left hand: -1 turns its up / down round (off the back of the hand)");
  bridge_var("spheres.l_z", BRIDGE_F32, &g_signs[0].z, 1, "left hand: -1 turns its left / right round (along the bending line)");
  bridge_var("spheres.r_x", BRIDGE_F32, &g_signs[1].x, 1, "right hand: along the bone");
  bridge_var("spheres.r_y", BRIDGE_F32, &g_signs[1].y, 1, "right hand: off the back of the hand");
  bridge_var("spheres.r_z", BRIDGE_F32, &g_signs[1].z, 1, "right hand: along the bending line");
  bridge_var("spheres.n", BRIDGE_I32, &g_n, 0, "hand spheres in handzones.json as last read");
  bridge_var("spheres.left", BRIDGE_I32, &g_placed[0], 0, "shapes placed on the left arm this frame (spheres and their nodes)");
  bridge_var("spheres.right", BRIDGE_I32, &g_placed[1], 0, "... on the right arm");
  bridge_var("spheres.sel", BRIDGE_I32, &g_sel, 0, "the sphere picked in the app (-1 = none)");
  bridge_var("spheres.sel_ok", BRIDGE_I32, &g_sel_ok, 0, "1 = the picked sphere is placed this frame");
  bridge_var("spheres.reads", BRIDGE_U32, &g_reads, 0, "times handzones.json was read");
  bridge_var("spheres.bad", BRIDGE_U32, &g_bad, 0, "times it was not a whole file (caught half-written)");
  bridge_var_str("spheres.text", g_text, sizeof(g_text), 0, "the spheres' last event");
  bridge_var("spheres.gun", BRIDGE_I32, &g_gun_on, 1, "1 = the shapes made for the gun in hand (gunshapes.json) stand in for its one tube");
  bridge_var("spheres.gun_right", BRIDGE_I32, &g_gun_right, 1, "1 = the right hand's own fingers meet them too (Village's way); 0 = only the free left hand's");
  bridge_var("spheres.gun_n", BRIDGE_I32, &g_gun_n, 0, "shapes placed on the gun in hand this frame (nodes counted)");
  bridge_var("spheres.gun_sel_ok", BRIDGE_I32, &g_gun_sel_ok, 0, "1 = the picked shape of the gun in hand is placed this frame");
  bridge_var("spheres.gun_part_x", BRIDGE_F32, &g_gun_sel_model[0], 0, "the part the picked shape rides, in the gun's own space: along the barrel (world units)");
  bridge_var("spheres.gun_part_y", BRIDGE_F32, &g_gun_sel_model[1], 0, "... to its side");
  bridge_var("spheres.gun_part_z", BRIDGE_F32, &g_gun_sel_model[2], 0, "... up");
  bridge_var("spheres.gun_x", BRIDGE_F32, &g_gun_sel_world[0], 0, "the picked gun shape's middle in the world (units); shot.at_x .. is the game's own muzzle");
  bridge_var("spheres.gun_y", BRIDGE_F32, &g_gun_sel_world[1], 0, "... y");
  bridge_var("spheres.gun_z", BRIDGE_F32, &g_gun_sel_world[2], 0, "... z");
  bridge_var("spheres.gun_reads", BRIDGE_U32, &g_gun_reads, 0, "times gunshapes.json was read");
  bridge_var_str("spheres.gun_text", g_gun_text, sizeof(g_gun_text), 0, "the gun shapes' last event");
  // Enhanced VR Presence's Collision tab (PORTING.md step 10): the name is the sentence up to the colon
  bridge_var("collide.spheres", BRIDGE_I32, &g_on, 1, "added zone spheres: 1 = the spheres made in the Spheres tab count [switch]");
}

namespace {
// gunshapes.json, the same way as handzones.json below
void PollGun(const std::wstring& dir) {
  const std::wstring file = dir + L"gunshapes.json";
  WIN32_FILE_ATTRIBUTE_DATA fa;
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_gun_have) return;
    g_gun_have = false;
    g_gun_file = GunFile{};
    g_gun_wrote = FILETIME{};
    std::snprintf(g_gun_text, sizeof(g_gun_text), "gunshapes.json is gone: no gun shapes");
    if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[SPHERES] {}", g_gun_text);
    return;
  }
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_gun_have && CompareFileTime(&fa.ftLastWriteTime, &g_gun_wrote) == 0) return;
  }
  std::string text;
  GunFile f;
  if (!ReadWhole(file, &text) || !ParseGunShapes(text, &f)) {
    std::lock_guard<std::mutex> lock(g_mu);
    ++g_bad;
    return;
  }
  size_t shapes = 0;
  for (const auto& g : f.guns) shapes += g.second.size();
  std::lock_guard<std::mutex> lock(g_mu);
  std::snprintf(g_gun_text, sizeof(g_gun_text), "gunshapes.json read: %zu shapes on %zu guns, picked %d", shapes, f.guns.size(), f.sel);
  g_gun_file = std::move(f);
  g_gun_have = true;
  g_gun_wrote = fa.ftLastWriteTime;
  ++g_gun_reads;
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[SPHERES] {}", g_gun_text);
}

// a picked sphere's world place and frame in the ROOM, for the state file; not ok when there is no view or no hands
Sel InRoom(const Sel& world) {
  Sel room;
  float rows[16];
  dkxr::HandSample hs;
  if (!world.ok || !dkxr::LastView(rows) || !dkxr::LastHands(&hs)) return room;
  float at[3];
  WorldToRoom(rows, hs.head_p, hs.head_q, kUnitsPerMetre, world.at, at);
  room.ok = true;
  room.at = {at[0], at[1], at[2]};
  room.frame.x = DirToRoom(rows, hs.head_q, world.frame.x);
  room.frame.y = DirToRoom(rows, hs.head_q, world.frame.y);
  room.frame.z = DirToRoom(rows, hs.head_q, world.frame.z);
  return room;
}
}  // namespace

void Poll(const std::wstring& dir) {
  RegisterVars();
  PollGun(dir);
  const std::wstring file = dir + L"handzones.json";
  WIN32_FILE_ATTRIBUTE_DATA fa;
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_have) {
      g_have = false;
      g_file = HandFile{};
      g_wrote = FILETIME{};
      g_n = 0;
      g_sel = -1;
      std::snprintf(g_text, sizeof(g_text), "handzones.json is gone: no added zone spheres");
      if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[SPHERES] {}", g_text);
    }
    return;
  }
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_have && CompareFileTime(&fa.ftLastWriteTime, &g_wrote) == 0) return;
  }
  std::string text;
  HandFile f;
  if (!ReadWhole(file, &text) || !ParseHandZones(text, &f)) {   // the next poll gets it
    std::lock_guard<std::mutex> lock(g_mu);
    ++g_bad;
    return;
  }
  int per[2] = {0, 0};
  for (const Zone& z : f.zones) ++per[z.side];
  std::lock_guard<std::mutex> lock(g_mu);
  g_file = std::move(f);
  g_have = true;
  g_wrote = fa.ftLastWriteTime;
  g_n = static_cast<int32_t>(g_file.zones.size());
  g_sel = g_file.sel;
  ++g_reads;
  std::snprintf(g_text, sizeof(g_text), "handzones.json read: %d zone spheres (left hand %d, right hand %d), picked %d", g_n, per[0], per[1], g_sel);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[SPHERES] {}", g_text);
}

void AddHandSpheres(dkfingers::In* in, const fm::Sizes& sizes) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  Sel sel_world;
  g_placed[0] = g_placed[1] = 0;
  if (g_on == 1 && g_hands == 1 && g_have)
    for (int h = 0; h < dkfingers::kHands; ++h) {
      dkfingers::Hand& hand = in->hand[h];
      if (!hand.there) continue;
      const fm::Arm arm = fm::build(hand.finger, hand.wrist, hand.elbow, sizes);
      int src[fm::EXTRA_MAX];
      hand.extras = PlaceHand(g_file, h, arm, hand.axis, g_signs[h], hand.extra, src, fm::EXTRA_MAX, &sel_world);
      g_placed[h] = hand.extras;
    }
  g_sel_ok = sel_world.ok ? 1 : 0;
  g_sel_room = InRoom(sel_world);
}

void AddGunShapes(dkfingers::In* in, const fm::Sizes& sizes) {
  // the gun first, before our own lock: which one, where it sits in the hand, where its parts are
  dkgt::Rel rel;
  dkgm::PartPose part[dkgunmodel::kPartPoses];
  GunPlace place;
  const int gun = dkgunmodel::HeldParts(&rel, part);
  const bool placed = gun >= 0 && dkgt::Sane(rel) && dkgun::HandFrameNow(place.pt, place.ax);
  if (placed) {
    std::memcpy(place.rot, rel.rot, sizeof(place.rot));
    std::memcpy(place.t, rel.t, sizeof(place.t));
    place.size = dkaim::Scale();
  }
  std::lock_guard<std::mutex> lock(g_mu);
  g_gun_n = 0;
  g_gun_sel_ok = 0;
  g_gun_measured = false;
  Sel sel_world;
  std::string id, joints;
  fm::Tube tube[kGunShapesMax];
  if (gun >= 0) {
    id = GunId(gun);
    const dkgt::Parts& p = dkgt::At(gun).parts;
    if (p.rack >= 0) joints = RackName(dkgt::At(gun).kind);
    if (p.magazine >= 0) joints += (joints.empty() ? "" : ",") + std::string(kMagazineName);
    const auto list = g_gun_file.guns.find(id);
    if (placed && g_on == 1 && g_gun_on == 1 && g_gun_have && list != g_gun_file.guns.end())
      for (int i = 0; i < static_cast<int>(list->second.size()) && g_gun_n < kGunShapesMax; ++i) {
        const GunShape& s = list->second[i];
        const int on = p.rack >= 0 && s.on == RackName(dkgt::At(gun).kind) ? 1 : p.magazine >= 0 && s.on == kMagazineName ? 2 : 0;
        const dkgm::PartPose& pose = part[on];
        if (!pose.there) continue;             // the magazine is out of the gun
        // the gun's own shapes are counted from the gun's origin, one on a part from that part's joint (Village's way)
        const Frame f = GunFrame(place, pose.at, pose.ax, kUnitsPerMetre);
        const int made = PlaceGunShape(s, f, place.size, tube + g_gun_n, kGunShapesMax - g_gun_n);
        if (i == g_gun_file.sel && made > 0) {
          sel_world.ok = true;
          sel_world.at = (tube[g_gun_n].a + tube[g_gun_n].b) * 0.5f;
          sel_world.frame = f;
          for (int k = 0; k < 3; ++k) g_gun_sel_model[k] = pose.at[k];
        }
        g_gun_n += made;
      }
  }
  if (g_gun_n > 0) {
    for (int h = 0; h < dkfingers::kHands; ++h) {
      dkfingers::Hand& hand = in->hand[h];
      if (!hand.there) continue;
      g_gun_gaps[h] = fm::measure_tubes(fm::build(hand.finger, hand.wrist, hand.elbow, sizes), tube, g_gun_n);
      if (h == 1 && g_gun_right != 1) continue;
      int kept = 0;                            // the one tube the gun has been until now makes way
      for (int t = 0; t < hand.things; ++t) {
        if (hand.thing_id[t] == dkfingers::kWithGun) continue;
        hand.thing[kept] = hand.thing[t];
        hand.thing_id[kept++] = hand.thing_id[t];
      }
      for (int t = 0; t < g_gun_n && kept < dkfingers::kThings; ++t) {
        hand.thing[kept] = tube[t];
        hand.thing_id[kept++] = dkfingers::kWithGunShape + t;
      }
      hand.things = kept;
    }
    g_gun_measured = in->hand[0].there && in->hand[1].there;
  }
  g_gun_sel_world[0] = sel_world.at.x * kUnitsPerMetre;
  g_gun_sel_world[1] = sel_world.at.y * kUnitsPerMetre;
  g_gun_sel_world[2] = sel_world.at.z * kUnitsPerMetre;
  g_gun_id = id;
  g_gun_joints = joints;
  g_gun_sel_ok = sel_world.ok ? 1 : 0;
  g_gun_sel_room = InRoom(sel_world);
}

std::string StateJson() {
  std::lock_guard<std::mutex> lock(g_mu);
  return HandZonesJson(g_n, g_sel, g_sel_room) + GunShapesJson(g_gun_id, g_gun_joints, g_gun_n, g_gun_file.sel, g_gun_sel_room, g_gun_measured ? g_gun_gaps : nullptr);
}

}  // namespace dkspheres
