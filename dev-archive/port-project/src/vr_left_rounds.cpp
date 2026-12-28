// The Darkness VR: loose ammunition seen in the left hand (2026-12-28, DRK-069, port b140). What and where:
// vr_left_rounds_logic.h; the reading: engine-research/2026-12-28-reader-shells-and-clips-in-the-hand.md [inferred-static].
//
// The drawn player has THREE held-item records: A the right gun, B the left one, C (ClientData + 10128) for something else
// again, empty in ordinary play. Both drawers ask about C whenever its model number is not 0. So while loose rounds are in the
// left hand the piece's number is written there at the question about A, a moment before C is looked at (the drawn copy is
// made anew every frame).
// The pieces are "multitrimesh" models: drawn as many times as the draw's own state says, at the places it points to (state
// + 64 = a block with the matrices at + 36, + 32 = the first, + 36 = how many), and NOT drawn at all without it. The game
// draws its flying cases just so (sub_826ED438); Placed() does the same.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "vr_gun_model.h"
#include "vr_gun_table.h"
#include "vr_hand_reload.h"
#include "vr_left_rounds.h"
#include "vr_left_rounds_logic.h"

DECLARE_REX_FUNC(sub_82342F50);   // r3 = the level's list, r4 = a model's name, r5 = 1: its number, 0 = not on it
DECLARE_REX_FUNC(sub_8228E4C0);   // r3 = the drawer's store, r4 = how many matrices, r5 = r6 = 0: a block for this picture, or 0

namespace {

constexpr uint32_t kRecordC = 10128u, kModel = 42u, kAttach = 50u, kBone = 59u;
constexpr uint8_t kLeftAttach = 1u, kLeftBone = 23u;                // the left hand, as for record B (vr_left_mag_logic.h)
constexpr uint32_t kAskC[2] = {0x821683FCu, 0x8212B040u};           // where sub_82165D20 and sub_82129D90 ask about record C
constexpr uint32_t kPlayerVtable = 0x82061FE0u;                     // the same number as in vr_one_gun.cpp
constexpr uint32_t kObjWorld = 636u, kWorldMap = 432u;
constexpr uint32_t kEngineStore = 164u, kBlockPlaces = 36u;
constexpr uint32_t kStateFirst = 32u, kStateCount = 36u, kStateBlock = 64u;
constexpr uint32_t kFrameBytes = 320u, kStackAlignMask = ~0xFu, kNameAt = 192u, kNameRoom = 96u;
constexpr uint32_t kAskAgainTicks = 90u;                            // 3 s: a new level has a list of its own
constexpr int kLogMax = 60;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_LEFT_ROUNDS"); return e ? std::atoi(e) : 1; }();
float g_tune[3] = {0, 0, 0}, g_size = 1.0f;
int32_t g_force = 0;                      // rounds.force: this many are shown whatever is held (a picture)
std::atomic<int32_t> g_number{0};
std::atomic<int> g_gun{-1};               // the gun the number was asked for
uint32_t g_cd = 0;                        // the drawn ClientData record C was lent on
uint32_t g_wrote = 0, g_ticks = 0;
int32_t g_number_shown = 0, g_n_shown = 0;
uint32_t g_lends = 0, g_draws = 0, g_no_block = 0, g_games = 0;
char g_text[200] = "nothing yet";
int g_log = 0;

void Store(uint8_t* base, uint32_t at, float f) {
  uint32_t bits;
  std::memcpy(&bits, &f, sizeof(bits));
  REX_STORE_U32(at, bits);
}
float Load(uint8_t* base, uint32_t at) {
  const uint32_t bits = REX_LOAD_U32(at);
  float f;
  std::memcpy(&f, &bits, sizeof(f));
  return f;
}
void Say() {
  if (g_log < kLogMax) { ++g_log; REXGPU_INFO("[ROUNDS] {}", g_text); }
}

const dkrounds::Loose* Now() {
  const int gun = dkgunmodel::HeldGun(nullptr);
  return gun >= 0 ? dkrounds::LooseOf(dkgt::At(gun).file) : nullptr;
}
bool Wanted() { return g_on == 1 && g_number.load() > 0 && Now() != nullptr && (g_force > 0 || dkreload::LooseAmmoInHand()); }

}  // namespace

namespace dkrounds {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("rounds.on", BRIDGE_I32, &g_on, 1, "1 = shells and clips are seen in the left hand on the way to the gun");
  bridge_var("rounds.x", BRIDGE_F32, &g_tune[0], 1, "them moved along the hand's barrel line (world units, about an inch)");
  bridge_var("rounds.y", BRIDGE_F32, &g_tune[1], 1, "... sideways");
  bridge_var("rounds.z", BRIDGE_F32, &g_tune[2], 1, "... up the handle");
  bridge_var("rounds.size", BRIDGE_F32, &g_size, 1, "times their size");
  bridge_var("rounds.force", BRIDGE_I32, &g_force, 1, "test: show this many whatever is held (0 = off)");
  bridge_var("rounds.number", BRIDGE_I32, &g_number_shown, 0, "the piece's number on this level's list (0 = this gun has none, or not on it)");
  bridge_var("rounds.n", BRIDGE_I32, &g_n_shown, 0, "how many were drawn last");
  bridge_var("rounds.lends", BRIDGE_U32, &g_lends, 0, "draws for which the third held record was lent the piece");
  bridge_var("rounds.draws", BRIDGE_U32, &g_draws, 0, "... and its places given");
  bridge_var("rounds.no_block", BRIDGE_U32, &g_no_block, 0, "... and no room for its places: nothing drawn");
  bridge_var("rounds.games", BRIDGE_U32, &g_games, 0, "times the third record held something of the game's: left alone");
  bridge_var_str("rounds.text", g_text, sizeof(g_text), 0, "the last thing that happened");
}

void GameTick(PPCContext& ctx, uint8_t* base, uint32_t character) {
  RegisterVars();
  const int gun = dkgunmodel::HeldGun(nullptr);
  if (g_on != 1 || (gun == g_gun.load() && ++g_ticks % kAskAgainTicks != 0u)) return;
  const Loose* l = Now();
  int32_t n = 0;
  if (l != nullptr) {
    const uint32_t world = REX_LOAD_U32(character + kObjWorld), map = world != 0u ? REX_LOAD_U32(world + kWorldMap) : 0u;
    if (map == 0u) return;
    const PPCContext saved = ctx;
    const uint32_t frame = (ctx.r1.u32 - kFrameBytes) & kStackAlignMask, at = frame + kNameAt;
    REX_STORE_U32(frame, ctx.r1.u32);   // back chain
    for (uint32_t i = 0; i < kNameRoom; ++i) {
      REX_STORE_U8(at + i, static_cast<uint8_t>(l->model[i]));
      if (l->model[i] == 0) break;
    }
    ctx.r1.u64 = frame;
    ctx.r3.u64 = map;
    ctx.r4.u64 = at;
    ctx.r5.u64 = 1u;
    sub_82342F50(ctx, base);
    n = ctx.r3.s32;
    const auto fpscr = ctx.fpscr;       // the host's rounding state as it is now
    ctx = saved;
    ctx.fpscr = fpscr;
  }
  if (gun != g_gun.load() || n != g_number.load()) {
    if (l != nullptr) { std::snprintf(g_text, sizeof(g_text), "%s: '%s' = number %d", dkgt::At(gun).name, l->model, n); Say(); }
  }
  g_number.store(n > 0 && n < 0x10000 ? n : 0);
  g_number_shown = n;
  g_gun.store(gun);
}

void AtAsk(uint8_t* base, uint32_t cd) {
  const uint32_t at = cd + kRecordC + kModel, now = REX_LOAD_U16(at);
  if (Wanted()) {
    const uint32_t n = static_cast<uint32_t>(g_number.load());
    if (now != 0u && !(cd == g_cd && now == g_wrote)) { ++g_games; return; }
    REX_STORE_U8(cd + kRecordC + kAttach, kLeftAttach);
    REX_STORE_U8(cd + kRecordC + kBone, kLeftBone);
    REX_STORE_U16(at, static_cast<uint16_t>(n));
    g_cd = cd;
    g_wrote = n;
    ++g_lends;
  } else if (g_wrote != 0u && cd == g_cd) {
    if (now == g_wrote) REX_STORE_U16(at, 0u);
    g_wrote = 0;
  }
}

bool IsOurs(uint8_t* base, uint32_t record, uint32_t from) {
  return g_wrote != 0u && (from == kAskC[0] || from == kAskC[1]) && record == g_cd + kRecordC && REX_LOAD_U32(g_cd) == kPlayerVtable &&
         REX_LOAD_U16(record + kModel) == g_wrote;
}

void Placed(PPCContext& ctx, uint8_t* base, uint32_t engine, uint32_t state, uint32_t item) {
  const Loose* l = Now();
  if (ctx.r3.u32 == 0u) return;
  const int n = l == nullptr ? 0 : Shown(l->most, l->a_clip, g_force > 0 ? g_force : dkreload::GoesIn());
  uint32_t block = 0;
  if (n > 0 && engine != 0u && state != 0u && item != 0u) {
    const PPCContext saved = ctx;
    ctx.r3.u64 = engine;
    ctx.ctr.u64 = REX_LOAD_U32(REX_LOAD_U32(engine) + kEngineStore);
    REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
    ctx.r4.u64 = static_cast<uint32_t>(n);
    ctx.r5.u64 = 0u;
    ctx.r6.u64 = 0u;
    sub_8228E4C0(ctx, base);
    block = ctx.r3.u32;
    const auto fpscr = ctx.fpscr;
    ctx = saved;
    ctx.fpscr = fpscr;
  }
  const uint32_t places = block != 0u ? REX_LOAD_U32(block + kBlockPlaces) : 0u;
  if (places == 0u) { ++g_no_block; ctx.r3.u64 = 0u; return; }   // no places = nothing drawn
  float hand[16];
  for (uint32_t i = 0; i < 16u; ++i) hand[i] = Load(base, item + 4u * i);
  for (int k = 0; k < n; ++k) {
    float at[3], m[16];
    SpotOf(*l, k, n, at);
    for (int i = 0; i < 3; ++i) at[i] += g_tune[i];
    MatrixOf(hand, at, l->size * g_size, m);
    for (uint32_t i = 0; i < 16u; ++i) Store(base, places + 64u * static_cast<uint32_t>(k) + 4u * i, m[i]);
  }
  REX_STORE_U32(state + kStateBlock, block);
  REX_STORE_U32(state + kStateFirst, 0u);
  REX_STORE_U32(state + kStateCount, static_cast<uint32_t>(n));
  g_n_shown = n;
  if (g_draws++ == 0u) {
    std::snprintf(g_text, sizeof(g_text), "first draw: %d of number %u, the hand at %.1f %.1f %.1f", n, g_wrote, hand[12], hand[13], hand[14]);
    Say();
  }
}

}  // namespace dkrounds
