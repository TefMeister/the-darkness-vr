// vr_body_turn.cpp -- Jackie's body follows the headset: it turns after the head past a dead zone, with a small lag,
// and steps after the headset in the room (2026-12-07, DRK-028, Visceral Village's recipe). The rules and why they are
// done through the game's own sticks: vr_body_turn_logic.h. [compile-verified] until the run.
//
//   body.on    DK_VR_BODY_TURN, default 1: the turn       body.step  DK_VR_BODY_STEP, default 1: the step
//   body.dead / body.lag / body.push / body.free: Village's numbers, live
//   body.gsign / body.rsign: the game's yaw and stick signs (+1 each; the first run settles them)
//   body.reset 1: the room's turn back to 0 (the view jumps by it once)
// Readouts: body.turned, body.off, body.rate, body.step_off, body.rx, body.text; [BODY] log lines.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "vr_body_turn.h"
#include "vr_body_turn_logic.h"
#include "vr_lean.h"
#include "vr_xr_head.h"

namespace dkview { bool InLevelNow(); }

namespace {

constexpr float kStickDead = 0.15f;      // a player stick past this is the player's (vr_bridge.cpp's kXrStickDead)
constexpr double kMinStepS = 0.003;      // camera builds closer than this are one game frame (the two eyes)
constexpr double kMaxStepS = 0.1;        // a longer gap counts as this (a hitch, a load)
constexpr int kLogMax = 200;
constexpr float kRadToDeg = 57.29578f, kDegToRad = 1.0f / 57.29578f;

int32_t EnvInt(const char* name, int32_t def) { const char* e = std::getenv(name); return e ? std::atoi(e) : def; }

std::mutex g_mu;
dkbt::Settings g_set;
dkbt::Body g_body;
int32_t g_on = EnvInt("DK_VR_BODY_TURN", 1);
int32_t g_step_on = EnvInt("DK_VR_BODY_STEP", 1);
int32_t g_reset = 0;
std::atomic<float> g_turned{0.0f};                 // degrees, right +: read by the head sampler
std::atomic<float> g_out_rx{0.0f}, g_out_lx{0.0f}, g_out_ly{0.0f};
std::atomic<bool> g_user_turn{false}, g_user_walk{false};
std::atomic<float> g_neck_x{0.0f}, g_neck_z{0.0f};
std::atomic<bool> g_have_head{false};
float g_view_shown = 0.0f, g_game_shown = 0.0f;   // the drawn view's and the game's own yaw (atan2(fx, fy), degrees)
float g_turned_shown = 0.0f, g_off_shown = 0.0f, g_rate_shown = 0.0f, g_step_shown = 0.0f, g_rx_shown = 0.0f;
char g_text[160] = "not started";
bool g_was_following = false, g_was_stepping = false;
int g_logs = 0;
std::chrono::steady_clock::time_point g_last;
bool g_have_last = false;

void Log(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_logs++ < kLogMax) REXGPU_INFO("[BODY] {}", what);
}

// The head's turn off the body: the turned-back head's yaw, right + (vr_bridge.cpp HeadYaw's measure).
bool HeadOff(float* deg) {
  dkxr::HandSample h;
  if (!dkxr::LastHands(&h)) return false;
  const float x = h.head_q[0], y = h.head_q[1], z = h.head_q[2], w = h.head_q[3];
  const float fx = -(2.0f * (x * z + w * y)), fz = -(1.0f - 2.0f * (x * x + y * y));
  if (fx == 0.0f && fz == 0.0f) return false;
  *deg = std::atan2(fx, -fz) * kRadToDeg;
  return true;
}

void QuatYaw(float turned_deg, float out[4]) {   // a turn about the room's up (+y) by +turned_deg
  const float h = 0.5f * turned_deg * kDegToRad;
  out[0] = 0.0f; out[1] = std::sin(h); out[2] = 0.0f; out[3] = std::cos(h);
}

void QuatMul(const float a[4], const float b[4], float out[4]) {   // a * b, x y z w
  const float x = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
  const float y = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
  const float z = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
  const float w = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
  out[0] = x; out[1] = y; out[2] = z; out[3] = w;
}

}  // namespace

namespace dkbody {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("body.on", BRIDGE_I32, &g_on, 1, "1 = Jackie's body turns after the head past a dead zone (the game's own turn)");
  bridge_var("body.step", BRIDGE_I32, &g_step_on, 1, "1 = Jackie steps after the headset in the room (the left stick pushed)");
  bridge_var("body.dead", BRIDGE_F32, &g_set.dead_deg, 1, "standing still: degrees the head may be off the body before it turns (60; Village: 25)");
  bridge_var("body.walk_dead", BRIDGE_F32, &g_set.walk_dead_deg, 1, "walking: degrees the head may be off the body before it turns (8)");
  bridge_var("body.walk_lag", BRIDGE_F32, &g_set.walk_lag_s, 1, "walking: the body's lag after the head, seconds (0.08)");
  bridge_var("body.lag", BRIDGE_F32, &g_set.lag_s, 1, "the body's lag after the head, seconds (Village: 0.18)");
  bridge_var("body.push", BRIDGE_F32, &g_set.push, 1, "the left stick's push for a step (Village: 0.18)");
  bridge_var("body.free", BRIDGE_F32, &g_set.free_m, 1, "metres the neck may be off the body before a step (Village: 0.12)");
  bridge_var("body.gsign", BRIDGE_F32, &g_set.gsign, 1, "+1 = the game's yaw grows when Jackie turns right");
  bridge_var("body.rsign", BRIDGE_F32, &g_set.rsign, 1, "+1 = the right stick to the right turns him right");
  bridge_var("body.min", BRIDGE_F32, &g_set.stick_min, 1, "the smallest turn push (above the game's own stick dead zone)");
  bridge_var("body.rate_full", BRIDGE_F32, &g_set.rate_full, 1, "the first guess of the game's turn at a full stick, degrees a second");
  bridge_var("body.reset", BRIDGE_I32, &g_reset, 1, "1 = the room's turn back to 0 (the view jumps by it once)");
  bridge_var("body.turned", BRIDGE_F32, &g_turned_shown, 0, "how far the body turned by itself, degrees right (the room is turned back by it)");
  bridge_var("body.off", BRIDGE_F32, &g_off_shown, 0, "the head's turn off the body, degrees right");
  bridge_var("body.rate", BRIDGE_F32, &g_rate_shown, 0, "the game's turn at a full stick as learned, degrees a second (0 = not yet)");
  bridge_var("body.step_off", BRIDGE_F32, &g_step_shown, 0, "the neck's distance from where the body stands, metres");
  bridge_var("body.rx", BRIDGE_F32, &g_rx_shown, 0, "the turn push on the right stick now");
  bridge_var("body.view", BRIDGE_F32, &g_view_shown, 0, "the drawn picture's yaw, degrees (holds still while the body turns by itself)");
  bridge_var("body.game", BRIDGE_F32, &g_game_shown, 0, "the game's own camera yaw (the body), degrees");
  bridge_var_str("body.text", g_text, sizeof(g_text), 0, "the body's last event");
}

void Frame(const float fwd[3], const float right[3], const float pos[3]) {
  RegisterVars();
  const auto now = std::chrono::steady_clock::now();
  std::lock_guard<std::mutex> lock(g_mu);
  double dt = g_have_last ? std::chrono::duration<double>(now - g_last).count() : 0.0;
  if (g_have_last && dt < kMinStepS) return;
  g_last = now;
  g_have_last = true;
  if (dt > kMaxStepS) dt = kMaxStepS;
  if (g_reset == 1) {
    g_reset = 0;
    g_body = dkbt::Body{};
    g_turned.store(0.0f);
    Log("the room's turn set back to 0");
  }
  const float ff = std::sqrt(fwd[0] * fwd[0] + fwd[1] * fwd[1]), rf = std::sqrt(right[0] * right[0] + right[1] * right[1]);
  dkbt::In in{};
  in.dt = static_cast<float>(dt);
  in.in_level = (g_on == 1 || g_step_on == 1) && dkview::InLevelNow() && ff > 0.2f && rf > 0.2f && g_have_head.load();
  if (in.in_level) {
    in.game_yaw_deg = std::atan2(fwd[0], fwd[1]) * kRadToDeg;
    for (int i = 0; i < 3; ++i) in.game_pos[i] = pos[i];
    in.fwd[0] = fwd[0] / ff; in.fwd[1] = fwd[1] / ff;
    in.right[0] = right[0] / rf; in.right[1] = right[1] / rf;
    in.head_ok = g_on == 1 && HeadOff(&in.head_off_deg);
    in.neck[0] = g_neck_x.load(); in.neck[1] = g_neck_z.load();
    in.user_turn = g_user_turn.load();
    in.user_walk = g_user_walk.load();
  }
  g_set.step = g_step_on == 1 && !dklean::On();   // a lean and a step would both answer the same head movement
  const dkbt::Out o = g_body.Step(in, g_set);
  g_turned.store(g_body.Turned());
  g_out_rx.store(g_on == 1 ? o.rx : 0.0f);
  g_out_lx.store(o.lx);
  g_out_ly.store(o.ly);
  {
    float rows[16];
    if (dkxr::LastView(rows) && rows[8] * rows[8] + rows[9] * rows[9] > 0.04f) g_view_shown = std::atan2(rows[8], rows[9]) * kRadToDeg;
    if (ff > 0.2f) g_game_shown = std::atan2(fwd[0], fwd[1]) * kRadToDeg;
  }
  g_turned_shown = g_body.Turned();
  g_off_shown = in.head_off_deg;
  g_rate_shown = g_body.Rate();
  g_step_shown = g_body.StepOff();
  g_rx_shown = o.rx;
  if (o.following != g_was_following) {
    char what[160];
    if (o.following)
      std::snprintf(what, sizeof(what), "the head %.1f degrees off the body: the body turns after it (turned so far %.1f)",
                    in.head_off_deg, g_body.Turned());
    else
      std::snprintf(what, sizeof(what), "the body caught up with the head (%.1f off; turned so far %.1f; turn rate %.0f a second)",
                    in.head_off_deg, g_body.Turned(), g_body.Rate());
    Log(what);
    g_was_following = o.following;
  }
  if (o.stepping != g_was_stepping) {
    char what[160];
    if (o.stepping)
      std::snprintf(what, sizeof(what), "the neck %.2f m off where the body stands: a step (push %.2f right %.2f forward)",
                    g_body.StepOff(), o.lx, o.ly);
    else
      std::snprintf(what, sizeof(what), "the step ended (the neck %.2f m off)", g_body.StepOff());
    Log(what);
    g_was_stepping = o.stepping;
  }
}

void NoteRawHead(const float q[4], const float p[3]) {
  // the neck: g_set.neck_m behind the eyes along the head's flat forward (forward = q * (0, 0, -1))
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  float fx = -(2.0f * (x * z + w * y)), fz = -(1.0f - 2.0f * (x * x + y * y));
  const float l = std::sqrt(fx * fx + fz * fz);
  if (l > 1e-4f) { fx /= l; fz /= l; } else { fx = 0.0f; fz = 0.0f; }
  g_neck_x.store(p[0] - g_set.neck_m * fx);
  g_neck_z.store(p[2] - g_set.neck_m * fz);
  g_have_head.store(true);
}

float TurnedDeg() { return g_turned.load(std::memory_order_relaxed); }

void TurnQuat(float q[4]) {
  const float t = g_turned.load(std::memory_order_relaxed);
  if (t == 0.0f) return;
  float r[4], out[4];
  QuatYaw(t, r);
  QuatMul(r, q, out);
  for (int i = 0; i < 4; ++i) q[i] = out[i];
}

void TurnPose(float pose[7], const float head_p[3]) { TurnPoseBy(g_turned.load(std::memory_order_relaxed), pose, head_p); }

void TurnPoseBy(float t, float pose[7], const float head_p[3]) {
  if (t == 0.0f) return;
  const float rel[2] = {pose[0] - head_p[0], pose[2] - head_p[2]};
  float turned[2];
  dkbt::RoomTurn(t, rel, turned);
  pose[0] = head_p[0] + turned[0];
  pose[2] = head_p[2] + turned[1];
  float r[4], out[4];
  QuatYaw(t, r);
  QuatMul(r, pose + 3, out);
  for (int i = 0; i < 4; ++i) pose[3 + i] = out[i];
}

bool Pad(float user_rx, float user_lx, float user_ly, float* rx, float* lx, float* ly) {
  g_user_turn.store(std::fabs(user_rx) > kStickDead);
  g_user_walk.store(std::fabs(user_lx) > kStickDead || std::fabs(user_ly) > kStickDead);
  *rx = g_out_rx.load();
  *lx = g_out_lx.load();
  *ly = g_out_ly.load();
  return *rx != 0.0f || *lx != 0.0f || *ly != 0.0f;
}

}  // namespace dkbody
