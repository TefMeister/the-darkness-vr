// The Darkness VR: the two Darkness heads bend away from Jackie's hands (2026-12-02, DRK-022). The rules are in
// vr_heads_logic.cpp; this file finds the heads' bones in the running game and writes the push into them.
//
// WHERE THE GAME DRAWS THE HEADS [inferred-static 2026-12-02, generated code]:
// - The heads are drawn by the client render of `CWObject_TentacleSystem` (the class name sits at 0x820951D0, beside
//   "DemonHead/Blinks", "hitEffect_tentacle", "Items/heart_01"): `sub_827357E0` (9,825 generated lines), called only
//   from `sub_82716C28`. It makes a skeleton instance for the head's skeleton (`sub_8228E4C0`, stored in its
//   animation state at r1 + 448 + 64), asks the animation layers (`sub_82428238`), works the bones out
//   (`sub_824220E8`), then hands the head to the engine: `engine->vtbl[+100](engine, model, world, state = r1 + 448,
//   0, flags)` at 0x8273xxxx (generated line 6802 of the function), and again later for further passes with the same
//   state. The heart a head eats is hung on that instance's bone 47 afterwards (hugin has 48 bones, munin 47).
// - The engine's vtbl + 100 is `sub_825E45B8` (`CXR_EngineImpl`, dossier 6p): r4 = the model, r6 = the 88-byte
//   animation state, + 64 = the skeleton instance; the bone table `*(instance + 36) + 64 * bone` is read by pointer
//   when the queue is rendered, so a change made at this call is what gets drawn.
// So: while `sub_827357E0` runs on this thread, a call of `sub_825E45B8` whose instance has 47 or 48 bones is a head.
// NOT RUN YET. What the first run must show is in the note
// modding-notes/2026-12-02c-the-darkness-heads-are-two-snakes-of-bones.md.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "vr_heads.h"
#include "vr_heads_logic.h"

namespace {

constexpr uint32_t kStateInstance = 64u;      // animation state + this: the skeleton instance
constexpr uint32_t kInstWorld = 36u;          // instance + this: the bone-to-world 4x4 table (64 bytes a bone)
constexpr uint32_t kInstWorldCount = 60u;     // u16: how many bones that table holds
constexpr uint32_t kMatrix = 64u;
constexpr int64_t kHandFreshUs = 500000;      // a hand position older than this is not used
constexpr int kLogMax = 40;
constexpr int kHeads = 2;                     // 0 = the 48-bone head (hugin), 1 = the 47-bone one (munin)

// The joints' places in the model (the files' NODES blocks; the two heads have the same numbers): bones 1 .. 11, then 41.
constexpr float kPivot[dkheads::kChain + 1][3] = {
    {-12.2099f, 0.0f, -0.1359f}, {-10.7338f, 0.0071f, -0.0358f}, {-9.4667f, -0.0006f, 0.0410f},
    {-8.2038f, 0.0051f, 0.1239f}, {-6.9880f, 0.0142f, 0.2010f},  {-5.7265f, 0.0238f, 0.2746f},
    {-4.5922f, 0.0292f, 0.3321f}, {-3.5434f, 0.0290f, 0.3753f},  {-2.5754f, 0.0222f, 0.4047f},
    {-1.7468f, 0.0139f, 0.4256f}, {-0.6723f, -0.0164f, 0.4267f}, {3.3630f, 0.0f, -1.2815f}};

// 2026-12-02 b066 run: OFF by default. The heads seen on screen are NOT drawn from the table these hooks change
// (heads.test_z 40 and heads.test_hide 1 changed nothing on the picture, at the engine call and after the bone step
// alike; the skin probe's palette nudge of bone 11 did move them). heads.on 1 turns the hooks back on for tests.
int32_t g_on = [] { const char* e = std::getenv("DK_VR_HEADS"); return e ? std::atoi(e) : 0; }();
dkheads::Settings g_set;
std::mutex g_mu;
dkheads::State g_state[kHeads];
int64_t g_step_us[kHeads] = {-1, -1};
uint32_t g_table[kHeads] = {0u, 0u};          // the table last written, and what its head bone's place was left at
float g_wrote[kHeads][3] = {};
float g_hand[2][3] = {};
int64_t g_hand_us[2] = {-1, -1};

uint32_t g_calls = 0, g_renders = 0, g_seen = 0, g_other = 0, g_again = 0, g_moved = 0, g_touches = 0;
uint32_t g_last_count = 0, g_other_count = 0;
int32_t g_touching = 0, g_joint = -1;
float g_depth = 0.0f, g_near[kHeads] = {-1.0f, -1.0f};
float g_test[3] = {};                         // heads.test_*: a push put on every joint whatever the hands do
int32_t g_at = 1;                             // heads.at: 1 = write right after the bone step (sub_824220E8), 0 = at the engine's draw
int32_t g_hide = 0;                           // heads.test_hide: 1 = fold every bone of both heads away (a whole head gone)
uint32_t g_solves = 0, g_seen_head[kHeads] = {0u, 0u};
char g_text[200] = "not started";
char g_where[200] = "no head seen yet";
std::atomic<int> g_log{0};

thread_local int tl_depth = 0;                // > 0 while the tentacle system's render runs on this thread

int64_t NowUs() {
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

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

// a point of the model through a bone's matrix (rows = axes, row 3 = position; a point is a row vector)
void Through(uint8_t* base, uint32_t m, const float p[3], float out[3]) {
  for (int c = 0; c < 3; ++c)
    out[c] = p[0] * GuestFloat(base, m + 4u * c) + p[1] * GuestFloat(base, m + 16u + 4u * c) +
             p[2] * GuestFloat(base, m + 32u + 4u * c) + GuestFloat(base, m + 48u + 4u * c);
}

void Say(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[HEADS] {}", what);
}

// One head's bone table, just before the engine queues it.
void Bend(uint8_t* base, uint32_t table, uint32_t count) {
  const int head = count == static_cast<uint32_t>(dkheads::kMaxBones) ? 0 : 1;
  const uint32_t head_row = table + kMatrix * dkheads::kHeadBone + 48u;
  std::lock_guard<std::mutex> lock(g_mu);
  ++g_seen_head[head];
  if (g_hide == 1) {                            // test: every point of the head on its root
    const float root[3] = {GuestFloat(base, table + 48u), GuestFloat(base, table + 52u), GuestFloat(base, table + 56u)};
    for (uint32_t b = 0; b < count; ++b) {
      for (uint32_t k = 0; k < 12u; ++k) StoreGuestFloat(base, table + kMatrix * b + 4u * k, 0.0f);
      for (uint32_t c = 0; c < 3u; ++c) StoreGuestFloat(base, table + kMatrix * b + 48u + 4u * c, root[c]);
    }
    return;
  }
  if (g_table[head] == table && GuestFloat(base, head_row) == g_wrote[head][0] &&
      GuestFloat(base, head_row + 4u) == g_wrote[head][1] && GuestFloat(base, head_row + 8u) == g_wrote[head][2]) {
    ++g_again;                                // a further pass of the same frame: the push is already in the table
    return;
  }
  const int64_t now = NowUs();
  dkheads::In in{};
  for (int j = 0; j < dkheads::kChain; ++j) Through(base, table + kMatrix * (j + 1), kPivot[j], in.joint[j]);
  Through(base, table + kMatrix * dkheads::kSnout, kPivot[dkheads::kChain], in.snout);
  float nearest = -1.0f;
  for (int h = 0; h < 2; ++h) {
    in.hand[h] = g_hand_us[h] >= 0 && now - g_hand_us[h] <= kHandFreshUs;
    if (!in.hand[h]) continue;
    for (int c = 0; c < 3; ++c) in.hand_pt[h][c] = g_hand[h][c];
    const float* hp = in.joint[dkheads::kChain - 1];
    const float d = std::sqrt((hp[0] - g_hand[h][0]) * (hp[0] - g_hand[h][0]) + (hp[1] - g_hand[h][1]) * (hp[1] - g_hand[h][1]) +
                              (hp[2] - g_hand[h][2]) * (hp[2] - g_hand[h][2]));
    if (nearest < 0.0f || d < nearest) nearest = d;
  }
  g_near[head] = nearest;
  in.dt = g_step_us[head] < 0 ? 0.0f : static_cast<float>(now - g_step_us[head]) * 1.0e-6f;
  g_step_us[head] = now;
  dkheads::Out out = dkheads::Step(in, g_set, &g_state[head]);
  g_touching = out.touching ? 1 : 0;
  g_joint = out.joint;
  g_depth = out.depth;
  std::snprintf(g_where, sizeof(g_where), "head %d (%u bones): root (%.1f %.1f %.1f) head (%.1f %.1f %.1f) snout (%.1f %.1f %.1f)",
                head, count, in.joint[0][0], in.joint[0][1], in.joint[0][2], in.joint[10][0], in.joint[10][1],
                in.joint[10][2], in.snout[0], in.snout[1], in.snout[2]);
  if (out.touched) {
    ++g_touches;
    char what[160];
    std::snprintf(what, sizeof(what), "a hand touched head %d at joint %d, %.1f units deep (touch %u)", head, out.joint,
                  out.depth, g_touches);
    Say(what);
  }
  bool any = false;
  for (uint32_t b = 1; b < count; ++b) {
    const int j = dkheads::ChainOf(static_cast<int>(b));
    if (j < 0) continue;
    const float off[3] = {out.off[j][0] + g_test[0], out.off[j][1] + g_test[1], out.off[j][2] + g_test[2]};
    if (off[0] == 0.0f && off[1] == 0.0f && off[2] == 0.0f) continue;
    const uint32_t row = table + kMatrix * b + 48u;
    for (uint32_t c = 0; c < 3u; ++c) StoreGuestFloat(base, row + 4u * c, GuestFloat(base, row + 4u * c) + off[c]);
    any = true;
  }
  if (any) ++g_moved;
  g_table[head] = table;
  for (uint32_t c = 0; c < 3u; ++c) g_wrote[head][c] = GuestFloat(base, head_row + 4u * c);
}

}  // namespace

namespace dkheads {

void RegisterVars() {
  static bool done = false;
  if (done) return;
  done = true;
  bridge_var("heads.on", BRIDGE_I32, &g_on, 1, "1 = the Darkness heads bend away from the hands and spring back");
  bridge_var("heads.hand_r", BRIDGE_F32, &g_set.hand_r, 1, "a hand's ball, world units (about inches)");
  bridge_var("heads.neck_r", BRIDGE_F32, &g_set.neck_r, 1, "the neck's ball at each joint");
  bridge_var("heads.head_r", BRIDGE_F32, &g_set.head_r, 1, "the head's ball (at the head bone and at the snout)");
  bridge_var("heads.max_push", BRIDGE_F32, &g_set.max_push, 1, "no joint is moved further than this");
  bridge_var("heads.stiff", BRIDGE_F32, &g_set.stiff, 1, "the spring: how hard the push is followed");
  bridge_var("heads.damp", BRIDGE_F32, &g_set.damp, 1, "the spring: how fast the swing dies");
  bridge_var("heads.test_x", BRIDGE_F32, &g_test[0], 1, "test: every joint of both heads moved by this, world x");
  bridge_var("heads.test_y", BRIDGE_F32, &g_test[1], 1, "test: ... world y");
  bridge_var("heads.test_z", BRIDGE_F32, &g_test[2], 1, "test: ... world z");
  bridge_var("heads.test_hide", BRIDGE_I32, &g_hide, 1, "test: 1 = both heads folded away (nothing of them should show)");
  bridge_var("heads.at", BRIDGE_I32, &g_at, 1, "1 = the push written right after the game's bone step, 0 = at the engine's draw call");
  bridge_var("heads.solves", BRIDGE_U32, &g_solves, 0, "bone steps (sub_824220E8) inside the tentacle system's render with a head's bone count");
  bridge_var("heads.seen0", BRIDGE_U32, &g_seen_head[0], 0, "pushes worked out for the 48-bone head (hugin)");
  bridge_var("heads.seen1", BRIDGE_U32, &g_seen_head[1], 0, "pushes worked out for the 47-bone head (munin)");
  bridge_var("heads.calls", BRIDGE_U32, &g_calls, 0, "runs of the tentacle system's render (sub_827357E0)");
  bridge_var("heads.renders", BRIDGE_U32, &g_renders, 0, "models it handed to the engine (sub_825E45B8 inside it)");
  bridge_var("heads.seen", BRIDGE_U32, &g_seen, 0, "of those, with a head's 47 or 48 bones");
  bridge_var("heads.other", BRIDGE_U32, &g_other, 0, "of those, with another bone count or no skeleton instance");
  bridge_var("heads.other_count", BRIDGE_U32, &g_other_count, 0, "the last other bone count (0 = no instance)");
  bridge_var("heads.again", BRIDGE_U32, &g_again, 0, "further passes of a table already pushed");
  bridge_var("heads.moved", BRIDGE_U32, &g_moved, 0, "tables whose bones were moved");
  bridge_var("heads.touches", BRIDGE_U32, &g_touches, 0, "times a hand came to touch a head");
  bridge_var("heads.touching", BRIDGE_I32, &g_touching, 0, "1 while a hand is inside the last head stepped");
  bridge_var("heads.joint", BRIDGE_I32, &g_joint, 0, "the joint pushed deepest (0-9 the neck from the root, 10 the head; -1 none)");
  bridge_var("heads.depth", BRIDGE_F32, &g_depth, 0, "how deep the deepest overlap is, world units");
  bridge_var("heads.near0", BRIDGE_F32, &g_near[0], 0, "the nearer hand's distance from the 48-bone head's head bone (-1 = no hand)");
  bridge_var("heads.near1", BRIDGE_F32, &g_near[1], 0, "... from the 47-bone head's");
  bridge_var_str("heads.where", g_where, sizeof(g_where), 0, "the last head stepped: where its root, head and snout are (world)");
  bridge_var_str("heads.text", g_text, sizeof(g_text), 0, "the heads' last event");
}

void NoteHand(int hand, const float world_pt[3]) {
  if (hand < 0 || hand > 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  for (int c = 0; c < 3; ++c) g_hand[hand][c] = world_pt[c];
  g_hand_us[hand] = NowUs();
}

}  // namespace dkheads

DECLARE_REX_FUNC(sub_827357E0);
DECLARE_REX_FUNC(sub_825E45B8);
DECLARE_REX_FUNC(sub_824220E8);

// The tentacle system's client render: everything it hands to the engine while it runs is one of its models.
REX_HOOK_RAW(sub_827357E0) {
  dkheads::RegisterVars();
  ++g_calls;
  ++tl_depth;
  __imp__sub_827357E0(ctx, base);
  --tl_depth;
}

// The engine's "draw this model" (vtbl + 100): r4 = the model, r5 = its world matrix, r6 = the animation state.
REX_HOOK_RAW(sub_825E45B8) {
  if (tl_depth > 0 && g_on == 1) {
    ++g_renders;
    const uint32_t state = ctx.r6.u32;
    const uint32_t inst = state != 0u ? REX_LOAD_U32(state + kStateInstance) : 0u;
    const uint32_t table = inst != 0u ? REX_LOAD_U32(inst + kInstWorld) : 0u;
    const uint32_t count = inst != 0u ? REX_LOAD_U16(inst + kInstWorldCount) : 0u;
    if (table != 0u && (count == static_cast<uint32_t>(dkheads::kMaxBones) || count == static_cast<uint32_t>(dkheads::kMinBones))) {
      if (g_seen++ == 0u) Say("the first head handed to the engine");
      g_last_count = count;
      if (g_at == 0) Bend(base, table, count);
    } else {
      ++g_other;
      g_other_count = table != 0u ? count : 0u;
    }
  }
  __imp__sub_825E45B8(ctx, base);
}

// 2026-12-02 (b066, after the b064 run): a push written at the engine's draw call did not show (heads.moved rising,
// heads.test_z 40 changed nothing on the picture), so the game uses the bones before that call. The game's bone step:
// r6 = the skeleton instance (the heads' render, generated line 3658: r6 = r26 = what sub_8228E4C0 made); the push
// goes in right after it.
REX_HOOK_RAW(sub_824220E8) {
  const uint32_t inst = ctx.r6.u32;
  __imp__sub_824220E8(ctx, base);
  if (tl_depth <= 0 || g_on != 1 || g_at != 1 || inst == 0u) return;
  const uint32_t table = REX_LOAD_U32(inst + kInstWorld);
  const uint32_t count = REX_LOAD_U16(inst + kInstWorldCount);
  if (table == 0u || (count != static_cast<uint32_t>(dkheads::kMaxBones) && count != static_cast<uint32_t>(dkheads::kMinBones))) return;
  ++g_solves;
  Bend(base, table, count);
}
