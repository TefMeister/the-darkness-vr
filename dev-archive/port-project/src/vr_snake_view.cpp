// vr_snake_view.cpp -- the Creeping Dark (the steered snake that climbs walls) ridden with a level horizon
// (2026-11-28, /pd, static; Tefa's idea "the steerable snake watched from outside", its smaller first step).
//
// Where the snake's view comes from (static read, dossier 6l, [inferred-static 2026-11-28]):
//   our view-build hook sub_823F9B00 asks the player for a camera with message 32 -> the character's client message
//   handler sub_821570E8 -> sub_821DC6F8 (the character's camera). While the Creeping Dark is out (client data +7664
//   bit 0x200, the snake object's number at +7676) that calls the snake's own camera sub_82699568(snake, server,
//   out matrix, client data + 8316, tick, f1 = tick fraction). Its rotation is a full quaternion kept in the client
//   data (+8336 and +8352, blended by the tick fraction), so on a wall or a ceiling the view rolls with the surface.
//   For the first 5 ticks of the ride (and the last, coming back) sub_821DC6F8 blends between Jackie's ordinary
//   camera (sub_821DC078) and the snake's; after that the snake's matrix is used as it is. sub_821DC078 is not what
//   builds the ride.
// So the ride reaches our camera hook like any other view, and ctl.flat_view (vr_probe_frame.inc) already rebuilds
// it level. Two holes remain there, both on purpose for ordinary play and both normal for the snake:
//   1. when the view points nearly straight up or down (forward's level part under 0.2: climbing a wall) the
//      rebuild is skipped, so the raw rolled view shows for those frames;
//   2. the rebuild keeps the down row's side, so on a ceiling the picture stays upside down.
// ctl.snake_level = 1 closes both while the snake's camera is the one drawn, and changes nothing else:
//   - the heading is forward's level part; past about 64 degrees up or down, down's level part times forward's
//     height is blended in, which for a camera that only pitches is exactly the heading at every pitch, straight up
//     and down included (looking up, the bottom of the picture points where the view came from); when even that is
//     too short, the last heading;
//   - down is world down on the side an ordinary level view has (learnt from the frames before the ride);
//   - the level push of the right stick (ctl.level) is held off during the ride: its "pitch" would be the wall's.
// Nothing here has been run. [compile-verified 2026-11-28, not run]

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
#include <cstdlib>

#include "vr_snake_view.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int64_t kFreshMs = 200;        // the snake's camera answered within this long: the ride is on
constexpr float kMinHeading = 0.05f;     // a heading shorter than this is not trusted: the last one is kept
constexpr float kBlendFrom = 0.9f;       // forward's height past this (about 64 degrees up or down): down's level part joins the heading
constexpr float kUprightMin = 0.7f;     // an ordinary view whose down row's height is past this teaches the upright side
constexpr float kRadToDeg = 57.29578f;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_SNAKE_LEVEL"); return e ? std::atoi(e) : 0; }();
std::atomic<int64_t> g_view_ms{0};
float g_upright = 0.0f;                  // the down row's height sign of an ordinary level view (0 = not learnt yet)
float g_last_h[2] = {0.0f, 0.0f};
bool g_have_h = false;
bool g_was = false;
uint32_t g_views = 0, g_levelled = 0, g_held = 0, g_rides = 0;
float g_tilt_shown = 0.0f, g_upright_shown = 0.0f;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Vars() {
  static std::atomic<bool> done{false};   // 2026-11-29: also called from the bridge's start, so the switch can be set before the first ride
  if (done.exchange(true)) return;
  bridge_var("ctl.snake_level", BRIDGE_I32, &g_on, 1, "1 = while the Creeping Dark is ridden the view is held level and right side up (walls and ceilings too)");
  bridge_var("snake.views", BRIDGE_U32, &g_views, 0, "camera builds the snake's camera answered");
  bridge_var("snake.rides", BRIDGE_U32, &g_rides, 0, "rides started (the snake's camera taking over)");
  bridge_var("snake.levelled", BRIDGE_U32, &g_levelled, 0, "snake views rebuilt level by ctl.snake_level");
  bridge_var("snake.held", BRIDGE_U32, &g_held, 0, "of those, with the last heading (the view pointed straight up or down and rolled)");
  bridge_var("snake.tilt", BRIDGE_F32, &g_tilt_shown, 0, "degrees the game's snake view was tilted off upright at the last build (wall about 90, ceiling about 180)");
  bridge_var("snake.upright", BRIDGE_F32, &g_upright_shown, 0, "the down row's height side of an ordinary level view (+1 / -1; 0 = not learnt)");
}

}  // namespace

namespace dksnake {

void RegisterVars() {
  Vars();
  RegisterWatchVars();
}

bool ViewNow() { return NowMs() - g_view_ms.load(std::memory_order_relaxed) < kFreshMs; }
bool LevelOn() { return g_on == 1; }

void NoteOrdinary(const float down[3]) {
  if (std::fabs(down[2]) > kUprightMin) {
    g_upright = down[2] > 0.0f ? 1.0f : -1.0f;
    g_upright_shown = g_upright;
  }
}

bool Level(float r[3], float d[3], float f[3]) {
  Vars();
  const float side = g_upright != 0.0f ? g_upright : (d[2] > 0.0f ? 1.0f : -1.0f);
  const float c = d[2] * side;
  g_tilt_shown = std::acos(c > 1.0f ? 1.0f : (c < -1.0f ? -1.0f : c)) * kRadToDeg;
  // down's part comes in only near straight up / down: elsewhere a roll would turn it into a sideways error
  // (7 degrees at pitch 10, roll 45 in the first test). For a camera that only pitches it never changes the heading.
  const float az = std::fabs(f[2]);
  const float w = az <= kBlendFrom ? 0.0f : (az - kBlendFrom) / (1.0f - kBlendFrom);
  float hx = f[0] + w * f[2] * d[0], hy = f[1] + w * f[2] * d[1];
  float len = std::sqrt(hx * hx + hy * hy);
  if (len < kMinHeading) {
    if (!g_have_h) return false;
    hx = g_last_h[0];
    hy = g_last_h[1];
    len = 1.0f;
    ++g_held;
  } else {
    hx /= len;
    hy /= len;
    g_last_h[0] = hx;
    g_last_h[1] = hy;
    g_have_h = true;
  }
  // right = hand * (down x forward), the handedness of the game's own basis (the stencil's winding depends on it)
  const float cx = d[1] * f[2] - d[2] * f[1], cy = d[2] * f[0] - d[0] * f[2], cz = d[0] * f[1] - d[1] * f[0];
  const float hand = (cx * r[0] + cy * r[1] + cz * r[2]) >= 0.0f ? 1.0f : -1.0f;
  const float nf[3] = {hx, hy, 0.0f};
  const float nd[3] = {0.0f, 0.0f, side};
  r[0] = hand * (nd[1] * nf[2] - nd[2] * nf[1]);
  r[1] = hand * (nd[2] * nf[0] - nd[0] * nf[2]);
  r[2] = hand * (nd[0] * nf[1] - nd[1] * nf[0]);
  for (int i = 0; i < 3; ++i) {
    d[i] = nd[i];
    f[i] = nf[i];
  }
  ++g_levelled;
  return true;
}

}  // namespace dksnake

// sub_82699568(r3 = the Creeping Dark object, r4 = the server, r5 = out matrix, r6 = client data + 8316, r7 = tick;
// f1 = tick fraction): the snake's camera. Returns 1 in r3 when the view is the snake's. Watched only.
DECLARE_REX_FUNC(sub_82699568);

REX_HOOK_RAW(sub_82699568) {
  Vars();
  const uint32_t lr = static_cast<uint32_t>(ctx.lr), snake = ctx.r3.u32, cd_look = ctx.r6.u32;
  __imp__sub_82699568(ctx, base);
  const bool on = (ctx.r3.u32 & 0xFFu) != 0u;
  dksnake::WatchSnakeCall(lr, snake, cd_look, on ? 1u : 0u);   // DRK-019 probe, vr_snake_watch.cpp
  if (!on) return;
  ++g_views;
  g_view_ms.store(NowMs(), std::memory_order_relaxed);
  if (!g_was) {
    g_was = true;
    ++g_rides;
    g_have_h = false;
    REXGPU_INFO("[SNAKE] the Creeping Dark's camera took the view (ride {}; ctl.snake_level={})", g_rides, g_on);
  }
}

namespace dksnake {
void NoteNotSnake() {
  if (g_was && !ViewNow()) {
    g_was = false;
    REXGPU_INFO("[SNAKE] back to Jackie's view ({} snake builds, {} levelled, {} on the last heading)", g_views,
                g_levelled, g_held);
  }
}
}  // namespace dksnake
