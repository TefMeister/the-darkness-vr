// The Darkness VR: the red dot on the barrel, and the Darkness orders where the gun points (2026-12-28, DRK-076). Tefa
// 2026-12-27: the red dots float about and the darklings do not go where the gun points. The reading, with every address:
// engine-research/2026-12-28-reader-pointers.md [inferred-static].
//
// THE DOT is a sprite in the world, drawn once per hand and picture by sub_82164A88. It starts at the gun's muzzle already; the
// game runs it from there to a point the BODY faces. The game has "along the gun" built in for other cases (its row 0 of the
// drawn gun's matrix, 2048 units); that end point is handed to its line trace instead, told by the place it is called from.
// THE ORDERS (a darkling's, the demon arm's, the black hole's) are traces from Jackie's own middle along the body's forward, which
// our port holds level: never at the floor. They keep their start (a gun pushed through a wall must not order what is behind it) and
// get an end toward the place the dot lies on, as far as the game's own reach.
// Nothing of the game's own aim is written: the body turns after that, and its hand solve reads it.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "vr_one_gun.h"
#include "vr_pointers.h"
#include "vr_shot_clock.h"

namespace {

constexpr uint32_t kFromDot = 0x82165018u, kFromOrder = 0x821CCD70u, kFromOrder2 = 0x821CCEECu, kFromArm = 0x821833D4u, kFromHole = 0x8218425Cu;
constexpr uint32_t kDotGunRow = 144u;             // the dot's caller's stack: row 0 of the drawn gun's matrix
constexpr uint32_t kHitFlags = 80u, kHitPlace = 96u, kHitBit = 0x40000000u;   // the trace's result
constexpr uint32_t kRightRecord = 9760u;          // ClientData -> the right hand's held-item record (the caller keeps ClientData in r22)
constexpr float kDotReach = 2048.0f;              // the game's own
constexpr float kOrder2Past = 32.0f;              // the order's second trace starts this far past the first hit
constexpr float kNearest = 8.0f;                  // a dot nearer to the start than this gives no direction
constexpr int64_t kFreshMs = 250;
constexpr float kDeg = 57.29578f;

int EnvInt(const char* name, int otherwise) {
  const char* e = std::getenv(name);
  return e ? std::atoi(e) : otherwise;
}

int32_t g_dot = EnvInt("DK_VR_DOT", 1);           // dot.gun
int32_t g_still = 1;                              // dot.still
int32_t g_orders = EnvInt("DK_VR_ORDERS", 1), g_arm = 1, g_hole = 1;
uint32_t g_dots = 0, g_hits = 0, g_others = 0, g_ordered = 0, g_armed = 0, g_holed = 0, g_stale = 0;
float g_off = 0.0f, g_order_off = 0.0f, g_dist = 0.0f;
float g_order_at[3] = {0, 0, 0}, g_dot_at[3] = {0, 0, 0};
float g_shot_off = -1.0f, g_yaw = 0.0f, g_pitch = 0.0f;
thread_local bool t_order_turned = false;        // this thread's order got our end: its second trace must follow it

struct Dot {                                      // the right gun's: written by a drawing worker, read by the game's own thread
  std::atomic<float> at[3], dir[3];
  std::atomic<int64_t> ms{0};
};
Dot g_right;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Load3(uint8_t* base, uint32_t at, float v[3]) {
  for (uint32_t i = 0; i < 3u; ++i) {
    const uint32_t bits = REX_LOAD_U32(at + 4u * i);
    std::memcpy(&v[i], &bits, sizeof(float));
  }
}
uint32_t Bits(float f) {
  uint32_t b;
  std::memcpy(&b, &f, sizeof(b));
  return b;
}
void Store3(uint8_t* base, uint32_t at, const float v[3]) {
  for (uint32_t i = 0; i < 3u; ++i) REX_STORE_U32(at + 4u * i, Bits(v[i]));
}
float Length(const float v[3]) { return std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); }
float AngleDeg(const float a[3], const float b[3]) {
  const float n = Length(a) * Length(b);
  if (!(n > 1e-6f)) return 0.0f;
  const float c = (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]) / n;
  return std::acos(c > 1.0f ? 1.0f : (c < -1.0f ? -1.0f : c)) * kDeg;
}

// The end of a trace turned toward the dot, `reach` long as the game had it. False = no dot lately: the game's own.
bool TowardDot(uint8_t* base, uint32_t start_at, uint32_t end_at) {
  if (NowMs() - g_right.ms.load(std::memory_order_acquire) > kFreshMs) { ++g_stale; return false; }
  float start[3], end[3], to[3], was[3];
  Load3(base, start_at, start);
  Load3(base, end_at, end);
  for (int i = 0; i < 3; ++i) {
    was[i] = end[i] - start[i];
    to[i] = g_right.at[i].load(std::memory_order_relaxed) - start[i];
  }
  const float reach = Length(was), far_ = Length(to);
  if (!(reach > 1.0f) || !(far_ > kNearest)) return false;
  g_order_off = AngleDeg(was, to);
  for (int i = 0; i < 3; ++i) end[i] = start[i] + to[i] * reach / far_;
  Store3(base, end_at, end);
  for (int i = 0; i < 3; ++i) g_order_at[i] = end[i];
  return true;
}

}  // namespace

namespace dkpoint {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("dot.gun", BRIDGE_I32, &g_dot, 1, "1 = the red dot lies where the gun's barrel points, 0 = the game's own (where the body faces)");
  bridge_var("dot.still", BRIDGE_I32, &g_still, 1, "1 = the dot stays on the aim during the recoil, 0 = it jumps with the gun");
  bridge_var("point.orders", BRIDGE_I32, &g_orders, 1, "1 = a darkling is sent toward the dot, 0 = straight ahead of the body (the game's own)");
  bridge_var("point.arm", BRIDGE_I32, &g_arm, 1, "... the demon arm");
  bridge_var("point.hole", BRIDGE_I32, &g_hole, 1, "... the black hole");
  bridge_var("dot.set", BRIDGE_U32, &g_dots, 0, "dots of the player's put on the barrel's line");
  bridge_var("dot.hits", BRIDGE_U32, &g_hits, 0, "... that met something");
  bridge_var("dot.others", BRIDGE_U32, &g_others, 0, "dots of anybody else's, left as they are");
  bridge_var("dot.off", BRIDGE_F32, &g_off, 0, "degrees between the barrel and the game's own line at the last dot");
  bridge_var("dot.shot_off", BRIDGE_F32, &g_shot_off, 0, "degrees between the dot's line and the last shot's barrel (-1 = no shot yet)");
  bridge_var("dot.x", BRIDGE_F32, &g_dot_at[0], 0, "where the last dot lies, world units");
  bridge_var("dot.y", BRIDGE_F32, &g_dot_at[1], 0, "... y");
  bridge_var("dot.z", BRIDGE_F32, &g_dot_at[2], 0, "... z");
  bridge_var("dot.yaw", BRIDGE_F32, &g_yaw, 0, "the way the dot's line goes in the world, degrees");
  bridge_var("dot.pitch", BRIDGE_F32, &g_pitch, 0, "... up from level");
  bridge_var("dot.dist", BRIDGE_F32, &g_dist, 0, "world units from the muzzle to the last dot");
  bridge_var("point.ordered", BRIDGE_U32, &g_ordered, 0, "darkling orders sent toward the dot");
  bridge_var("point.armed", BRIDGE_U32, &g_armed, 0, "demon arm traces turned toward the dot");
  bridge_var("point.holed", BRIDGE_U32, &g_holed, 0, "black hole traces turned toward the dot");
  bridge_var("point.stale", BRIDGE_U32, &g_stale, 0, "... left to the game: no dot lately (no gun out, no rounds at all)");
  bridge_var("point.off", BRIDGE_F32, &g_order_off, 0, "degrees the last order was turned by");
  bridge_var("point.x", BRIDGE_F32, &g_order_at[0], 0, "where the last order's line ends, world units");
  bridge_var("point.y", BRIDGE_F32, &g_order_at[1], 0, "... y");
  bridge_var("point.z", BRIDGE_F32, &g_order_at[2], 0, "... z");
}

void NoteShot(const float barrel[3]) {
  if (NowMs() - g_right.ms.load(std::memory_order_acquire) > kFreshMs) return;
  const float dir[3] = {g_right.dir[0].load(), g_right.dir[1].load(), g_right.dir[2].load()};
  g_shot_off = AngleDeg(dir, barrel);
}

}  // namespace dkpoint

// The game's line trace: r4 = the start, r5 = the end, r9 = the result; true = something was met.
DECLARE_REX_FUNC(sub_824329D0);

REX_HOOK_RAW(sub_824329D0) {
  const uint32_t from = static_cast<uint32_t>(ctx.lr);
  if (from == kFromDot && g_dot != 0) {
    if (!dkgun::IsPlayersRecord(base, ctx.r22.u32 + kRightRecord)) {
      ++g_others;
      __imp__sub_824329D0(ctx, base);
      return;
    }
    const uint32_t start_at = ctx.r4.u32, end_at = ctx.r5.u32, result = ctx.r9.u32;
    float start[3], dir[3], old_end[3], line[3], end[3];
    Load3(base, start_at, start);
    Load3(base, ctx.r1.u32 + kDotGunRow, dir);
    Load3(base, end_at, old_end);
    if (g_still != 0) dkkick::AimLine(start, dir);
    const float n = Length(dir);
    if (n > 0.5f && n < 2.0f) {
      for (int i = 0; i < 3; ++i) {
        dir[i] /= n;
        line[i] = old_end[i] - start[i];
        end[i] = start[i] + kDotReach * dir[i];
      }
      Store3(base, end_at, end);
      g_off = AngleDeg(line, dir);
      __imp__sub_824329D0(ctx, base);
      const bool hit = (ctx.r3.u32 & 0xFFu) != 0u && (REX_LOAD_U32(result + kHitFlags) & kHitBit) != 0u;
      if (hit) {
        Load3(base, result + kHitPlace, end);
        ++g_hits;
      } else {                                    // the caller takes the end from its own registers then, not from memory
        ctx.r30.u64 = Bits(end[0]);
        ctx.r29.u64 = Bits(end[1]);
        ctx.r28.u64 = Bits(end[2]);
      }
      for (int i = 0; i < 3; ++i) {
        line[i] = end[i] - start[i];
        g_dot_at[i] = end[i];
        g_right.at[i].store(end[i], std::memory_order_relaxed);
        g_right.dir[i].store(dir[i], std::memory_order_relaxed);
      }
      g_right.ms.store(NowMs(), std::memory_order_release);
      g_dist = Length(line);
      g_yaw = std::atan2(dir[1], dir[0]) * kDeg;
      g_pitch = std::atan2(dir[2], std::hypot(dir[0], dir[1])) * kDeg;
      ++g_dots;
      return;
    }
  } else if (from == kFromOrder && g_orders != 0) {
    t_order_turned = TowardDot(base, ctx.r4.u32, ctx.r5.u32);
    if (t_order_turned) ++g_ordered;
  } else if (from == kFromOrder2 && t_order_turned) {
    // past the first thing met: the end is still ours, the start was set along the body's forward
    float hit[3], end[3], on[3];
    Load3(base, ctx.r9.u32 + kHitPlace, hit);
    Load3(base, ctx.r5.u32, end);
    for (int i = 0; i < 3; ++i) on[i] = end[i] - hit[i];
    const float n = Length(on);
    if (n > 1.0f) {
      for (int i = 0; i < 3; ++i) hit[i] += kOrder2Past * on[i] / n;
      Store3(base, ctx.r4.u32, hit);
    }
  } else if (from == kFromArm && g_arm != 0) {
    if (TowardDot(base, ctx.r4.u32, ctx.r5.u32)) ++g_armed;
  } else if (from == kFromHole && g_hole != 0) {
    if (TowardDot(base, ctx.r4.u32, ctx.r5.u32)) ++g_holed;
  }
  __imp__sub_824329D0(ctx, base);
}
