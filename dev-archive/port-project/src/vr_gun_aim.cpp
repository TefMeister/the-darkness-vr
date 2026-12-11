// vr_gun_aim.cpp -- see vr_gun_aim.h: the Weapon tab's aim (turn, move, size) for the gun in the right hand.

#include "vr_gun_aim.h"

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cmath>
#include <cstdio>

#include "vr_gun_parts.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr float kDegToRad = 0.01745329252f;
constexpr float kCmToM = 0.01f;
constexpr float kAngleMax = 45.0f;      // degrees, the app's own slider ends
constexpr float kMoveMax = 10.0f;       // cm
constexpr float kSizeMax = 50.0f;       // percent
enum { kPitch, kYaw, kRoll, kX, kY, kZ, kSize };

// plain floats: each is one 32-bit store, read on the game's threads (the bridge's rule for its own vars)
float g_v[dkaim::kNumbers] = {};
int32_t g_on = 1;
uint32_t g_sets = 0;
char g_text[120] = "no aim set";

float Clamp(float v, float lim) { return v < -lim ? -lim : v > lim ? lim : v; }

// Turns rows a and b of ax toward each other by rad: a' = a cos + b sin, b' = b cos - a sin (both stay unit, square).
void Plane(float ax[3][3], int a, int b, float rad) {
  const float c = std::cos(rad), s = std::sin(rad);
  for (int i = 0; i < 3; ++i) {
    const float va = ax[a][i], vb = ax[b][i];
    ax[a][i] = c * va + s * vb;
    ax[b][i] = c * vb - s * va;
  }
}

}  // namespace

namespace dkaim {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("gunaim.on", BRIDGE_I32, &g_on, 1, "1 = the gun in the right hand takes the Weapon tab's aim (zones.json \"aim\")");
  bridge_var("gunaim.pitch", BRIDGE_F32, &g_v[kPitch], 1, "the gun's muzzle up, degrees (the file sets it again when it changes)");
  bridge_var("gunaim.yaw", BRIDGE_F32, &g_v[kYaw], 1, "the gun's muzzle to the left, degrees");
  bridge_var("gunaim.roll", BRIDGE_F32, &g_v[kRoll], 1, "the gun's top to the left, degrees");
  bridge_var("gunaim.x", BRIDGE_F32, &g_v[kX], 1, "the gun and its hand to the right, cm");
  bridge_var("gunaim.y", BRIDGE_F32, &g_v[kY], 1, "the gun and its hand up, cm");
  bridge_var("gunaim.z", BRIDGE_F32, &g_v[kZ], 1, "the gun and its hand forward along the barrel, cm");
  bridge_var("gunaim.size", BRIDGE_F32, &g_v[kSize], 1, "the gun's size, percent over the game's own (0 = as the game draws it)");
  bridge_var("gunaim.sets", BRIDGE_U32, &g_sets, 0, "times zones.json handed an aim over");
  bridge_var_str("gunaim.text", g_text, sizeof(g_text), 0, "the aim as last taken from zones.json");
}

void Set(const float v[kNumbers]) {
  for (int i = 0; i < kNumbers; ++i) g_v[i] = Clamp(v[i], i <= kRoll ? kAngleMax : i == kSize ? kSizeMax : kMoveMax);
  ++g_sets;
  std::snprintf(g_text, sizeof(g_text), "pitch %.1f yaw %.1f roll %.1f deg, right %.1f up %.1f forward %.1f cm, size %+.0f %%",
                g_v[kPitch], g_v[kYaw], g_v[kRoll], g_v[kX], g_v[kY], g_v[kZ], g_v[kSize]);
}

// Yaw, then pitch, then roll, each about the gun's own axis as the turns before it left it (Village's order, y x z).
// Written by what each turn MEANS on the rows, so no handedness is assumed:
//   yaw left    the muzzle (minus back) goes toward the left (minus right):  back' = back cos + right sin
//   pitch up    the muzzle goes toward up:                                    back' = back cos - up sin
//   roll left   the gun's top goes toward the left:                           up'   = up cos - right sin
void TurnAxes(float ax[3][3]) {
  if (g_on != 1) return;
  const float pitch = g_v[kPitch], yaw = g_v[kYaw], roll = g_v[kRoll];
  if (pitch == 0.0f && yaw == 0.0f && roll == 0.0f) return;
  Plane(ax, dkparts::kBack, dkparts::kRight, yaw * kDegToRad);
  Plane(ax, dkparts::kBack, dkparts::kUp, -pitch * kDegToRad);
  Plane(ax, dkparts::kUp, dkparts::kRight, -roll * kDegToRad);
}

bool Moves() { return g_on == 1 && (g_v[kX] != 0.0f || g_v[kY] != 0.0f || g_v[kZ] != 0.0f); }

void MovePoint(const float ax[3][3], float units_per_m, float pt[3]) {
  if (!Moves()) return;
  const float k = kCmToM * units_per_m;
  for (int i = 0; i < 3; ++i)
    pt[i] += k * (g_v[kX] * ax[dkparts::kRight][i] + g_v[kY] * ax[dkparts::kUp][i] - g_v[kZ] * ax[dkparts::kBack][i]);
}

float Scale() { return g_on == 1 ? 1.0f + Clamp(g_v[kSize], kSizeMax) * 0.01f : 1.0f; }

}  // namespace dkaim
