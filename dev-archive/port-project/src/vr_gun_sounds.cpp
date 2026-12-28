// The Darkness VR: the sounds of working a gun by hand (2026-12-28, DRK-079, port b135; Tefa: "guns have no sounds to go with all the
// weapon interactions - racking, reloading, inserting the mag").
//
// The game's reload sounds hang on its reload animation, which the hand reload never runs. Which sound the game plays at which step of
// which gun, and how a sound is played by name, is read in engine-research/2026-12-28-reader-reload-sounds.md [inferred-static; names and times
// measured]. The game has nothing for the pistols, the revolver and the SMG: theirs are the nearest of its own.
// - A name gets its number from the level's list (sub_82343BA0), closed after loading. A name that is not on it can be given a number
//   with the list open for that moment, but it stays silent: its sound was not loaded [verified-live 2026-12-28, simulator, two names,
//   10 plays each, dk_sounds.py]. So a step names a second sound for the levels that lack the first ("first|second").
// - With no place of its own in the bank (the dry click) it is heard in the middle; the others come from the gun hand.
// - Played by the server world's +728 at the player, moved to the gun hand; every client hears it, no enemy is told.
// Any thread may Want() a step; the game's own tick plays it.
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

#include "vr_gun_model.h"
#include "vr_gun_sounds.h"
#include "vr_gun_sounds_logic.h"
#include "vr_gun_table.h"

DECLARE_REX_FUNC(sub_82343BA0);   // r3 = the level's list, r4 = a name: its number, 0 = not known

namespace {

constexpr uint32_t kObjWorld = 636u, kObjSoundId = 368u, kObjPlace = 128u;
constexpr uint32_t kWorldMap = 432u, kWorldPlay = 728u, kMapFlags = 24u, kListClosed = 1u;
constexpr uint32_t kPlayAtObject = 0x824132D0u;   // what +728 is in a server's world; in a client's it reads messages
constexpr uint32_t kFrameBytes = 320u, kStackAlignMask = ~0xFu, kVecA = 160u, kVecB = 176u, kNameAt = 192u, kNameRoom = 96u;
constexpr uint32_t kStackVec = 84u, kStackZero = 92u;
constexpr uint32_t kImageFrom = 0x82000000u, kImageTo = 0x83000000u;
constexpr float kFarthest = 120.0f;       // world units: a hand's place farther from him than this is stale
constexpr int kLogMax = 200, kMostAtOnce = 3;
constexpr int32_t kNoNumber = 0;

struct Voice { const char* file; const char* say[dksound::kSteps]; };   // out, in, back, home, dry
const Voice kVoices[] = {
    {"gun_1911.xmd", {"$fol_wea_handl_03_03:,,64", "$fol_wea_auto_02:,,64,400", "$fol_wea_handl_03_04:40", "$fol_wea_handl_03_01", nullptr}},
    {"gun_50cal.xmd", {"$fol_wea_handl_03_03:,,64", "$fol_wea_auto_02:,,64,400", "$fol_wea_handl_03_04:40", "$fol_wea_handl_03_01", nullptr}},
    {"gun_so2.xmd", {"$fol_wea_handl_03_03:,,64", "$fol_wea_auto_02:,,64,400", "$fol_wea_handl_03_04:40", "$fol_wea_handl_03_01", nullptr}},
    {"gun_revolver_01.xmd", {"3@$fol_wea_handl_04_10:50,250", "$fol_wea_sgload_003:50,120,,256|wp_riflereload_in", nullptr, nullptr, nullptr}},
    {"gun_mauser_01.xmd", {nullptr, "wp_riflereload_in", "wp_riflereload_cock", "$fol_wea_handl_03_01", nullptr}},
    {"smg.xmd", {"$fol_wea_auto_01:,,64,400", "$fol_wea_auto_02:,,64,400", "$fol_wea_handl_03_04:40", "$fol_wea_handl_03_01", nullptr}},
    {"shg_combat.xmd", {nullptr, "$fol_wea_sgload_003:50,120,,256|wp_riflereload_in", "wp_rel_sgcom_003", "wp_rel_sgcom_004", nullptr}},
    {"shg_riot.xmd", {"wp_rel_sgriot_001", "wp_rel_sgriot_003", "wp_rel_sgriot_004", nullptr, nullptr}},
    {"ass_automatic.xmd", {"$fol_wea_auto_01:,,64,400", "$fol_wea_auto_02:,,64,400", "wp_riflereload_cock", nullptr, nullptr}},
    {"ass_tactical.xmd", {"$wp_pickup2_aut_03:,,128", "$wp_pickup2_tact_01:,,128", "wp_riflereload_cock", nullptr, nullptr}},
    {"ww1_rifle_01.xmd", {"wp_riflereload_out", "wp_riflereload_in", "wp_riflereload_cock", nullptr, nullptr}},
};
const char* const kDryName = "wp_dryfire_01";     // the game's for every gun
const char* const kStepName[dksound::kSteps] = {"out", "in", "back", "home", "dry"};

int32_t g_on = [] { const char* e = std::getenv("DK_VR_SOUNDS"); return e ? std::atoi(e) : 1; }();
float g_loud = 1.0f, g_test_side = 0.0f;
char g_try[96] = "wp_dryfire_01";
int32_t g_open = 0, g_try_now = 0, g_ask_all = 0, g_number = 0, g_closed = -1;
uint32_t g_table = 0, g_entry = 0, g_ticks = 0;
uint32_t g_played = 0, g_opened = 0, g_none = 0, g_no_world = 0, g_by_step[dksound::kSteps] = {};
char g_text[200] = "nothing yet";
int g_log = 0;

std::atomic<uint32_t> g_want[dksound::kSteps];
std::atomic<float> g_hand[3];
std::atomic<bool> g_hand_ok{false};
dksound::Stroke g_stroke;                 // the hand thread's
bool g_pulled = false;                    // the pad thread's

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

const char* NameOf(int gun, int step) {
  if (step == dksound::kDry) return kDryName;
  if (gun < 0) return nullptr;
  for (const Voice& v : kVoices)
    if (std::strcmp(v.file, dkgt::At(gun).file) == 0) return v.say[step];
  return nullptr;
}

// The name's number in this level; `open` = also when it was not asked for while loading. ctx is the caller's to put back.
int32_t Number(PPCContext& ctx, uint8_t* base, uint32_t frame, uint32_t map, const char* name, bool open) {
  const uint32_t at = frame + kNameAt;
  for (uint32_t i = 0; i < kNameRoom; ++i) {
    const char c = i + 1u < kNameRoom ? name[i] : 0;
    REX_STORE_U8(at + i, static_cast<uint8_t>(c));
    if (c == 0) break;
  }
  const uint32_t flags = REX_LOAD_U32(map + kMapFlags);
  g_closed = static_cast<int32_t>(flags & kListClosed);
  auto ask = [&] {
    ctx.r1.u64 = frame;
    ctx.r3.u64 = map;
    ctx.r4.u64 = at;
    sub_82343BA0(ctx, base);
    return ctx.r3.s32;
  };
  int32_t n = ask();
  if (n == 0 && open && (flags & kListClosed) != 0u) {
    REX_STORE_U32(map + kMapFlags, flags & ~kListClosed);
    n = ask();
    REX_STORE_U32(map + kMapFlags, flags);
    if (n > 0) ++g_opened;
  }
  return n;
}

bool ServerWorld(uint8_t* base, uint32_t world) {
  if (world == 0u) return false;
  g_table = REX_LOAD_U32(world);
  g_entry = g_table >= kImageFrom && g_table < kImageTo ? REX_LOAD_U32(g_table + kWorldPlay) : 0u;
  return g_entry == kPlayAtObject && REX_LOAD_U32(world + kWorldMap) != 0u;
}

void Play(PPCContext& ctx, uint8_t* base, uint32_t object, const char* name, const char* why) {
  const uint32_t world = REX_LOAD_U32(object + kObjWorld);
  const PPCContext saved = ctx;
  const uint32_t frame = (ctx.r1.u32 - kFrameBytes) & kStackAlignMask;
  REX_STORE_U32(frame, ctx.r1.u32);   // back chain
  char one[kNameRoom];
  float louder = 1.0f;                   // "3@name" = three times as loud as the game made it
  if (name[0] >= '0' && name[0] <= '9' && std::strchr(name, '@') != nullptr) {
    louder = std::strtof(name, nullptr);
    name = std::strchr(name, '@') + 1;
  }
  int32_t n = kNoNumber;
  for (const char* at = name; n == kNoNumber && at != nullptr && *at != 0;) {   // the first of "a|b" this level has
    const char* bar = std::strchr(at, '|');
    std::snprintf(one, sizeof(one), "%.*s", static_cast<int>(bar != nullptr ? bar - at : static_cast<long long>(std::strlen(at))), at);
    n = Number(ctx, base, frame, REX_LOAD_U32(world + kWorldMap), one, g_open == 1);
    at = bar != nullptr ? bar + 1 : nullptr;
  }
  g_number = n;
  float off[3] = {0, 0, 0};
  if (g_hand_ok.load()) {
    float far2 = 0.0f;
    for (uint32_t i = 0; i < 3u; ++i) {
      off[i] = g_hand[i].load() - Load(base, object + kObjPlace + 4u * i);
      far2 += off[i] * off[i];
    }
    if (!(far2 < kFarthest * kFarthest)) off[0] = off[1] = off[2] = 0.0f;
  }
  if (n > 0) {
    for (uint32_t i = 0; i < 3u; ++i) {
      Store(base, frame + kVecA + 4u * i, off[i] + (i == 0u ? g_test_side : 0.0f));
      REX_STORE_U32(frame + kVecB + 4u * i, 0u);
    }
    REX_STORE_U32(frame + kStackVec, frame + kVecA);
    REX_STORE_U32(frame + kStackZero, 0u);
    ctx.r1.u64 = frame;
    ctx.r3.u64 = world;
    ctx.r4.u64 = REX_LOAD_U16(object + kObjSoundId);
    ctx.r5.u64 = static_cast<uint32_t>(n);
    ctx.r6.u64 = 0u;
    ctx.r7.u64 = 0u;
    ctx.r8.u64 = 0u;
    ctx.r9.s64 = -1;
    ctx.r10.u64 = frame + kVecB;
    ctx.f1.f64 = g_loud * louder;
    ctx.ctr.u64 = REX_LOAD_U32(REX_LOAD_U32(world) + kWorldPlay);
    REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
    ++g_played;
  } else {
    ++g_none;
  }
  const auto fpscr = ctx.fpscr;        // the host's rounding state as it is now
  ctx = saved;
  ctx.fpscr = fpscr;
  std::snprintf(g_text, sizeof(g_text), "%s: '%s' = number %d, %.0f %.0f %.0f from him", why, one, n, off[0], off[1], off[2]);
  if (g_log < kLogMax) { ++g_log; REXGPU_INFO("[SOUND] {}", g_text); }
}

// a check: the number of every name of the table, the list closed and then open for the moment
void AskAll(PPCContext& ctx, uint8_t* base, uint32_t object) {
  const uint32_t world = REX_LOAD_U32(object + kObjWorld);
  const PPCContext saved = ctx;
  const uint32_t frame = (ctx.r1.u32 - kFrameBytes) & kStackAlignMask, map = REX_LOAD_U32(world + kWorldMap);
  REX_STORE_U32(frame, ctx.r1.u32);
  for (const Voice& v : kVoices)
    for (int s = 0; s < dksound::kSteps; ++s) {
      const char* name = s == dksound::kDry ? kDryName : v.say[s];
      if (name == nullptr) continue;
      char one[kNameRoom];
      std::snprintf(one, sizeof(one), "%s", std::strchr(name, '@') != nullptr ? std::strchr(name, '@') + 1 : name);
      for (char* at = one; at != nullptr;) {
        char* bar = std::strchr(at, '|');
        if (bar != nullptr) *bar = 0;
        const int32_t n = Number(ctx, base, frame, map, at, false);
        REXGPU_INFO("[SOUND] ask {} {} '{}': number {} (list closed {})", v.file, kStepName[s], at, n, g_closed);
        at = bar != nullptr ? bar + 1 : nullptr;
      }
    }
  const auto fpscr = ctx.fpscr;
  ctx = saved;
  ctx.fpscr = fpscr;
}

}  // namespace

namespace dksound {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("sound.on", BRIDGE_I32, &g_on, 1, "1 = working the gun by hand is heard (magazine, slide, bolt, pump, dry trigger)");
  bridge_var("sound.loud", BRIDGE_F32, &g_loud, 1, "how loud, 1 = as the game made them (0 to 16)");
  bridge_var_str("sound.try", g_try, sizeof(g_try), 1, "test: a sound's name ...");
  bridge_var("sound.try_now", BRIDGE_I32, &g_try_now, 1, "... write 1 to play it once");
  bridge_var("sound.side", BRIDGE_F32, &g_test_side, 1, "test: world units added along the world's x, to hear the side change");
  bridge_var("sound.open", BRIDGE_I32, &g_open, 1, "test: 1 = a name the level did not load gets a number all the same (silent so far)");
  bridge_var("sound.ask_all", BRIDGE_I32, &g_ask_all, 1, "test: write 1: the number of every name of the table goes to the log");
  bridge_var("sound.closed", BRIDGE_I32, &g_closed, 0, "1 = the level's list of names was closed at the last ask");
  bridge_var("sound.number", BRIDGE_I32, &g_number, 0, "the last name's number (0 = this level has none of them)");
  bridge_var("sound.played", BRIDGE_U32, &g_played, 0, "sounds played");
  bridge_var("sound.opened", BRIDGE_U32, &g_opened, 0, "names that needed the list opened");
  bridge_var("sound.none", BRIDGE_U32, &g_none, 0, "names without a number: nothing played");
  bridge_var("sound.no_world", BRIDGE_U32, &g_no_world, 0, "his ticks in a world that is no server's: left alone");
  bridge_var("sound.ticks", BRIDGE_U32, &g_ticks, 0, "his ticks in a server's world: where a sound can be played");
  bridge_var("sound.table", BRIDGE_U32, &g_table, 0, "the last world's function table");
  bridge_var("sound.entry", BRIDGE_U32, &g_entry, 0, "... its play function (0x824132D0 = 2185310928 in a server's)");
  bridge_var("sound.n_out", BRIDGE_U32, &g_by_step[kOut], 0, "magazines heard going out");
  bridge_var("sound.n_in", BRIDGE_U32, &g_by_step[kIn], 0, "... going in");
  bridge_var("sound.n_back", BRIDGE_U32, &g_by_step[kBack], 0, "slides, bolts, pumps heard going back");
  bridge_var("sound.n_home", BRIDGE_U32, &g_by_step[kHome], 0, "... coming home");
  bridge_var("sound.n_dry", BRIDGE_U32, &g_by_step[kDry], 0, "dry triggers");
  bridge_var_str("sound.text", g_text, sizeof(g_text), 0, "the last one");
}

void Want(Step step) { g_want[step].fetch_add(1); }

void Slide(bool gun_held, float part, const float hand[3]) {
  if (!gun_held) { g_stroke = Stroke{}; return; }
  for (int i = 0; i < 3; ++i) g_hand[i].store(hand[i]);
  g_hand_ok.store(true);
  const Stroke::Said said = g_stroke.Step(part);
  if (said == Stroke::kWentBack) Want(kBack);
  if (said == Stroke::kWentHome) Want(kHome);
}

void Trigger(bool pulled, bool held_back) {
  if (pulled && !g_pulled && held_back) Want(kDry);
  g_pulled = pulled;
}

void GameTick(PPCContext& ctx, uint8_t* base, uint32_t character) {
  RegisterVars();
  if (!ServerWorld(base, REX_LOAD_U32(character + kObjWorld))) { ++g_no_world; return; }   // left for his other copy
  ++g_ticks;
  if (g_ask_all == 1) { g_ask_all = 0; AskAll(ctx, base, character); }
  if (g_try_now == 1) { g_try_now = 0; Play(ctx, base, character, g_try, "a try"); }
  const int gun = dkgunmodel::HeldGun(nullptr);
  int left = kMostAtOnce;
  for (int s = 0; s < kSteps; ++s) {
    if (g_want[s].exchange(0) == 0u || g_on != 1) continue;   // more than one of a kind in a tick is one sound
    ++g_by_step[s];
    const char* name = NameOf(gun, s);
    if (name != nullptr && left-- > 0) Play(ctx, base, character, name, kStepName[s]);
  }
}

}  // namespace dksound
