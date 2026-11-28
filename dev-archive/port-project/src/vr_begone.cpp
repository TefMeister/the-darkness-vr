// The Darkness VR: the BeG0nE recorders wired in (2026-11-28; Lanes PROTOCOL sections 18 and 20: every VR mod in
// early development carries the jitter recorder, and one with hand gestures the ghost hand recorder).
//
// Both recorders write only while the headset session runs, into %LOCALAPPDATA%\\BeG0nE\\ (jitter\\*.jl and
// ghost-hand\\*.ghl), where the rider and the collector pick them up. They start at the first head sample the SDK
// hands over (so a flat run writes nothing) and stop when the game ends.
//   camera jitter: P = the head sample (vr_xr_head.cpp Sample), C = the game camera of each first eye
//                  (vr_probe_frame.inc, the camera hook), a present line per pair shown (the swap hook, the
//                  second eye's swap), and one hand line per controller read.
//   ghost hand:    real = the controller's point in world units (what vr_hand_ik.cpp asks the hand solver for),
//                  game = the position row of the solver's own hand matrix at sub_821EE4E0
//                  [hypothesis 2026-11-28: that row is the solved grip position; not checked against a picture].
// The header files are copies of the plugin's begone/camera-jitter/jitterlog.h and begone/ghost-hand/ghosthand.h.
// DK_BEGONE=0 switches both off.

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>

#define JITTERLOG_IMPLEMENTATION
#include "begone/jitterlog.h"
#define GHOSTHAND_IMPLEMENTATION
#include "begone/ghosthand.h"

#include "vr_begone.h"

namespace {

constexpr float kRadToDeg = 57.29577951f;
std::once_flag g_once;
std::atomic<bool> g_on{false};

bool Wanted() {
  static const bool v = [] {
    const char* e = std::getenv("DK_BEGONE");
    return e == nullptr || e[0] != '0';
  }();
  return v;
}

void Stop() {
  if (g_on.exchange(false)) {
    jl_vr_off();
    gh_vr_off();
  }
}

// Called at the first head sample: the headset session is running.
void Start() {
  std::call_once(g_once, [] {
    // The place the run happened in, which the checkers never pool: the simulator or a real headset.
    const char* rt = std::getenv("XR_RUNTIME_JSON");
    const bool sim = rt != nullptr && (std::strstr(rt, "imulator") != nullptr);
    const char* where = sim ? "openxr-sim" : "openxr-headset";
    jl_init("the-darkness-vr", where);
    gh_init("the-darkness-vr", where);
    jl_vr_on();
    gh_vr_on();
    g_on.store(true);
    std::atexit(Stop);
  });
}

}  // namespace

namespace dkbg {

void Head(const float q[4], const float p[3]) {
  if (!Wanted()) return;
  Start();
  jl_pose_q(q[0], q[1], q[2], q[3], p[0], p[1], p[2]);
}

void Hand(int hand, bool tracked, const float grip[7]) {
  if (!g_on.load(std::memory_order_relaxed)) return;
  jl_hand_q(hand == 0 ? 'L' : 'R', tracked ? 1 : 0, grip[3], grip[4], grip[5], grip[6], grip[0], grip[1], grip[2]);
}

void Camera(const float right[3], const float down[3], const float fwd[3], const float pos[3]) {
  if (!g_on.load(std::memory_order_relaxed)) return;
  // The world's up axis is its third (walking leaves it alone, 2026-11-28). The checker compares the stream with
  // itself, so only consistency matters.
  const float f2 = fwd[2] > 1.f ? 1.f : (fwd[2] < -1.f ? -1.f : fwd[2]);
  const float yaw = std::atan2(fwd[0], fwd[1]) * kRadToDeg;
  const float pitch = std::asin(f2) * kRadToDeg;
  const float roll = std::atan2(right[2], -down[2]) * kRadToDeg;
  jl_camera_ypr(yaw, pitch, roll, pos[0], pos[1], pos[2]);
  gh_frame();
}

void Present() {
  if (!g_on.load(std::memory_order_relaxed)) return;
  jl_present();
}

void HandReal(int hand, bool tracked, const float p[3]) {
  if (!g_on.load(std::memory_order_relaxed)) return;
  gh_real(hand == 0 ? 'L' : 'R', tracked ? 1 : 0, p[0], p[1], p[2]);
}

void HandGame(int hand, const float p[3]) {
  if (!g_on.load(std::memory_order_relaxed)) return;
  gh_game(hand == 0 ? 'L' : 'R', p[0], p[1], p[2]);
}

}  // namespace dkbg
