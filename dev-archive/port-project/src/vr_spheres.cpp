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
// NOT DRAWN. The port cannot draw a shape at a world place yet (the open spheres route), so the file's "show" does
// nothing here: the app's own 3D view shows the picked sphere on its bone, and "sel_at" (the ROOM's, like every place
// this port gives the app) lets its camera helper look at it.
#include "vr_spheres.h"

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include <windows.h>

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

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
  // Enhanced VR Presence's Collision tab (PORTING.md step 10): the name is the sentence up to the colon
  bridge_var("collide.spheres", BRIDGE_I32, &g_on, 1, "added zone spheres: 1 = the spheres made in the Spheres tab count [switch]");
}

void Poll(const std::wstring& dir) {
  RegisterVars();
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
  g_sel_room = Sel{};
  float rows[16];
  dkxr::HandSample hs;
  if (sel_world.ok && dkxr::LastView(rows) && dkxr::LastHands(&hs)) {
    float at[3];
    WorldToRoom(rows, hs.head_p, hs.head_q, kUnitsPerMetre, sel_world.at, at);
    g_sel_room.ok = true;
    g_sel_room.at = {at[0], at[1], at[2]};
    g_sel_room.frame.x = DirToRoom(rows, hs.head_q, sel_world.frame.x);
    g_sel_room.frame.y = DirToRoom(rows, hs.head_q, sel_world.frame.y);
    g_sel_room.frame.z = DirToRoom(rows, hs.head_q, sel_world.frame.z);
  }
}

std::string StateJson() {
  std::lock_guard<std::mutex> lock(g_mu);
  return HandZonesJson(g_n, g_sel, g_sel_room);
}

}  // namespace dkspheres
