// The Body tab's hooks against the game's own arm solve (2026-12-28, DRK-039). Built and run by run.py; see README.txt.
// The game's functions are the build's generated ones; this file makes the guest memory they need (Jackie's arm bones),
// stands in for the rest of the port, plays frames the way sub_821CED18 orders them and measures the result.
#include "darknessrecomp_pch.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

#include <windows.h>

extern "C" {
#include "bridge/bridge.h"
}
#include "vr_begone.h"
#include "vr_body.h"
#include "vr_body_touch.h"
#include "vr_ctl.h"
#include "vr_fingers.h"
#include "vr_gun_aim.h"
#include "vr_hand_pose.h"
#include "vr_heads.h"
#include "vr_one_gun.h"
#include "vr_shot_aim.h"
#include "vr_shot_clock.h"
#include "vr_xr_head.h"

DECLARE_REX_FUNC(sub_821BF988);
DECLARE_REX_FUNC(sub_821EE4E0);
DECLARE_REX_FUNC(sub_821B8300);
DECLARE_REX_FUNC(sub_82420678);

// ---- the guest memory -----------------------------------------------------------------------------------------------
namespace {

constexpr uint32_t kSkel = 0x40000100u, kNodes = 0x40001000u, kKids = 0x40008000u, kSi = 0x40000200u, kLocals = 0x40010000u,
                   kWorlds = 0x40020000u, kClient = 0x40030000u, kIk = kClient + 4384u, kChar = 0x40040000u, kWorldObj = 0x40050000u,
                   kStack = 0x70010000u, kHeapBase = 0x40000000u, kHeapSize = 0x100000u, kStackBase = 0x70000000u, kStackSize = 0x20000u,
                   kImageBase = 0x82000000u, kPlayerVt = 0x82061FE0u;
constexpr int kBonesHere = 68;
constexpr float kUnits = 39.37f;
uint8_t* g_base = nullptr;

struct Bind { int bone, parent; float p[3]; };
constexpr Bind kBind[] = {   // the player's model, the arms and what they hang from, units [measured 2026-12-28]
    {1, 0, {-0.4082f, 0.0000f, 30.8072f}},   {12, 1, {0.0480f, -0.5943f, 46.2304f}},  {13, 12, {-0.9499f, -5.7907f, 46.0197f}},
    {14, 13, {-1.1885f, -12.3800f, 40.1918f}}, {16, 14, {-0.9186f, -18.6708f, 34.6319f}}, {22, 16, {-0.7869f, -20.1868f, 32.4577f}},
    {17, 1, {0.0480f, 0.5943f, 46.2304f}},   {18, 17, {-0.9499f, 5.7907f, 46.0197f}}, {19, 18, {-1.1885f, 12.3800f, 40.1918f}},
    {21, 19, {-0.9186f, 18.6708f, 34.6319f}}, {23, 21, {-0.7869f, 20.1868f, 32.4577f}},
    {2, 1, {0.1514f, -3.2003f, 29.0340f}},   {3, 2, {-0.0253f, -3.3950f, 16.1854f}},  {4, 3, {-1.0743f, -3.5272f, 3.6922f}},
    {5, 1, {0.1514f, 3.2003f, 29.0340f}},    {6, 5, {-0.0253f, 3.3950f, 16.1854f}},   {7, 6, {-1.0743f, 3.5272f, 3.6922f}}};
struct ArmBones { int c, u, f, h, g; uint8_t chain; };
constexpr ArmBones kArm[2] = {{17, 18, 19, 21, 23, 0}, {12, 13, 14, 16, 22, 1}};   // [0] left, [1] right
struct Ask { float len[3], size; };                                                // one arm: factors on shoulder, upper arm, forearm; the hand's size
constexpr float kLenOwn[3] = {5.2957f, 8.7999f, 8.4000f};                          // collar to shoulder, upper arm, forearm

float F(uint32_t a) { uint8_t* base = g_base; const uint32_t b = REX_LOAD_U32(a); float v; std::memcpy(&v, &b, 4); return v; }
void F(uint32_t a, float v) { uint8_t* base = g_base; uint32_t b; std::memcpy(&b, &v, 4); REX_STORE_U32(a, b); }
void U32(uint32_t a, uint32_t v) { uint8_t* base = g_base; REX_STORE_U32(a, v); }
void U16(uint32_t a, uint16_t v) { uint8_t* base = g_base; REX_STORE_U16(a, v); }
void U8(uint32_t a, uint8_t v) { uint8_t* base = g_base; REX_STORE_U8(a, v); }
uint32_t U32(uint32_t a) { uint8_t* base = g_base; return REX_LOAD_U32(a); }

struct V { float v[3]; };
struct M { float r[3][3], t[3]; };
V Sub(const V& a, const V& b) { return {{a.v[0] - b.v[0], a.v[1] - b.v[1], a.v[2] - b.v[2]}}; }
float Len(const V& a) { return std::sqrt(a.v[0] * a.v[0] + a.v[1] * a.v[1] + a.v[2] * a.v[2]); }
V Through(const V& p, const M& m, bool place) {
  V o;
  for (int j = 0; j < 3; ++j) o.v[j] = p.v[0] * m.r[0][j] + p.v[1] * m.r[1][j] + p.v[2] * m.r[2][j] + (place ? m.t[j] : 0.0f);
  return o;
}
M ReadM(uint32_t a) {
  M m;
  for (uint32_t k = 0; k < 3; ++k) for (uint32_t i = 0; i < 3; ++i) m.r[k][i] = F(a + 16u * k + 4u * i);
  for (uint32_t i = 0; i < 3; ++i) m.t[i] = F(a + 48u + 4u * i);
  return m;
}
void WriteM(uint32_t a, const M& m) {
  for (uint32_t k = 0; k < 3; ++k) { for (uint32_t i = 0; i < 3; ++i) F(a + 16u * k + 4u * i, m.r[k][i]); F(a + 16u * k + 12u, 0.0f); }
  for (uint32_t i = 0; i < 3; ++i) F(a + 48u + 4u * i, m.t[i]);
  F(a + 60u, 1.0f);
}
V Pivot(int b) { for (const Bind& k : kBind) if (k.bone == b) return {{k.p[0], k.p[1], k.p[2]}}; return {{0, 0, 0}}; }
M World(int b) { return ReadM(kWorlds + 64u * b); }
V Drawn(int b) { return Through(Pivot(b), World(b), true); }

std::mt19937 g_rand(1);
float Rnd(float a, float b) { return std::uniform_real_distribution<float>(a, b)(g_rand); }
M TurnAbout(float x, float y, float z, float a) {
  const float n = std::sqrt(x * x + y * y + z * z), c = std::cos(a), s = std::sin(a), C = 1 - c;
  x /= n; y /= n; z /= n;
  return {{{c + x * x * C, x * y * C + z * s, x * z * C - y * s}, {x * y * C - z * s, c + y * y * C, y * z * C + x * s}, {x * z * C + y * s, y * z * C - x * s, c + z * z * C}}, {0, 0, 0}};
}
M AnyTurn(float most) { return TurnAbout(Rnd(-1, 1), Rnd(-1, 1), Rnd(0.1f, 1), Rnd(-most, most)); }

void MakeSkeleton() {
  U32(kSkel + 12u, kNodes);
  U32(kSkel + 8u, kKids);
  U32(kNodes, kBonesHere);
  uint32_t kid = 0;
  std::map<int, std::vector<int>> kids;
  for (const Bind& k : kBind) kids[k.parent].push_back(k.bone);
  for (int b = 0; b < kBonesHere; ++b) {
    const uint32_t a = kNodes + 16u + 48u * b;
    U16(a + 28u, 0xFFFFu);
    F(a + 12u, 1.0f);
    U16(a + 26u, static_cast<uint16_t>(kid));
    U8(a + 34u, static_cast<uint8_t>(kids[b].size()));
    for (int c : kids[b]) U16(kKids + 4u + 2u * kid++, static_cast<uint16_t>(c));
  }
  U32(kKids, kid);
  for (const Bind& k : kBind) {
    const uint32_t a = kNodes + 16u + 48u * k.bone;
    for (uint32_t i = 0; i < 3; ++i) F(a + 4u * i, k.p[i]);
    U16(a + 28u, static_cast<uint16_t>(k.parent));
  }
  U32(kSi + 32u, kLocals);
  U32(kSi + 36u, kWorlds);
  U32(kClient, kPlayerVt);
}

PPCContext g_ctx{};
void Call(void (*fn)(PPCContext& __restrict, uint8_t*), std::initializer_list<uint32_t> args) {
  g_ctx.r1.u64 = kStack;
  PPCRegister* r[] = {&g_ctx.r3, &g_ctx.r4, &g_ctx.r5, &g_ctx.r6, &g_ctx.r7, &g_ctx.r8, &g_ctx.r9, &g_ctx.r10};
  int i = 0;
  for (uint32_t a : args) r[i++]->u64 = a;
  fn(g_ctx, g_base);
}

// ---- one frame ------------------------------------------------------------------------------------------------------
struct Body { M local[kBonesHere]; M root; };
Body g_pose;
void NewPose() {
  for (M& m : g_pose.local) m = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {0, 0, 0}};
  g_pose.local[1] = TurnAbout(0, 0, 1, Rnd(-3, 3));
  for (int b : {12, 17}) g_pose.local[b] = AnyTurn(0.2f);
  for (int b : {13, 18}) g_pose.local[b] = AnyTurn(0.8f);
  for (int b : {14, 19}) g_pose.local[b] = AnyTurn(1.0f);
  for (int b : {16, 21, 2, 5, 3, 6}) g_pose.local[b] = AnyTurn(0.4f);
  for (int b : {22, 23}) { g_pose.local[b] = AnyTurn(0.2f); for (float& t : g_pose.local[b].t) t = Rnd(-1.5f, 1.5f); }   // the weapon's bone has a movement of its own
  g_pose.root = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, {500 + Rnd(-50, 50), -300, 64}};
}
void Evaluate() {   // what sub_824220E8 leaves: fresh locals, the whole body composed
  for (int b = 0; b < kBonesHere; ++b) WriteM(kLocals + 64u * b, g_pose.local[b]);
  WriteM(kWorlds, g_pose.root);
  Call(__imp__sub_82420678, {kSkel, 1u, kWorlds, kSi});
}

float g_view[16];
dkxr::HandSample g_hands;
bool g_fed[2] = {true, true};
V g_want[2];
M g_want_turn[2];
M Quat(const float q[4]) {   // the way vr_hand_ik.cpp's axes come out for a head that looks along the camera (tested below)
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  return {{{1 - 2 * (y * y + z * z), 2 * (x * y + z * w), 2 * (x * z - y * w)}, {2 * (x * y - z * w), 1 - 2 * (x * x + z * z), 2 * (y * z + x * w)}, {2 * (x * z + y * w), 2 * (y * z - x * w), 1 - 2 * (x * x + y * y)}}, {0, 0, 0}};
}
constexpr float kLook[12] = {1, 0, 0, 0, 0, 0, -1, 0, 0, 1, 0, 0};   // the camera's right, down and forward, looking level
float g_quat[2][4];
// the camera where the player's pick wants it (over the place rows of the upper arms' matrices, vr_hand_ik.cpp), and the
// controllers as seen from it, so that they are at g_want
void PlaceHead() {
  const float* rows = kLook;
  V mid{{0, 0, 35.0f}};
  for (const ArmBones& a : kArm) { const M s = World(a.u); for (int i = 0; i < 3; ++i) mid.v[i] += 0.5f * s.t[i]; }
  std::memcpy(g_view, kLook, sizeof(kLook));
  for (int i = 0; i < 3; ++i) g_view[12 + i] = mid.v[i];
  for (int h = 0; h < 2; ++h) {
    float v[3];
    for (int i = 0; i < 3; ++i) v[i] = (g_want[h].v[i] - mid.v[i]) / kUnits;
    g_hands.grip[h][0] = v[0] * rows[0] + v[1] * rows[1] + v[2] * rows[2];
    g_hands.grip[h][1] = -(v[0] * rows[4] + v[1] * rows[5] + v[2] * rows[6]);
    g_hands.grip[h][2] = -(v[0] * rows[8] + v[1] * rows[9] + v[2] * rows[10]);
    std::memcpy(g_hands.grip[h] + 3, g_quat[h], sizeof(g_quat[h]));
  }
  g_hands.serial = 1;
}
// both controllers somewhere the arm reaches with these lengths
void NewTargets(const Ask ask[2], float share_lo, float share_hi) {
  const float* rows = kLook;
  for (int h = 0; h < 2; ++h) {
    const ArmBones& a = kArm[h];
    float* q = g_quat[h];
    for (int i = 0; i < 4; ++i) q[i] = i < 3 ? Rnd(-1, 1) : Rnd(0.2f, 1);
    const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
    for (int i = 0; i < 4; ++i) q[i] /= n;
    const M c = Quat(q);   // the controller's axes (rows) in the head's axes
    M axes{};
    for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) axes.r[j][i] = c.r[j][0] * rows[0 + i] - c.r[j][1] * rows[4 + i] - c.r[j][2] * rows[8 + i];
    g_want_turn[h] = axes;
    // the shoulder with the asked width, then a wrist inside the arm's reach, then the grip point of this hand
    const M wc = World(a.c);
    V s = Drawn(a.u);
    const V out = Through(Sub(Pivot(a.u), Pivot(a.c)), wc, false);
    for (int i = 0; i < 3; ++i) s.v[i] += (ask[h].len[0] - 1.0f) * out.v[i];
    const float l1 = ask[h].len[1] * kLenOwn[1], l2 = ask[h].len[2] * kLenOwn[2], away = std::fmax(std::fabs(l1 - l2) + 1.5f, Rnd(share_lo, share_hi) * (l1 + l2));
    V d{{Rnd(-1, 1), Rnd(-1, 1), Rnd(-1, 0.2f)}};
    const float dl = Len(d);
    V grip = Through(Sub(Pivot(a.g), Pivot(a.h)), axes, false);
    for (int i = 0; i < 3; ++i) g_want[h].v[i] = s.v[i] + away * d.v[i] / dl + ask[h].size * grip.v[i];
  }
}

int g_b8300_calls = 0, g_b8300_solves = 1, g_target_left = 0;
std::vector<uint8_t> g_after_link, g_at_measure;
std::vector<uint8_t> Bones() { return std::vector<uint8_t>(g_base + kLocals, g_base + kWorlds + 64u * kBonesHere); }

// sub_821CED18's hand part
void HandStep() {
  PlaceHead();
  g_hands.flags = (g_fed[0] ? 0x03u : 0u) | (g_fed[1] ? 0x30u : 0u);
  Call(sub_821BF988, {kIk, kSkel, kSi, kWorldObj, kChar});
  if ((g_ctx.r3.u32 & 0xFFu) == 0u && (U32(kIk + 1856u) & 0x20000000u) == 0u) Call(sub_821B8300, {kIk, kSkel, kSi, kWorldObj, kWorldObj});
}
void Frame(const Ask ask[2], float lo = 0.35f, float hi = 0.9f) {
  NewPose();
  Evaluate();
  NewTargets(ask, lo, hi);
  HandStep();
}

// ---- what is measured -----------------------------------------------------------------------------------------------
struct Seen { float grip = 0, turn = 0, len[3] = {}, weapon = 0; };
bool Lengths(const Seen& s, float within) { return s.len[0] < within && s.len[1] < within && s.len[2] < within; }
void Worst(Seen* w, const Ask ask[2], int h) {
  const ArmBones& a = kArm[h];
  const M hand = World(a.h);
  w->grip = std::fmax(w->grip, Len(Sub(Through(Pivot(a.g), hand, true), g_want[h])));
  for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) w->turn = std::fmax(w->turn, std::fabs(hand.r[i][j] - ask[h].size * g_want_turn[h].r[i][j]));
  const float seen[3] = {Len(Sub(Drawn(a.u), Drawn(a.c))), Len(Sub(Drawn(a.f), Drawn(a.u))), Len(Sub(Drawn(a.h), Drawn(a.f)))};
  for (int i = 0; i < 3; ++i) w->len[i] = std::fmax(w->len[i], std::fabs(seen[i] - ask[h].len[i] * kLenOwn[i]));
  // the weapon: its own bone where the target puts it, at its own size, with its own movement
  M t = g_want_turn[h];
  const V at = Through(Pivot(a.g), t, false);
  for (int i = 0; i < 3; ++i) t.t[i] = g_want[h].v[i] - at.v[i];
  V p = Pivot(a.g);
  for (int i = 0; i < 3; ++i) p.v[i] -= g_pose.local[a.g].t[i];   // its movement is minus its local's row 3
  w->weapon = std::fmax(w->weapon, Len(Sub(Drawn(a.g), Through(p, t, true))));
  const M gun = World(a.g);
  for (int i = 0; i < 3; ++i) w->weapon = std::fmax(w->weapon, std::fabs(Len(V{{gun.r[i][0], gun.r[i][1], gun.r[i][2]}}) - 1.0f));
}

std::map<std::string, void*> g_vars;
float VarF(const char* n) { return *static_cast<float*>(g_vars.at(n)); }
int32_t& VarI(const char* n) { return *static_cast<int32_t*>(g_vars.at(n)); }

int g_pass = 0, g_fail = 0;
void Check(bool ok, const char* what) { std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what); ++(ok ? g_pass : g_fail); }

std::wstring g_dir;
void BodyFile(const char* text) {   // the app's way: written, then the port's own poll reads it
  const std::wstring p = g_dir + L"body.json";
  if (text == nullptr) { DeleteFileW(p.c_str()); dklimbs::Poll(g_dir); return; }
  FILE* f = _wfopen(p.c_str(), L"wb");
  std::fputs(text, f);
  std::fclose(f);
  static uint64_t stamp = 133000000000000000ull;   // two writes in one tick must not look like one
  stamp += 10000000ull;
  const FILETIME ft = {static_cast<DWORD>(stamp), static_cast<DWORD>(stamp >> 32)};
  HANDLE h = CreateFileW(p.c_str(), FILE_WRITE_ATTRIBUTES, 0, nullptr, OPEN_EXISTING, 0, nullptr);
  SetFileTime(h, nullptr, nullptr, &ft);
  CloseHandle(h);
  dklimbs::Poll(g_dir);
}
constexpr Ask kOwn[2] = {{{1, 1, 1}, 1}, {{1, 1, 1}, 1}};
constexpr uint32_t kGameTarget = kWorldObj + 0x1000u;   // where the stood-in sub_821B8300 keeps its target

}  // namespace

// ---- the rest of the port, stood in for ---------------------------------------------------------------------------
extern "C" int bridge_var(const char* name, bridge_type, void* ptr, int, const char*) { g_vars[name] = ptr; return 0; }
extern "C" int bridge_var_str(const char* name, char* buf, size_t, int, const char*) { g_vars[name] = buf; return 0; }
namespace dkxr {
bool LastView(float rows[16]) { std::memcpy(rows, g_view, sizeof(g_view)); return true; }
bool LastHands(HandSample* out) { *out = g_hands; return true; }
}
namespace dkgun {
void NoteHand(float, uint32_t) {}
void NotePlayerKind(uint32_t) {}
bool TwoHandAim(const float[3], const float[3][3], const float[3], float[3][3]) { return false; }
bool TwoHandAxes(float[3][3]) { return false; }
bool DockStep(bool, uint32_t, const float[3], const float[3][3], const float[3][3], float[3]) { return false; }
bool DockAxes(float[3][3]) { return false; }
void PartGet(PartNow* out) { *out = PartNow{}; }
}
namespace dkkick {
void Sample(uint32_t, uint32_t) {}
void LayOn(float, float[3], float[3][3]) {}
void TurnOn(float[3][3]) {}
}
namespace dkaim {
void RegisterVars() {}
void TurnAxes(float[3][3]) {}
void MovePoint(const float[3][3], float, float[3]) {}
bool Moves() { return false; }
}
namespace dktouch { void Touch(const float[16], const bool[2], float[2][3], bool, bool, const float (*)[3], bool) {} }
namespace dkbg { void HandReal(int, bool, const float[3]) {} void HandGame(int, const float[3]) {} }
namespace dkheads { void NoteHand(int, const float[3]) {} }
namespace dkshot { void NoteHand(int, const float[3], const float[3]) {} }
namespace dkctl { void NoteGunDir(const float[3]) {} }
namespace dkpose {
void Start() {}
void NoteHeld(uint32_t) {}
void NoteDarkness(uint32_t) {}
void RequestLineUp(uint32_t) {}
bool HandRows(int, const float[3][3], const float c[3][3], float out[3][3]) {   // the controller's own axes, the third turned round: a pure turn
  for (int i = 0; i < 3; ++i) { out[0][i] = c[0][i]; out[1][i] = c[1][i]; out[2][i] = -c[2][i]; }
  return true;
}
}
namespace dkfingers {
void Apply(uint8_t*, uint32_t, bool[2][5]) { g_after_link = Bones(); }      // straight after the solves
void Measure(uint8_t*, uint32_t, uint32_t) { g_at_measure = Bones(); }      // the very end of the Body step
}
// The game's own hand IK: only what matters here, arm solves on the skeleton as it stands, to targets of its own.
extern "C" REX_FUNC(__imp__sub_821B8300) {
  ++g_b8300_calls;
  for (int h = 0; h < 2; ++h)
    for (int n = 0; n < g_b8300_solves; ++n) {
      M t = g_want_turn[h];
      for (int i = 0; i < 3; ++i) t.t[i] = g_want[h].v[i];
      WriteM(kGameTarget, t);
      U8(kIk + 40u, kArm[h].chain);
      const uint32_t args[] = {kIk + 32u, kSkel, kSi, kGameTarget, kWorldObj, kChar, 0u, 0u};
      PPCRegister* r[] = {&ctx.r3, &ctx.r4, &ctx.r5, &ctx.r6, &ctx.r7, &ctx.r8, &ctx.r9, &ctx.r10};
      for (int i = 0; i < 8; ++i) r[i]->u64 = args[i];
      sub_821EE4E0(ctx, base);
      const M after = ReadM(kGameTarget);
      if (std::memcmp(&after, &t, sizeof(t)) != 0) ++g_target_left;
    }
}

int main(int argc, char** argv) {
  if (argc < 3) return 2;
  g_ctx.fpscr.InitHost();         // as a guest thread starts (xthread.cpp)
  g_base = static_cast<uint8_t*>(VirtualAlloc(nullptr, 0x100010000ull, MEM_RESERVE, PAGE_READWRITE));
  VirtualAlloc(g_base + kHeapBase, kHeapSize, MEM_COMMIT, PAGE_READWRITE);
  VirtualAlloc(g_base + kStackBase, kStackSize, MEM_COMMIT, PAGE_READWRITE);
  FILE* img = std::fopen(argv[1], "rb");   // the constants the game's functions read
  if (img == nullptr) { std::printf("no image: %s\n", argv[1]); return 2; }
  std::fseek(img, 0, SEEK_END);
  const long size = std::ftell(img);
  std::fseek(img, 0, SEEK_SET);
  VirtualAlloc(g_base + kImageBase, static_cast<size_t>(size), MEM_COMMIT, PAGE_READWRITE);
  if (std::fread(g_base + kImageBase, 1, static_cast<size_t>(size), img) != static_cast<size_t>(size)) return 2;
  std::fclose(img);
  for (const char* c = argv[2]; *c; ++c) g_dir.push_back(static_cast<wchar_t>(*c));
  MakeSkeleton();
  Frame(kOwn);                    // the variables are registered on the first call
  VarI("ik.snap") = 1;            // the hand held at once, no blend-in
  Frame(kOwn);

  std::printf("no body.json: nothing is touched\n");
  {
    Seen w;
    bool same_step = true, same_solve = true;
    float port = 0;
    for (int n = 0; n < 200; ++n) {
      Frame(kOwn);
      for (int h = 0; h < 2; ++h) Worst(&w, kOwn, h);
      port = std::fmax(port, std::fmax(VarF("limbs.grip_off_left"), VarF("limbs.grip_off_right")));
      same_step = same_step && g_after_link == g_at_measure;
      const std::vector<uint8_t> ours = Bones();
      Evaluate();                 // the same pose again, the same targets, the game's hand step without our hook on it:
      Call(__imp__sub_821BF988, {kIk, kSkel, kSi, kWorldObj, kChar});   // no body, no Body step
      same_solve = same_solve && ours == Bones();
    }
    std::printf("  grip off %.4f (the port's own number: %.4f)\n", w.grip, port);
    Check(w.grip < 0.01f && w.turn < 0.001f && Lengths(w, 0.01f), "the test itself is sound: the game's solve puts the grip point and the turn where the controllers are");
    Check(same_step, "the Body step writes not one byte of the bones");
    Check(same_solve, "every byte of the locals and the composed bones is what the hand step gives without the Body tab");
    Check(VarI("limbs.told") == 0 && VarI("limbs.frames") == 0 && VarI("limbs.active") == 0 && VarI("limbs.odd_moves") == 0, "limbs.told, frames, active and odd_moves stay 0");
  }

  const char* const kFile = "{\"joints\": {\"L_Shoulder\": {\"length\": 20}, \"L_UpperArm\": {\"length\": 25, \"width\": 30, \"size\": 0}, \"L_Forearm\": {\"length\": -20, \"width\": -10, \"size\": 0}, \"L_Hand\": {\"size\": 25},"
                            " \"R_Shoulder\": {\"length\": -15}, \"R_UpperArm\": {\"length\": -30, \"width\": 0, \"size\": 0}, \"R_Forearm\": {\"length\": 40, \"width\": 20, \"size\": 10}, \"R_Hand\": {\"size\": -20}, \"L_Thigh\": {\"width\": 25}}}";
  constexpr Ask kAsk[2] = {{{1.2f, 1.25f, 0.8f}, 1.25f}, {{0.85f, 0.7f, 1.54f}, 0.8f}};
  std::printf("a body: left shoulder +20, upper arm +25 long +30 wide, forearm -20 / -10, hand +25; right shoulder -15, upper arm -30, forearm +40 long +20 wide +10 all ways, hand -20\n");
  {
    BodyFile(kFile);
    Seen w;
    float port = 0, port_len = 0, legs = 0;
    bool collar = true;
    for (int n = 0; n < 200; ++n) {
      Frame(kAsk);
      for (int h = 0; h < 2; ++h) Worst(&w, kAsk, h);
      port = std::fmax(port, std::fmax(VarF("limbs.grip_off_left"), VarF("limbs.grip_off_right")));
      for (const char* v : {"shoulder", "upper", "fore"})
        for (const char* s : {"left", "right"})
          port_len = std::fmax(port_len, std::fabs(VarF((std::string("limbs.") + v + "_len_" + s).c_str()) - VarF((std::string("limbs.want_") + v + "_" + s).c_str())));
      const M c[2] = {World(17), World(12)};
      legs = std::fmax(legs, std::fabs(Len(Sub(Drawn(6), Drawn(5))) - Len(Sub(Pivot(6), Pivot(5)))));
      Evaluate();
      const M d[2] = {World(17), World(12)};
      collar = collar && std::memcmp(c, d, sizeof(c)) == 0;
    }
    std::printf("  grip off %.4f (the port's own number: %.4f), lengths off %.4f %.4f %.4f, the weapon off %.4f\n", w.grip, port, w.len[0], w.len[1], w.len[2], w.weapon);
    Check(w.grip < 0.01f && port < 0.01f, "both grip points are on the controllers, 200 poses");
    Check(w.turn < 0.001f, "... both hands turned as the controllers, at 1.25 and 0.8 of their size");
    Check(Lengths(w, 0.01f) && port_len < 0.01f, "... shoulders, upper arms and forearms are drawn at the asked lengths, and the port's readouts say so");
    Check(w.weapon < 0.01f, "... the weapon's bone stands where the controller puts it, at its own size, its own movement kept");
    Check(collar, "... both collars are bit for bit the game's own afterwards");
    Check(legs < 0.01f, "... a thigh's width does not move the knee");
    Check(VarI("limbs.told") == 400 && VarI("limbs.odd_moves") == 0 && VarI("limbs.active") == 3 && VarI("limbs.not_yet") == 0, "limbs.told counts two solves a frame, odd_moves 0, active 3 (two arms, a leg)");
  }

  std::printf("near the end of the reach\n");
  {
    Seen w;
    for (int n = 0; n < 100; ++n) { Frame(kAsk, 0.97f, 0.99f); for (int h = 0; h < 2; ++h) Worst(&w, kAsk, h); }
    std::printf("  grip off %.4f, limbs.reach_left %.3f\n", w.grip, VarF("limbs.reach_left"));
    Check(w.grip < 0.02f && VarF("limbs.reach_left") > 0.96f && VarF("limbs.reach_left") < 1.0f, "97 to 99 % of the NEW arm's length: the grip point is on the controller, limbs.reach says how far that is");
    w = Seen{};
    Frame(kAsk, 1.2f, 1.2f);
    Check(VarF("limbs.reach_left") > 1.15f && VarF("limbs.grip_off_left") > 1.0f, "20 % too far: limbs.reach is over 1 and grip_off is large, as it must be");
  }

  std::printf("the control: limbs.solve = 0, stretched but not told\n");
  {
    VarI("limbs.solve") = 0;
    float most = 0, least = 1e9f, port = 0;
    for (int n = 0; n < 100; ++n) {
      Frame(kAsk);
      for (int h = 0; h < 2; ++h) { Seen w; Worst(&w, kAsk, h); most = std::fmax(most, w.grip); least = std::fmin(least, w.grip); }
      port = std::fmax(port, VarF("limbs.grip_off_left"));
    }
    VarI("limbs.solve") = 1;
    std::printf("  grip off %.2f to %.2f (the port's own number, left: up to %.2f)\n", least, most, port);
    Check(least > 0.3f && most > 2.0f && port > 1.0f, "the grip points are off by whole units, so grip_off really measures the thing");
  }

  std::printf("a hand 25 %% bigger, nothing else\n");
  {
    BodyFile("{\"joints\": {\"L_Hand\": {\"size\": 25}, \"R_Hand\": {\"size\": 25}}}");
    constexpr Ask kHand[2] = {{{1, 1, 1}, 1.25f}, {{1, 1, 1}, 1.25f}};
    const int told = VarI("limbs.told");
    Seen w;
    for (int n = 0; n < 100; ++n) { Frame(kHand); for (int h = 0; h < 2; ++h) Worst(&w, kHand, h); }
    std::printf("  grip off %.4f, limbs.left_hand %.3f\n", w.grip, VarF("limbs.left_hand"));
    Check(w.grip < 0.01f && w.weapon < 0.01f && std::fabs(VarF("limbs.left_hand") - 1.25f) < 0.001f && VarI("limbs.told") == told, "the grip point stays on the controller (0.66 units off in b118); no longer arm is shown to the solve");
  }

  std::printf("a frame the game did not evaluate again\n");
  {
    BodyFile(nullptr);
    Seen own;                      // a solve that starts from its own answer turns by almost nothing, and the game's arc cosine
    for (int n = 0; n < 200; ++n) {   // is coarse there: how far off is the game by itself?
      Frame(kOwn);
      for (int k = 0; k < 3; ++k) HandStep();
      for (int h = 0; h < 2; ++h) Worst(&own, kOwn, h);
    }
    BodyFile(kFile);
    Seen w;
    const int twice = VarI("limbs.twice");
    for (int n = 0; n < 200; ++n) {
      Frame(kAsk);
      for (int k = 0; k < 3; ++k) HandStep();
      for (int h = 0; h < 2; ++h) Worst(&w, kAsk, h);
    }
    std::printf("  grip off %.4f after three more hand steps on the same bones; the game's own arm, no body.json: %.4f\n", w.grip, own.grip);
    Check(w.grip < 2.0f * own.grip && own.grip < 0.15f && w.turn < 0.001f && Lengths(w, 0.01f) && w.weapon < 2.0f * own.grip && VarI("limbs.twice") > twice, "our scale is taken off before the solve and laid on once: no drift");
  }

  std::printf("one hand without a controller\n");
  {
    g_fed[0] = false;
    Seen w, l;
    bool left_quiet = true;
    for (int n = 0; n < 50; ++n) {
      U32(kIk, 0u);
      U8(kIk + 1448u, 0);
      Frame(kAsk);
      Worst(&w, kAsk, 1);
      Worst(&l, kAsk, 0);
      left_quiet = left_quiet && VarF("limbs.grip_off_left") == -1.0f && VarF("limbs.reach_left") == -1.0f;
    }
    Check(w.grip < 0.01f && Lengths(w, 0.01f), "the right hand is on its controller");
    Check(Lengths(l, 0.01f) && left_quiet && g_b8300_calls == 0, "the left arm, not solved, has its asked lengths too, and its grip_off says -1 (not measured)");
  }

  std::printf("no controllers: the game's own hand IK solves after sub_821BF988 returned 0\n");
  {
    g_fed[0] = g_fed[1] = false;
    for (int solves = 1; solves <= 2; ++solves) {
      g_b8300_solves = solves;
      Seen w;
      const int calls = g_b8300_calls, frames = VarI("limbs.frames");
      for (int n = 0; n < 50; ++n) {
        U32(kIk, 0u);
        U16(kIk + 1448u, 0);
        U16(kIk + 1450u, 0);
        Frame(kAsk);
        for (int h = 0; h < 2; ++h) Worst(&w, kAsk, h);
      }
      std::printf("  %d solve(s) an arm: grip off %.4f; calls %d, frames %d, odd_moves %d, targets changed %d\n", solves, w.grip, g_b8300_calls - calls, VarI("limbs.frames") - frames, VarI("limbs.odd_moves"), g_target_left);
      Check(w.grip < 0.05f && w.turn < 0.001f && Lengths(w, 0.01f), "its hands land, the arms at the asked lengths (fault 2 of b118: up to 7.8 units off)");
      Check(g_b8300_calls == calls + 50 && VarI("limbs.frames") == frames + 50 && VarI("limbs.odd_moves") == 0 && g_target_left == 0, "one Body step a frame, after it; the game's target handed back untouched");
    }
    U32(kIk + 1856u, 0x20000000u);
    const int calls = g_b8300_calls, frames = VarI("limbs.frames");
    Seen w;
    for (int n = 0; n < 20; ++n) { Frame(kAsk); for (int h = 0; h < 2; ++h) Worst(&w, kAsk, h); }
    Check(g_b8300_calls == calls && VarI("limbs.frames") == frames + 20 && Lengths(w, 0.01f), "with the game's IK switched off (IK+1856 bit 0x20000000) the Body step comes at once");
    U32(kIk + 1856u, 0u);
    g_fed[0] = g_fed[1] = true;
  }

  std::printf("the file gone\n");
  {
    Frame(kAsk);
    NewTargets(kOwn, 0.4f, 0.8f);
    BodyFile(nullptr);
    HandStep();                     // no evaluation in between: what is ours has to go by our own hand
    Seen w;
    for (int h = 0; h < 2; ++h) Worst(&w, kOwn, h);
    float leg = 0;
    const M thigh = World(5);
    for (int i = 0; i < 3; ++i) leg = std::fmax(leg, std::fabs(Len(V{{thigh.r[i][0], thigh.r[i][1], thigh.r[i][2]}}) - 1.0f));
    std::printf("  grip off %.4f, lengths off %.4f %.4f %.4f\n", w.grip, w.len[0], w.len[1], w.len[2]);
    Check(w.grip < 0.01f && w.turn < 0.001f && Lengths(w, 0.01f) && w.weapon < 0.01f && leg < 0.001f, "in the very next hand step the arms, hands and legs are the game's own again");
    HandStep();
    Check(g_after_link == g_at_measure && VarI("limbs.active") == 0, "... and after that nothing is written any more");
  }

  std::printf("character+10396\n");
  {
    F(kChar + 10396u, 0.1f);
    Frame(kOwn);
    std::printf("  0.1 there: grip off %.3f, limbs.pull %.2f\n", VarF("limbs.grip_off_left"), VarF("limbs.pull"));
    Check(std::fabs(VarF("limbs.pull") - 0.1f) < 1e-6f && VarF("limbs.grip_off_left") > 0.1f, "limbs.pull shows it, and the game's own solve then misses even with no body.json");
    F(kChar + 10396u, 0.0f);
  }

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
