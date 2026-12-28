// The Darkness VR: Enhanced VR Presence's Body tab on the port (2026-12-28, DRK-039). BUILD 1: a limb's WIDTH and a
// hand's SIZE. BUILD 2 (the same day): the arm's LENGTHS and the SHOULDER. The app writes body.json into the link's
// folder (Village's file, percent per part); the rules are vr_body_logic.cpp; this file reads the file and writes
// Jackie's bones.
//
// Tefa, 2026-12-28: "please work on bringing full functionality of EVP to the darkness".
//
// WHICH STEP RUNS LAST. The game places the hands in sub_821BF988 (its own two-bone solve, fed our controller
// targets), or, when that placed none, in sub_821B8300 right after it. The Hand Poser link's BodyStep runs behind
// whichever was the last and is the last writer of the arm's joints in the frame; Apply is called there, after the
// link's own writes and the fingers' bend, and the caller re-composes each changed limb from its first bone.
//
// A WIDTH AND A HAND'S SIZE move no joint of the arm (vr_body_logic.h), so the solve's answer still holds afterwards.
//
// A LENGTH moves joints, so the solve has to know it BEFORE and the bones are stretched AFTER [inferred-static
// 2026-12-28, engine-research/2026-12-28-reader-body-lengths-where-from.md, where each line below was read]:
//   - the solve (sub_821EE4E0) stores no lengths: it measures the arm as it stands, each joint = the bone's bind pivot
//     through its PARENT's composed matrix. It never looks at a local's own movement (row 3) while measuring;
//   - so BeforeSolve moves the COMPOSED matrices the three joints are measured through: the collar's (the shoulder, put
//     back by AfterSolve), the upper arm's and the forearm's (the solve makes those two again itself), and puts the
//     elbow's shift in the forearm's local, which the solve composes from while it aims;
//   - Apply then takes that shift out again, stretches both bones along their own lines, which moves the elbow and the
//     wrist to the very places the solve worked with, and moves the shoulder for good (the upper arm's local row 3).
// A BIGGER HAND holds the grip point further from the wrist (2.65 units at size 1): BeforeSolve draws the target back
// by that much, so the grip stays on the controller, not the wrist.
// The factors are taken ONCE per arm and frame, at the solve, and Apply uses the same ones: a file read again between
// the two halves would send the hand off for a frame.
//
// IT PROVES ITS OWN EFFECT: after the re-compose the arms are read back from the composed matrices.
//   limbs.left_hand / right_hand     the hand bones' size (1.00 = the game's own), beside limbs.want_*
//   limbs.grip_off_left / _right     units between the hand's grip point as drawn and where the game wanted it; under
//                                    0.05 whatever body.json says; -1 = this arm was not solved in this frame
//   limbs.shoulder_len_*, limbs.upper_len_*, limbs.fore_len_*   the drawn lengths, beside limbs.want_shoulder_* ...
//   limbs.reach_*                    how far the hand is asked to reach, 1 = the arm's whole length: judge under 1 only
//   limbs.solve = 0                  THE CONTROL: the bones are stretched but the solve is not told. grip_off must then go
//                                    to whole units at +25 %; if it does not, the reading above is wrong.
//
// A FRAME DRAWN TWICE: when the game did not write a bone's local again since our last write, the local still holds
// our scale; it is recognised bit for bit and the scale goes on the matrix it was made from, never twice
// (vr_fingers.cpp's rule). BeforeSolve takes it off first for the same reason: the solve is right for pure turns only.
//
// THE BONES [engine-research/ENGINE-DOSSIER.md, the skeleton table; sides as vr_fingers.cpp has them, verified-live
// 2026-11-15 for the hands]: right arm 13 upper, 14 forearm, 16 hand (+22, the weapon's bone), under collar 12; left arm
// 18, 19, 21 (+23), under collar 17. Legs 2-3-4 and 5-6-7 under the pelvis 1; which leg is the left one is a
// hypothesis (5-6-7), limbs.swap_legs turns it round. The solve's chain byte 0 = the left arm, 1 = the right.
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
#include "vr_hand_poser_link.h"

namespace {

// ---- the guest layout (as in vr_hand_poser_link.cpp) ----------------------------------------------------------------
constexpr uint32_t kSiLocal = 32u, kSiWorld = 36u, kBoneBytes = 64u, kRowBytes = 16u, kPlaceRow = 48u;
constexpr uint32_t kSkelNodes = 12u;                       // *(skel+12): +0 the node count ...
constexpr uint32_t kNodesHeader = 16u, kNodeBytes = 48u;   // ... +16 the 48-byte records, +0 of each the bind pivot (x y z w)
constexpr uint32_t kSharedBones = 68u, kMaxBones = 1024u;  // fewer or more: not a body's skeleton
constexpr uint32_t kCharacterPull = 10396u;                // character + this: when not 0 the solve draws the joints together

// ---- the settings ---------------------------------------------------------------------------------------------------
constexpr size_t kFileMax = 1u << 16;
constexpr int kLogMax = 40;
constexpr int kKeepNone = -1;
constexpr float kNotMeasured = -1.0f;      // limbs.grip_off_* / limbs.reach_* of an arm that was not solved
constexpr float kOddMove = 1e-4f;          // units: an arm bone's own movement above this is not the 0 the reading says

// one limb: root, middle, end, the end's child that keeps its own size, the root's parent
struct ChainBones { int root, mid, end, keep, parent; bool has_hand; };
constexpr ChainBones kChain[dklimbs::kChains] = {
    {13, 14, 16, 22, 12, true},          // the right arm
    {18, 19, 21, 23, 17, true},          // the left arm
    {2, 3, 4, kKeepNone, 1, false},      // a leg (the right one, by the hypothesis)
    {5, 6, 7, kKeepNone, 1, false},      // the other leg
};
constexpr int kSideOfChain[dklimbs::kChains] = {1, 0, 1, 0};       // the file's side: 0 = L_, 1 = R_
constexpr int kArms = 2;                                          // the first two of kChain
constexpr int kArmOfSolver[kArms] = {1, 0};                        // the solve's chain byte -> kChain
constexpr int kBonesAChain = 4;                                   // root, middle, end, keep
enum Len : int { kLenShoulder, kLenUpper, kLenFore, kLens };

std::mutex g_mu;
dklimbs::Body g_body;                 // as last read
bool g_have = false;
FILETIME g_wrote_time = {};
int32_t g_on = 1, g_swap_legs = 0, g_solve = 1;
uint32_t g_reads = 0, g_bad = 0, g_frames = 0, g_twice = 0, g_told = 0, g_odd = 0;
int32_t g_not_yet = 0, g_active = 0;
float g_pull = 0.0f;
float g_want[2] = {1.0f, 1.0f};      // the hand's size asked: left, right
float g_seen[2] = {1.0f, 1.0f};      // ... as drawn (read back)
float g_len[2][kLens] = {}, g_len_want[2][kLens] = {};   // units, [the file's side]
float g_grip_off[2] = {kNotMeasured, kNotMeasured}, g_reach[2] = {kNotMeasured, kNotMeasured};
char g_text[200] = "no body.json yet";
std::atomic<int> g_log{0};

struct Local { float turn[3][3], move[3]; };   // a bone's local: its rows, and row 3 (MINUS its own movement)
struct Wrote {                       // per bone: what we wrote last, and what it was made from
  bool valid = false;
  Local base, wrote;
};
Wrote g_wrote[dklimbs::kChains][kBonesAChain];

struct Solved {                      // per arm, from the solve to the Body step of the same frame
  bool live = false;
  uint32_t si = 0u;
  dklimbs::Factors f;
  float grip[3] = {};                // where the game wanted the grip point
  float reach = 0.0f;                // units from the shoulder's joint to the wrist it asks for
};
Solved g_solved[kArms];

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
void Read3(uint8_t* base, uint32_t a, float v[3]) {
  for (uint32_t i = 0; i < 3u; ++i) v[i] = GuestFloat(base, a + 4u * i);
}
void Write3(uint8_t* base, uint32_t a, const float v[3]) {   // the fourth float is left alone
  for (uint32_t i = 0; i < 3u; ++i) StoreGuestFloat(base, a + 4u * i, v[i]);
}
void ReadRows(uint8_t* base, uint32_t a, float m[3][3]) {
  for (uint32_t k = 0; k < 3u; ++k) Read3(base, a + kRowBytes * k, m[k]);
}
void ReadLocal(uint8_t* base, uint32_t a, Local* l) {
  ReadRows(base, a, l->turn);
  Read3(base, a + kPlaceRow, l->move);
}
void WriteLocal(uint8_t* base, uint32_t a, const Local& l) {
  for (uint32_t k = 0; k < 3u; ++k) Write3(base, a + kRowBytes * k, l.turn[k]);
  Write3(base, a + kPlaceRow, l.move);
}
uint32_t BoneAt(uint32_t array, int bone) { return array + kBoneBytes * static_cast<uint32_t>(bone); }
void Pivot(uint8_t* base, uint32_t nodes, int bone, float p[3]) {
  Read3(base, nodes + kNodesHeader + kNodeBytes * static_cast<uint32_t>(bone), p);
}
// a bone's joint as drawn: its bind pivot through a composed matrix (its own, or its parent's: the same point)
void Joint(uint8_t* base, const float pivot[3], uint32_t world, float out[3]) {
  float m[3][3], at[3];
  ReadRows(base, world, m);
  Read3(base, world + kPlaceRow, at);
  dklimbs::Through(pivot, m, out);
  for (int i = 0; i < 3; ++i) out[i] += at[i];
}
float Apart(const float a[3], const float b[3]) {
  float s = 0.0f;
  for (int i = 0; i < 3; ++i) s += (a[i] - b[i]) * (a[i] - b[i]);
  return std::sqrt(s);
}
// a composed matrix moved by a shift given in the bone's own bind axes
void Shift(uint8_t* base, uint32_t world, const float by[3]) {
  float m[3][3], at[3], d[3];
  ReadRows(base, world, m);
  Read3(base, world + kPlaceRow, at);
  dklimbs::Through(by, m, d);
  for (int i = 0; i < 3; ++i) at[i] += d[i];
  Write3(base, world + kPlaceRow, at);
}

struct Pivots { float parent[3], root[3], mid[3], end[3], keep[3]; };
void ReadPivots(uint8_t* base, uint32_t nodes, const ChainBones& cb, Pivots* p) {
  Pivot(base, nodes, cb.parent, p->parent);
  Pivot(base, nodes, cb.root, p->root);
  Pivot(base, nodes, cb.mid, p->mid);
  Pivot(base, nodes, cb.end, p->end);
  Pivot(base, nodes, cb.keep == kKeepNone ? cb.end : cb.keep, p->keep);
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

// ---- all of these with g_mu held ------------------------------------------------------------------------------------
// what the file asks of a limb now
dklimbs::Factors FactorsOf(int c) {
  if (g_on != 1 || !g_have) return dklimbs::Factors{};
  int side = kSideOfChain[c];
  if (!kChain[c].has_hand && g_swap_legs == 1) side = 1 - side;
  return kChain[c].has_hand ? dklimbs::ArmOf(g_body.t[side]) : dklimbs::LegOf(g_body.t[side]);
}
void BonesOf(int c, int bones[kBonesAChain]) {
  bones[0] = kChain[c].root; bones[1] = kChain[c].mid; bones[2] = kChain[c].end; bones[3] = kChain[c].keep;
}
// the game's own local of a bone now: what is there, or what our last write was made from when it was not rewritten
void GameLocal(uint8_t* base, uint32_t a, Wrote* w, Local* out) {
  ReadLocal(base, a, out);
  if (w->valid && std::memcmp(out, &w->wrote, sizeof(w->wrote)) == 0) {
    *out = w->base;
    ++g_twice;
  }
  w->base = *out;
}
void Put(uint8_t* base, uint32_t a, Wrote* w, const Local& l) {
  WriteLocal(base, a, l);
  ReadLocal(base, a, &w->wrote);   // what the guest now holds, so the comparison next frame is bit for bit
  w->valid = std::memcmp(&w->wrote, &w->base, sizeof(w->base)) != 0;   // the same as the game's own = nothing of ours there
}
// our scale taken off an arm the game did not evaluate again. True = the arm has to be composed again.
bool TakeOff(uint8_t* base, uint32_t locals, int c) {
  int bones[kBonesAChain];
  BonesOf(c, bones);
  bool any = false;
  for (int k = 0; k < kBonesAChain; ++k) {
    Wrote* w = &g_wrote[c][k];
    if (bones[k] == kKeepNone || !w->valid) continue;
    Local now;
    ReadLocal(base, BoneAt(locals, bones[k]), &now);
    if (std::memcmp(&now, &w->wrote, sizeof(now)) != 0) continue;
    WriteLocal(base, BoneAt(locals, bones[k]), w->base);
    w->valid = false;
    ++g_twice;
    any = true;
  }
  return any;
}

}  // namespace

namespace dklimbs {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_BODY")) g_on = std::atoi(e);
  bridge_var("limbs.on", BRIDGE_I32, &g_on, 1, "1 = the Body tab's body.json counts (0 = the game's own body)");
  bridge_var("limbs.solve", BRIDGE_I32, &g_solve, 1, "1 = the arm solve is told the lengths; 0 = the control that must fail (stretched, not told)");
  bridge_var("limbs.swap_legs", BRIDGE_I32, &g_swap_legs, 1, "1 = the file's left leg is bones 2-3-4 (first guess: 5-6-7)");
  bridge_var("limbs.active", BRIDGE_I32, &g_active, 0, "limbs changed from the game's own this frame (0..4)");
  bridge_var("limbs.not_yet", BRIDGE_I32, &g_not_yet, 0, "numbers of the file the port does not do (a leg's length or size)");
  bridge_var("limbs.want_left_hand", BRIDGE_F32, &g_want[0], 0, "the left hand's size asked (1 = the game's own)");
  bridge_var("limbs.want_right_hand", BRIDGE_F32, &g_want[1], 0, "... the right hand's");
  bridge_var("limbs.left_hand", BRIDGE_F32, &g_seen[0], 0, "the left hand's size AS DRAWN (read back from its composed bone)");
  bridge_var("limbs.right_hand", BRIDGE_F32, &g_seen[1], 0, "... the right hand's");
  bridge_var("limbs.grip_off_left", BRIDGE_F32, &g_grip_off[0], 0, "units: the left hand's grip point as drawn, off the place the game wanted (-1 = arm not solved)");
  bridge_var("limbs.grip_off_right", BRIDGE_F32, &g_grip_off[1], 0, "... the right hand's");
  bridge_var("limbs.reach_left", BRIDGE_F32, &g_reach[0], 0, "how far the left hand is asked to reach, 1 = the arm's whole length (over 1 it cannot; -1 = not solved)");
  bridge_var("limbs.reach_right", BRIDGE_F32, &g_reach[1], 0, "... the right hand");
  static const char* const kLenName[2][kLens][2] = {   // [side][length] {as drawn, asked}
      {{"limbs.shoulder_len_left", "limbs.want_shoulder_left"}, {"limbs.upper_len_left", "limbs.want_upper_left"}, {"limbs.fore_len_left", "limbs.want_fore_left"}},
      {{"limbs.shoulder_len_right", "limbs.want_shoulder_right"}, {"limbs.upper_len_right", "limbs.want_upper_right"}, {"limbs.fore_len_right", "limbs.want_fore_right"}}};
  static const char* const kLenHelp[kLens][2] = {
      {"units from the collar's joint to the arm's AS DRAWN", "... as body.json asks (the game's own: 5.30)"},
      {"the upper arm's length AS DRAWN, units", "... as body.json asks (the game's own: 8.80)"},
      {"the forearm's length AS DRAWN, units", "... as body.json asks (the game's own: 8.40)"}};
  for (int s = 0; s < 2; ++s)
    for (int l = 0; l < kLens; ++l) {
      bridge_var(kLenName[s][l][0], BRIDGE_F32, &g_len[s][l], 0, kLenHelp[l][0]);
      bridge_var(kLenName[s][l][1], BRIDGE_F32, &g_len_want[s][l], 0, kLenHelp[l][1]);
    }
  bridge_var("limbs.told", BRIDGE_U32, &g_told, 0, "arm solves that were shown a longer or shorter arm");
  bridge_var("limbs.odd_moves", BRIDGE_U32, &g_odd, 0, "arm bones the game itself had moved (the reading says never: more than 0 = look)");
  bridge_var("limbs.pull", BRIDGE_F32, &g_pull, 0, "character+10396 at the last solve: not 0 = the game draws the arm's joints together and grip_off grows");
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
  const Factors l = ArmOf(b.t[0]), r = ArmOf(b.t[1]);
  std::snprintf(g_text, sizeof(g_text),
                "body.json read, L / R: hand %.2f/%.2f, forearm %.2f/%.2f long %.2f/%.2f wide, upper arm %.2f/%.2f long "
                "%.2f/%.2f wide, shoulder %.2f/%.2f; %d not done",
                l.end_size, r.end_size, l.along_mid, r.along_mid, l.across_mid, r.across_mid, l.along_root, r.along_root,
                l.across_root, r.across_root, l.before, r.before, g_not_yet);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[BODY] {}", g_text);
}

void BeforeSolve(PPCContext& ctx, uint8_t* base, uint32_t skel, uint32_t si, uint32_t target, uint32_t solver_chain,
                 uint32_t character, Lent* lent) {
  RegisterVars();
  if (solver_chain >= static_cast<uint32_t>(kArms) || skel == 0u || si == 0u || target == 0u) return;
  const uint32_t nodes = REX_LOAD_U32(skel + kSkelNodes);
  if (nodes == 0u || REX_LOAD_U32(nodes) < kSharedBones || REX_LOAD_U32(nodes) > kMaxBones) return;
  const uint32_t locals = REX_LOAD_U32(si + kSiLocal), worlds = REX_LOAD_U32(si + kSiWorld);
  if (locals == 0u || worlds == 0u) return;
  const int c = kArmOfSolver[solver_chain];
  const ChainBones& cb = kChain[c];
  const uint32_t collar = BoneAt(worlds, cb.parent);

  std::lock_guard<std::mutex> lock(g_mu);
  const Factors f = FactorsOf(c);
  Pivots p;
  ReadPivots(base, nodes, cb, &p);
  Moves mv;
  MovesOf(p.parent, p.root, p.mid, p.end, p.keep, f, &mv);
  if (character != 0u) g_pull = GuestFloat(base, character + kCharacterPull);

  Solved& sv = g_solved[c];
  const bool again = sv.live && sv.si == si;   // the same arm solved twice in one hand step (sub_821B8300 does)
  sv.live = true;
  sv.si = si;
  sv.f = f;
  Read3(base, target + kPlaceRow, sv.grip);
  float rows[3][3], shoulder[3], wrist[3], out[3];
  ReadRows(base, target, rows);
  Joint(base, p.root, collar, shoulder);
  {
    float m[3][3], d[3], hand[3];
    ReadRows(base, collar, m);
    Through(mv.root, m, d);
    for (int i = 0; i < 3; ++i) { shoulder[i] += d[i]; hand[i] = f.end_size * (p.keep[i] - p.end[i]); }
    Through(hand, rows, d);
    for (int i = 0; i < 3; ++i) wrist[i] = sv.grip[i] - d[i];
  }
  sv.reach = Apart(wrist, shoulder);

  const bool left_over = TakeOff(base, locals, c);
  const bool tell = g_solve == 1 && f.Lengths();
  if (f.end_size != 1.0f) {   // the grip point of a bigger hand is further from the wrist: the target drawn back by that
    lent->target_at = target + kPlaceRow;
    for (uint32_t i = 0; i < 3u; ++i) lent->target[i] = REX_LOAD_U32(lent->target_at + 4u * i);
    Through(mv.keep, rows, out);
    for (int i = 0; i < 3; ++i) out[i] = sv.grip[i] - out[i];
    Write3(base, lent->target_at, out);
  }
  if (!tell && !left_over) return;   // the arm stands as the game evaluated it, and as long as it is

  const uint32_t root_move = BoneAt(locals, cb.root) + kPlaceRow, mid_move = BoneAt(locals, cb.mid) + kPlaceRow;
  if (tell) {
    if (!again)
      for (uint32_t a : {root_move, mid_move}) {
        Read3(base, a, out);
        if (std::fabs(out[0]) > kOddMove || std::fabs(out[1]) > kOddMove || std::fabs(out[2]) > kOddMove) ++g_odd;
      }
    if (f.before != 1.0f) {   // the shoulder: the collar moved for the solve's length, AfterSolve puts it back
      lent->collar_at = collar + kPlaceRow;
      for (uint32_t i = 0; i < 3u; ++i) lent->collar[i] = REX_LOAD_U32(lent->collar_at + 4u * i);
      Shift(base, collar, mv.root);
    }
    const float none[3] = {0.0f, 0.0f, 0.0f}, elbow[3] = {-mv.mid[0], -mv.mid[1], -mv.mid[2]};
    Write3(base, root_move, none);
    Write3(base, mid_move, elbow);   // the forearm hangs from the moved elbow while the solve aims the two bones
  }
  dkposer::Recompose(ctx, base, skel, cb.root, collar, si);
  if (tell) {   // for the solve's measuring only: it makes both of these matrices again itself
    Shift(base, BoneAt(worlds, cb.root), mv.mid);
    Shift(base, BoneAt(worlds, cb.mid), mv.end);
    ++g_told;
  }
}

void AfterSolve(uint8_t* base, const Lent& lent) {
  for (uint32_t i = 0; i < 3u; ++i) {
    if (lent.collar_at != 0u) REX_STORE_U32(lent.collar_at + 4u * i, lent.collar[i]);
    if (lent.target_at != 0u) REX_STORE_U32(lent.target_at + 4u * i, lent.target[i]);
  }
}

void Apply(uint8_t* base, uint32_t si, uint32_t nodes, uint32_t locals, Redo* redo) {
  RegisterVars();
  redo->n = 0;
  std::lock_guard<std::mutex> lock(g_mu);
  int active = 0;
  for (int c = 0; c < kChains; ++c) {
    const ChainBones& cb = kChain[c];
    const bool solved = c < kArms && g_solved[c].live && g_solved[c].si == si;
    const Factors f = solved ? g_solved[c].f : FactorsOf(c);   // the very numbers the solve was told
    if (cb.has_hand) g_want[kSideOfChain[c]] = f.end_size;
    const bool want = f.Any();
    Wrote* w = g_wrote[c];
    const bool ours_there = w[0].valid || w[1].valid || w[2].valid || w[3].valid;
    if (!want && !ours_there) continue;   // the game's own limb, and nothing of ours left in it
    int bones[kBonesAChain];
    BonesOf(c, bones);
    uint32_t at[kBonesAChain] = {};
    Local game[kBonesAChain];
    for (int k = 0; k < kBonesAChain; ++k) {
      if (bones[k] == kKeepNone) continue;
      at[k] = BoneAt(locals, bones[k]);
      GameLocal(base, at[k], &w[k], &game[k]);
      if (cb.has_hand && k < 2) {   // an arm bone has no movement of its own; what stands there is BeforeSolve's
        for (float& v : game[k].move) v = 0.0f;
        w[k].base = game[k];
      }
    }
    if (want) {
      Pivots p;
      ReadPivots(base, nodes, cb, &p);
      Moves mv;
      MovesOf(p.parent, p.root, p.mid, p.end, p.keep, f, &mv);
      Chain ch;
      std::memcpy(ch.root, game[0].turn, sizeof(ch.root));
      std::memcpy(ch.mid, game[1].turn, sizeof(ch.mid));
      std::memcpy(ch.end, game[2].turn, sizeof(ch.end));
      ScaleChain(p.root, p.mid, p.end, f, &ch);
      std::memcpy(game[0].turn, ch.root, sizeof(ch.root));
      std::memcpy(game[1].turn, ch.mid, sizeof(ch.mid));
      std::memcpy(game[2].turn, ch.end, sizeof(ch.end));
      for (int i = 0; i < 3; ++i) game[0].move[i] -= mv.root[i];   // the shoulder, for good (row 3 is MINUS the movement)
      if (cb.keep != kKeepNone) KeepSize(f.end_size, game[3].turn, game[3].move);
      ++active;
    }
    for (int k = 0; k < kBonesAChain; ++k)   // (asked for nothing any more: the game's own locals back)
      if (bones[k] != kKeepNone) Put(base, at[k], &w[k], game[k]);
    redo->root[redo->n] = cb.root;
    redo->parent[redo->n++] = cb.parent;
  }
  g_active = active;
  if (active > 0) ++g_frames;
}

void ReadBack(uint8_t* base, uint32_t si, uint32_t nodes, uint32_t worlds) {
  std::lock_guard<std::mutex> lock(g_mu);
  for (int c = 0; c < kArms; ++c) {
    const ChainBones& cb = kChain[c];
    const int side = kSideOfChain[c];
    const uint32_t hand = BoneAt(worlds, cb.end);
    float rows[3][3];
    ReadRows(base, hand, rows);
    float sum = 0.0f;
    for (int k = 0; k < 3; ++k) sum += std::sqrt(rows[k][0] * rows[k][0] + rows[k][1] * rows[k][1] + rows[k][2] * rows[k][2]);
    g_seen[side] = sum / 3.0f;

    Solved& sv = g_solved[c];
    const bool solved = sv.live && sv.si == si;
    const Factors f = solved ? sv.f : FactorsOf(c);
    Pivots p;
    ReadPivots(base, nodes, cb, &p);
    float collar[3], shoulder[3], elbow[3], wrist[3], grip[3];
    Joint(base, p.parent, BoneAt(worlds, cb.parent), collar);
    Joint(base, p.root, BoneAt(worlds, cb.root), shoulder);
    Joint(base, p.mid, BoneAt(worlds, cb.mid), elbow);
    Joint(base, p.end, hand, wrist);
    Joint(base, p.keep, hand, grip);
    g_len[side][kLenShoulder] = Apart(collar, shoulder);
    g_len[side][kLenUpper] = Apart(shoulder, elbow);
    g_len[side][kLenFore] = Apart(elbow, wrist);
    g_len_want[side][kLenShoulder] = f.before * Apart(p.parent, p.root);
    g_len_want[side][kLenUpper] = f.along_root * Apart(p.root, p.mid);
    g_len_want[side][kLenFore] = f.along_mid * Apart(p.mid, p.end);
    g_grip_off[side] = solved ? Apart(grip, sv.grip) : kNotMeasured;
    g_reach[side] = solved ? sv.reach / (g_len_want[side][kLenUpper] + g_len_want[side][kLenFore]) : kNotMeasured;
    sv.live = false;   // used: the next frame's solve fills it again
  }
  static bool told_pivot = false;
  if (!told_pivot) {   // the reading's own check, once: w has to be 1, the place about (-1.19 12.38 40.19)
    told_pivot = true;
    const uint32_t a = nodes + kNodesHeader + kNodeBytes * static_cast<uint32_t>(kChain[kArmOfSolver[0]].mid);
    REXGPU_INFO("[BODY] the left elbow's bind pivot: {:.2f} {:.2f} {:.2f} w {:.2f} (w has to be 1); character+10396 = {:.3f} (has to be 0)",
                GuestFloat(base, a), GuestFloat(base, a + 4u), GuestFloat(base, a + 8u), GuestFloat(base, a + 12u), g_pull);
  }
}

}  // namespace dklimbs
