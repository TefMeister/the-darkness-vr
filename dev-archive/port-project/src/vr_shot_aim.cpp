// vr_shot_aim.cpp -- the SHOT goes where the controller points; the player's view angles are never touched
// (2026-11-28, DRK-013; after designs 1-5 of "write the gun's direction into the view angles" turned Jackie's body).
//
// The fire path (static read + seen live on the simulator, 2026-11-28; modding note 2026-11-28c):
//   the weapon item's activate (the pistols are CRPG_Object_Gun, vtable 0x8206F578) -> sub_82325E70 ->
//   sub_82325770(this, r4 = a 4x4 matrix, r5 = root, r6 = the owner's object number, r7, r8, r9)
//   -> the gun's spawn sub_8232C670 -> sub_82325530 (r6 = the matrix the projectile is made with).
// The matrix handed to sub_82325770 is the CAMERA's (start = the camera's place, row 0 = the view's forward). The
// gun's spawn takes the START from the gun model's muzzle (sub_822C3778, the hand's bone) and only the DIRECTION
// from this matrix, adds the spread, and the projectile flies along row 0 of the result.
// A matrix is 16 floats: row 0 forward, row 1 left, row 2 up, row 3 (+48) the start point.
//
// The hooks:
//   sub_82325770   for a shot of the player's (it starts at the camera), with shot.aim = 1 (DK_VR_SHOT_AIM) rows 0..2
//                  are rebuilt around the controller's direction for the length of the call and put back after it
//                  (the caller's matrix is the character's cached camera matrix, used by other things too).
//   sub_822C3778   the muzzle matrix of the gun model: logged; with shot.aim = 2 the direction is the gun MODEL's
//                  own (row shot.barrel_row), so the shot leaves along the barrel that is seen.
//   sub_82325530   the matrix the projectile is made with: logged (shot.final_off), nothing changed unless the
//                  test switch shot.pos is 1.
//   sub_8231DF38   a projectile hit something (r5 = the hit point): for the player's last shot, how far the hit
//                  lies off the line the projectile was started on (shot.hit_off, degrees) and how far away
//                  (shot.hit_dist). Read only. [compile-verified 2026-11-28, not run]
//   shot.log > 0   that many [SHOT] lines go into the log.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "vr_shot_aim.h"
#include "vr_shot_clock.h"
#include "vr_pointers.h"
#include "vr_wide_view.h"
#include "vr_xr_head.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int64_t kFreshMs = 250;          // a controller direction older than this is not used
constexpr float kNearCamDefault = 8.0f;    // world units: a shot that starts this near the camera is the player's
constexpr float kDegToRad = 0.01745329252f;
constexpr float kMinFlat = 0.001f;         // below this the direction is straight up / down: the left row falls back
constexpr uint32_t kMatPos = 48u;          // the matrix's start point
constexpr int kViewFwd = 8, kViewPos = 12; // dkxr::LastView rows: +32 forward, +48 position (floats 8.., 12..)
constexpr int kLastRow = 2;                // a matrix has direction rows 0..2
// The weapon item's fields the gun's spawn works from (dossier 6j), logged with a shot:
constexpr uint32_t kItemGunAttach = 392u;  // the attach point on the gun model (the muzzle), -1 = none
constexpr uint32_t kItemBodyAttach = 474u; // the attach point on the body model (a byte)
constexpr uint32_t kItemHandBone = 483u;   // the hand's bone (a byte)
constexpr uint32_t kClusterOwner = 626u;   // the projectile cluster's shooter: u16, the object number times 8
constexpr uint32_t kOwnerShift = 3u;
constexpr float kMinHitDist = 1.0f;        // a hit nearer the muzzle than this gives no angle
constexpr uint32_t kItemFlags = 580u;      // bit 0x10000000: the shot's direction comes from the muzzle matrix too

int EnvInt(const char* name, int fallback) { const char* e = std::getenv(name); return e ? std::atoi(e) : fallback; }
float EnvFloat(const char* name, float fallback) { const char* e = std::getenv(name); return e ? float(std::atof(e)) : fallback; }

int32_t g_on = EnvInt("DK_VR_SHOT_AIM", 0);
int32_t g_log = EnvInt("DK_VR_SHOT_LOG", 0);
int32_t g_pos = EnvInt("DK_VR_SHOT_POS", 0);
int32_t g_left = EnvInt("DK_VR_SHOT_LEFT", 0);
int32_t g_barrel_row = EnvInt("DK_VR_SHOT_BARREL_ROW", 0);
float g_barrel_sign = EnvFloat("DK_VR_SHOT_BARREL_SIGN", 1.0f);
float g_near = EnvFloat("DK_VR_SHOT_NEAR", kNearCamDefault);
float g_trim_yaw = EnvFloat("DK_VR_SHOT_TRIM_YAW", 0.0f);
float g_trim_pitch = EnvFloat("DK_VR_SHOT_TRIM_PITCH", 0.0f);
float g_muzzle = EnvFloat("DK_VR_SHOT_MUZZLE", 0.0f);
uint32_t g_obj = 0, g_calls = 0, g_set = 0, g_last_obj = 0, g_last_self = 0;
float g_last_off_deg = 0.0f, g_barrel_off_deg = 0.0f, g_final_off_deg = 0.0f, g_hit_off_deg = 0.0f, g_hit_dist = 0.0f;
uint32_t g_hits = 0;
float g_at[3] = {};                        // shot.at_x / _y / _z: the gun model's muzzle at the player's last shot, as the game gave it
// The line the player's last projectile was started on (written at the spawn, read at the hit; another thread may
// run the hit, so each float is its own atomic: a torn read costs one wrong test line, never the game).
std::atomic<float> g_line_start[3], g_line_dir[3];
std::atomic<bool> g_have_line{false};

struct HandNote {
  std::atomic<float> fwd[3], pos[3];
  std::atomic<int64_t> ms{0};
};
HandNote g_hand[2];

// One shot of the player's, from sub_82325770 down to the spawn, on the thread that runs it.
struct Live {
  bool on = false, have_gun = false;
  uint32_t mat = 0;
  int hand = 1;
  float gun[3] = {0.0f, 0.0f, 0.0f};
};
thread_local Live t_live;

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Vars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("shot.aim", BRIDGE_I32, &g_on, 1, "the player's shots: 0 = the game's own (the camera), 1 = where the controller points, 2 = along the gun model's barrel");
  bridge_var("shot.log", BRIDGE_I32, &g_log, 1, "test: this many [SHOT] lines go into the log");
  bridge_var("shot.pos", BRIDGE_I32, &g_pos, 1, "test: 1 = the shot also STARTS at the controller (plus shot.muzzle along it); 0 = the gun's muzzle");
  bridge_var("shot.left", BRIDGE_I32, &g_left, 1, "which controller aims: 0 = the right one, 1 = the left one, 2 = the one nearer the gun's muzzle");
  bridge_var("shot.near", BRIDGE_F32, &g_near, 1, "a shot handed down from within this many world units of the camera is the player's");
  bridge_var("shot.obj", BRIDGE_U32, &g_obj, 0, "the player's object number, learnt from the first such shot");
  bridge_var("shot.trim_yaw", BRIDGE_F32, &g_trim_yaw, 1, "degrees added to the direction, to the right");
  bridge_var("shot.trim_pitch", BRIDGE_F32, &g_trim_pitch, 1, "degrees added to the direction, upward");
  bridge_var("shot.muzzle", BRIDGE_F32, &g_muzzle, 1, "test, with shot.pos: world units from the controller to the muzzle along the shot");
  bridge_var("shot.barrel_row", BRIDGE_I32, &g_barrel_row, 1, "with shot.aim 2: which row of the gun model's muzzle matrix is the barrel (0..2)");
  bridge_var("shot.barrel_sign", BRIDGE_F32, &g_barrel_sign, 1, "with shot.aim 2: +1 or -1, the barrel along or against that row");
  bridge_var("shot.calls", BRIDGE_U32, &g_calls, 0, "shot spawns seen (everybody's)");
  bridge_var("shot.set", BRIDGE_U32, &g_set, 0, "shots re-aimed");
  bridge_var("shot.last_obj", BRIDGE_U32, &g_last_obj, 0, "the object number of the last shot's owner");
  bridge_var("shot.last_self", BRIDGE_U32, &g_last_self, 0, "the weapon item of the last shot");
  bridge_var("shot.last_off", BRIDGE_F32, &g_last_off_deg, 0, "degrees between the game's direction and the controller's at the last re-aimed shot");
  bridge_var("shot.barrel_off", BRIDGE_F32, &g_barrel_off_deg, 0, "degrees between the gun model's barrel and the controller's direction at the last shot");
  bridge_var("shot.at_x", BRIDGE_F32, &g_at[0], 0, "the gun model's muzzle at the last shot, in the world (units), as the game gave it");
  bridge_var("shot.at_y", BRIDGE_F32, &g_at[1], 0, "... y");
  bridge_var("shot.at_z", BRIDGE_F32, &g_at[2], 0, "... z");
  bridge_var("shot.hits", BRIDGE_U32, &g_hits, 0, "projectile hits of the player's seen");
  bridge_var("shot.hit_off", BRIDGE_F32, &g_hit_off_deg, 0, "degrees between the last hit (seen from the muzzle) and the line the shot was started on");
  bridge_var("shot.hit_dist", BRIDGE_F32, &g_hit_dist, 0, "world units from the muzzle to the last hit");
  bridge_var("shot.final_off", BRIDGE_F32, &g_final_off_deg, 0, "degrees between the projectile's direction and the controller's at the last shot (the spread is in it)");
}

float LoadF(uint8_t* base, uint32_t a) { const uint32_t w = REX_LOAD_U32(a); float f; std::memcpy(&f, &w, 4); return f; }
void StoreF(uint8_t* base, uint32_t a, float f) { uint32_t w; std::memcpy(&w, &f, 4); REX_STORE_U32(a, w); }

bool Hand(int hand, float fwd[3], float pos[3]) {
  const HandNote& n = g_hand[hand];
  if (NowMs() - n.ms.load(std::memory_order_relaxed) > kFreshMs) return false;
  for (int i = 0; i < 3; ++i) { fwd[i] = n.fwd[i].load(std::memory_order_relaxed); pos[i] = n.pos[i].load(std::memory_order_relaxed); }
  return true;
}

float Dist(const float a[3], const float b[3]) {
  return std::sqrt((a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]));
}

float AngleDeg(const float a[3], const float b[3]) {
  const float dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  return std::acos(dot > 1.0f ? 1.0f : (dot < -1.0f ? -1.0f : dot)) / kDegToRad;
}

// A direction with the two trims, as the matrix's rows: forward, left, up (the world's up is +Z).
void Rows(const float gun[3], float rows[3][3]) {
  const float flat = std::sqrt(gun[0] * gun[0] + gun[1] * gun[1]);
  const float yaw = std::atan2(gun[1], gun[0]) - g_trim_yaw * kDegToRad;   // +Y is left, so "to the right" is minus
  const float pitch = std::atan2(gun[2], flat) + g_trim_pitch * kDegToRad;
  float* f = rows[0];
  f[0] = std::cos(pitch) * std::cos(yaw); f[1] = std::cos(pitch) * std::sin(yaw); f[2] = std::sin(pitch);
  float* l = rows[1];
  l[0] = -f[1]; l[1] = f[0]; l[2] = 0.0f;   // up x forward
  float len = std::sqrt(l[0] * l[0] + l[1] * l[1]);
  if (len < kMinFlat) { l[0] = -std::sin(yaw); l[1] = std::cos(yaw); len = 1.0f; }
  l[0] /= len; l[1] /= len;
  float* u = rows[2];   // forward x left
  u[0] = f[1] * l[2] - f[2] * l[1]; u[1] = f[2] * l[0] - f[0] * l[2]; u[2] = f[0] * l[1] - f[1] * l[0];
}

void StoreRows(uint8_t* base, uint32_t mat, const float rows[3][3]) {
  for (uint32_t r = 0; r < 3u; ++r)
    for (uint32_t i = 0; i < 3u; ++i) StoreF(base, mat + 16u * r + 4u * i, rows[r][i]);
}

}  // namespace

namespace dkshot {

void NoteHand(int hand, const float fwd[3], const float pos[3]) {
  if (hand < 0 || hand > 1) return;
  HandNote& n = g_hand[hand];
  for (int i = 0; i < 3; ++i) { n.fwd[i].store(fwd[i], std::memory_order_relaxed); n.pos[i].store(pos[i], std::memory_order_relaxed); }
  n.ms.store(NowMs(), std::memory_order_relaxed);
}

}  // namespace dkshot

DECLARE_REX_FUNC(sub_82325770);

REX_HOOK_RAW(sub_82325770) {
  Vars();
  const uint32_t self = ctx.r3.u32, mat = ctx.r4.u32, obj = ctx.r6.u32;
  ++g_calls;
  g_last_obj = obj;
  g_last_self = self;
  if (mat == 0u) { __imp__sub_82325770(ctx, base); return; }

  float m[16];
  for (uint32_t i = 0; i < 16u; ++i) m[i] = LoadF(base, mat + 4u * i);
  float view[16] = {};
  const bool have_view = dkxr::LastGameView(view);   // the shot starts at the game's own camera, not at a leaned one
  float hf[2][3] = {}, hp[2][3] = {};
  const bool have[2] = {Hand(0, hf[0], hp[0]), Hand(1, hf[1], hp[1])};
  const float cam_dist = have_view ? Dist(m + 12, view + kViewPos) : -1.0f;
  const bool players = cam_dist >= 0.0f && cam_dist < g_near;

  if (g_log > 0 && players) {
    --g_log;
    REXGPU_INFO("[SHOT] self={:08X} vt={:08X} obj={} r7={} r8={} r9={} fwd=({:.3f} {:.3f} {:.3f}) pos=({:.1f} {:.1f} {:.1f}) cam_dist={:.1f} | "
                "R have={} fwd=({:.3f} {:.3f} {:.3f}) pos=({:.1f} {:.1f} {:.1f}) | L have={} fwd=({:.3f} {:.3f} {:.3f}) pos=({:.1f} {:.1f} {:.1f}) | "
                "item 392={:08X} 474={} 483={} 580={:08X}",
                self, REX_LOAD_U32(self), obj, ctx.r7.u32, ctx.r8.u32, ctx.r9.u32, m[0], m[1], m[2], m[12], m[13], m[14], cam_dist,
                have[1] ? 1 : 0, hf[1][0], hf[1][1], hf[1][2], hp[1][0], hp[1][1], hp[1][2], have[0] ? 1 : 0, hf[0][0], hf[0][1], hf[0][2],
                hp[0][0], hp[0][1], hp[0][2], REX_LOAD_U32(self + kItemGunAttach), REX_LOAD_U8(self + kItemBodyAttach),
                REX_LOAD_U8(self + kItemHandBone), REX_LOAD_U32(self + kItemFlags));
  }
  if (!players || !dkview::InLevelNow()) { __imp__sub_82325770(ctx, base); return; }
  g_obj = obj;
  dkkick::Shot();   // 2026-12-28 (DRK-039): the shot's clock starts (the kick, the slide, FIRE held on a frame)

  const int hand = g_left == 1 ? 0 : 1;   // shot.left 2 is settled at the muzzle (sub_822C3778's hook)
  t_live = Live{};
  t_live.on = true;
  t_live.mat = mat;
  t_live.hand = hand;
  t_live.have_gun = have[hand];
  for (int i = 0; i < 3; ++i) t_live.gun[i] = hf[hand][i];
  if (g_on == 1 && have[hand] && g_left != 2) {
    float rows[3][3];
    Rows(hf[hand], rows);
    g_last_off_deg = AngleDeg(rows[0], m);
    StoreRows(base, mat, rows);
    ++g_set;
  }
  __imp__sub_82325770(ctx, base);
  t_live.on = false;
  for (uint32_t i = 0; i < 16u; ++i) StoreF(base, mat + 4u * i, m[i]);   // the caller's matrix as it was
}

// The muzzle matrix of the gun model (out = r3). Inside a shot of the player's: logged; the direction handed down is
// replaced here when it depends on the muzzle (shot.aim 2: the barrel's own; shot.left 2: the controller nearer the
// muzzle). The gun's spawn reads the handed-down direction only after this call.
DECLARE_REX_FUNC(sub_822C3778);

REX_HOOK_RAW(sub_822C3778) {
  const uint32_t out = ctx.r3.u32;
  __imp__sub_822C3778(ctx, base);
  if (!t_live.on || out == 0u) return;
  float b[16];
  for (uint32_t i = 0; i < 16u; ++i) b[i] = LoadF(base, out + 4u * i);
  for (int i = 0; i < 3; ++i) g_at[i] = b[12 + i];
  if (g_left == 2) {   // which hand holds this gun: the controller nearer its muzzle
    float hf[2][3], hp[2][3];
    const bool have[2] = {Hand(0, hf[0], hp[0]), Hand(1, hf[1], hp[1])};
    const int hand = (have[0] && (!have[1] || Dist(b + 12, hp[0]) < Dist(b + 12, hp[1]))) ? 0 : 1;
    t_live.hand = hand;
    t_live.have_gun = have[hand];
    for (int i = 0; i < 3; ++i) t_live.gun[i] = hf[hand][i];
    if (g_on == 1 && have[hand]) {
      float rows[3][3];
      Rows(hf[hand], rows);
      StoreRows(base, t_live.mat, rows);
      ++g_set;
    }
  }
  const int row = g_barrel_row < 0 ? 0 : (g_barrel_row > kLastRow ? kLastRow : g_barrel_row);
  float barrel[3];
  for (int i = 0; i < 3; ++i) barrel[i] = g_barrel_sign * b[4 * row + i];
  // 2026-12-28 (DRK-039): the last round's kick, still on the drawn gun, taken out of this shot's start and direction
  if (g_on != 0) {
    float muzzle[3] = {b[12], b[13], b[14]};
    dkkick::ShotLine(muzzle, barrel);
    dkpoint::NoteShot(barrel);
    for (int i = 0; i < 3; ++i)
      if (muzzle[i] != b[12 + i]) StoreF(base, out + kMatPos + 4u * uint32_t(i), b[12 + i] = muzzle[i]);
  }
  if (t_live.have_gun) g_barrel_off_deg = AngleDeg(barrel, t_live.gun);
  if (g_log > 0)
    REXGPU_INFO("[SHOT] barrel hand={} r0=({:.3f} {:.3f} {:.3f}) r1=({:.3f} {:.3f} {:.3f}) r2=({:.3f} {:.3f} {:.3f}) muzzle=({:.1f} {:.1f} {:.1f}) "
                "controller=({:.3f} {:.3f} {:.3f}) off={:.2f}", t_live.hand, b[0], b[1], b[2], b[4], b[5], b[6], b[8], b[9], b[10], b[12], b[13],
                b[14], t_live.gun[0], t_live.gun[1], t_live.gun[2], g_barrel_off_deg);
  // Whichever matrix the gun's spawn takes its direction from (the handed-down one, or this muzzle matrix when the
  // item's flag 0x10000000 and its animation test say so: seen live for the pistols), both get the same rows.
  float rows[3][3];
  if (g_on == 2) {
    Rows(barrel, rows);
  } else if (g_on == 1 && t_live.have_gun) {
    Rows(t_live.gun, rows);
  } else {
    return;
  }
  StoreRows(base, t_live.mat, rows);
  StoreRows(base, out, rows);
  if (g_on == 2) ++g_set;
}

// The spawn: r6 = the matrix the projectile is made with (start = the muzzle, row 0 = the direction with the spread).
DECLARE_REX_FUNC(sub_82325530);

REX_HOOK_RAW(sub_82325530) {
  const uint32_t fin = ctx.r6.u32;
  if (t_live.on && fin != 0u) {
    float f[16];
    for (uint32_t i = 0; i < 16u; ++i) f[i] = LoadF(base, fin + 4u * i);
    float hf[3], hp[3];
    if (g_pos == 1 && Hand(t_live.hand, hf, hp))   // test: the start from the controller too
      for (uint32_t i = 0; i < 3u; ++i) StoreF(base, fin + kMatPos + 4u * i, hp[i] + g_muzzle * f[i]);
    if (t_live.have_gun) g_final_off_deg = AngleDeg(f, t_live.gun);
    for (int i = 0; i < 3; ++i) {
      g_line_dir[i].store(f[i], std::memory_order_relaxed);
      g_line_start[i].store(LoadF(base, fin + kMatPos + 4u * uint32_t(i)), std::memory_order_relaxed);
    }
    g_have_line.store(true, std::memory_order_relaxed);
    if (g_log > 0)
      REXGPU_INFO("[SHOT] final fwd=({:.3f} {:.3f} {:.3f}) start=({:.1f} {:.1f} {:.1f}) controller=({:.3f} {:.3f} {:.3f}) off={:.2f}", f[0], f[1],
                  f[2], f[12], f[13], f[14], t_live.gun[0], t_live.gun[1], t_live.gun[2], g_final_off_deg);
  }
  __imp__sub_82325530(ctx, base);
}

// A projectile hit something: r3 = the cluster, r4 = the projectile's index, r5 = the hit point (3 floats), r6 = the
// hit object's number (dossier 6k). For the player's shots only, and nothing is changed.
DECLARE_REX_FUNC(sub_8231DF38);

REX_HOOK_RAW(sub_8231DF38) {
  const uint32_t cluster = ctx.r3.u32, at = ctx.r5.u32;
  if (cluster != 0u && at != 0u && g_obj != 0u && g_have_line.load(std::memory_order_relaxed) &&
      (uint32_t(REX_LOAD_U16(cluster + kClusterOwner)) >> kOwnerShift) == g_obj) {
    float hit[3], start[3], dir[3], to[3];
    for (int i = 0; i < 3; ++i) {
      hit[i] = LoadF(base, at + 4u * uint32_t(i));
      start[i] = g_line_start[i].load(std::memory_order_relaxed);
      dir[i] = g_line_dir[i].load(std::memory_order_relaxed);
    }
    const float dist = Dist(hit, start);
    ++g_hits;
    g_hit_dist = dist;
    if (dist > kMinHitDist) {
      for (int i = 0; i < 3; ++i) to[i] = (hit[i] - start[i]) / dist;
      g_hit_off_deg = AngleDeg(to, dir);
    }
    if (g_log > 0)
      REXGPU_INFO("[SHOT] hit at=({:.1f} {:.1f} {:.1f}) object={} dist={:.1f} off_line={:.2f} index={}", hit[0], hit[1], hit[2], ctx.r6.u32,
                  dist, g_hit_off_deg, ctx.r4.u32);
  }
  __imp__sub_8231DF38(ctx, base);
}
