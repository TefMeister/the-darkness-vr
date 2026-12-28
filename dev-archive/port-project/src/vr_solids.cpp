// The Darkness VR: the shapes on the BODY and in the WORLD that both hands stop at (2026-12-28, DRK-039; build 3 of
// engine-research/2026-12-25-spheres-tab-plan.md). The app writes solids.json into the link's folder; the rules are
// vr_spheres_logic.cpp's (Village's solids.cpp, sum for sum); this file finds the places and moves the hands.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// WHICH STEP RUNS LAST. The hands' targets are made in vr_hand_ik.cpp's Feed: the controller, the kick, the body touch, then
// this push, then the arm solve. Nothing moves a target after it but the dock, and a docked hand is not pushed.
//
// THE BODY'S JOINTS come from the frame before (they are drawn after the solve): kept relative to the camera, so walking adds
// no lag; a turn of the body is one frame late. A shape on an arm rides that arm.
//
// A WORLD SPHERE is made by the app at the right hand's ROOM place (the only places this port gives the app). The first
// time one is seen its place is turned into the game's world, with the room's axes of that moment, and kept in
// solids_world.txt, so it stays on its wall when he walks and is there again at the next start.
// It counts in the level it was made in: the server's world keeps the level's bare name at +456 (a string object: its text's
// address at +4, two bytes of head, then one byte a letter) [inferred-static 2026-12-28, the reader's current-level-name].
// Until the name is known no world shape is placed.
//
// NOT DRAWN, as in vr_spheres.cpp: "show" does nothing here.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

#include <windows.h>

#include "vr_solids.h"
#include "vr_spheres.h"
#include "vr_spheres_logic.h"
#include "vr_xr_head.h"

namespace {

namespace fm = vr8::fingermath;
namespace sp = dkspheres;

constexpr size_t kFileMax = 1u << 20;
constexpr float kUnitsPerMetre = 39.37f;                    // the hands' world units (vr_body_touch.cpp)
constexpr int kLogMax = 40;
constexpr auto kBodyFresh = std::chrono::milliseconds(500);  // joints older than this are not his body any more (a load)
constexpr uint32_t kBoneBytes = 64u, kRowBytes = 16u, kPlaceRow = 48u, kNodesHeader = 16u, kNodeBytes = 48u;
// the bones of Village's fifteen names [measured 2026-11-15 from the model file, dossier "The rest of the body"; the
// sides: +y is the left, verified-live for the hands, and 5-6-7 stand on +y as the left arm 18-19-21 does]
constexpr int kBone[sp::kBodyJoints] = {11, 10, 15, 8, 1, 17, 12, 18, 13, 5, 2, 6, 3, 7, 4};

std::mutex g_mu;
sp::SolidFile g_file;                         // as last read
bool g_have = false;
FILETIME g_wrote = {};
std::atomic<bool> g_body_wanted{false};       // a shape rides the body
std::vector<sp::Kept> g_kept;                 // the world places
bool g_kept_read = false, g_kept_dirty = false;
sp::Frame g_joint[sp::kBodyJoints];           // metres; the origin RELATIVE TO THE CAMERA
std::chrono::steady_clock::time_point g_joint_at;
bool g_joint_ok = false;
fm::Tube g_tube[sp::kSolidTubes];
sp::Sel g_sel_room;
float g_sel_world[3] = {};
int32_t g_on = 1, g_n = 0, g_shapes = 0, g_world_near = 0, g_sel_ok = 0;
float g_push_mm[2] = {0.0f, 0.0f};
float g_hand_r = sp::kSolidHandR;
uint32_t g_reads = 0, g_bad = 0, g_pushed[2] = {0, 0};
char g_text[160] = "no solids.json yet";
std::atomic<int> g_log{0};

char g_level[64] = "";                        // the level's name in small letters; empty = not known
constexpr uint32_t kCharWorld = 636u, kWorldName = 456u;   // character -> the server's world -> its level's name
constexpr uint32_t kNotNarrow = 0xA000u;                   // the text's head: 0x8000 = wide, 0x2000 = empty

inline float GuestFloat(uint8_t* base, uint32_t a) {
  const uint32_t bits = REX_LOAD_U32(a);
  float v;
  std::memcpy(&v, &bits, sizeof(v));
  return v;
}
fm::V Read3(uint8_t* base, uint32_t a) { return {GuestFloat(base, a), GuestFloat(base, a + 4u), GuestFloat(base, a + 8u)}; }
fm::V UnitOr(fm::V v, fm::V other) {
  const float l = fm::len(v);
  return l > 1e-4f ? v * (1.0f / l) : other;   // a bone drawn at no size (a hidden head) still has a place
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
void Say() {
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[SOLIDS] {}", g_text);
}

// a world shape's place and axes, g_mu held: kept, or made now from the room place the app wrote
const sp::Frame& WorldPlace(const sp::Solid& s, const float rows[16], const dkxr::HandSample& h) {
  const std::string key = s.Key();
  for (const sp::Kept& k : g_kept)
    if (k.key == key && k.level == g_level) return k.f;
  sp::Kept k;
  k.level = g_level;
  k.key = key;
  const float room[3] = {s.made.x, s.made.y, s.made.z};
  k.f = sp::RoomFrame(rows, h.head_q, sp::RoomToWorld(rows, h.head_p, h.head_q, kUnitsPerMetre, room));
  g_kept.push_back(k);
  g_kept_dirty = true;
  std::snprintf(g_text, sizeof(g_text), "a world shape made at %s in %s stands at %.2f %.2f %.2f", key.c_str(), g_level, k.f.o.x, k.f.o.y, k.f.o.z);
  Say();
  return g_kept.back().f;
}

// the shapes of this frame, g_mu held
void Place(const float rows[16], const dkxr::HandSample& h) {
  g_n = 0;
  g_world_near = 0;
  sp::Sel sel;
  const bool body = g_joint_ok && std::chrono::steady_clock::now() - g_joint_at < kBodyFresh;
  const fm::V eye = fm::V{rows[12], rows[13], rows[14]} * (1.0f / kUnitsPerMetre);
  if (g_on == 1 && g_have)
    for (int i = 0; i < static_cast<int>(g_file.shapes.size()) && g_n < sp::kSolidTubes; ++i) {
      const sp::Solid& s = g_file.shapes[i];
      sp::Frame f;
      if (s.world) {
        if (g_level[0] == 0) continue;
        f = WorldPlace(s, rows, h);
        if (fm::len(f.o + f.x * s.z.off.x + f.y * s.z.off.y + f.z * s.z.off.z - eye) > sp::kSolidNear) continue;
        ++g_world_near;
      } else {
        if (!body || s.joint < 0) continue;
        f = g_joint[s.joint];
        f.o = f.o + eye;
      }
      const int made = sp::PlaceSolid(s.z, f, g_tube + g_n, sp::kSolidTubes - g_n);
      if (i == g_file.sel && made > 0) {
        sel.ok = true;
        sel.at = (g_tube[g_n].a + g_tube[g_n].b) * 0.5f;
        sel.frame = f;
      }
      g_n += made;
    }
  g_sel_ok = sel.ok ? 1 : 0;
  g_sel_world[0] = sel.at.x * kUnitsPerMetre;
  g_sel_world[1] = sel.at.y * kUnitsPerMetre;
  g_sel_world[2] = sel.at.z * kUnitsPerMetre;
  g_sel_room = sp::InRoom(sel);
}

// the kept places from the last run, once, g_mu held; the ones no shape asks for any more are let go
void ReadKeptOnce(const std::wstring& dir) {
  if (g_kept_read) return;
  g_kept_read = true;
  std::string text;
  if (!ReadWhole(dir + L"solids_world.txt", &text)) return;
  for (sp::Kept& k : sp::ReadKept(text)) {
    bool asked = false;
    for (const sp::Solid& s : g_file.shapes) asked = asked || (s.world && s.Key() == k.key);
    if (asked) g_kept.push_back(std::move(k));
  }
}

}  // namespace

namespace dksolids {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_SOLIDS")) g_on = std::atoi(e);
  bridge_var("solids.on", BRIDGE_I32, &g_on, 1, "1 = the hands stop at the shapes made on the body and in the world (solids.json)");
  bridge_var("solids.n", BRIDGE_I32, &g_n, 0, "shapes placed this frame (nodes counted)");
  bridge_var("solids.shapes", BRIDGE_I32, &g_shapes, 0, "shapes in solids.json as last read");
  bridge_var("solids.world_near", BRIDGE_I32, &g_world_near, 0, "world shapes within 8 m this frame");
  bridge_var("solids.sel_ok", BRIDGE_I32, &g_sel_ok, 0, "1 = the picked shape is placed this frame");
  bridge_var("solids.sel_x", BRIDGE_F32, &g_sel_world[0], 0, "the picked shape's middle in the world (units)");
  bridge_var("solids.sel_y", BRIDGE_F32, &g_sel_world[1], 0, "... y");
  bridge_var("solids.sel_z", BRIDGE_F32, &g_sel_world[2], 0, "... z (up)");
  bridge_var("solids.push_left", BRIDGE_F32, &g_push_mm[0], 0, "how far the left hand was moved out of a shape this frame, millimetres");
  bridge_var("solids.push_right", BRIDGE_F32, &g_push_mm[1], 0, "... the right hand");
  bridge_var("solids.pushed_left", BRIDGE_U32, &g_pushed[0], 0, "solves in which the left hand was moved");
  bridge_var("solids.pushed_right", BRIDGE_U32, &g_pushed[1], 0, "... the right hand");
  bridge_var("solids.hand_r", BRIDGE_F32, &g_hand_r, 1, "a hand's ball, metres (Village's 0.035)");
  bridge_var("solids.reads", BRIDGE_U32, &g_reads, 0, "times solids.json was read");
  bridge_var("solids.bad", BRIDGE_U32, &g_bad, 0, "times it was not a whole file (caught half-written)");
  bridge_var_str("solids.level", g_level, sizeof(g_level), 0, "the level's name, in small letters");
  bridge_var_str("solids.text", g_text, sizeof(g_text), 0, "the last event");
  // Enhanced VR Presence's Collision tab (PORTING.md step 10): the name is the sentence up to the colon
  bridge_var("collide.solids", BRIDGE_I32, &g_on, 1, "into added shapes: 1 = the hands stop at the spheres made on the body and in the world [switch]");
}

void Poll(const std::wstring& dir) {
  RegisterVars();
  std::string kept;
  bool write = false;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_kept_dirty) {
      kept = sp::WriteKept(g_kept);
      write = true;
      g_kept_dirty = false;
    }
  }
  if (write) {
    const std::wstring file = dir + L"solids_world.txt", tmp = file + L".new";
    FILE* f = _wfopen(tmp.c_str(), L"wb");
    bool ok = f != nullptr && std::fwrite(kept.data(), 1, kept.size(), f) == kept.size();
    if (f != nullptr) ok = std::fclose(f) == 0 && ok;
    if (!ok || !MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING)) {   // the next poll tries again
      std::lock_guard<std::mutex> lock(g_mu);
      g_kept_dirty = true;
    }
  }
  const std::wstring file = dir + L"solids.json";
  WIN32_FILE_ATTRIBUTE_DATA fa;
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (!g_have) return;
    g_have = false;
    g_file = sp::SolidFile{};
    g_wrote = FILETIME{};
    g_shapes = 0;
    g_body_wanted = false;
    std::snprintf(g_text, sizeof(g_text), "solids.json is gone: no body or world shapes");
    Say();
    return;
  }
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_have && CompareFileTime(&fa.ftLastWriteTime, &g_wrote) == 0) return;
  }
  std::string text;
  sp::SolidFile f;
  if (!ReadWhole(file, &text) || !sp::ParseSolids(text, &f)) {   // the next poll gets it
    std::lock_guard<std::mutex> lock(g_mu);
    ++g_bad;
    return;
  }
  int world = 0, body = 0;
  for (const sp::Solid& s : f.shapes) { world += s.world ? 1 : 0; body += s.joint >= 0 ? 1 : 0; }
  std::lock_guard<std::mutex> lock(g_mu);
  g_file = std::move(f);
  g_have = true;
  g_wrote = fa.ftLastWriteTime;
  g_shapes = static_cast<int32_t>(g_file.shapes.size());
  g_body_wanted = body > 0;
  ++g_reads;
  ReadKeptOnce(dir);
  std::snprintf(g_text, sizeof(g_text), "solids.json read: %d shapes (%d on the body, %d in the world), picked %d", g_shapes, body, world, g_file.sel);
  Say();
}

void NoteBody(uint8_t* base, uint32_t nodes, uint32_t worlds) {
  if (!g_body_wanted) return;
  float rows[16];
  if (nodes == 0u || worlds == 0u || !dkxr::LastView(rows)) return;
  const fm::V eye{rows[12], rows[13], rows[14]};
  sp::Frame joint[sp::kBodyJoints];
  for (int j = 0; j < sp::kBodyJoints; ++j) {
    const uint32_t b = static_cast<uint32_t>(kBone[j]), m = worlds + kBoneBytes * b;
    const fm::V pivot = Read3(base, nodes + kNodesHeader + kNodeBytes * b);
    const fm::V ahead = Read3(base, m), left = Read3(base, m + kRowBytes), up = Read3(base, m + 2u * kRowBytes);
    const fm::V at = Read3(base, m + kPlaceRow) + ahead * pivot.x + left * pivot.y + up * pivot.z;
    joint[j].o = (at - eye) * (1.0f / kUnitsPerMetre);
    joint[j].x = UnitOr(left, fm::V{0, 1, 0}) * -1.0f;   // the sliders: right, up, front
    joint[j].y = UnitOr(up, fm::V{0, 0, 1});
    joint[j].z = UnitOr(ahead, fm::V{1, 0, 0});
  }
  std::lock_guard<std::mutex> lock(g_mu);
  std::memcpy(g_joint, joint, sizeof(g_joint));
  g_joint_at = std::chrono::steady_clock::now();
  g_joint_ok = true;
}

void NoteLevel(uint8_t* base, uint32_t character) {
  RegisterVars();
  const uint32_t world = character != 0u ? REX_LOAD_U32(character + kCharWorld) : 0u;
  const uint32_t text = world != 0u ? REX_LOAD_U32(world + kWorldName + 4u) : 0u;
  char name[sizeof(g_level)] = "";
  if (text != 0u && (REX_LOAD_U16(text) & kNotNarrow) == 0u)
    for (uint32_t i = 0; i + 1u < sizeof(name); ++i) {
      const char c = static_cast<char>(REX_LOAD_U8(text + 2u + i));
      if (c == 0) break;
      name[i] = c >= 'A' && c <= 'Z' ? static_cast<char>(c + 32) : c > ' ' && c < 127 ? c : '_';
      name[i + 1u] = 0;
    }
  std::lock_guard<std::mutex> lock(g_mu);
  if (std::strcmp(name, g_level) == 0) return;
  std::memcpy(g_level, name, sizeof(g_level));
  std::snprintf(g_text, sizeof(g_text), "the level is %s", name[0] != 0 ? name : "not named");
  Say();
}

void Push(int hand, bool on, const float rows[16], const dkxr::HandSample& h, float pt[3]) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  if (hand == 1) Place(rows, h);
  g_push_mm[hand] = 0.0f;
  if (!on || g_n == 0) return;
  float deep = 0.0f;
  const fm::V out = sp::PushOut(g_tube, g_n, fm::V{pt[0], pt[1], pt[2]} * (1.0f / kUnitsPerMetre), g_hand_r, &deep);
  if (deep <= 0.0f) return;
  pt[0] += out.x * kUnitsPerMetre;
  pt[1] += out.y * kUnitsPerMetre;
  pt[2] += out.z * kUnitsPerMetre;
  g_push_mm[hand] = deep * 1000.0f;
  ++g_pushed[hand];
}

std::string StateJson() {
  std::lock_guard<std::mutex> lock(g_mu);
  return sp::SolidsJson(g_n, g_shapes, g_world_near, g_file.sel, g_sel_room, g_push_mm);
}

}  // namespace dksolids
