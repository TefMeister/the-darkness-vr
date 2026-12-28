// vr_gun_model.cpp -- the pistol's slide and magazine SEEN to move, and a magazine seen in the left hand, all from the
// game's own pistol model (2026-12-02, /pd, static; DRK-015). The rules and what the model holds: vr_gun_model_logic.h.
// NOT RUN: [compile-verified] at most until a run on the pretend headset.
//
// WHERE [inferred-static 2026-12-02, from the generated code]:
//   sub_821D4BC8 (the held-item record's set-up, already hooked in vr_one_gun.cpp) fills the draw's animation state
//   (r9, 88 bytes) and, when its caller hands it a place to make one (the character drawers do), a skeleton instance
//   for the item: animation state + 64. Its last call is
//     sub_821D3DA0(r3 = the record, r4 = the item's skeleton, r5 = the animation state, r6 = the item's world 4x4,
//                  r7, r8 = &time)
//   which asks the item for its animation layers (sub_82428238) and works the bones out (sub_824220E8). Two ways out:
//     (a) layers playing: the instance's bone-to-world table *(instance + 36) + 64 * bone is filled (the same table
//         the fingers are posed in, dossier 6i: rows = axes, row 3 = position, p' = p * M);
//     (b) no layer playing: animation state + 64 is set to 0 and the item is drawn stiff from its world matrix.
//   This hook runs the original and then, for the player's right-hand gun (and the left-hand record when it stands in
//   as the magazine), moves or folds away single bones in that table. In case (b) there is no table to change, so,
//   only when something has to change, the instance the caller made is put back with every bone = the item's world
//   matrix (what "stiff" means) and then changed. [hypothesis: an instance whose bones all equal the item's matrix
//   draws the same picture as no instance; the first run's picture settles it: gunmodel.stiff 0 switches (b) off].
//   Only a gun known by its whole skeleton is touched (Identify: bone count and every pivot), and of it only the bones its
//   row in vr_gun_table.cpp names as moving parts (dkgt::Parts; 2026-12-23, port b093: until then the 1911 alone).
//
// The thread's "which record is being set up" comes from vr_one_gun.cpp's hook (Begin / End), so nothing here guesses
// whose gun it is.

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
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "vr_gun_model.h"
#include "vr_gun_model_logic.h"
#include "vr_gun_table.h"
#include "vr_hand_reload.h"
#include "vr_left_rounds_logic.h"
#include "vr_one_gun.h"
#include "vr_gun_aim.h"
#include "vr_shot_clock.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kStateInstance = 64u;      // animation state + this: the skeleton instance (0 = drawn stiff)
constexpr uint32_t kInstWorld = 36u;          // instance + this: the bone-to-world 4x4 table (64 bytes a bone)
constexpr uint32_t kInstWorldCount = 60u;     // u16: how many bones that table holds
constexpr uint32_t kSkelNodes = 12u;          // skeleton + this: the node block; + 0 the count, + 16 the 48-byte records
constexpr uint32_t kNodeFirst = 16u, kNodeSize = 48u;   // a record starts with the bone's pivot (vec4)
constexpr uint32_t kMatrix = 64u;
constexpr uint32_t kSizeBonesMax = 64u;       // no gun's skeleton has more bones than this (the Weapon tab's size)
constexpr uint32_t kFrameBone = 0u;           // the bone a folded part is folded onto (the skeleton's root)
constexpr int kDefaultGun = 0;                // the 1911's row: the magazine's way for a gun that has none of its own
constexpr int kLogMax = 60;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_GUN_MODEL"); return e ? std::atoi(e) : 1; }();
int32_t g_stiff = 1;                          // gunmodel.stiff: 1 = also when no animation plays (case b)
dkgm::Settings g_set;                         // mag_down is the gun's own at every use (WantFor)
float g_down_test[2] = {0.0f, 0.0f};          // gunmodel.down_x / down_z: test, both 0 = the gun's own way
int32_t g_rack_bone = -1, g_mag_bone = -1;    // gunmodel.rack_bone / mag_bone: the right-hand gun's, from its row
uint32_t g_rack_draws = 0, g_mag_draws = 0;   // gunmodel.rack_draws / mag_draws: draws with that part moved or folded
float g_rack_off = 0.0f, g_mag_off_shown = 0.0f;   // gunmodel.rack_off / mag_off: how far each was moved at the last draw
std::atomic<float> g_slide_back{0.0f}, g_well_in{-1.0f};
std::atomic<bool> g_mag_move{false};          // 2026-12-22 (DRK-039 Moves): the app plays the magazine's pull
std::atomic<float> g_mag_off[3] = {};
std::atomic<uint32_t> g_drops_seen{0};
std::atomic<int64_t> g_drop_ms{-1};
uint32_t g_moved = 0, g_stiff_made = 0, g_other_model = 0, g_no_instance = 0;
uint32_t g_nodes_shown = 0;
int32_t g_left_shown = 0, g_mag_gun_shown = 1;
float g_left_tune[3] = {0.0f, 0.0f, 0.0f};    // gunmodel.left_x / _y / _z: the left hand's magazine moved, the model's own space
float g_left_off_shown[3] = {0.0f, 0.0f, 0.0f};   // gunmodel.left_off_x / _y / _z: how far it was moved at the last draw
uint32_t g_left_draws = 0;                    // gunmodel.left_draws: draws of the left-hand record as a magazine
char g_text[160] = "not started";
std::atomic<int> g_log{0};

// ---- 2026-12-07 (DRK-027): which gun the drawn right hand holds, and where its model sits in that hand ----
constexpr int64_t kGunFreshMs = 500;          // a gun not drawn for this long is not in the hand any more
constexpr int kRelLogAt = 30;                 // the place is logged once this many samples are in (about half a second)
std::mutex g_gun_mu;                          // the draw thread writes, the hand hook reads
int g_gun = -1;                               // dkgt index of the right hand's gun
int64_t g_gun_ms = -1;
dkgt::Rel g_rel;
int32_t g_gun_shown = -1;                     // gunmodel.gun
uint32_t g_rel_samples = 0;                   // gunmodel.rel_n
char g_gun_text[400] = "no gun seen yet";     // gunmodel.gun_text (2026-12-07 b079: the full learned place too)

thread_local int tl_role = dkgunmodel::kNoRole;
thread_local bool tl_done = false;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

inline float GuestFloat(uint8_t* base, uint32_t a) {
  const uint32_t bits = REX_LOAD_U32(a);
  float v;
  std::memcpy(&v, &bits, sizeof(v));
  return v;
}

inline void StoreGuestFloat(uint8_t* base, uint32_t a, float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, sizeof(bits));
  REX_STORE_U32(a, bits);
}

void LoadMatrix(uint8_t* base, uint32_t a, float m[16]) {
  for (int i = 0; i < 16; ++i) m[i] = GuestFloat(base, a + 4u * i);
}

void StoreMatrix(uint8_t* base, uint32_t a, const float m[16]) {
  for (int i = 0; i < 16; ++i) StoreGuestFloat(base, a + 4u * i, m[i]);
}

// 2026-12-11 (DRK-039, the Weapon tab's size, vr_gun_aim.h): THE LAST WRITE on the right-hand gun's matrices: the item's
// own world matrix made s times as big about its own origin, and with it every bone of its instance (when it has one:
// an animation playing, or the pistol's instance put back). The place was learned from the unscaled matrix before this.
uint32_t g_sized = 0;
float g_size_shown = 1.0f;
void ScaleAbout(float m[16], const float origin[3], float s) {
  for (int i = 0; i < 12; ++i) m[i] *= s;
  for (int i = 0; i < 3; ++i) m[12 + i] = origin[i] + s * (m[12 + i] - origin[i]);
}
void SizeRightGun(uint8_t* base, uint32_t state, uint32_t world) {
  const float s = dkaim::Scale();
  g_size_shown = s;
  if (s == 1.0f) return;
  float item[16], origin[3];
  LoadMatrix(base, world, item);
  for (int i = 0; i < 3; ++i) origin[i] = item[12 + i];
  ScaleAbout(item, origin, s);
  StoreMatrix(base, world, item);
  const uint32_t inst = REX_LOAD_U32(state + kStateInstance);
  const uint32_t table = inst != 0u ? REX_LOAD_U32(inst + kInstWorld) : 0u;
  const uint32_t count = table != 0u ? REX_LOAD_U16(inst + kInstWorldCount) : 0u;
  for (uint32_t b = 0; b < count && b < kSizeBonesMax; ++b) {
    float m[16];
    LoadMatrix(base, table + kMatrix * b, m);
    ScaleAbout(m, origin, s);
    StoreMatrix(base, table + kMatrix * b, m);
  }
  ++g_sized;
}

void Say(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[GUNMODEL] {}", what);
}

// The magazine's way out of that gun (vr_gun_model.h, MagWay).
void WayOf(int gun, float down[3], float* length) {
  const bool own = gun >= 0 && dkgt::At(gun).parts.magazine >= 0;
  const dkgt::Parts& p = dkgt::At(own ? gun : kDefaultGun).parts;
  for (int i = 0; i < 3; ++i) down[i] = p.mag_down[i];
  if (g_down_test[0] != 0.0f || g_down_test[1] != 0.0f) {
    down[0] = g_down_test[0];
    down[1] = 0.0f;
    down[2] = g_down_test[1];
  }
  if (length != nullptr) *length = p.mag_len;
}

// How far back the game's own animation has bone `rack` against the frame, along the model's -x (0 = no animation playing).
float GameSlideBack(uint8_t* base, uint32_t state, int rack) {
  const uint32_t inst = rack >= 0 ? REX_LOAD_U32(state + kStateInstance) : 0u;
  const uint32_t table = inst != 0u ? REX_LOAD_U32(inst + kInstWorld) : 0u;
  if (table == 0u || REX_LOAD_U16(inst + kInstWorldCount) <= static_cast<uint32_t>(rack)) return 0.0f;
  float r[16], f[16];
  LoadMatrix(base, table + kMatrix * static_cast<uint32_t>(rack), r);
  LoadMatrix(base, table + kMatrix * kFrameBone, f);
  float back = 0.0f;
  for (int i = 0; i < 3; ++i) back -= (r[12 + i] - f[12 + i]) * f[i];
  return back;
}

// What the logic wants now of that gun. shot_back: what a held shot adds to the slide over the game's own (can be under 0).
dkgm::Out Want(int gun, float shot_back = 0.0f) {
  dkgm::In in{};
  bool in_gun = true, in_hand = false;
  unsigned drops = 0;
  dkreload::Look(&in_gun, &drops, &in_hand);
  if (drops != g_drops_seen.exchange(drops)) g_drop_ms.store(NowMs());
  const int64_t t0 = g_drop_ms.load();
  const float hand_back = g_slide_back.load(std::memory_order_relaxed);
  in.slide_back = hand_back > 0.0f ? std::fmax(hand_back, shot_back) : shot_back;
  in.well_in = g_well_in.load(std::memory_order_relaxed);
  in.mag_in_gun = in_gun;
  in.mag_in_hand = in_hand;
  in.mag_move = g_mag_move.load(std::memory_order_relaxed);
  for (int i = 0; i < 3; ++i) in.mag_off[i] = g_mag_off[i].load(std::memory_order_relaxed);
  in.drop_s = t0 < 0 ? -1.0f : static_cast<float>(NowMs() - t0) * 0.001f;
  g_mag_gun_shown = in_gun ? 1 : 0;
  dkgm::Settings s = g_set;
  WayOf(gun, s.mag_down, nullptr);
  return dkgm::Step(in, s);
}

// Which gun this skeleton is (vr_gun_table.h): its bone count and every bone's pivot.
int Identify(uint8_t* base, uint32_t skel) {
  const uint32_t block = REX_LOAD_U32(skel + kSkelNodes);
  if (block == 0u) return -1;
  const uint32_t nodes = REX_LOAD_U32(block);
  g_nodes_shown = nodes;
  if (nodes == 0u || nodes > static_cast<uint32_t>(dkgt::kMaxNodes)) return -1;
  float piv[dkgt::kMaxNodes][3] = {};
  for (uint32_t b = 0; b < nodes; ++b)
    for (int i = 0; i < 3; ++i) piv[b][i] = GuestFloat(base, block + kNodeFirst + kNodeSize * b + 4u * i);
  return dkgt::Find(static_cast<int>(nodes), piv);
}

// 2026-12-28 (DRK-039): the parts of the right hand's gun as this draw leaves them, before the Weapon tab's size: the
// frame, the slide / bolt / pump and the magazine, in the gun's own space (dkgm::PoseOf). For the app's gun shapes.
dkgm::PartPose g_part[dkgunmodel::kPartPoses];   // under g_gun_mu
void NotePartPoses(uint8_t* base, uint32_t skel, uint32_t state, uint32_t world, int gun) {
  dkgm::PartPose got[dkgunmodel::kPartPoses];
  if (gun >= 0) {
    const dkgt::Parts& p = dkgt::At(gun).parts;
    const int bone[dkgunmodel::kPartPoses] = {static_cast<int>(kFrameBone), p.rack, p.magazine};
    const uint32_t block = REX_LOAD_U32(skel + kSkelNodes);
    const uint32_t inst = REX_LOAD_U32(state + kStateInstance);
    const uint32_t table = inst != 0u ? REX_LOAD_U32(inst + kInstWorld) : 0u;
    const int count = table != 0u ? static_cast<int>(REX_LOAD_U16(inst + kInstWorldCount)) : 0;
    float item[16];
    LoadMatrix(base, world, item);
    for (int k = 0; k < dkgunmodel::kPartPoses; ++k) {
      if (bone[k] < 0 || block == 0u) continue;
      const uint32_t b = static_cast<uint32_t>(bone[k]);
      float pivot[3], m[16];
      for (uint32_t i = 0; i < 3u; ++i) pivot[i] = k == 0 ? 0.0f : GuestFloat(base, block + kNodeFirst + kNodeSize * b + 4u * i);   // the frame: the gun's own origin
      if (bone[k] < count) LoadMatrix(base, table + kMatrix * b, m); else std::memcpy(m, item, sizeof(m));   // no instance: the gun is stiff
      got[k] = dkgm::PoseOf(item, m, pivot);
    }
  }
  std::lock_guard<std::mutex> lock(g_gun_mu);
  for (int k = 0; k < dkgunmodel::kPartPoses; ++k) g_part[k] = got[k];
}

// The right hand's gun was drawn with this item matrix: note which gun it is and learn where it sits in the hand.
void NoteRightGun(int gun, const float item[16]) {
  float pt[3], ax[3][3];
  const bool still = dkgun::LastHandFrame(pt, ax);
  std::lock_guard<std::mutex> lock(g_gun_mu);
  if (gun != g_gun) {
    g_gun = gun;
    g_rel = dkgt::Rel{};
    g_rel_samples = 0;
    std::snprintf(g_gun_text, sizeof(g_gun_text), "%s", gun >= 0 ? dkgt::At(gun).name : "a gun not in the table (the old zones)");
    REXGPU_INFO("[GUNS] in the drawn right hand: {}{}{}", g_gun_text, gun >= 0 ? ", a " : "", gun >= 0 ? dkgt::KindName(dkgt::At(gun).kind) : "");
  }
  g_gun_ms = NowMs();
  g_gun_shown = gun;
  if (gun < 0 || !still) return;
  dkgt::Learn(&g_rel, item, pt, ax);
  g_rel_samples = static_cast<uint32_t>(g_rel.samples);
  // b079: the text is refreshed every kRelLogAt samples with the whole learned place (rot[k][a] = model axis a along
  // the controller's axis k: k = right, back, up; a = barrel x, side y, up z), so a run can read it at any time; the
  // log line is written once, at the first kRelLogAt.
  if (g_rel.samples % kRelLogAt == 0) {
    const bool sane = dkgt::Sane(g_rel);
    const float(&r)[3][3] = g_rel.rot;
    std::snprintf(g_gun_text, sizeof(g_gun_text),
                  "%s: origin %.2f right %.2f back %.2f up of the right grip; barrel x -> %.2f %.2f %.2f, side y -> %.2f %.2f "
                  "%.2f, up z -> %.2f %.2f %.2f (right back up); scale %.2f; n %d: %s",
                  dkgt::At(gun).name, g_rel.t[0], g_rel.t[1], g_rel.t[2], r[0][0], r[1][0], r[2][0], r[0][1], r[1][1],
                  r[2][1], r[0][2], r[1][2], r[2][2], g_rel.scale, g_rel.samples,
                  sane ? "its zones ride on it" : "NOT a gun held in this hand: the old zones");
    if (g_rel.samples == kRelLogAt) REXGPU_INFO("[GUNS] {}", g_gun_text);
  }
}

}  // namespace

namespace dkgunmodel {

int HeldGun(dkgt::Rel* rel) {
  std::lock_guard<std::mutex> lock(g_gun_mu);
  if (g_gun < 0 || g_gun_ms < 0 || NowMs() - g_gun_ms > kGunFreshMs) return -1;
  if (rel != nullptr) *rel = g_rel;
  return g_gun;
}

int HeldParts(dkgt::Rel* rel, dkgm::PartPose part[kPartPoses]) {
  const int gun = HeldGun(rel);
  if (gun < 0) return -1;
  std::lock_guard<std::mutex> lock(g_gun_mu);
  for (int k = 0; k < kPartPoses; ++k) part[k] = g_part[k];
  return gun;
}

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("gunmodel.sized", BRIDGE_U32, &g_sized, 0, "draws of the right-hand gun whose size the Weapon tab changed (gunaim.size)");
  bridge_var("gunmodel.size", BRIDGE_F32, &g_size_shown, 0, "the right-hand gun's size as last drawn: 1 = the game's own");
  bridge_var("gunmodel.on", BRIDGE_I32, &g_on, 1, "1 = a gun's slide / handle / pump and magazine are moved on the model, a magazine is seen in the left hand");
  bridge_var("gunmodel.stiff", BRIDGE_I32, &g_stiff, 1, "1 = also while the gun plays no animation (an instance is put back for it); 0 = only while one plays");
  bridge_var("gunmodel.rack_bone", BRIDGE_I32, &g_rack_bone, 0, "the bone that is pulled back on the right-hand gun (slide, handle, bolt, pump; -1 = none)");
  bridge_var("gunmodel.mag_bone", BRIDGE_I32, &g_mag_bone, 0, "the bone that is its magazine (-1 = none)");
  bridge_var("gunmodel.rack_draws", BRIDGE_U32, &g_rack_draws, 0, "draws of the right-hand gun with that part pulled back");
  bridge_var("gunmodel.mag_draws", BRIDGE_U32, &g_mag_draws, 0, "draws of the right-hand gun with its magazine moved or folded away");
  bridge_var("gunmodel.rack_off", BRIDGE_F32, &g_rack_off, 0, "how far back that part was drawn last (world units)");
  bridge_var("gunmodel.mag_off", BRIDGE_F32, &g_mag_off_shown, 0, "how far out the magazine was drawn last (world units)");
  bridge_var("gunmodel.back_x", BRIDGE_F32, &g_set.back[0], 1, "the slide's way back in the model, x (the barrel is +x)");
  bridge_var("gunmodel.back_z", BRIDGE_F32, &g_set.back[2], 1, "the slide's way back in the model, z");
  bridge_var("gunmodel.down_x", BRIDGE_F32, &g_down_test[0], 1, "test: the magazine's way out of the gun in the model, x (x and z both 0 = the gun's own)");
  bridge_var("gunmodel.down_z", BRIDGE_F32, &g_down_test[1], 1, "test: the magazine's way out of the gun in the model, z");
  bridge_var("gunmodel.out", BRIDGE_F32, &g_set.mag_out, 1, "how far a magazine 'half way in' sticks out (world units)");
  bridge_var("gunmodel.fall_s", BRIDGE_F32, &g_set.fall_s, 1, "how long the dropped magazine is seen falling (seconds)");
  bridge_var("gunmodel.moved", BRIDGE_U32, &g_moved, 0, "draws of a held gun whose bones were changed");
  bridge_var("gunmodel.stiff_made", BRIDGE_U32, &g_stiff_made, 0, "of those, draws with no animation playing (the instance put back)");
  bridge_var("gunmodel.other", BRIDGE_U32, &g_other_model, 0, "held items left alone: no gun of the table, or one with no moving part");
  bridge_var("gunmodel.no_inst", BRIDGE_U32, &g_no_instance, 0, "held guns left alone: no skeleton instance to change");
  bridge_var("gunmodel.nodes", BRIDGE_U32, &g_nodes_shown, 0, "the bones of the last held item's skeleton (the pistol: 5)");
  bridge_var("gunmodel.left", BRIDGE_I32, &g_left_shown, 0, "1 while the left-hand record is drawn as a magazine");
  bridge_var("gunmodel.left_x", BRIDGE_F32, &g_left_tune[0], 1, "the left hand's magazine moved along the barrel (model x, world units)");
  bridge_var("gunmodel.left_y", BRIDGE_F32, &g_left_tune[1], 1, "the left hand's magazine moved sideways (model y)");
  bridge_var("gunmodel.left_z", BRIDGE_F32, &g_left_tune[2], 1, "the left hand's magazine moved up (model z)");
  bridge_var("gunmodel.left_off_x", BRIDGE_F32, &g_left_off_shown[0], 0, "how far the left hand's magazine was moved at the last draw, model x");
  bridge_var("gunmodel.left_off_y", BRIDGE_F32, &g_left_off_shown[1], 0, "the same, model y");
  bridge_var("gunmodel.left_off_z", BRIDGE_F32, &g_left_off_shown[2], 0, "the same, model z");
  bridge_var("gunmodel.left_draws", BRIDGE_U32, &g_left_draws, 0, "draws of the left-hand record as a magazine");
  bridge_var("gunmodel.mag_in_gun", BRIDGE_I32, &g_mag_gun_shown, 0, "1 while a magazine sits in the gun (the look only)");
  bridge_var_str("gunmodel.text", g_text, sizeof(g_text), 0, "the gun model's last event");
  bridge_var("gunmodel.gun", BRIDGE_I32, &g_gun_shown, 0, "the drawn right hand's gun in vr_gun_table.cpp's list (-1 = not in it)");
  bridge_var("gunmodel.rel_n", BRIDGE_U32, &g_rel_samples, 0, "samples of where that gun's model sits in the right hand");
  bridge_var_str("gunmodel.gun_text", g_gun_text, sizeof(g_gun_text), 0, "the gun in the right hand and where its model sits");
}

void NoteParts(float slide_back, float well_in) {
  g_slide_back.store(slide_back, std::memory_order_relaxed);
  g_well_in.store(well_in, std::memory_order_relaxed);
}

void NoteMagMove(bool on, const float off_model[3]) {
  for (int i = 0; i < 3; ++i) g_mag_off[i].store(on ? off_model[i] : 0.0f, std::memory_order_relaxed);
  g_mag_move.store(on, std::memory_order_relaxed);
}

void MagWay(int gun, float down[3], float* length) { WayOf(gun, down, length); }

bool LeftDrawn() {
  RegisterVars();
  const bool draw = g_on == 1 && Want(-1).left_draw;   // whether, not where: the same for every gun
  g_left_shown = draw ? 1 : 0;
  return draw;
}

void Begin(int role) {
  tl_role = g_on == 1 ? role : kNoRole;
  tl_done = false;
}

bool End() {
  const bool done = tl_done;
  tl_role = kNoRole;
  tl_done = false;
  return done;
}

}  // namespace dkgunmodel

DECLARE_REX_FUNC(sub_821D3DA0);

REX_HOOK_RAW(sub_821D3DA0) {
  const int role = tl_role;
  if (role == dkgunmodel::kNoRole) {
    __imp__sub_821D3DA0(ctx, base);
    return;
  }
  const uint32_t skel = ctx.r4.u32, state = ctx.r5.u32, world = ctx.r6.u32;
  const uint32_t made = state != 0u ? REX_LOAD_U32(state + kStateInstance) : 0u;   // the instance the caller made
  __imp__sub_821D3DA0(ctx, base);
  if (ctx.r3.u32 == 0u || skel == 0u || state == 0u || world == 0u) return;
  const int gun = Identify(base, skel);
  const dkgt::Parts parts = gun >= 0 ? dkgt::At(gun).parts : dkgt::Parts{-1, -1, {0.0f, 0.0f, -1.0f}, 0.0f};
  if (role == dkgunmodel::kRightGun) {   // 2026-12-07 (DRK-027): every gun, before its own parts below
    float item[16];
    LoadMatrix(base, world, item);
    NoteRightGun(gun, item);
    g_rack_bone = parts.rack;
    g_mag_bone = parts.magazine;
    g_rack_off = g_mag_off_shown = 0.0f;
  }
  // 2026-12-11 (DRK-039): whatever path the gun's own parts take below, the Weapon tab's size is written after it
  struct SizeLast {
    uint8_t* base; uint32_t skel, state, world; int gun; bool right;
    ~SizeLast() { if (right) { NotePartPoses(base, skel, state, world, gun); SizeRightGun(base, state, world); } }
  } size_last{base, skel, state, world, gun, role == dkgunmodel::kRightGun};
  const bool left = role == dkgunmodel::kLeftMagazine;
  // 2026-12-28 (DRK-069): the revolver's own rounds in the palm. Only while the right hand's gun is one of the kind: a
  // revolver that happens to be the hidden left gun has nothing to show for a pistol's magazine.
  const int held = left ? dkgunmodel::HeldGun(nullptr) : -1;
  const bool own_rounds = left && parts.rounds > 0 && held >= 0 && dkgt::At(held).parts.rounds > 0;
  if (!own_rounds && ((parts.rack < 0 && parts.magazine < 0) || (left && parts.magazine < 0))) {   // nothing on it moves, or no magazine to show
    if (g_other_model++ == 0u) {
      char what[150];
      std::snprintf(what, sizeof(what), "a held item left alone: %s (%u bones), no moving part to draw",
                    gun >= 0 ? dkgt::At(gun).name : "not in the gun table", g_nodes_shown);
      Say(what);
    }
    return;
  }
  dkgm::Out want = Want(gun, left ? 0.0f : dkkick::SlideBack(gun, GameSlideBack(base, state, parts.rack)));
  if (left && !want.left_draw) return;
  if (own_rounds) {
    for (int i = 0; i < 3; ++i) g_left_off_shown[i] = want.left_off[i] = dkrounds::kRingToPalm[i] + g_left_tune[i];
    ++g_left_draws;
  } else if (left) {   // 2026-12-27 (DRK-069): a long gun's magazine brought into the palm (LeftOff)
    const uint32_t block = REX_LOAD_U32(skel + kSkelNodes);
    float pivot[3];
    for (int i = 0; i < 3; ++i) pivot[i] = GuestFloat(base, block + kNodeFirst + kNodeSize * static_cast<uint32_t>(parts.magazine) + 4u * i);
    dkgm::LeftOff(pivot, dkgt::At(gun).hand_space, g_left_tune, want.left_off);
    for (int i = 0; i < 3; ++i) g_left_off_shown[i] = want.left_off[i];
    ++g_left_draws;
  }
  if (!left) {
    const bool rack_moves = parts.rack >= 0 && want.rack.off[0] != 0.0f;
    const bool mag_moves = parts.magazine >= 0 && (want.mag.hide || want.mag.off[0] != 0.0f || want.mag.off[1] != 0.0f || want.mag.off[2] != 0.0f);
    if (!rack_moves && !mag_moves) {          // the gun exactly as the game draws it
      tl_done = true;
      return;
    }
  }

  uint32_t inst = REX_LOAD_U32(state + kStateInstance);
  bool stiff = false;
  if (inst == 0u) {                           // case (b): no animation playing
    if (g_stiff != 1 || made == 0u) { ++g_no_instance; return; }
    inst = made;
    stiff = true;
  }
  const uint32_t table = REX_LOAD_U32(inst + kInstWorld);
  const int bones = dkgt::At(gun).nodes;
  if (table == 0u || REX_LOAD_U16(inst + kInstWorldCount) < static_cast<uint32_t>(bones)) { ++g_no_instance; return; }
  float item[16];
  LoadMatrix(base, world, item);
  if (stiff) {
    for (int b = 0; b < bones; ++b) StoreMatrix(base, table + kMatrix * b, item);
    REX_STORE_U32(state + kStateInstance, inst);
    ++g_stiff_made;
  }
  float frame[16];
  LoadMatrix(base, table + kMatrix * kFrameBone, frame);
  if (own_rounds) {   // the cylinder turns with the game's animation, so each round is written fresh from the item, not moved
    const int shown = dkrounds::Shown(parts.rounds, false, dkreload::GoesIn());
    for (int b = 0; b < bones; ++b) {
      const bool round = b >= parts.round_first && b < parts.round_first + shown;
      float m[16];
      std::memcpy(m, item, sizeof(m));
      if (round) dkgm::Move(m, want.left_off); else dkgm::Fold(m, &frame[12]);
      StoreMatrix(base, table + kMatrix * b, m);
    }
    tl_done = true;
    return;
  }
  for (int b = 0; b < bones; ++b) {
    const dkgm::Bone w = dkgm::BoneOf(want, left, b, parts.rack, parts.magazine);
    if (!w.hide && w.off[0] == 0.0f && w.off[1] == 0.0f && w.off[2] == 0.0f) continue;
    float m[16];
    LoadMatrix(base, table + kMatrix * b, m);
    if (w.hide) dkgm::Fold(m, &frame[12]); else dkgm::Move(m, w.off);
    StoreMatrix(base, table + kMatrix * b, m);
    if (left) continue;
    const float far_off = std::sqrt(w.off[0] * w.off[0] + w.off[1] * w.off[1] + w.off[2] * w.off[2]);
    if (b == parts.rack) { ++g_rack_draws; g_rack_off = far_off; }
    if (b == parts.magazine) { ++g_mag_draws; g_mag_off_shown = far_off; }
  }
  tl_done = true;
  if (g_moved++ == 0u || (stiff && g_stiff_made == 1u)) {
    char what[150];
    std::snprintf(what, sizeof(what), "first %s draw changed (%s): slide %.2f back, magazine %s",
                  left ? "left-hand magazine" : dkgt::At(gun).name,
                  stiff ? "no animation playing, instance put back" : "animation playing",
                  want.rack.off[0], want.mag.hide ? "out" : "in or moving");
    Say(what);
  }
}
