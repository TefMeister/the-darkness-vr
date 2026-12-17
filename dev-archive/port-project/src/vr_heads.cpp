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
#include "vr_heads_react_logic.h"
#include "vr_xr_head.h"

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

// 2026-12-17 (DRK-044 / DRK-045): what a touched head does next (vr_heads_react_logic.cpp)
constexpr int kLookFrom = 4;                  // the chain joint the look's curl starts at (bone 5): each of the six joints past it turns a sixth more, about the joint before it
constexpr float kTipMaxDeg = 60.0f;           // the head alone tips up or down to the eyes by at most this
constexpr int kClosingSteps = 4;              // the closing speed is the mean of this many steps
constexpr int64_t kShapeFreshUs = 300000;
constexpr int kViewPos = 12;                  // the view buffer's position (vr_xr_head.h: + 48 bytes)
dkreact::Settings g_react_set;
dkreact::State g_react[kHeads];
float g_tint[kHeads] = {}, g_look[kHeads] = {};
// the colour: the head's own draw colour (animation state + 32, ARGB; the surface layers are multiplied by it: the
// reader, engine-research/inbox/2026-12-17-reader-heads-colour-hiss-recipes.md A-1) is multiplied toward this one
constexpr uint32_t kStateColour = 32u;
float g_tint_col[3] = {1.0f, 0.22f, 0.12f};   // FIRST GUESS: red, a little orange (a multiply can only take colour away)
float g_test_look = 0.0f;                     // heads.test_look: both heads turned this far (0 .. 1) to Jackie, nothing touched
float g_test_tint = 0.0f;                     // heads.test_tint: this much of the colour on both heads, nothing touched
uint32_t g_tinted = 0;
int g_hiss_owed[kHeads] = {};
uint32_t g_hits = 0, g_soft = 0, g_turned = 0;
float g_speed = 0.0f;                         // heads.speed: the closing speed of the last touch or hit
float g_hand_vel[2][3] = {};                  // each hand's own speed, world units a second (NoteHand)
float g_root[kHeads][3] = {};                 // the head's root joint at the last step (the root rides with the body)
bool g_root_ok[kHeads] = {};
constexpr int64_t kVelMinUs = 2000, kVelMaxUs = 100000;   // a hand speed is taken only over a step this long
float g_closing[kHeads][kClosingSteps] = {};
int g_closing_at[kHeads] = {};
float g_look_r[kHeads][dkheads::kChain][3][3] = {};   // the look's move of each chain joint past kLookFrom: world point p -> r * p + t
float g_look_t[kHeads][dkheads::kChain][3] = {};
float g_shape[kHeads][dkheads::kChain + 1][3] = {};
int64_t g_shape_us[kHeads] = {-1, -1};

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
  {   // 2026-12-17: the head as drawn (pushed), for the fingers; and how fast a hand is closing on it
    for (int j = 0; j < dkheads::kChain; ++j)
      for (int c = 0; c < 3; ++c) g_shape[head][j][c] = in.joint[j][c] + out.off[j][c];
    for (int c = 0; c < 3; ++c) g_shape[head][dkheads::kChain][c] = in.snout[c] + out.off[dkheads::kChain - 1][c];
    g_shape_us[head] = now;
    // how fast a hand is closing on the head: the hand's own speed less the head root's (so walking and turning with
    // the Darkness out is no speed), along the line from the hand to the head's nearest joint. The head's own sway is
    // left out on purpose.
    float root_vel[3] = {0.0f, 0.0f, 0.0f};
    if (g_root_ok[head] && in.dt > 1.0e-4f)
      for (int c = 0; c < 3; ++c) root_vel[c] = (in.joint[0][c] - g_root[head][c]) / in.dt;
    for (int c = 0; c < 3; ++c) g_root[head][c] = in.joint[0][c];
    g_root_ok[head] = true;
    float closing = 0.0f;
    for (int h = 0; h < 2; ++h) {
      if (!in.hand[h]) continue;
      float d = -1.0f, way[3] = {0.0f, 0.0f, 0.0f};
      for (int j = 1; j <= dkheads::kChain; ++j) {
        const float* p = j < dkheads::kChain ? in.joint[j] : in.snout;
        const float v[3] = {p[0] - g_hand[h][0], p[1] - g_hand[h][1], p[2] - g_hand[h][2]};
        const float dj = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        if (d < 0.0f || dj < d) { d = dj; for (int c = 0; c < 3; ++c) way[c] = v[c]; }
      }
      if (d > 1.0e-3f) {
        float along = 0.0f;
        for (int c = 0; c < 3; ++c) along += (g_hand_vel[h][c] - root_vel[c]) * way[c] / d;
        closing = std::fmax(closing, along);
      }
    }
    g_closing[head][g_closing_at[head]] = closing;
    g_closing_at[head] = (g_closing_at[head] + 1) % kClosingSteps;
    // the MEAN of the last steps, not the fastest: one step's jitter between the hand's clock and the draw's read as
    // 30 units a second and more on a slow approach (the fourth run: two false hits at 0.1 m/s)
    float fastest = 0.0f;
    for (float v : g_closing[head]) fastest += v / static_cast<float>(kClosingSteps);
    const dkreact::Out re = dkreact::Step({out.touching, fastest, in.dt}, g_react_set, &g_react[head]);
    g_tint[head] = re.tint;
    const float look = std::fmin(1.0f, std::fmax(re.look, g_test_look));
    g_look[head] = look;
    if (re.hit || re.touch) {
      g_speed = re.speed;
      re.hit ? ++g_hits : ++g_soft;
      if (re.hit) ++g_hiss_owed[head];
      char what[160];
      std::snprintf(what, sizeof(what), "head %d %s: the hand came in at %.0f units a second (about %.2f m/s; a hit is %.0f or more)", head,
                    re.hit ? "was HIT: colour, look at Jackie, hiss" : "was touched: colour", re.speed, re.speed * 0.0254f,
                    g_react_set.hard_speed);
      Say(what);
    }
    // the look: the head's own line (head joint to snout) turned onto the line to Jackie's eyes, the four joints past
    // kLookFrom each a quarter more, all about that joint's place
    float rows[16];
    if (look > 0.0f && dkxr::LastView(rows)) {
      const float* hj = g_shape[head][dkheads::kChain - 1];
      float from[3], to[3];
      for (int c = 0; c < 3; ++c) {
        from[c] = g_shape[head][dkheads::kChain][c] - hj[c];
        to[c] = rows[kViewPos + c] - hj[c];
      }
      // a true curl (the first run turned every joint about ONE place and folded the neck flat): each joint past
      // kLookFrom turns one share more than the joint before it, about that joint's own (already moved) place
      // THE CURL IS LEVEL (the second run took the shortest way round, which rolled the head over on its side): the
      // neck curls about the world's up line only, and the head alone then tips up or down to the eyes.
      const int n = dkheads::kChain - 1 - kLookFrom;
      const float from_flat[3] = {from[0], from[1], 0.0f}, to_flat[3] = {to[0], to[1], 0.0f};
      float inc[3][3];
      dkreact::Turn(from_flat, to_flat, look / static_cast<float>(n), g_react_set.look_max, inc);   // a share of the whole (limited) angle
      float r[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}, t[3] = {0, 0, 0};
      for (int j = kLookFrom + 1; j < dkheads::kChain; ++j) {
        const float* q = g_shape[head][j - 1];      // the joint before, where it was
        float iq[3], d[3], nr[3][3];
        for (int c = 0; c < 3; ++c) iq[c] = inc[c][0] * q[0] + inc[c][1] * q[1] + inc[c][2] * q[2];
        for (int c = 0; c < 3; ++c) d[c] = q[c] - iq[c];
        for (int c = 0; c < 3; ++c) t[c] += r[c][0] * d[0] + r[c][1] * d[1] + r[c][2] * d[2];
        for (int c = 0; c < 3; ++c)
          for (int k = 0; k < 3; ++k) nr[c][k] = r[c][0] * inc[0][k] + r[c][1] * inc[1][k] + r[c][2] * inc[2][k];
        std::memcpy(r, nr, sizeof(r));
        std::memcpy(g_look_r[head][j], r, sizeof(r));
        std::memcpy(g_look_t[head][j], t, sizeof(t));
      }
      {   // the head's tip up or down, about the head joint where the curl has carried it
        const int hd = dkheads::kChain - 1;
        float now_dir[3], moved[3], tip[3][3], nr[3][3], nt[3];
        for (int c = 0; c < 3; ++c) {
          now_dir[c] = r[c][0] * from[0] + r[c][1] * from[1] + r[c][2] * from[2];
          moved[c] = r[c][0] * hj[0] + r[c][1] * hj[1] + r[c][2] * hj[2] + t[c];
        }
        const float to_moved[3] = {rows[kViewPos] - moved[0], rows[kViewPos + 1] - moved[1], rows[kViewPos + 2] - moved[2]};
        dkreact::Turn(now_dir, to_moved, look, kTipMaxDeg, tip);
        for (int c = 0; c < 3; ++c) {
          for (int k = 0; k < 3; ++k) nr[c][k] = tip[c][0] * r[0][k] + tip[c][1] * r[1][k] + tip[c][2] * r[2][k];
          nt[c] = tip[c][0] * t[0] + tip[c][1] * t[1] + tip[c][2] * t[2] + moved[c] -
                  (tip[c][0] * moved[0] + tip[c][1] * moved[1] + tip[c][2] * moved[2]);
        }
        std::memcpy(g_look_r[head][hd], nr, sizeof(nr));
        std::memcpy(g_look_t[head][hd], nt, sizeof(nt));
      }
    } else {
      g_look[head] = 0.0f;
    }
  }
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
    const bool looks = g_look[head] > 0.0f && j > kLookFrom;
    if (off[0] == 0.0f && off[1] == 0.0f && off[2] == 0.0f && !looks) continue;
    const uint32_t c = shadow + kPaletteInShadow + kSlotBytes * slot;
    for (uint32_t k = 0; k < 3u; ++k) {
      const uint32_t w = c + 16u * k + 12u;
      StoreGuestFloat(base, w, GuestFloat(base, w) + off[k]);
    }
    if (looks) {   // the three numbers are the rows of "model point -> world x, y, z": moved in the world by r * p + t
      const float (*r)[3] = g_look_r[head][j];
      const float* tr = g_look_t[head][j];
      float m[3][4], t[3][4];
      for (uint32_t k = 0; k < 3u; ++k)
        for (uint32_t i = 0; i < 4u; ++i) m[k][i] = GuestFloat(base, c + 16u * k + 4u * i);
      for (int k = 0; k < 3; ++k) {
        for (int i = 0; i < 4; ++i) t[k][i] = r[k][0] * m[0][i] + r[k][1] * m[1][i] + r[k][2] * m[2][i];
        t[k][3] += tr[k];
      }
      for (uint32_t k = 0; k < 3u; ++k)
        for (uint32_t i = 0; i < 4u; ++i) StoreGuestFloat(base, c + 16u * k + 4u * i, t[k][i]);
      ++g_turned;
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
  // 2026-12-17 (DRK-044 / DRK-045): the colour on a touch, the look at Jackie and the hiss on a harder hit
  bridge_var("heads.react", BRIDGE_I32, &g_react_set.on, 1, "what a touched head does besides bending away: 0 nothing, 1 the colour, 2 colour + look at Jackie + hiss on a hard hit");
  bridge_var("heads.hard_speed", BRIDGE_F32, &g_react_set.hard_speed, 1, "a hand closing at this many world units a second or more is a HIT (39 = 1 m/s)");
  bridge_var("heads.hit_window", BRIDGE_F32, &g_react_set.hit_window, 1, "a hit is judged only this many seconds after the hand came to touch");
  bridge_var("heads.rest", BRIDGE_F32, &g_react_set.rest, 1, "seconds after a hit before the same head can be hit again");
  bridge_var("heads.tint_out", BRIDGE_F32, &g_react_set.tint_out, 1, "seconds the colour takes to fade once the hand has left");
  bridge_var("heads.touch_tint", BRIDGE_F32, &g_react_set.touch_tint, 1, "the colour's strength on a touch (0 .. 1)");
  bridge_var("heads.hit_tint", BRIDGE_F32, &g_react_set.hit_tint, 1, "... on a hit");
  bridge_var("heads.look_s", BRIDGE_F32, &g_react_set.look_s, 1, "seconds a hit head keeps looking at Jackie");
  bridge_var("heads.look_in", BRIDGE_F32, &g_react_set.look_in, 1, "seconds it takes to turn to him");
  bridge_var("heads.look_out", BRIDGE_F32, &g_react_set.look_out, 1, "seconds to turn back");
  bridge_var("heads.look_max", BRIDGE_F32, &g_react_set.look_max, 1, "degrees the head is turned at most");
  bridge_var("heads.tint_r", BRIDGE_F32, &g_tint_col[0], 1, "the touch colour the head's own colour is multiplied toward: red (0 .. 1)");
  bridge_var("heads.tint_g", BRIDGE_F32, &g_tint_col[1], 1, "... green");
  bridge_var("heads.tint_b", BRIDGE_F32, &g_tint_col[2], 1, "... blue");
  bridge_var("heads.test_tint", BRIDGE_F32, &g_test_tint, 1, "test: this much of the touch colour (0 .. 1) on both heads, nothing touched");
  bridge_var("heads.test_look", BRIDGE_F32, &g_test_look, 1, "test: both heads turned this far (0 .. 1) to Jackie's eyes, nothing touched");
  bridge_var("heads.tinted", BRIDGE_U32, &g_tinted, 0, "head draws coloured so far");
  bridge_var("heads.hits", BRIDGE_U32, &g_hits, 0, "hard hits so far");
  bridge_var("heads.soft", BRIDGE_U32, &g_soft, 0, "soft touches so far");
  bridge_var("heads.speed", BRIDGE_F32, &g_speed, 0, "the closing speed the last touch or hit was judged by, world units a second");
  bridge_var("heads.tint0", BRIDGE_F32, &g_tint[0], 0, "how much of the touch colour the 48-bone head shows now (0 .. 1)");
  bridge_var("heads.tint1", BRIDGE_F32, &g_tint[1], 0, "... the 47-bone head");
  bridge_var("heads.look0", BRIDGE_F32, &g_look[0], 0, "how far the 48-bone head is turned to Jackie now (0 .. 1)");
  bridge_var("heads.look1", BRIDGE_F32, &g_look[1], 0, "... the 47-bone head");
  bridge_var("heads.turned", BRIDGE_U32, &g_turned, 0, "bone slots turned for the look so far");
  bridge_var_str("heads.where", g_where, sizeof(g_where), 0, "the last head stepped: where its root, head and snout are (world)");
  bridge_var_str("heads.text", g_text, sizeof(g_text), 0, "the heads' last event");
}

void NoteHand(int hand, const float world_pt[3]) {
  if (hand < 0 || hand > 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  const int64_t now = NowUs();
  const int64_t step = g_hand_us[hand] < 0 ? 0 : now - g_hand_us[hand];
  if (step >= kVelMinUs) {   // a second call in the same game step (the game runs two player characters) changes nothing
    for (int c = 0; c < 3; ++c) {
      g_hand_vel[hand][c] = step <= kVelMaxUs ? (world_pt[c] - g_hand[hand][c]) / (static_cast<float>(step) * 1.0e-6f) : 0.0f;
      g_hand[hand][c] = world_pt[c];
    }
    g_hand_us[hand] = now;
  } else if (g_hand_us[hand] < 0) {
    for (int c = 0; c < 3; ++c) g_hand[hand][c] = world_pt[c];
    g_hand_us[hand] = now;
  }
}

bool Shape(int head, float joint[12][3]) {
  if (head < 0 || head >= kHeads) return false;
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_on != 1 || g_shape_us[head] < 0 || NowUs() - g_shape_us[head] > kShapeFreshUs) return false;
  std::memcpy(joint, g_shape[head], sizeof(g_shape[head]));
  return true;
}

float Tint(int head) {
  if (head < 0 || head >= kHeads) return 0.0f;
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_on != 1 || g_shape_us[head] < 0 || NowUs() - g_shape_us[head] > kShapeFreshUs) return 0.0f;
  return g_tint[head];
}

int TakeHisses(int head) {
  if (head < 0 || head >= kHeads) return 0;
  std::lock_guard<std::mutex> lock(g_mu);
  const int n = g_hiss_owed[head];
  g_hiss_owed[head] = 0;
  return n;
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
  uint32_t colour_at = 0u, colour_old = 0u;
  if (tl_depth > 0) {
    const uint32_t state = ctx.r6.u32;
    const uint32_t inst = state != 0u ? REX_LOAD_U32(state + kStateInstance) : 0u;
    const uint32_t table = inst != 0u ? REX_LOAD_U32(inst + kInstTable) : 0u;
    const int head = table != 0u ? HeadOfCount(REX_LOAD_U16(inst + kInstCount)) : -1;
    if (head >= 0) {
      std::lock_guard<std::mutex> lock(g_mu);
      const int64_t now_us = NowUs();
      ++g_seen[head];
      NoteTable(base, table, head, now_us);
      // 2026-12-17 (DRK-044): the touch colour, on this draw only (the engine copies the state; ours is put back below)
      const bool fresh = g_on == 1 && g_step_us[head] >= 0 && now_us - g_step_us[head] < kShapeFreshUs;
      const float t = std::fmin(1.0f, std::fmax(fresh ? g_tint[head] : 0.0f, g_test_tint));
      const uint32_t old = REX_LOAD_U32(state + kStateColour);
      if (t > 0.0f && (old >> 24) == 0xFFu) {   // alpha under 255 would switch the draw to see-through: left alone
        uint32_t now = 0xFF000000u;
        for (int c = 0; c < 3; ++c) {
          const uint32_t shift = 16u - 8u * static_cast<uint32_t>(c);
          const float v = static_cast<float>((old >> shift) & 0xFFu) * (1.0f - t * (1.0f - g_tint_col[c]));
          now |= static_cast<uint32_t>(v < 0.0f ? 0.0f : v > 255.0f ? 255.0f : v) << shift;
        }
        REX_STORE_U32(state + kStateColour, now);
        colour_at = state + kStateColour;
        colour_old = old;
        ++g_tinted;
      }
    }
  }
  __imp__sub_825E45B8(ctx, base);
  if (colour_at != 0u) REX_STORE_U32(colour_at, colour_old);
}

// The palette writer: r7 = the descriptor (table, bone list, count). The push goes onto the numbers it has just written.
REX_HOOK_RAW(sub_8224AB18) {
  const uint32_t desc = ctx.r7.u32;
  __imp__sub_8224AB18(ctx, base);
  if (desc != 0u) AfterPalette(base, desc);
}
