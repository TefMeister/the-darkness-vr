// The Darkness VR: the Darkness speaking costs frames (2027-01-01, DRK-105). Tefa: "when the Darkness speaks and the
// screen changes the effects, the framerate dropped significantly. is there a way to turn off these effects and just dim
// the whole picture with Vignette at the corners, maybe stylized vignette with barbed tentacles moving at the side of
// view or something custom that doesn't attack frame rate?"
//
// WHAT THE GAME DOES [inferred-static 2027-01-01, nothing of it seen in the game yet]:
//   The player's client data (player object +396) holds an AMOUNT at +4376 (0..1) and a flag byte at +7264.
//   sub_821A65D8 (r3 = the client data), once a game tick: bit 1 of the flags set = the amount rises (a rate at
//   0x82A48E40); bit 0 alone = it holds; neither = it falls. The respawn reset sub_821A38C0 clears it.
//   The client screen pass sub_821570E8 reads both (two sites, 0x82159100 and a twin) and, when the amount is above a
//   small number, adds a full-screen pass with the shader XREngine_RadialBlurInvert, its strength the amount.
//   The player's template names a colour table for it: DARKNESSVOICE_CC = cc_darknessvoice, and DARKNESSVOICEMIN 0.2.
//   That this amount IS "the Darkness speaks" is [hypothesis] until a run shows it rise during a speech: fx.voice_seen.
//
// WHAT THIS FILE DOES
//   fx.voice_seen / fx.voice_flags   the game's amount and flags, as the game left them on the last tick
//   fx.voice_force 1                 testing: holds the "rising" flag up, so the effect can be measured anywhere
//   fx.voice_off 1                   the game's effect is not drawn: for the length of the screen pass the amount and the
//                                    two flag bits read 0, then they are put back (the game's own state is not changed)
//   veil.on  -1 = our dark frame shows while the game's effect is switched off and the amount is above 0 (the default),
//             0 = never, 1 = always (to look at it)
//   veil.dist / veil.tangent / veil.from / veil.roll / veil.roll_s / veil.breath   where it hangs and how it moves
// The frame is SDK patch 29's second picture, fixed to the head (rex_xr_veil). At full strength it is never drawn
// again: it moves by its pose only. The fade steps through dkveil::kLevels strengths, one small upload each.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include "vr_veil_logic.h"
#include "vr_voice_fx.h"

DECLARE_REX_FUNC(sub_821A65D8);
DECLARE_REX_FUNC(sub_821570E8);

namespace {

constexpr uint32_t kCdVoiceAmount = 4376u, kCdVoiceFlags = 7264u;
constexpr uint32_t kFlagHold = 0x1u, kFlagRise = 0x2u;
constexpr int kSide = 512;                 // the frame's picture, pixels each way
constexpr double kFreshS = 0.5;            // a tick older than this: the client data is not trusted any more
constexpr double kStaleHideS = 0.4;        // no screen pass for this long: the frame is taken down (menus, loading)
constexpr int kWatchMs = 100;
constexpr uint32_t kLogLimit = 12u;

int32_t FromEnv(const char* name, int32_t otherwise) {
  const char* e = std::getenv(name);
  return e && e[0] ? std::atoi(e) : otherwise;
}

int32_t g_off = FromEnv("DK_VR_VOICE_OFF", 0);
int32_t g_force = 0;
float g_seen = 0.0f;
uint32_t g_flags_seen = 0, g_ticks = 0, g_hidden_draws = 0, g_rises = 0;

int32_t g_veil_on = -1;
float g_dist = 2.0f, g_tangent = 1.8f, g_from = 1.7f, g_roll = 3.0f, g_roll_s = 11.0f, g_breath = 0.02f;
uint32_t g_uploads = 0, g_refused = 0;
int32_t g_level = 0;

std::atomic<uint32_t> g_cd{0};
std::atomic<double> g_tick_at{0.0}, g_frame_at{0.0};
std::atomic<bool> g_forced_bit{false};
std::mutex g_veil_mu;
bool g_veil_up = false;

double Now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

float Float(uint8_t* base, uint32_t at) {
  const uint32_t bits = REX_LOAD_U32(at);
  float f;
  std::memcpy(&f, &bits, sizeof(f));
  return f;
}

void SetFloat(uint8_t* base, uint32_t at, float f) {
  uint32_t bits;
  std::memcpy(&bits, &f, sizeof(bits));
  REX_STORE_U32(at, bits);
}

using VeilFn = int (*)(const uint8_t*, uint32_t, uint32_t, const float*, float, float, int);
VeilFn Veil() {
  static const VeilFn fn = [] {
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    VeilFn f = gpu ? reinterpret_cast<VeilFn>(reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_veil"))) : nullptr;
    REXGPU_INFO("[VOICE] the dark frame {}", f ? "on (rex_xr_veil, SDK patch 29)" : "NOT in this SDK build: nothing is shown in its place");
    return f;
  }();
  return fn;
}

void HideLocked() {
  if (!g_veil_up) return;
  if (const VeilFn f = Veil()) f(nullptr, 0, 0, nullptr, 0.0f, 0.0f, 0);
  g_veil_up = false;
  g_level = 0;
}

// Once per screen pass (so once per eye's frame; everything here goes by the clock). amount = the game's own.
void VeilFrame(float amount) {
  const VeilFn f = Veil();
  if (!f) return;
  static std::vector<float> cov;
  static std::vector<uint8_t> px;
  static dkveil::Look look;
  std::lock_guard<std::mutex> lock(g_veil_mu);
  const bool want = g_veil_on == 1 || (g_veil_on == -1 && g_off == 1 && amount > 0.001f);
  if (!want) {
    HideLocked();
    return;
  }
  const float a = g_veil_on == 1 ? 1.0f : amount;
  const int level = dkveil::LevelFor(a);
  const uint8_t* fresh = nullptr;
  if (level != g_level) {
    if (cov.empty()) dkveil::DrawTentacles(look, kSide, &cov);
    dkveil::DrawVeil(look, kSide, cov, level, &px);
    fresh = px.data();
    g_level = level;
    ++g_uploads;
  }
  const double t = Now();
  const float roll = g_roll_s > 0.1f ? g_roll * std::sin(static_cast<float>(std::fmod(t, g_roll_s) / g_roll_s) * 2.0f * dkveil::kPi) : 0.0f;
  const float breath_s = g_roll_s > 0.1f ? g_roll_s * 0.37f : 4.0f;
  const float breath = 1.0f + g_breath * std::sin(static_cast<float>(std::fmod(t, breath_s) / breath_s) * 2.0f * dkveil::kPi);
  float pose[7], side_m = 1.0f;
  dkveil::Place(g_dist, g_tangent, dkveil::ScaleFor(a, g_from) * breath, roll, pose, &side_m);
  if (!f(fresh, kSide, kSide, pose, side_m, side_m, 1)) ++g_refused;
  g_veil_up = true;
}

// Menus and loading screens run no screen pass: a frame left up would stay. Taken down when the passes stop.
void Watch() {
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kWatchMs));
    const double at = g_frame_at.load();
    if (at > 0.0 && Now() - at > kStaleHideS) {
      std::lock_guard<std::mutex> lock(g_veil_mu);
      HideLocked();
    }
  }
}

}  // namespace

namespace dkvoice {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("fx.voice_off", BRIDGE_I32, &g_off, 1, "the Darkness speaking: 1 = the game's own screen effect is not drawn (DK_VR_VOICE_OFF at the start)");
  bridge_var("fx.voice_force", BRIDGE_I32, &g_force, 1, "testing: 1 = hold the game's 'rising' flag up, so the effect comes on anywhere");
  bridge_var("fx.voice_seen", BRIDGE_F32, &g_seen, 0, "the game's own amount of the effect after the last tick, 0 to 1");
  bridge_var("fx.voice_flags", BRIDGE_U32, &g_flags_seen, 0, "the game's flag byte beside it: bit 1 = rising, bit 0 = holding");
  bridge_var("fx.voice_ticks", BRIDGE_U32, &g_ticks, 0, "game ticks the amount was read on");
  bridge_var("fx.voice_rises", BRIDGE_U32, &g_rises, 0, "times the amount left 0 by the game's own doing or ours");
  bridge_var("fx.voice_hidden", BRIDGE_U32, &g_hidden_draws, 0, "screen passes drawn with the effect hidden");
  bridge_var("veil.on", BRIDGE_I32, &g_veil_on, 1, "our dark frame: -1 = while the game's effect is off and would show, 0 = never, 1 = always");
  bridge_var("veil.level", BRIDGE_I32, &g_level, 0, "its strength now, 0 (hidden) to 8");
  bridge_var("veil.uploads", BRIDGE_U32, &g_uploads, 0, "times its picture was drawn again (only the fade does that)");
  bridge_var("veil.refused", BRIDGE_U32, &g_refused, 0, "times the drawing layer did not take it");
  bridge_var("veil.dist", BRIDGE_F32, &g_dist, 1, "how far ahead of the eyes it hangs, metres");
  bridge_var("veil.tangent", BRIDGE_F32, &g_tangent, 1, "how far out its edge lies (tan of the angle from straight ahead); smaller = the frame closes in");
  bridge_var("veil.from", BRIDGE_F32, &g_from, 1, "it comes in from this many times its size while it fades in");
  bridge_var("veil.roll", BRIDGE_F32, &g_roll, 1, "its slow roll, degrees each way");
  bridge_var("veil.roll_s", BRIDGE_F32, &g_roll_s, 1, "seconds for one roll there and back");
  bridge_var("veil.breath", BRIDGE_F32, &g_breath, 1, "its slow breath: this share larger and smaller");
  static std::thread watch(Watch);
  watch.detach();
}

}  // namespace dkvoice

// The tick: r3 = the player's client data.
REX_HOOK_RAW(sub_821A65D8) {
  const uint32_t cd = ctx.r3.u32;
  dkvoice::RegisterVars();
  if (cd != 0u) {
    const uint32_t flags = REX_LOAD_U8(cd + kCdVoiceFlags);
    if (g_force == 1) {
      REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags | kFlagRise));
      g_forced_bit = true;
    } else if (g_forced_bit.exchange(false)) {
      REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags & ~kFlagRise));
    }
  }
  __imp__sub_821A65D8(ctx, base);
  if (cd == 0u) return;
  const float now = Float(base, cd + kCdVoiceAmount);
  const uint32_t flags = REX_LOAD_U8(cd + kCdVoiceFlags);
  static uint32_t times_logged = 0;
  if (now > 0.0001f && !(g_seen > 0.0001f)) {
    ++g_rises;
    if (times_logged < kLogLimit) {
      ++times_logged;
      REXGPU_INFO("[VOICE] the game's effect comes on: clientdata=0x{:08X} amount={:.3f} flags=0x{:02X} forced={} off={}",
                  cd, now, flags, g_force, g_off);
    }
  } else if (!(now > 0.0001f) && g_seen > 0.0001f && times_logged < kLogLimit) {
    ++times_logged;
    REXGPU_INFO("[VOICE] the game's effect is gone again (flags=0x{:02X})", flags);
  }
  g_seen = now;
  g_flags_seen = flags;
  ++g_ticks;
  g_cd = cd;
  g_tick_at = Now();
}

// The client screen pass. With fx.voice_off the amount and the two flag bits read 0 while it runs.
REX_HOOK_RAW(sub_821570E8) {
  const double t = Now();
  g_frame_at = t;
  const uint32_t cd = g_cd.load();
  const bool fresh = cd != 0u && t - g_tick_at.load() < kFreshS;
  const float amount = fresh ? g_seen : 0.0f;
  VeilFrame(amount);
  if (g_off != 1 || !fresh) {
    __imp__sub_821570E8(ctx, base);
    return;
  }
  const uint32_t flags = REX_LOAD_U8(cd + kCdVoiceFlags);
  const float kept = Float(base, cd + kCdVoiceAmount);
  REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags & ~(kFlagHold | kFlagRise)));
  SetFloat(base, cd + kCdVoiceAmount, 0.0f);
  __imp__sub_821570E8(ctx, base);
  // Put back what the game had, unless a tick on another thread wrote meanwhile (then its values stand).
  if (REX_LOAD_U8(cd + kCdVoiceFlags) == (flags & ~(kFlagHold | kFlagRise))) REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags));
  if (Float(base, cd + kCdVoiceAmount) == 0.0f) SetFloat(base, cd + kCdVoiceAmount, kept);
  if (kept > 0.0001f) ++g_hidden_draws;
}
