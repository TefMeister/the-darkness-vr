// The Darkness VR: Jackie's drawn body goes along with the lean (2026-12-28, DRK-095, port b134). The reading, with the order of
// every step: engine-research/2026-12-28-reader-body-follows-lean.md [inferred-static].
//
// Ducking 50 cm put the view inside his own chest [seen 2026-12-28, simulator, b129]. The hand step's hook hands over the drawn copy's
// skeleton after the animation and before the arm solve: every composed bone matrix is moved by the lean the VIEW has (one
// kept number for both, or the chest swims against the picture). Arms, gun, coat, laser and spheres are all worked out from
// those matrices afterwards, so they follow by themselves; the hands stay on the controllers.
// THE FEET would sink into the floor, so the legs are solved once more by the game's own two-bone solver (chain 5 the right leg, 4
// the left), to where the feet were plus only the level part of the lean. The game itself lowers him by at most 15 units that way
// on uneven ground; past that (38 cm) the knees would fold shut, so from there on the feet sink.
// Only the picture: the copy the game reckons with is another one, and nothing of the game's own place is written.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "vr_lean.h"

DECLARE_REX_FUNC(sub_821EE4E0);   // the two-bone solver: r3 = IK+32, r4 = skeleton, r5 = its instance, r6 = the target, r7 = world, r8 = CD

namespace {

constexpr uint32_t kSiWorld = 36u, kSiBones = 60u, kBoneBytes = 64u, kRowBytes = 16u, kPlaceRow = 48u;
constexpr uint32_t kSkelNodes = 12u, kNodesHeader = 16u, kNodeBytes = 48u;   // *(skel+12): 48-byte records from +16, each a bind pivot first
constexpr uint32_t kIkBodyPlace = 1376u;       // the place of joint 24 the game's own hand step reads
constexpr uint32_t kIkSolver = 32u, kIkChain = 40u;
constexpr uint32_t kFewestBones = 68u, kMostBones = 512u;
constexpr uint32_t kFrameBytes = 256u, kTargetAt = 128u, kStackAlignMask = ~0xFu;
constexpr uint32_t kPelvis = 1u;
struct Leg { uint8_t chain; uint32_t foot; };
constexpr Leg kLegs[2] = {{5u, 4u}, {4u, 7u}};   // the right one's bones are 2, 3, 4, the left one's 5, 6, 7

int32_t g_body = 1;                                                    // lean.body
int32_t g_legs = [] { const char* e = std::getenv("DK_VR_LEAN_LEGS"); return e ? std::atoi(e) : 1; }();   // lean.legs
float g_legs_most = 15.0f;                                             // lean.legs_most
float g_test_up = 0.0f;                                                // lean.body_test
uint32_t g_shifted = 0, g_solved = 0, g_bones = 0;
float g_pelvis_z = 0.0f, g_foot_z = 0.0f, g_foot_off = 0.0f;

float Load(uint8_t* base, uint32_t at) {
  const uint32_t bits = REX_LOAD_U32(at);
  float f;
  std::memcpy(&f, &bits, sizeof(f));
  return f;
}
void Store(uint8_t* base, uint32_t at, float f) {
  uint32_t bits;
  std::memcpy(&bits, &f, sizeof(bits));
  REX_STORE_U32(at, bits);
}

// where a bone's joint stands: its bind pivot through its composed matrix
void Joint(uint8_t* base, uint32_t nodes, uint32_t worlds, uint32_t bone, float out[3]) {
  const uint32_t pivot = nodes + kNodesHeader + kNodeBytes * bone, m = worlds + kBoneBytes * bone;
  for (uint32_t i = 0; i < 3u; ++i) {
    out[i] = Load(base, m + kPlaceRow + 4u * i);
    for (uint32_t k = 0; k < 3u; ++k) out[i] += Load(base, pivot + 4u * k) * Load(base, m + kRowBytes * k + 4u * i);
  }
}

}  // namespace

namespace dklean {

void RegisterBodyVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("lean.body", BRIDGE_I32, &g_body, 1, "1 = Jackie's drawn body goes along with the lean");
  bridge_var("lean.legs", BRIDGE_I32, &g_legs, 1, "1 = his feet stay on the floor when he ducks (the knees bend), 0 = they sink into it");
  bridge_var("lean.legs_most", BRIDGE_F32, &g_legs_most, 1, "how far down the knees bend, world units; the feet sink for the rest");
  bridge_var("lean.body_test", BRIDGE_F32, &g_test_up, 1, "test: the body moved up by this many world units with no lean at all");
  bridge_var("lean.body_moved", BRIDGE_U32, &g_shifted, 0, "poses of the drawn body moved");
  bridge_var("lean.legs_solved", BRIDGE_U32, &g_solved, 0, "legs solved again");
  bridge_var("lean.bones", BRIDGE_U32, &g_bones, 0, "bones moved a pose");
  bridge_var("lean.pelvis_z", BRIDGE_F32, &g_pelvis_z, 0, "the drawn pelvis' height in the world after the move");
  bridge_var("lean.foot_z", BRIDGE_F32, &g_foot_z, 0, "the drawn right foot's height after the move and the leg solve");
  bridge_var("lean.foot_off", BRIDGE_F32, &g_foot_off, 0, "world units a foot is from where it was wanted after the last solve");
}

void MoveBody(PPCContext& ctx, uint8_t* base, uint32_t ik, uint32_t skel, uint32_t si, uint32_t world, uint32_t cd) {
  RegisterBodyVars();
  float by[3];
  LastWorldLean(by);
  by[2] += g_test_up;
  const uint32_t worlds = si != 0u ? REX_LOAD_U32(si + kSiWorld) : 0u, n = si != 0u ? REX_LOAD_U16(si + kSiBones) : 0u;
  if (worlds == 0u || n < kFewestBones || n > kMostBones) return;
  const uint32_t nodes = skel != 0u ? REX_LOAD_U32(skel + kSkelNodes) : 0u;
  if (g_body != 1 || (by[0] == 0.0f && by[1] == 0.0f && by[2] == 0.0f)) {
    g_pelvis_z = Load(base, worlds + kBoneBytes * kPelvis + kPlaceRow + 8u);
    return;
  }
  const bool legs = g_legs == 1 && by[2] < 0.0f && nodes != 0u;
  float rows[2][9], want[2][3];
  for (int l = 0; legs && l < 2; ++l) {
    const uint32_t m = worlds + kBoneBytes * kLegs[l].foot;
    for (uint32_t k = 0; k < 3u; ++k)
      for (uint32_t i = 0; i < 3u; ++i) rows[l][3u * k + i] = Load(base, m + kRowBytes * k + 4u * i);
    Joint(base, nodes, worlds, kLegs[l].foot, want[l]);
    want[l][0] += by[0];
    want[l][1] += by[1];
    want[l][2] += std::min(0.0f, by[2] + g_legs_most);
  }
  for (uint32_t b = 0; b < n; ++b)
    for (uint32_t i = 0; i < 3u; ++i) {
      const uint32_t at = worlds + kBoneBytes * b + kPlaceRow + 4u * i;
      Store(base, at, Load(base, at) + by[i]);
    }
  for (uint32_t i = 0; i < 3u; ++i) Store(base, ik + kIkBodyPlace + 4u * i, Load(base, ik + kIkBodyPlace + 4u * i) + by[i]);
  g_bones = n;
  ++g_shifted;
  if (legs) {
    const PPCContext saved = ctx;
    const uint8_t chain = REX_LOAD_U8(ik + kIkChain);
    const uint32_t frame = (ctx.r1.u32 - kFrameBytes) & kStackAlignMask, target = frame + kTargetAt;
    REX_STORE_U32(frame, ctx.r1.u32);            // back chain
    float off = 0.0f;
    for (int l = 0; l < 2; ++l) {
      for (uint32_t k = 0; k < 3u; ++k) {
        for (uint32_t i = 0; i < 3u; ++i) Store(base, target + kRowBytes * k + 4u * i, rows[l][3u * k + i]);
        Store(base, target + kRowBytes * k + 12u, 0.0f);
        Store(base, target + kPlaceRow + 4u * k, want[l][k]);
      }
      Store(base, target + kPlaceRow + 12u, 1.0f);
      REX_STORE_U8(ik + kIkChain, kLegs[l].chain);
      ctx.r1.u64 = frame;
      ctx.r3.u64 = ik + kIkSolver;
      ctx.r4.u64 = skel;
      ctx.r5.u64 = si;
      ctx.r6.u64 = target;
      ctx.r7.u64 = world;
      ctx.r8.u64 = cd;
      ctx.r9.u64 = 0u;
      ctx.r10.u64 = 0u;
      __imp__sub_821EE4E0(ctx, base);
      ++g_solved;
      float at[3];
      Joint(base, nodes, worlds, kLegs[l].foot, at);
      off = std::max(off, std::sqrt((at[0] - want[l][0]) * (at[0] - want[l][0]) + (at[1] - want[l][1]) * (at[1] - want[l][1]) + (at[2] - want[l][2]) * (at[2] - want[l][2])));
    }
    REX_STORE_U8(ik + kIkChain, chain);
    const auto fpscr = ctx.fpscr;                // the host's rounding state as it is now, not as it was
    ctx = saved;
    ctx.fpscr = fpscr;
    g_foot_off = off;
  }
  g_pelvis_z = Load(base, worlds + kBoneBytes * kPelvis + kPlaceRow + 8u);
  if (nodes != 0u) {
    float at[3];
    Joint(base, nodes, worlds, kLegs[0].foot, at);
    g_foot_z = at[2];
  }
}

}  // namespace dklean
