// The Darkness VR: how fast the automatic guns fire (2026-12-28, DRK-081, port b135; Tefa: "fire rates have to be ajusted, right now
// rifles deplete too quickly").
//
// The port does not fire faster than the game: 10.3, 7.6 and 15.7 shots a second for the assault rifle, the tactical rifle and the
// SMG, one round a shot, 30 ticks a second [verified-live 2026-12-28, simulator, dk_rate.py, n=1]. So this only slows them, by taste.
// A gun may fire again when its "ready" tick (item +556) has passed; the game sets it at every shot, and the extra ticks go on
// top. Its own wait (+308) stays as it is: enemies never see this, and nothing of it is kept.
// The reading: engine-research/2026-12-28-reader-fire-rate.md [inferred-static].
#include "generated/default/darknessrecomp_pch.h"

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdlib>
#include <cstring>

#include "vr_fire_rate.h"
#include "vr_fire_rate_logic.h"
#include "vr_gun_model.h"
#include "vr_gun_table.h"

namespace {

constexpr uint32_t kOwnWait = 308u, kReadyTick = 556u;   // the item's: the wait of its template in ticks, the tick it is ready again

struct Rate { const char* file; float a_second; };
Rate g_rates[] = {{"ass_automatic.xmd", 7.0f}, {"ass_tactical.xmd", 6.0f}, {"smg.xmd", 10.0f}};
int32_t g_on = [] { const char* e = std::getenv("DK_VR_RATES"); return e ? std::atoi(e) : 1; }();
uint32_t g_shots = 0, g_slowed = 0;
int32_t g_last_extra = 0, g_last_wait = 0;
uint32_t g_item = 0;
dkrate::Pace g_pace;

}  // namespace

namespace dkrate {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("rate.on", BRIDGE_I32, &g_on, 1, "1 = the rates below, 0 = the game's own rate of fire");
  bridge_var("rate.assault", BRIDGE_F32, &g_rates[0].a_second, 1, "the assault rifle, shots a second (the game: 10; 0 = the game's own; never faster)");
  bridge_var("rate.tactical", BRIDGE_F32, &g_rates[1].a_second, 1, "the tactical rifle (the game: 7.5)");
  bridge_var("rate.smg", BRIDGE_F32, &g_rates[2].a_second, 1, "the SMG (the game: 15)");
  bridge_var("rate.shots", BRIDGE_U32, &g_shots, 0, "shots of the gun in the right hand counted");
  bridge_var("rate.slowed", BRIDGE_U32, &g_slowed, 0, "... of them told to wait longer");
  bridge_var("rate.extra", BRIDGE_I32, &g_last_extra, 0, "game ticks the last one waits longer");
  bridge_var("rate.own_wait", BRIDGE_I32, &g_last_wait, 0, "the gun's own wait, ticks (the gap is one more)");
}

void AfterShot(uint8_t* base, uint32_t item) {
  RegisterVars();
  ++g_shots;
  if (item != g_item) { g_item = item; g_pace = Pace{}; }
  const int gun = dkgunmodel::HeldGun(nullptr);
  const int32_t wait = static_cast<int32_t>(REX_LOAD_U32(item + kOwnWait));
  g_last_wait = wait;
  g_last_extra = 0;
  if (g_on != 1 || gun < 0 || wait <= 0) return;
  for (const Rate& r : g_rates) {
    if (std::strcmp(r.file, dkgt::At(gun).file) != 0) continue;
    g_last_extra = g_pace.Extra(r.a_second, wait + 1);
    if (g_last_extra <= 0) return;
    REX_STORE_U32(item + kReadyTick, REX_LOAD_U32(item + kReadyTick) + static_cast<uint32_t>(g_last_extra));
    ++g_slowed;
    return;
  }
}

}  // namespace dkrate
