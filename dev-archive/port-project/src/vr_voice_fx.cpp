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
//   fx.voice_off 1 (the default)     the game's effect is not drawn: for the length of the screen pass the amount and the
//                                    two flag bits read 0, then they are put back (the game's own state is not changed)
//   veil.on  -1 = our dark frame shows while the game's effect is switched off and the amount is above 0 (the default until b158),
//             0 = never (the default since b159), 1 = always (to look at it)
//   veil.dist / veil.tangent / veil.from / veil.roll / veil.roll_s / veil.breath   where it hangs and how it moves
// The frame is SDK patch 29's second picture, fixed to the head (rex_xr_veil): a tunnel with a completely black rim that
// closes in from outside the view while barbed tentacles grow out of the black, over veil.in_s; it pulls back over
// veil.out_s. Fully grown it is never drawn again: it moves by its pose only. The growth has dkveil::kStages steps,
// one small upload each.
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
#include "vr_cores.h"

DECLARE_REX_FUNC(sub_821A65D8);
DECLARE_REX_FUNC(sub_821570E8);

namespace {

constexpr uint32_t kCdVoiceAmount = 4376u, kCdVoiceFlags = 7264u;
constexpr uint32_t kFlagHold = 0x1u, kFlagRise = 0x2u;
constexpr int kSide = 512;                 // the frame's picture, pixels each way
constexpr double kFreshS = 0.5;            // a tick older than this: the client data is not trusted any more
constexpr double kStaleHideS = 0.4;        // no screen pass for this long: the frame is taken down (menus, loading)
constexpr int kWatchMs = 100;
constexpr double kVeilStepS = 0.004;     // the screen pass runs many times a frame [measured 2027-01-01: about 2,500 a second]; the frame is placed this often
constexpr double kVeilHoldS = 0.6;       // the frame stays this long after the amount was last above 0 (between words)
constexpr uint32_t kLogLimit = 12u;

int32_t FromEnv(const char* name, int32_t otherwise) {
  const char* e = std::getenv(name);
  return e && e[0] ? std::atoi(e) : otherwise;
}

int32_t g_off = FromEnv("DK_VR_VOICE_OFF", 1);   // on since the measurement of 2027-01-01 (72 against 63 eye pairs a second); 0 = the game's own effect
int32_t g_force = 0;
float g_seen = 0.0f;
uint32_t g_flags_seen = 0, g_ticks = 0, g_hidden_draws = 0, g_rises = 0;

int32_t g_veil_on = 0;    // 0 since Tefa wore b158 (2027-01-01): "no effect at all", a frame that follows the head does not look good; -1 = the old way
float g_in_s = 2.5f, g_out_s = 0.6f;       // Tefa 2027-01-01: "gradually close in ... pull back quicky but smoothly"
float g_dist = 2.0f, g_tangent = 1.45f, g_from = 1.9f, g_roll = 3.0f, g_roll_s = 11.0f, g_breath = 0.02f;
dkveil::Look g_look;
dkveil::Maps g_maps;                       // made once by the watch thread, so no frame waits for it
std::atomic<bool> g_maps_ready{false};
uint32_t g_uploads = 0, g_refused = 0;
int32_t g_level = 0;

// The tick runs for more than one client data in turn (two seen in NY1_Chinatown [measured 2027-01-01]: the amount
// showed on one and not the other), so each is kept with its own last reading.
constexpr int kSlots = 4;
struct Slot {
  std::atomic<uint32_t> cd{0};
  std::atomic<double> at{0.0};
  std::atomic<float> amount{0.0f};
  std::atomic<uint32_t> flags{0};
};
Slot g_slots[kSlots];
std::atomic<double> g_frame_at{0.0};
std::atomic<int> g_release_ticks{0};       // after fx.voice_force went back to 0: ticks left on which the flag is cleared
constexpr int kReleaseTicks = 16;
std::atomic<uint32_t> g_pass_calls{0};     // screen passes so far (the speech's own rate reading, Watch)
float g_rate_before = 0.0f, g_rate_during = 0.0f, g_spoke_s = 0.0f;
uint32_t g_spoken = 0;
constexpr int kRing = 30;                  // 3 s of 100 ms samples before a speech
constexpr double kSpeechGapS = 0.6;        // the voice's loudness drops to nothing between words: still one speech

// The largest amount over the client datas that ticked lately, and the flags that go with it.
float SeenNow(double t, uint32_t* flags) {
  float best = 0.0f;
  uint32_t f = 0;
  for (Slot& s : g_slots) {
    if (s.cd.load() == 0u || t - s.at.load() > kFreshS) continue;
    const float a = s.amount.load();
    if (a >= best) {
      best = a;
      f = s.flags.load();
    }
  }
  if (flags) *flags = f;
  return best;
}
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
  if (!g_maps_ready.load()) return;
  static std::vector<uint8_t> px;
  std::lock_guard<std::mutex> lock(g_veil_mu);
  static double heard_at = 0.0, stepped_at = 0.0;
  static float shown = 0.0f;
  const double t = Now();
  if (amount > 0.001f) heard_at = t;
  const bool up = g_veil_on == 1 || (g_veil_on == -1 && g_off == 1 && heard_at > 0.0 && t - heard_at < kVeilHoldS);
  const float dt = stepped_at > 0.0 && t - stepped_at < 0.25 ? static_cast<float>(t - stepped_at) : 0.0f;
  stepped_at = t;
  shown = g_veil_on == 0 ? 0.0f : dkveil::Ease(shown, up, dt, g_in_s, g_out_s);
  if (!up && !(shown > 0.0f)) {
    HideLocked();
    return;
  }
  const float a = shown;
  const int level = dkveil::StageFor(a);
  const uint8_t* fresh = nullptr;
  if (level != g_level) {
    dkveil::DrawStage(g_look, g_maps, level, &px);
    fresh = px.data();
    g_level = level;
    ++g_uploads;
  }
  const float roll = g_roll_s > 0.1f ? g_roll * std::sin(static_cast<float>(std::fmod(t, g_roll_s) / g_roll_s) * 2.0f * dkveil::kPi) : 0.0f;
  const float breath_s = g_roll_s > 0.1f ? g_roll_s * 0.37f : 4.0f;
  const float breath = 1.0f + g_breath * std::sin(static_cast<float>(std::fmod(t, breath_s) / breath_s) * 2.0f * dkveil::kPi);
  float pose[7], side_m = 1.0f;
  dkveil::Place(g_dist, g_tangent, dkveil::ScaleFor(a, g_from) * breath, roll, pose, &side_m);
  if (!f(fresh, kSide, kSide, pose, side_m, side_m, 1)) ++g_refused;
  g_veil_up = true;
}

// Menus and loading screens run no screen pass: a frame left up would stay. Taken down when the passes stop.
// It also reads what a REAL speech does to the rate (nothing forced): screen passes a second in the 3 s before it
// against during it. The passes per frame stay the same, so the two numbers compare as frames do.
void Watch() {
  dkcores::ThisThreadIsAHelper();   // 2027-01-02 (DRK-115): one of our small threads
  dkveil::MakeMaps(g_look, kSide, &g_maps);
  g_maps_ready = true;
  uint32_t ring[kRing] = {};
  int ring_at = 0, ring_n = 0;
  uint32_t last_calls = g_pass_calls.load(), during_calls = 0, logged = 0;
  double last_t = Now(), speech_from = 0.0, speech_last = 0.0, during_s = 0.0;
  float before = 0.0f;
  bool speaking = false;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kWatchMs));
    const double t = Now();
    const double at = g_frame_at.load();
    if (at > 0.0 && t - at > kStaleHideS) {
      std::lock_guard<std::mutex> lock(g_veil_mu);
      HideLocked();
    }
    const uint32_t calls = g_pass_calls.load(), step = calls - last_calls;
    const double dt = t - last_t;
    last_calls = calls;
    last_t = t;
    uint32_t flags = 0;
    const float amount = SeenNow(t, &flags);
    const bool voiced = g_force == 0 && amount > 0.001f && (flags & kFlagHold) != 0u;
    if (voiced) speech_last = t;
    if (!speaking && voiced) {
      speaking = true;
      speech_from = t;
      during_calls = 0;
      during_s = 0.0;
      uint32_t sum = 0;
      for (int i = 0; i < ring_n; ++i) sum += ring[i];
      before = ring_n > 0 ? static_cast<float>(sum / (ring_n * kWatchMs * 0.001)) : 0.0f;
    }
    if (speaking) {
      during_calls += step;
      during_s += dt;
      if (t - speech_last > kSpeechGapS) {
        speaking = false;
        g_rate_before = before;
        g_rate_during = during_s > 0.0 ? static_cast<float>(during_calls / during_s) : 0.0f;
        g_spoke_s = static_cast<float>(speech_last - speech_from);
        ++g_spoken;
        if (logged < kLogLimit * 2u) {
          ++logged;
          REXGPU_INFO("[VOICE] a speech of {:.1f} s: screen passes a second {:.0f} in the 3 s before, {:.0f} during (off={} veil={})",
                      g_spoke_s, g_rate_before, g_rate_during, g_off, g_veil_on);
        }
        ring_n = 0;
      }
    } else {
      ring[ring_at] = step;
      ring_at = (ring_at + 1) % kRing;
      if (ring_n < kRing) ++ring_n;
    }
  }
}

}  // namespace

namespace dkvoice {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("fx.voice_off", BRIDGE_I32, &g_off, 1, "the Darkness speaking: 1 = the game's own screen effect is not drawn (the default; DK_VR_VOICE_OFF=0 starts with the game's own)");
  bridge_var("fx.voice_force", BRIDGE_I32, &g_force, 1, "testing: 1 = hold the game's 'rising' flag up, so the effect comes on anywhere");
  bridge_var("fx.voice_seen", BRIDGE_F32, &g_seen, 0, "the game's own amount of the effect after the last tick, 0 to 1");
  bridge_var("fx.voice_flags", BRIDGE_U32, &g_flags_seen, 0, "the game's flag byte beside it: bit 1 = rising, bit 0 = holding");
  bridge_var("fx.voice_ticks", BRIDGE_U32, &g_ticks, 0, "game ticks the amount was read on");
  bridge_var("fx.voice_rises", BRIDGE_U32, &g_rises, 0, "times the amount left 0 by the game's own doing or ours");
  bridge_var("fx.voice_hidden", BRIDGE_U32, &g_hidden_draws, 0, "screen passes drawn with the effect hidden");
  bridge_var("fx.voice_spoken", BRIDGE_U32, &g_spoken, 0, "speeches of the game's own (nothing forced) that ended so far");
  bridge_var("fx.voice_spoke_s", BRIDGE_F32, &g_spoke_s, 0, "the last one's length, seconds");
  bridge_var("fx.voice_rate_before", BRIDGE_F32, &g_rate_before, 0, "screen passes a second in the 3 s before the last speech");
  bridge_var("fx.voice_rate_during", BRIDGE_F32, &g_rate_during, 0, "and during it");
  bridge_var("veil.on", BRIDGE_I32, &g_veil_on, 1, "our dark frame: -1 = while the game's effect is off and would show, 0 = never, 1 = always");
  bridge_var("veil.level", BRIDGE_I32, &g_level, 0, "its growth now, 0 (hidden) to 24");
  bridge_var("veil.uploads", BRIDGE_U32, &g_uploads, 0, "times its picture was drawn again (only the growing and the pulling back do that)");
  bridge_var("veil.refused", BRIDGE_U32, &g_refused, 0, "times the drawing layer did not take it");
  bridge_var("veil.in_s", BRIDGE_F32, &g_in_s, 1, "seconds it takes to close in and grow");
  bridge_var("veil.out_s", BRIDGE_F32, &g_out_s, 1, "seconds it takes to pull back");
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

// The tick: r3 = a player's client data.
REX_HOOK_RAW(sub_821A65D8) {
  const uint32_t cd = ctx.r3.u32;
  dkvoice::RegisterVars();
  if (cd != 0u) {
    const uint32_t flags = REX_LOAD_U8(cd + kCdVoiceFlags);
    if (g_force == 1) {
      REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags | kFlagRise));
      g_release_ticks = kReleaseTicks;
    } else if (g_release_ticks.load() > 0) {   // every client data gets its turn to have the flag taken off again
      --g_release_ticks;
      REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags & ~kFlagRise));
    }
  }
  __imp__sub_821A65D8(ctx, base);
  if (cd == 0u) return;
  const float now = Float(base, cd + kCdVoiceAmount);
  const uint32_t flags = REX_LOAD_U8(cd + kCdVoiceFlags);
  const double t = Now();
  Slot* slot = nullptr;
  for (Slot& s : g_slots) {
    if (s.cd.load() == cd) {
      slot = &s;
      break;
    }
  }
  if (!slot) {   // a new one takes the place of the one that ticked longest ago
    slot = &g_slots[0];
    for (Slot& s : g_slots) {
      if (s.at.load() < slot->at.load()) slot = &s;
    }
    slot->cd = cd;
  }
  slot->amount = now;
  slot->flags = flags;
  slot->at = t;
  uint32_t best_flags = 0;
  const float best = SeenNow(t, &best_flags);
  static uint32_t times_logged = 0;
  if (best > 0.0001f && !(g_seen > 0.0001f)) {
    ++g_rises;
    if (times_logged < kLogLimit) {
      ++times_logged;
      REXGPU_INFO("[VOICE] the game's effect comes on: clientdata=0x{:08X} amount={:.3f} flags=0x{:02X} forced={} off={}",
                  cd, best, best_flags, g_force, g_off);
    }
  } else if (!(best > 0.0001f) && g_seen > 0.0001f && times_logged < kLogLimit) {
    ++times_logged;
    REXGPU_INFO("[VOICE] the game's effect is gone again (flags=0x{:02X})", best_flags);
  }
  g_seen = best;
  g_flags_seen = best_flags;
  ++g_ticks;
}

// The client screen pass. With fx.voice_off the amount and the two flag bits of every client data read 0 while it runs.
REX_HOOK_RAW(sub_821570E8) {
  const double t = Now();
  g_frame_at = t;
  ++g_pass_calls;
  const float amount = SeenNow(t, nullptr);
  static std::atomic<double> placed_at{0.0};
  if (t - placed_at.load() >= kVeilStepS) {
    placed_at = t;
    VeilFrame(amount);
  }
  if (g_off != 1 || !(amount > 0.0f)) {
    __imp__sub_821570E8(ctx, base);
    return;
  }
  uint32_t cds[kSlots] = {}, flags[kSlots] = {};
  float kept[kSlots] = {};
  constexpr uint32_t kBoth = kFlagHold | kFlagRise;
  for (int i = 0; i < kSlots; ++i) {
    const uint32_t cd = g_slots[i].cd.load();
    if (cd == 0u || t - g_slots[i].at.load() > kFreshS) continue;
    cds[i] = cd;
    flags[i] = REX_LOAD_U8(cd + kCdVoiceFlags);
    kept[i] = Float(base, cd + kCdVoiceAmount);
    REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags[i] & ~kBoth));
    SetFloat(base, cd + kCdVoiceAmount, 0.0f);
  }
  __imp__sub_821570E8(ctx, base);
  // Put back what the game had, unless a tick on another thread wrote meanwhile (then its values stand).
  for (int i = 0; i < kSlots; ++i) {
    const uint32_t cd = cds[i];
    if (cd == 0u) continue;
    if (REX_LOAD_U8(cd + kCdVoiceFlags) == (flags[i] & ~kBoth)) REX_STORE_U8(cd + kCdVoiceFlags, static_cast<uint8_t>(flags[i]));
    if (Float(base, cd + kCdVoiceAmount) == 0.0f) SetFloat(base, cd + kCdVoiceAmount, kept[i]);
  }
  ++g_hidden_draws;
}
