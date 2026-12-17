// The Darkness VR: Jackie's hands bump into his own body, into each other and into the gun (2026-12-02, idea 1).
// The rules are in vr_body_touch_logic.cpp; this file feeds them from the hand hook and shows what they did (touch.*).
// World up is +z [inferred-static 2026-12-02: vr_hand_ik.cpp measures "below the camera" as the camera's z minus the
// shoulders' z]. NOT RUN YET.
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "vr_body_touch.h"
#include "vr_body_touch_logic.h"

namespace {

constexpr int kRowDown = 4, kRowFwd = 8, kRowPos = 12;   // float index of the camera rows (dossier 6d)
constexpr int kLogMax = 40;
constexpr float kUnitsPerMetre = 39.37f;   // the hands' world units a metre (ik.scale's own number): collide.* is in metres
constexpr float kLengthMaxM = 1.0f;         // no collide.* length is ever a metre

int32_t g_on = [] { const char* e = std::getenv("DK_VR_TOUCH"); return e ? std::atoi(e) : 1; }();
dktouch::Settings g_set;
std::mutex g_mu;
uint32_t g_steps = 0, g_pushed[2] = {0, 0}, g_hits[4] = {0, 0, 0, 0};
uint32_t g_last_hit[2] = {0, 0};
float g_last_push[2] = {0.0f, 0.0f};
char g_text[200] = "not started";
// 2026-12-17 (DRK-043): the gun's line as the last solve had it, for the fingers (GunShape)
bool g_gun_there = false, g_gun_docked = false;
float g_gun_a[3] = {}, g_gun_b[3] = {};
std::chrono::steady_clock::time_point g_gun_at;
std::atomic<int> g_log{0};

const char* HitName(unsigned h) {
  if (h & dktouch::kGun) return "the gun";
  if (h & dktouch::kOtherHand) return "the other hand";
  if (h & dktouch::kHead) return "the head";
  if (h & dktouch::kChest) return "the chest";
  return "nothing";
}

}  // namespace

namespace dktouch {

void RegisterVars() {
  static bool done = false;
  if (done) return;
  done = true;
  bridge_var("touch.on", BRIDGE_I32, &g_on, 1, "1 = the hands bump into Jackie's body, each other and the gun (each part below has its own switch)");
  bridge_var("touch.body", BRIDGE_I32, &g_set.body, 1, "1 = the hands bump into the head and the chest");
  bridge_var("touch.hands", BRIDGE_I32, &g_set.hands, 1, "1 = the two hands bump into each other");
  bridge_var("touch.gun", BRIDGE_I32, &g_set.gun, 1, "1 = the free left hand bumps into the gun in the right hand");
  bridge_var("touch.hand_r", BRIDGE_F32, &g_set.hand_r, 1, "a hand's ball, world units (about inches)");
  bridge_var("touch.head_r", BRIDGE_F32, &g_set.head_r, 1, "the head's ball");
  bridge_var("touch.head_back", BRIDGE_F32, &g_set.head_back, 1, "the head ball's middle this far behind the eyes");
  bridge_var("touch.chest_top", BRIDGE_F32, &g_set.chest_top, 1, "the chest capsule from this far below the eyes");
  bridge_var("touch.chest_bottom", BRIDGE_F32, &g_set.chest_bottom, 1, "... to this far below them");
  bridge_var("touch.chest_back", BRIDGE_F32, &g_set.chest_back, 1, "the chest's middle line this far behind the eyes");
  bridge_var("touch.chest_r", BRIDGE_F32, &g_set.chest_r, 1, "the chest's radius");
  bridge_var("touch.gun_back_x", BRIDGE_F32, &g_set.gun_a[0], 1, "the gun capsule's back end, right controller axes: right");
  bridge_var("touch.gun_back", BRIDGE_F32, &g_set.gun_a[1], 1, "... back along the controller (+ = toward you)");
  bridge_var("touch.gun_back_up", BRIDGE_F32, &g_set.gun_a[2], 1, "... up the handle");
  bridge_var("touch.gun_front_x", BRIDGE_F32, &g_set.gun_b[0], 1, "its front end (the muzzle): right");
  bridge_var("touch.gun_front", BRIDGE_F32, &g_set.gun_b[1], 1, "... back (- = forward)");
  bridge_var("touch.gun_front_up", BRIDGE_F32, &g_set.gun_b[2], 1, "... up");
  bridge_var("touch.gun_r", BRIDGE_F32, &g_set.gun_r, 1, "the gun capsule's radius");
  bridge_var("touch.steps", BRIDGE_U32, &g_steps, 0, "hand solves seen");
  bridge_var("touch.pushed_left", BRIDGE_U32, &g_pushed[0], 0, "solves in which the left hand was pushed");
  bridge_var("touch.pushed_right", BRIDGE_U32, &g_pushed[1], 0, "solves in which the right hand was pushed");
  bridge_var("touch.by_head", BRIDGE_U32, &g_hits[0], 0, "pushes by the head");
  bridge_var("touch.by_chest", BRIDGE_U32, &g_hits[1], 0, "pushes by the chest");
  bridge_var("touch.by_hand", BRIDGE_U32, &g_hits[2], 0, "pushes of the left hand by the right hand");
  bridge_var("touch.by_gun", BRIDGE_U32, &g_hits[3], 0, "pushes of the left hand by the gun");
  bridge_var("touch.left_push", BRIDGE_F32, &g_last_push[0], 0, "how far the left hand was moved at the last solve (world units)");
  bridge_var("touch.right_push", BRIDGE_F32, &g_last_push[1], 0, "how far the right hand was moved at the last solve");
  bridge_var_str("touch.text", g_text, sizeof(g_text), 0, "the last new touch");
  // 2026-12-11 (DRK-039, Enhanced VR Presence's Collision tab; PORTING.md step 10): the same switches and sizes once more
  // as collide.*, in METRES and with the tags the tab builds its rows from (the name is the sentence up to the colon;
  // [switch] = a tick box, [m lo..hi] = a slider in cm). The touch.* names above stay for the test scripts.
  bridge_var("collide.on", BRIDGE_I32, &g_on, 1, "the hands bump into things: 1 = into the body, each other and the gun (each has its own switch) [switch]");
  bridge_var("collide.body", BRIDGE_I32, &g_set.body, 1, "into the head and chest: 1 = the hands stop at Jackie's head and chest [switch]");
  bridge_var("collide.hands", BRIDGE_I32, &g_set.hands, 1, "into each other: 1 = the two hands stop at each other [switch]");
  bridge_var("collide.gun", BRIDGE_I32, &g_set.gun, 1, "into the gun: 1 = the free left hand stops at the gun in the right hand [switch]");
  struct Length { const char* name; float* units; const char* help; };
  static const Length kLengths[] = {
      {"collide.hand", &g_set.hand_r, "the hand ball: the radius of the ball round each hand [m 0.01..0.12]"},
      {"collide.head", &g_set.head_r, "the head ball: its radius [m 0.05..0.25]"},
      {"collide.chest", &g_set.chest_r, "the chest: the radius of the chest's shape [m 0.05..0.30]"},
      {"collide.gun_size", &g_set.gun_r, "the gun's shape: the radius round the gun's line [m 0.01..0.10]"},
  };
  for (const Length& l : kLengths)
    bridge_var_fn(l.name,
                  [](char* out, size_t room, void* ctx) { std::snprintf(out, room, "%g", *static_cast<float*>(ctx) / kUnitsPerMetre); },
                  [](const char* text, void* ctx) {
                    char* end = nullptr;
                    const float m = std::strtof(text, &end);
                    if (end == text || !(m > 0.0f) || m > kLengthMaxM) return -1;
                    *static_cast<float*>(ctx) = m * kUnitsPerMetre;
                    return 0;
                  },
                  l.units, l.help);
}

void Touch(const float rows[16], const bool have[2], float pts[2][3], bool left, bool gun, const float (*right_ax)[3],
           bool left_docked) {
  RegisterVars();
  if (g_on != 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  In in{};
  for (int i = 0; i < 3; ++i) {
    in.eye[i] = rows[kRowPos + i];
    in.fwd[i] = rows[kRowFwd + i];
    in.up[i] = i == 2 ? 1.0f : 0.0f;
  }
  (void)kRowDown;
  in.hand[0] = left && have[0];
  in.hand[1] = have[1];
  for (int h = 0; h < 2; ++h)
    for (int i = 0; i < 3; ++i) in.pt[h][i] = pts[h][i];
  in.gun = gun && right_ax != nullptr;
  if (right_ax != nullptr)
    for (int r = 0; r < 3; ++r)
      for (int c = 0; c < 3; ++c) in.right_ax[r][c] = right_ax[r][c];
  in.left_docked = left_docked;
  const Out o = Step(in, g_set);
  if (left) ++g_steps;
  if (left) {   // 2026-12-17 (DRK-043): the gun's line in the world, for the fingers
    g_gun_there = in.gun && in.hand[1];
    g_gun_docked = left_docked;
    g_gun_at = std::chrono::steady_clock::now();
    for (int i = 0; i < 3; ++i) {
      g_gun_a[i] = o.pt[1][i];
      g_gun_b[i] = o.pt[1][i];
      for (int k = 0; k < 3; ++k) {
        g_gun_a[i] += g_set.gun_a[k] * in.right_ax[k][i];
        g_gun_b[i] += g_set.gun_b[k] * in.right_ax[k][i];
      }
    }
  }
  for (int h = left ? 0 : 1; h < (left ? 1 : 2); ++h) {
    if (!in.hand[h]) continue;
    for (int i = 0; i < 3; ++i) pts[h][i] = o.pt[h][i];
    g_last_push[h] = o.push[h];
    if (o.hit[h] != 0u) {
      ++g_pushed[h];
      if (o.hit[h] & kHead) ++g_hits[0];
      if (o.hit[h] & kChest) ++g_hits[1];
      if (o.hit[h] & kOtherHand) ++g_hits[2];
      if (o.hit[h] & kGun) ++g_hits[3];
    }
    if (o.hit[h] != 0u && g_last_hit[h] == 0u) {
      std::snprintf(g_text, sizeof(g_text), "the %s hand met %s (moved %.1f units)", h == 0 ? "left" : "right",
                    HitName(o.hit[h]), o.push[h]);
      if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[TOUCH] {}", g_text);
    }
    g_last_hit[h] = o.hit[h];
  }
}

bool GunShape(float a[3], float b[3], float* r, bool* left_docked) {
  std::lock_guard<std::mutex> lock(g_mu);
  *left_docked = g_gun_docked;
  if (!g_gun_there || std::chrono::steady_clock::now() - g_gun_at > std::chrono::milliseconds(500)) return false;
  for (int i = 0; i < 3; ++i) { a[i] = g_gun_a[i]; b[i] = g_gun_b[i]; }
  *r = g_set.gun_r;
  return true;
}

}  // namespace dktouch
