// The Darkness VR: Enhanced VR Presence's Body tab on the port (2026-12-28, DRK-039). BUILD 1: a limb's WIDTH and a
// hand's SIZE. The app writes body.json into the link's folder (Village's file, percent per part); the rules are
// vr_body_logic.cpp; this file reads the file and writes Jackie's bones.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// WHICH STEP RUNS LAST. The game places the hands in sub_821BF988 (its own two-bone solve, fed our controller
// targets). The Hand Poser link's AfterIk runs right after it and is the last writer of the arm's joints in the
// frame; Apply is called there, after the link's own writes and the fingers' bend, and the caller re-composes each
// changed limb from its first bone. A width or a hand's size is decided here, AFTER the solve, and that is right for
// them: neither moves a joint (vr_body_logic.h), so the solve's answer still holds. A LENGTH would be decided after
// the solve that needs it: that is why length is not in this build.
//
// IT PROVES ITS OWN EFFECT: after the re-compose the hand bones' rows are read back from the composed matrices;
// limbs.left_hand / limbs.right_hand are their length (1.00 = the game's own), beside what was asked (limbs.want_*).
// If the game's composer did not take a local that is no pure turn, the two differ and the run shows it.
//
// A FRAME DRAWN TWICE: when the game did not write a bone's local again since our last write, the local still holds
// our scale; it is recognised bit for bit and the scale goes on the matrix it was made from, never twice
// (vr_fingers.cpp's rule).
//
// THE BONES [engine-research/ENGINE-DOSSIER.md, the skeleton table; sides as vr_fingers.cpp has them, verified-live
// 2026-11-15 for the hands]: right arm 13 upper, 14 forearm, 16 hand (+22, the weapon's bone), under collar 12; left arm
// 18, 19, 21 (+23), under collar 17. Legs 2-3-4 and 5-6-7 under the pelvis 1; which leg is the left one is a
// hypothesis (5-6-7), limbs.swap_legs turns it round.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include <windows.h>

#include "vr_body.h"
#include "vr_body_logic.h"

namespace {

constexpr uint32_t kBoneBytes = 64u;
constexpr uint32_t kNodesHeader = 16u, kNodeBytes = 48u;   // *(skel+12): +16 the 48-byte records, +0 of each the pivot
constexpr size_t kFileMax = 1u << 16;
constexpr int kLogMax = 40;
constexpr int kKeepNone = -1;

// one limb: root, middle, end, the end's child that keeps its own size, the root's parent; which side of the file
struct ChainBones { int root, mid, end, keep, parent; dklimbs::Part root_part, mid_part; bool has_hand; };
constexpr ChainBones kChain[dklimbs::kChains] = {
    {13, 14, 16, 22, 12, dklimbs::kUpper, dklimbs::kFore, true},     // the right arm
    {18, 19, 21, 23, 17, dklimbs::kUpper, dklimbs::kFore, true},     // the left arm
    {2, 3, 4, kKeepNone, 1, dklimbs::kThigh, dklimbs::kShin, false}, // a leg (the right one, by the hypothesis)
    {5, 6, 7, kKeepNone, 1, dklimbs::kThigh, dklimbs::kShin, false}, // the other leg
};
constexpr int kSideOfChain[dklimbs::kChains] = {1, 0, 1, 0};       // the file's side: 0 = L_, 1 = R_
constexpr int kBonesAChain = 4;                                   // root, middle, end, keep

std::mutex g_mu;
dklimbs::Body g_body;                 // as last read
bool g_have = false;
FILETIME g_wrote_time = {};
int32_t g_on = 1, g_swap_legs = 0;
uint32_t g_reads = 0, g_bad = 0, g_frames = 0, g_twice = 0;
int32_t g_not_yet = 0, g_active = 0;
float g_want[2] = {1.0f, 1.0f};      // the hand's size asked: left, right
float g_seen[2] = {1.0f, 1.0f};      // ... as drawn (read back)
char g_text[160] = "no body.json yet";
std::atomic<int> g_log{0};

struct Wrote {                       // per bone: what we wrote last, and what it was made from
  bool valid = false;
  float base[3][3], wrote[3][3];
};
Wrote g_wrote[dklimbs::kChains][kBonesAChain];

inline float GuestFloat(uint8_t* base, uint32_t a) {
  const uint32_t bits = REX_LOAD_U32(a);
  float v;
  std::memcpy(&v, &bits, sizeof(v));
  return v;
}
inline void StoreGuestFloat(uint8_t* base, uint32_t a, float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, sizeof(bits));
  REX_STORE_U32(a, bits);
}
void ReadRows(uint8_t* base, uint32_t a, float m[3][3]) {
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) m[k][i] = GuestFloat(base, a + 16u * k + 4u * i);
}
void WriteRows(uint8_t* base, uint32_t a, const float m[3][3]) {
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) StoreGuestFloat(base, a + 16u * k + 4u * i, m[k][i]);
}
void Pivot(uint8_t* base, uint32_t nodes, int bone, float p[3]) {
  const uint32_t a = nodes + kNodesHeader + kNodeBytes * static_cast<uint32_t>(bone);
  for (uint32_t i = 0; i < 3u; ++i) p[i] = GuestFloat(base, a + 4u * i);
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
// the game's own local of a bone now: what is there, or what our last write was made from when it was not rewritten
void GameLocal(uint8_t* base, uint32_t a, Wrote* w, float out[3][3]) {
  ReadRows(base, a, out);
  if (w->valid && std::memcmp(out, w->wrote, sizeof(w->wrote)) == 0) {
    std::memcpy(out, w->base, sizeof(w->base));
    ++g_twice;
  }
  std::memcpy(w->base, out, sizeof(w->base));
}
void Put(uint8_t* base, uint32_t a, Wrote* w, const float m[3][3], bool ours) {
  WriteRows(base, a, m);
  ReadRows(base, a, w->wrote);   // what the guest now holds, so the comparison next frame is bit for bit
  w->valid = ours;
}

}  // namespace

namespace dklimbs {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_BODY")) g_on = std::atoi(e);
  bridge_var("limbs.on", BRIDGE_I32, &g_on, 1, "1 = the Body tab's body.json counts (0 = the game's own body)");
  bridge_var("limbs.swap_legs", BRIDGE_I32, &g_swap_legs, 1, "1 = the file's left leg is bones 2-3-4 (first guess: 5-6-7)");
  bridge_var("limbs.active", BRIDGE_I32, &g_active, 0, "limbs changed from the game's own this frame (0..4)");
  bridge_var("limbs.not_yet", BRIDGE_I32, &g_not_yet, 0, "parts of the file that ask for a length: not done in this build");
  bridge_var("limbs.want_left_hand", BRIDGE_F32, &g_want[0], 0, "the left hand's size asked (1 = the game's own)");
  bridge_var("limbs.want_right_hand", BRIDGE_F32, &g_want[1], 0, "... the right hand's");
  bridge_var("limbs.left_hand", BRIDGE_F32, &g_seen[0], 0, "the left hand's size AS DRAWN (read back from its composed bone)");
  bridge_var("limbs.right_hand", BRIDGE_F32, &g_seen[1], 0, "... the right hand's");
  bridge_var("limbs.frames", BRIDGE_U32, &g_frames, 0, "frames a limb was written in");
  bridge_var("limbs.twice", BRIDGE_U32, &g_twice, 0, "bones the game had not written again since our last scale (a frame drawn twice)");
  bridge_var("limbs.reads", BRIDGE_U32, &g_reads, 0, "times body.json was read");
  bridge_var("limbs.bad", BRIDGE_U32, &g_bad, 0, "times it was not a whole file (caught half-written)");
  bridge_var_str("limbs.text", g_text, sizeof(g_text), 0, "the body's last event");
}

void Poll(const std::wstring& dir) {
  RegisterVars();
  const std::wstring file = dir + L"body.json";
  WIN32_FILE_ATTRIBUTE_DATA fa;
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_have) {
      g_have = false;
      g_body = Body{};
      g_wrote_time = FILETIME{};
      g_not_yet = 0;
      std::snprintf(g_text, sizeof(g_text), "body.json is gone: the body is the game's own");
      if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[BODY] {}", g_text);
    }
    return;
  }
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (g_have && CompareFileTime(&fa.ftLastWriteTime, &g_wrote_time) == 0) return;
  }
  std::string text;
  Body b;
  if (!ReadWhole(file, &text) || !Parse(text, &b)) {   // the next poll gets it
    std::lock_guard<std::mutex> lock(g_mu);
    ++g_bad;
    return;
  }
  std::lock_guard<std::mutex> lock(g_mu);
  g_body = b;
  g_have = true;
  g_wrote_time = fa.ftLastWriteTime;
  g_not_yet = NotYet(b);
  ++g_reads;
  std::snprintf(g_text, sizeof(g_text), "body.json read: hands L %.2f R %.2f, forearms L %.2f R %.2f, upper arms L %.2f R %.2f; %d length(s) not done yet",
                Across(b.t[0][kHand], kHand), Across(b.t[1][kHand], kHand), Across(b.t[0][kFore], kFore), Across(b.t[1][kFore], kFore),
                Across(b.t[0][kUpper], kUpper), Across(b.t[1][kUpper], kUpper), g_not_yet);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[BODY] {}", g_text);
}

void Apply(uint8_t* base, uint32_t nodes, uint32_t locals, Redo* redo) {
  RegisterVars();
  redo->n = 0;
  std::lock_guard<std::mutex> lock(g_mu);
  int active = 0;
  for (int c = 0; c < kChains; ++c) {
    const ChainBones& cb = kChain[c];
    int side = kSideOfChain[c];
    if (!cb.has_hand && g_swap_legs == 1) side = 1 - side;
    const bool on = g_on == 1 && g_have;
    const float ar = on ? Across(g_body.t[side][cb.root_part], cb.root_part) : 1.0f;
    const float am = on ? Across(g_body.t[side][cb.mid_part], cb.mid_part) : 1.0f;
    const float es = on && cb.has_hand ? Across(g_body.t[side][kHand], kHand) : 1.0f;
    if (cb.has_hand) g_want[side] = es;
    const bool want = ar != 1.0f || am != 1.0f || es != 1.0f;
    Wrote* w = g_wrote[c];
    const bool ours_there = w[0].valid || w[1].valid || w[2].valid || w[3].valid;
    if (!want && !ours_there) continue;   // the game's own limb, and nothing of ours left in it
    const int bones[kBonesAChain] = {cb.root, cb.mid, cb.end, cb.keep};
    uint32_t at[kBonesAChain];
    float game[kBonesAChain][3][3];
    for (int k = 0; k < kBonesAChain; ++k) {
      if (bones[k] == kKeepNone) continue;
      at[k] = locals + kBoneBytes * static_cast<uint32_t>(bones[k]);
      GameLocal(base, at[k], &w[k], game[k]);
    }
    if (want) {
      Chain ch;
      std::memcpy(ch.root, game[0], sizeof(ch.root));
      std::memcpy(ch.mid, game[1], sizeof(ch.mid));
      std::memcpy(ch.end, game[2], sizeof(ch.end));
      float pr[3], pm[3], pe[3];
      Pivot(base, nodes, cb.root, pr);
      Pivot(base, nodes, cb.mid, pm);
      Pivot(base, nodes, cb.end, pe);
      ScaleChain(pr, pm, pe, ar, am, es, &ch);
      Put(base, at[0], &w[0], ch.root, true);
      Put(base, at[1], &w[1], ch.mid, true);
      Put(base, at[2], &w[2], ch.end, true);
      if (cb.keep != kKeepNone) {
        KeepSize(es, game[3]);
        Put(base, at[3], &w[3], game[3], true);
      }
      ++active;
    } else {
      for (int k = 0; k < kBonesAChain; ++k)   // the file asks for nothing any more: the game's own locals back
        if (bones[k] != kKeepNone) Put(base, at[k], &w[k], game[k], false);
    }
    redo->root[redo->n] = cb.root;
    redo->parent[redo->n++] = cb.parent;
  }
  g_active = active;
  if (active > 0) ++g_frames;
}

void ReadBack(uint8_t* base, uint32_t worlds) {
  std::lock_guard<std::mutex> lock(g_mu);
  for (int c = 0; c < 2; ++c) {   // the two arms
    float rows[3][3];
    ReadRows(base, worlds + kBoneBytes * static_cast<uint32_t>(kChain[c].end), rows);
    float sum = 0.0f;
    for (int k = 0; k < 3; ++k) sum += std::sqrt(rows[k][0] * rows[k][0] + rows[k][1] * rows[k][1] + rows[k][2] * rows[k][2]);
    g_seen[kSideOfChain[c]] = sum / 3.0f;
  }
}

}  // namespace dklimbs
