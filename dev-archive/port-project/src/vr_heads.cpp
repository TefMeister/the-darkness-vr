// The Darkness VR: the two Darkness heads bend away from Jackie's hands (2026-12-02, DRK-022). The rules are in
// vr_heads_logic.cpp; this file finds a head's bones in the running game and writes the push where it is drawn.
//
// WHERE THE PUSH IS WRITTEN (port b068, 2026-12-02, static; NOT RUN YET):
// - The game's palette writer is `sub_8224AB18` (dossier 6e), called from the pre-draw step `sub_82248C80` when the
//   draw's palette descriptor `*(attribute + 640)` is not the one cached at RC + 17192. The descriptor is 16 bytes,
//   made per mesh part by the mesh draw `sub_825C4C50`: + 0 the bone table (64 bytes a bone, rows = axes, row 3 =
//   the place), + 4 a u16 bone list for this part or 0, + 8 how many bones (at most 52 are written). The writer
//   copies each bone, as it is, into the shader's numbers c96 .. (three a bone, the place in each .w), in the
//   constants' shadow `*(RC + 15748) + 3456`.
// - That copy is the one thing a run has shown to move a head on the picture (the skin probe's nudge, b066). So the
//   push is added to the shader's numbers right after the game's copy: slot i holds bone list[i] (or bone i).
// - Which palette is a head's: the tentacle system's draw `sub_827357E0` hands each head to the engine
//   (`sub_825E45B8`, r6 = the animation state, + 64 the skeleton instance, + 36 its bone table, + 60 the count: 48 =
//   hugin, 47 = munin) [verified-live 2026-12-02, b064]. The table's address is noted there; a palette whose table
//   is that address, noted a moment ago, is that head's. While no palette has ever matched, a palette of 47 or 48
//   bones with no bone list is taken as a head instead (heads.pal_count), so one run settles both ways.
// - WHAT DID NOT WORK and is gone from this file (b064, b066) [verified-live 2026-12-02, n=1 run each]: writing the
//   push into that bone table at the engine's call, and right after the game's bone step `sub_824220E8`, left the
//   picture as it was. By the code the mesh draw passes that same table to the palette by address, so the cause is
//   not known; `heads.changed` counts palettes whose table no longer holds what it held at the engine's call.
// The run's checks are in modding-notes/2026-12-02e-the-heads-are-pushed-at-the-palette.md.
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

constexpr uint32_t kRenderContext = 0x82A69B00u;  // RC (dossier 6)
constexpr uint32_t kShadowPtr = 15748u;           // RC + this -> the vertex constants' shadow
constexpr uint32_t kPaletteInShadow = 3456u;      // shadow + this = c96, the first bone (1920 + 16 * 96)
constexpr uint32_t kPaletteCache = 17192u;        // RC + this: the descriptor whose palette is in the shadow now
constexpr uint32_t kSlotBytes = 48u;              // three constants a bone
constexpr uint32_t kPaletteMax = 52u;             // the writer's own cap
constexpr uint32_t kDescTable = 0u, kDescList = 4u, kDescCount = 8u;
constexpr uint32_t kStateInstance = 64u;          // animation state + this: the skeleton instance
constexpr uint32_t kInstTable = 36u;              // instance + this: the bone table
constexpr uint32_t kInstCount = 60u;              // u16: how many bones it holds
constexpr uint32_t kMatrix = 64u;
constexpr uint32_t kPlace = 48u;                  // a bone's place inside its 64 bytes
constexpr int64_t kHandFreshUs = 500000;          // a hand position older than this is not used
constexpr int64_t kNoteFreshUs = 100000;          // a table noted longer ago than this is not trusted (addresses come back)
constexpr int64_t kStepAnywayUs = 100000;         // a step is taken after this long even with no new tentacle draw
constexpr int kLogMax = 40;
constexpr int kHeads = 2;                         // 0 = the 48-bone head (hugin), 1 = the 47-bone one (munin)
constexpr int kNotes = 4;                         // head tables remembered (two heads, room for a second player copy)

// The joints' places in the model (the files' NODES blocks; the two heads have the same numbers): bones 1 .. 11, then 41.
constexpr float kPivot[dkheads::kChain + 1][3] = {
    {-12.2099f, 0.0f, -0.1359f}, {-10.7338f, 0.0071f, -0.0358f}, {-9.4667f, -0.0006f, 0.0410f},
    {-8.2038f, 0.0051f, 0.1239f}, {-6.9880f, 0.0142f, 0.2010f},  {-5.7265f, 0.0238f, 0.2746f},
    {-4.5922f, 0.0292f, 0.3321f}, {-3.5434f, 0.0290f, 0.3753f},  {-2.5754f, 0.0222f, 0.4047f},
    {-1.7468f, 0.0139f, 0.4256f}, {-0.6723f, -0.0164f, 0.4267f}, {3.3630f, 0.0f, -1.2815f}};

struct Note {                                 // a head's bone table, as the tentacle draw handed it to the engine
  uint32_t table = 0u;
  int head = 0;
  int64_t us = -1;
  float head_place[3] = {};
};

// OFF by default until a run shows the push on the picture; heads.on 1 or DK_VR_HEADS=1 turns it on.
int32_t g_on = [] { const char* e = std::getenv("DK_VR_HEADS"); return e ? std::atoi(e) : 0; }();
dkheads::Settings g_set;
std::mutex g_mu;
dkheads::State g_state[kHeads];
float g_off[kHeads][dkheads::kChain][3] = {};   // the push each head has in this frame
uint32_t g_step_frame[kHeads] = {0u, 0u};
int64_t g_step_us[kHeads] = {-1, -1};
Note g_notes[kNotes];
int g_note_next = 0;
float g_hand[2][3] = {};
int64_t g_hand_us[2] = {-1, -1};

uint32_t g_calls = 0, g_seen[kHeads] = {0u, 0u};
uint32_t g_pal = 0, g_hit[kHeads] = {0u, 0u}, g_by_count = 0, g_listed = 0, g_changed = 0, g_moved = 0, g_touches = 0;
int32_t g_touching = 0, g_joint = -1;
float g_depth = 0.0f, g_near[kHeads] = {-1.0f, -1.0f};
float g_test_z = 0.0f;                        // heads.test_z: a push up put on every joint whatever the hands do
char g_text[200] = "not started";
char g_where[200] = "no head palette seen yet";
std::atomic<int> g_log{0};

thread_local int tl_depth = 0;                // > 0 while the tentacle system's draw runs on this thread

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

// a point of the model through a bone's matrix (rows = axes, row 3 = the place; a point is a row vector)
void Through(uint8_t* base, uint32_t m, const float p[3], float out[3]) {
  for (int c = 0; c < 3; ++c)
    out[c] = p[0] * GuestFloat(base, m + 4u * c) + p[1] * GuestFloat(base, m + 16u + 4u * c) +
             p[2] * GuestFloat(base, m + 32u + 4u * c) + GuestFloat(base, m + kPlace + 4u * c);
}

void Say(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[HEADS] {}", what);
}

int HeadOfCount(uint32_t count) {
  if (count == static_cast<uint32_t>(dkheads::kMaxBones)) return 0;
  if (count == static_cast<uint32_t>(dkheads::kMinBones)) return 1;
  return -1;
}

// The tentacle draw hands a head to the engine: remember its table. Caller holds g_mu.
void NoteTable(uint8_t* base, uint32_t table, int head, int64_t now) {
  Note* n = nullptr;
  for (Note& k : g_notes)
    if (k.table == table) n = &k;
  if (n == nullptr) {
    n = &g_notes[g_note_next];
    g_note_next = (g_note_next + 1) % kNotes;
  }
  n->table = table;
  n->head = head;
  n->us = now;
  const uint32_t row = table + kMatrix * dkheads::kHeadBone + kPlace;
  for (uint32_t c = 0; c < 3u; ++c) n->head_place[c] = GuestFloat(base, row + 4u * c);
}

// The push of this frame for one head, worked out from the table the palette was just copied from. Caller holds g_mu.
void StepHead(uint8_t* base, uint32_t table, int head, int64_t now) {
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
  g_step_frame[head] = g_calls;
  const dkheads::Out out = dkheads::Step(in, g_set, &g_state[head]);
  for (int j = 0; j < dkheads::kChain; ++j)
    for (int c = 0; c < 3; ++c) g_off[head][j][c] = out.off[j][c];
  g_touching = out.touching ? 1 : 0;
  g_joint = out.joint;
  g_depth = out.depth;
  std::snprintf(g_where, sizeof(g_where), "head %d: root (%.1f %.1f %.1f) head (%.1f %.1f %.1f) snout (%.1f %.1f %.1f)", head,
                in.joint[0][0], in.joint[0][1], in.joint[0][2], in.joint[10][0], in.joint[10][1], in.joint[10][2],
                in.snout[0], in.snout[1], in.snout[2]);
  if (out.touched) {
    ++g_touches;
    char what[160];
    std::snprintf(what, sizeof(what), "a hand touched head %d at joint %d, %.1f units deep (touch %u)", head, out.joint,
                  out.depth, g_touches);
    Say(what);
  }
  if (out.ended) {   // b069: how far the head really went, so a wear can be read from the log alone
    char what[160];
    std::snprintf(what, sizeof(what), "head %d let go: it was pushed %.1f units at most (about %.0f cm)", head, out.peak,
                  out.peak * 2.54f);
    Say(what);
  }
}

// Right after the game's palette writer: is this a head's palette, and if so, push it.
void AfterPalette(uint8_t* base, uint32_t desc) {
  const uint32_t table = REX_LOAD_U32(desc + kDescTable);
  const uint32_t list = REX_LOAD_U32(desc + kDescList);
  uint32_t count = REX_LOAD_U32(desc + kDescCount);
  if (table == 0u || count == 0u) return;
  if (count > kPaletteMax) count = kPaletteMax;
  const uint32_t shadow = REX_LOAD_U32(kRenderContext + kShadowPtr);
  if (shadow == 0u) return;
  const int64_t now = NowUs();
  std::lock_guard<std::mutex> lock(g_mu);
  ++g_pal;
  int head = -1;
  for (const Note& n : g_notes) {
    if (n.table != table || n.us < 0 || now - n.us > kNoteFreshUs) continue;
    head = n.head;
    const uint32_t row = table + kMatrix * dkheads::kHeadBone + kPlace;
    if (GuestFloat(base, row) != n.head_place[0] || GuestFloat(base, row + 4u) != n.head_place[1] ||
        GuestFloat(base, row + 8u) != n.head_place[2])
      ++g_changed;
    if (g_hit[head]++ == 0u) Say(head == 0 ? "the first palette of the 48-bone head" : "the first palette of the 47-bone head");
    break;
  }
  if (head < 0) {
    if (g_hit[0] + g_hit[1] != 0u || list != 0u) return;   // the tables are known by address: this is another model
    head = HeadOfCount(count);
    if (head < 0) return;
    if (g_by_count++ == 0u) Say("a palette of 47 or 48 bones that is no noted head table: taken as a head");
  }
  if (list != 0u) ++g_listed;
  if (g_on != 1) return;
  if (g_step_frame[head] != g_calls || g_step_us[head] < 0 || now - g_step_us[head] > kStepAnywayUs)
    StepHead(base, table, head, now);
  bool any = false;
  for (uint32_t slot = 0; slot < count; ++slot) {
    const int bone = list != 0u ? static_cast<int>(REX_LOAD_U16(list + 2u * slot)) : static_cast<int>(slot);
    const int j = dkheads::ChainOf(bone);
    if (j < 0) continue;
    const float off[3] = {g_off[head][j][0], g_off[head][j][1], g_off[head][j][2] + g_test_z};
    if (off[0] == 0.0f && off[1] == 0.0f && off[2] == 0.0f) continue;
    const uint32_t c = shadow + kPaletteInShadow + kSlotBytes * slot;
    for (uint32_t k = 0; k < 3u; ++k) {
      const uint32_t w = c + 16u * k + 12u;
      StoreGuestFloat(base, w, GuestFloat(base, w) + off[k]);
    }
    any = true;
  }
  if (any) ++g_moved;
  // the next draw copies its palette afresh, also when its descriptor has this one's address (the cache is by address)
  REX_STORE_U32(kRenderContext + kPaletteCache, 0u);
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
  bridge_var("heads.gain", BRIDGE_F32, &g_set.gain, 1, "the head shies away this many times the overlap (b069)");
  bridge_var("heads.hold", BRIDGE_F32, &g_set.hold, 1, "seconds the head stays away after the hand leaves (b069)");
  bridge_var("heads.max_push",BRIDGE_F32, &g_set.max_push, 1, "no joint is moved further than this");
  bridge_var("heads.stiff", BRIDGE_F32, &g_set.stiff, 1, "the spring: how hard the push is followed");
  bridge_var("heads.damp", BRIDGE_F32, &g_set.damp, 1, "the spring: how fast the swing dies");
  bridge_var("heads.test_z", BRIDGE_F32, &g_test_z, 1, "test: every joint of both heads moved up by this (needs heads.on 1)");
  bridge_var("heads.calls", BRIDGE_U32, &g_calls, 0, "runs of the tentacle system's draw (sub_827357E0)");
  bridge_var("heads.seen0", BRIDGE_U32, &g_seen[0], 0, "times it handed the 48-bone head (hugin) to the engine");
  bridge_var("heads.seen1", BRIDGE_U32, &g_seen[1], 0, "... the 47-bone head (munin)");
  bridge_var("heads.pal", BRIDGE_U32, &g_pal, 0, "bone palettes the game wrote (every skinned model)");
  bridge_var("heads.pal_hit0", BRIDGE_U32, &g_hit[0], 0, "of those, from the 48-bone head's noted table");
  bridge_var("heads.pal_hit1", BRIDGE_U32, &g_hit[1], 0, "... from the 47-bone head's");
  bridge_var("heads.pal_count", BRIDGE_U32, &g_by_count, 0, "palettes taken as a head by 47 / 48 bones alone (only while no table ever matched)");
  bridge_var("heads.pal_list", BRIDGE_U32, &g_listed, 0, "head palettes that came with a bone list (a mesh part)");
  bridge_var("heads.changed", BRIDGE_U32, &g_changed, 0, "head palettes whose table had changed since the engine got it");
  bridge_var("heads.moved", BRIDGE_U32, &g_moved, 0, "head palettes pushed");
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
DECLARE_REX_FUNC(sub_8224AB18);

// The tentacle system's client draw: everything it hands to the engine while it runs is one of its models.
REX_HOOK_RAW(sub_827357E0) {
  dkheads::RegisterVars();
  ++g_calls;
  ++tl_depth;
  __imp__sub_827357E0(ctx, base);
  --tl_depth;
}

// The engine's "draw this model" (vtbl + 100): r4 = the model, r5 = its world matrix, r6 = the animation state.
REX_HOOK_RAW(sub_825E45B8) {
  if (tl_depth > 0) {
    const uint32_t state = ctx.r6.u32;
    const uint32_t inst = state != 0u ? REX_LOAD_U32(state + kStateInstance) : 0u;
    const uint32_t table = inst != 0u ? REX_LOAD_U32(inst + kInstTable) : 0u;
    const int head = table != 0u ? HeadOfCount(REX_LOAD_U16(inst + kInstCount)) : -1;
    if (head >= 0) {
      std::lock_guard<std::mutex> lock(g_mu);
      ++g_seen[head];
      NoteTable(base, table, head, NowUs());
    }
  }
  __imp__sub_825E45B8(ctx, base);
}

// The palette writer: r7 = the descriptor (table, bone list, count). The push goes onto the numbers it has just written.
REX_HOOK_RAW(sub_8224AB18) {
  const uint32_t desc = ctx.r7.u32;
  __imp__sub_8224AB18(ctx, base);
  if (desc != 0u) AfterPalette(base, desc);
}
