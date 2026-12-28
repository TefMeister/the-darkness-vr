// The Darkness VR: the headset turns the game camera (DK_XR_HEAD=1), 2026-10-25, Condemned 2's way.
//
// The SDK's patch 09 (DK_XR=1, with DK_SBS=1) sends each side-by-side pair to the headset. This file
// is the game's half, ported from condemned-2-vr's vr_head_pose.cpp:
//  * on the left eye's camera build it samples the head through the SDK's rex_xr_sample_head and
//    keeps it, so the right eye of the pair uses the same head;
//  * vr_viewport_probe.cpp's camera hook (sub_823F9B00) calls TurnCamera before the eye shift, so the
//    shift follows the turned right row;
//  * dk_xr_eye_fov tells the SDK the field of view the player view is drawn with, so the headset shows
//    the picture at its true size instead of stretched to the headset's own view.
//
// Settings (environment): DK_XR_HEAD=1 on. DK_XR_HEAD_MIRROR=1 if the view turns the wrong way (the
// camera's "right" row may point to screen-left, as the eye-shift comment suggests; unproven).
// 2026-10-28: the first headset run's curved head turn was the hook handing TurnCamera the rows in
// the wrong order (the buffer is right, up, forward, not forward, right, up); fixed in the hook.
// DK_XR_TAN_X / DK_XR_TAN_Y: the player view's half-width tangents (default from the authored
// projection, dossier: P00 = 1.07111 at 16:9). DK_XR_FOV=0 stops the export.
// Head POSITION is not applied: the world unit is not measured yet (board row).
// 2026-12-06: except by the FLY CAMERA (Enhanced VR Presence): while it flies, the picture alone takes the head's
// turn and walk away from where it was when FLY went on (FlyView, at fly.scale world units a metre).
// [compile-verified] at most until it has run.

#include "generated/default/darknessrecomp_pch.h"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <mutex>

#include <windows.h>

extern "C" {
#include "bridge/bridge.h"
}

#include "vr_xr_head.h"
#include "vr_body_turn.h"
#include "vr_lean.h"
#include "vr_wide_view.h"
#include "vr_begone.h"

namespace dkhudd { void NotePairHead(uint32_t pair, float fx, float fy, float fz); }   // vr_hud_draws.cpp

namespace {

constexpr float kTanXDefault = 0.93361f;          // 1 / 1.07111, the player view's P00 (dossier)
constexpr float kAspectDefault = 16.0f / 9.0f;    // all authored projections are 16:9 (dossier)
constexpr uint64_t kReportEverySamples = 600;      // one log line per this many head samples

struct Settings {
  bool xr = false, head = false, mirror = false, fov = true;
  float tan_x = kTanXDefault, tan_y = kTanXDefault / kAspectDefault;
};

const Settings& Get() {
  static const Settings s = [] {
    Settings r;
    if (const char* v = std::getenv("DK_XR")) r.xr = v[0] == '1';
    if (const char* v = std::getenv("DK_XR_HEAD")) r.head = v[0] == '1';
    if (const char* v = std::getenv("DK_XR_HEAD_MIRROR")) r.mirror = v[0] == '1';
    if (const char* v = std::getenv("DK_XR_FOV")) r.fov = v[0] != '0';
    if (const char* v = std::getenv("DK_XR_TAN_X")) r.tan_x = float(std::atof(v));
    if (const char* v = std::getenv("DK_XR_TAN_Y")) r.tan_y = float(std::atof(v));
    REXGPU_INFO("[DKXR] xr={} head={} mirror={} fov export={} tan_x={:.4f} tan_y={:.4f}", r.xr, r.head,
                r.mirror, r.fov, r.tan_x, r.tan_y);
    return r;
  }();
  return s;
}

using SampleFn = int (*)(uint32_t*, float*, float*);
SampleFn Sampler() {
  static const SampleFn fn = [] {
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    return gpu ? reinterpret_cast<SampleFn>(
                     reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_sample_head")))
               : nullptr;
  }();
  return fn;
}

// The head's rotation as a 3x3 matrix in OpenXR axes (+X right, +Y up, -Z forward), columns = where
// the head's own right, up and back axes point.
struct Rot {
  float m[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
};
Rot g_last;  // the newest sample, for builds with no pair number
float g_lean[3] = {0, 0, 0};   // its lean (vr_lean.cpp)
bool g_have = false;
uint64_t g_samples = 0, g_none = 0;

// One head sample per pair, so the SDK can show each pair with the pose it was drawn with
// (condemned-2-vr vr_head_pose.cpp's ring). Written on the game thread, read by the SDK's GPU thread.
constexpr uint32_t kPairRing = 64;
struct PairHead {
  std::atomic<uint32_t> pair{dkxr::kNoPair};
  std::atomic<uint32_t> id{0};
  Rot rot;
  float lean[3] = {0, 0, 0};
  float eye_q[4] = {0, 0, 0, 1}, eye_p[3] = {0, 0, 0};   // the real head of this pair (differs from rot while flying)
};
PairHead g_pairs[kPairRing];

Rot FromQuat(float x, float y, float z, float w) {
  Rot r;
  r.m[0][0] = 1 - 2 * (y * y + z * z); r.m[0][1] = 2 * (x * y - z * w);     r.m[0][2] = 2 * (x * z + y * w);
  r.m[1][0] = 2 * (x * y + z * w);     r.m[1][1] = 1 - 2 * (x * x + z * z); r.m[1][2] = 2 * (y * z - x * w);
  r.m[2][0] = 2 * (x * z - y * w);     r.m[2][1] = 2 * (y * z + x * w);     r.m[2][2] = 1 - 2 * (x * x + y * y);
  return r;
}

// The controllers (SDK patch 10): sampled right after every head sample, kept for the hand IK hook.
using HandsFn = int (*)(uint32_t*, float*, float*, uint32_t*);
HandsFn HandSampler() {
  static const HandsFn fn = [] {
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    HandsFn f = gpu ? reinterpret_cast<HandsFn>(
                          reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_sample_hands")))
                    : nullptr;
    REXGPU_INFO("[DKXR] controller sampling {}", f ? "found (rex_xr_sample_hands)" : "NOT in this SDK build");
    return f;
  }();
  return fn;
}
// 2026-12-01 (DRK-021): the pointing poses of the same controller read (the wheels' pointer).
using AimFn = int (*)(uint32_t, float*, float*);
AimFn AimSampler() {
  static const AimFn fn = [] {
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    AimFn f = gpu ? reinterpret_cast<AimFn>(reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_hands_aim"))) : nullptr;
    REXGPU_INFO("[DKXR] pointing poses {}", f ? "found (rex_xr_hands_aim)" : "NOT in this SDK build");
    return f;
  }();
  return fn;
}
std::mutex g_hands_mu;
dkxr::HandSample g_hands;

void SampleHands(const float o[4], const float p[3]) {
  const HandsFn fn = HandSampler();
  if (!fn) return;
  dkxr::HandSample h;
  uint32_t id = 0;
  fn(&id, h.grip[0], h.grip[1], &h.flags);
  if (const AimFn af = AimSampler(); !af || !af(id, h.aim[0], h.aim[1])) h.flags &= ~0x300u;
  dkbg::Hand(0, (h.flags & 0x02u) != 0u, h.grip[0]);   // BeG0nE: one line per controller read
  dkbg::Hand(1, (h.flags & 0x20u) != 0u, h.grip[1]);
  // 2026-12-07 (DRK-028): the room turned back by what the body turned by itself, the controllers about the head
  h.turned = dkbody::TurnedDeg();
  for (int k = 0; k < 2; ++k) {
    dkbody::TurnPoseBy(h.turned, h.grip[k], p);
    dkbody::TurnPoseBy(h.turned, h.aim[k], p);
  }
  for (int i = 0; i < 4; ++i) h.head_q[i] = o[i];
  for (int i = 0; i < 3; ++i) h.head_p[i] = p[i];
  std::lock_guard<std::mutex> lock(g_hands_mu);
  h.serial = g_hands.serial + 1;
  g_hands = h;
}

// ---- THE FLY CAMERA (2026-12-06, Enhanced VR Presence on The Darkness; vr_evp_link.cpp switches it) --------------
// Tefa: "get the very basic functions to work with The Darkness with EVP app". The app flies the simulator's head round
// the hands and the gun while they stay where they are (Visceral RE8's puppet.h does the same). Here the head is split
// in two while flying: EVERYTHING in the game (the hands' IK, the holsters, the wheels, walking where the head looks,
// the HUD panel, the camera rows the hand hooks read) keeps the head as it was when FLY went on (the anchor); only the
// drawn picture follows the real, flying head (FlyView, after NoteView in the camera hook). Off = as before, at once.
std::atomic<bool> g_fly_want{false};   // set by the app's link thread
bool g_fly_on = false;                 // game thread: flying now
float g_fly_q0[4] = {0, 0, 0, 1}, g_fly_p0[3] = {0, 0, 0};   // the anchor: the head when FLY went on (raw sample)
float g_eye_q[4] = {0, 0, 0, 1}, g_eye_p[3] = {0, 0, 0};     // the newest real head
float g_fly_scale = 39.37f;            // fly.scale: world units per metre (ik.scale's 39.37: 1 unit ~ 1 inch)
float g_fly_cm = 0.0f;                 // fly.cm: how far the drawn eye is from the anchor now, centimetres

// Samples the head; returns the SDK's sample id (0 = none) and updates g_last.
uint32_t Sample() {
  uint32_t id = 0;
  float o[4] = {0, 0, 0, 1}, p[3] = {0, 0, 0};
  const SampleFn fn = Sampler();
  const bool ok = fn && fn(&id, o, p);
  ++(ok ? g_samples : g_none);
  if (ok) dkbg::Head(o, p);   // BeG0nE: the head pose was just read
  if (ok) {
    for (int i = 0; i < 4; ++i) g_eye_q[i] = o[i];
    for (int i = 0; i < 3; ++i) g_eye_p[i] = p[i];
    const bool want = g_fly_want.load(std::memory_order_relaxed);
    if (want != g_fly_on) {
      g_fly_on = want;
      if (want) {
        for (int i = 0; i < 4; ++i) g_fly_q0[i] = o[i];
        for (int i = 0; i < 3; ++i) g_fly_p0[i] = p[i];
      }
      REXGPU_INFO("[EVP] fly {}: {}", want ? "ON" : "off",
                  want ? "the game keeps this head; only the picture follows the flying head" : "the game has the head again");
    }
    if (g_fly_on) {   // the game sees the anchor, not the flying head
      for (int i = 0; i < 4; ++i) o[i] = g_fly_q0[i];
      for (int i = 0; i < 3; ++i) p[i] = g_fly_p0[i];
    }
  }
  // 2026-12-07 (DRK-028, vr_body_turn.cpp): the raw head for the step's neck, then the room turned back by what the
  // body turned by itself, before the hands, the picture and everything else see this head
  if (ok) {
    dkbody::NoteRawHead(o, p);
    dklean::Take(o, p, g_lean);
    dkbody::TurnQuat(o);
  }
  if (ok) SampleHands(o, p);
  if (ok) {
    float x = o[0], y = o[1], z = o[2];
    if (Get().mirror) { y = -y; z = -z; }  // mirrored in X: the turn about up and forward reverses
    g_last = FromQuat(x, y, z, o[3]);
    g_have = true;
  }
  if ((g_samples + g_none) % kReportEverySamples == 1)
    REXGPU_INFO("[DKXR] head samples={} none={} q=({:.3f} {:.3f} {:.3f} {:.3f})", g_samples, g_none, o[0],
                o[1], o[2], o[3]);
  return ok ? id : 0u;
}

// The rotation for this camera build: the pair's own sample (taken at its first build), or the
// newest one when no pair number is known.
const Rot* RotFor(bool first_eye, uint32_t pair) {
  if (pair == dkxr::kNoPair) {
    if (first_eye || !g_have) Sample();
    return g_have ? &g_last : nullptr;
  }
  PairHead& slot = g_pairs[pair % kPairRing];
  if (slot.pair.load(std::memory_order_acquire) != pair) {
    const uint32_t id = Sample();
    if (!g_have) return nullptr;
    slot.rot = g_last;
    for (int i = 0; i < 3; ++i) slot.lean[i] = g_lean[i];
    for (int i = 0; i < 4; ++i) slot.eye_q[i] = g_eye_q[i];
    for (int i = 0; i < 3; ++i) slot.eye_p[i] = g_eye_p[i];
    slot.id.store(id, std::memory_order_relaxed);
    slot.pair.store(pair, std::memory_order_release);
    // 2026-11-30 (DRK-020): the HUD panel steps its heading once per pair, with the head both eyes are drawn with
    dkhudd::NotePairHead(pair, -g_last.m[0][2], -g_last.m[1][2], -g_last.m[2][2]);
  }
  return &slot.rot;
}

}  // namespace

namespace dkxr {

bool HeadOn() { return Get().xr && Get().head; }

void TurnCamera(float fwd[3], float right[3], float up[3], bool first_eye, uint32_t pair) {
  const Rot* rot = RotFor(first_eye, pair);
  if (rot == nullptr) return;
  const float (&g_m)[3][3] = rot->m;
  // A head-local vector (a, b, c) in OpenXR axes lands in the world at a*right + b*up - c*fwd.
  float f[3], r[3], u[3];
  for (int i = 0; i < 3; ++i) {
    r[i] = g_m[0][0] * right[i] + g_m[1][0] * up[i] - g_m[2][0] * fwd[i];
    u[i] = g_m[0][1] * right[i] + g_m[1][1] * up[i] - g_m[2][1] * fwd[i];
    f[i] = -(g_m[0][2] * right[i] + g_m[1][2] * up[i] - g_m[2][2] * fwd[i]);
  }
  for (int i = 0; i < 3; ++i) { fwd[i] = f[i]; right[i] = r[i]; up[i] = u[i]; }
}

}  // namespace dkxr

// Asked by SDK patch 09: which head sample was pair `pair` drawn with? (2026-10-28; without it the
// SDK showed every pair with the newest pose: sample_hits=0 in the 2026-10-25 and 10-28 logs.)
extern "C" __declspec(dllexport) int dk_xr_pair_sample(uint32_t pair, uint32_t* id) {
  const PairHead& slot = g_pairs[pair % kPairRing];
  if (slot.pair.load(std::memory_order_acquire) != pair) return 0;
  *id = slot.id.load(std::memory_order_relaxed);
  return *id != 0;
}

// Asked by SDK patch 09: the player view's tangents (left, right, up, down), all positive.
extern "C" __declspec(dllexport) int dk_xr_eye_fov(float t[4]) {
  const Settings& s = Get();
  {  // b018: a widened view reports the tangents it was really built with
    float wx, wy;
    if (s.fov && dkview::Tangents(&wx, &wy)) { t[0] = wx; t[1] = wx; t[2] = wy; t[3] = wy; return 1; }
  }
  if (!s.fov || s.tan_x <= 0.0f || s.tan_y <= 0.0f) return 0;
  t[0] = s.tan_x; t[1] = s.tan_x; t[2] = s.tan_y; t[3] = s.tan_y;
  return 1;
}

// ---- the newest view buffer, for the hand hooks (2026-10-28) --------------------------------------------
namespace {
float g_view[16], g_game_view[16];
std::atomic<bool> g_view_have{false};
}  // namespace

namespace dkxr {

void NoteView(uint8_t* base, uint32_t out) {
  for (uint32_t i = 0; i < 16u; ++i) {
    const uint32_t bits = REX_LOAD_U32(out + 4u * i);
    std::memcpy(&g_view[i], &bits, sizeof(float));
  }
  g_view_have.store(true, std::memory_order_release);
}

void NoteGameView(uint8_t* base, uint32_t out) {
  for (uint32_t i = 0; i < 16u; ++i) {
    const uint32_t bits = REX_LOAD_U32(out + 4u * i);
    std::memcpy(&g_game_view[i], &bits, sizeof(float));
  }
}

bool LastGameView(float rows[16]) {
  if (!g_view_have.load(std::memory_order_acquire)) return false;
  for (int i = 0; i < 16; ++i) rows[i] = g_game_view[i];
  return true;
}

void LeanOf(uint32_t pair, bool mirrored_too, float lean[3]) {
  const PairHead& slot = g_pairs[pair % kPairRing];
  const bool its_own = pair != kNoPair && slot.pair.load(std::memory_order_acquire) == pair;
  for (int i = 0; i < 3; ++i) lean[i] = its_own ? slot.lean[i] : g_lean[i];
  if (mirrored_too && Get().mirror) lean[0] = -lean[0];
}

bool LastView(float rows[16]) {
  if (!g_view_have.load(std::memory_order_acquire)) return false;
  for (int i = 0; i < 16; ++i) rows[i] = g_view[i];
  return true;
}

void SetFly(bool on) { g_fly_want.store(on, std::memory_order_relaxed); }
bool FlyNow() { return g_fly_on; }

void RegisterFlyVars() {
  bridge_var("fly.scale", BRIDGE_F32, &g_fly_scale, 1, "the fly camera: world units per metre the flying head moves the picture (ik.scale's 39.37)");
  bridge_var("fly.cm", BRIDGE_F32, &g_fly_cm, 0, "the fly camera: how far the drawn eye is from the head the game keeps, centimetres");
}

// The view buffer was turned with the anchor (TurnCamera while flying) and handed to the hand hooks (NoteView). Now the
// picture alone is moved to the real head: its turn away from the anchor in the anchor's own axes, and its walk away
// from the anchor, laid along the anchor-turned rows (a head-local (a, b, c) in OpenXR axes lands at a*right + b*up -
// c*fwd, as in TurnCamera), times fly.scale.
void FlyView(uint8_t* base, uint32_t out, uint32_t pair) {
  if (!g_fly_on) { g_fly_cm = 0.0f; return; }
  const float* eq = g_eye_q;
  const float* ep = g_eye_p;
  if (pair != kNoPair) {
    const PairHead& slot = g_pairs[pair % kPairRing];
    if (slot.pair.load(std::memory_order_acquire) == pair) { eq = slot.eye_q; ep = slot.eye_p; }
  }
  const bool mirror = Get().mirror;   // mirrored in X: the turn about up and forward reverses, and x walks the other way
  const Rot a = FromQuat(g_fly_q0[0], mirror ? -g_fly_q0[1] : g_fly_q0[1], mirror ? -g_fly_q0[2] : g_fly_q0[2], g_fly_q0[3]);
  const Rot e = FromQuat(eq[0], mirror ? -eq[1] : eq[1], mirror ? -eq[2] : eq[2], eq[3]);
  float m[3][3];   // the real head's axes in the anchor's own axes: a^T e
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) m[i][j] = a.m[0][i] * e.m[0][j] + a.m[1][i] * e.m[1][j] + a.m[2][i] * e.m[2][j];
  const float d[3] = {(mirror ? -1.0f : 1.0f) * (ep[0] - g_fly_p0[0]), ep[1] - g_fly_p0[1], ep[2] - g_fly_p0[2]};
  float l[3];      // the walk in the anchor's own axes
  for (int i = 0; i < 3; ++i) l[i] = a.m[0][i] * d[0] + a.m[1][i] * d[1] + a.m[2][i] * d[2];
  constexpr uint32_t kRowRight = 0u, kRowDown = 16u, kRowFwd = 32u, kPos = 48u;   // the view buffer (dossier 6d)
  auto load = [&](uint32_t at) { const uint32_t bits = REX_LOAD_U32(out + at); float f; std::memcpy(&f, &bits, 4); return f; };
  auto store = [&](uint32_t at, float f) { uint32_t bits; std::memcpy(&bits, &f, 4); REX_STORE_U32(out + at, bits); };
  float r[3], u[3], f[3], p[3];
  for (uint32_t i = 0; i < 3u; ++i) {
    r[i] = load(kRowRight + 4u * i);
    u[i] = -load(kRowDown + 4u * i);
    f[i] = load(kRowFwd + 4u * i);
    p[i] = load(kPos + 4u * i);
  }
  for (uint32_t i = 0; i < 3u; ++i) {
    const float nr = m[0][0] * r[i] + m[1][0] * u[i] - m[2][0] * f[i];
    const float nu = m[0][1] * r[i] + m[1][1] * u[i] - m[2][1] * f[i];
    const float nf = -(m[0][2] * r[i] + m[1][2] * u[i] - m[2][2] * f[i]);
    const float np = p[i] + (l[0] * r[i] + l[1] * u[i] - l[2] * f[i]) * g_fly_scale;
    store(kRowRight + 4u * i, nr);
    store(kRowDown + 4u * i, -nu);
    store(kRowFwd + 4u * i, nf);
    store(kPos + 4u * i, np);
  }
  g_fly_cm = std::sqrt(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]) * 100.0f;
}

}  // namespace dkxr

namespace dkxr {

bool LastHandsInRoom(HandSample* out) {
  if (!LastHands(out)) return false;
  for (int k = 0; k < 2; ++k) {
    dkbody::TurnPoseBy(-out->turned, out->grip[k], out->head_p);
    dkbody::TurnPoseBy(-out->turned, out->aim[k], out->head_p);
  }
  float head[7] = {out->head_p[0], out->head_p[1], out->head_p[2], out->head_q[0], out->head_q[1], out->head_q[2], out->head_q[3]};
  dkbody::TurnPoseBy(-out->turned, head, out->head_p);
  for (int i = 0; i < 4; ++i) out->head_q[i] = head[3 + i];
  return true;
}

bool LastHands(HandSample* out) {
  std::lock_guard<std::mutex> lock(g_hands_mu);
  if (g_hands.serial == 0) return false;
  *out = g_hands;
  return true;
}

}  // namespace dkxr
