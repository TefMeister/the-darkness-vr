// The Darkness VR: the game's own hand IK, fed a target of ours (2026-10-28).
//
// The reader's static pass (dev-archive/recon/2026-10-28-hand-ik-sim/2026-10-28-reader-hand-ik-solver*.md) found
// that the game's hand IK has an EXPLICIT-TARGET path: sub_821BF988(ik, skeleton, skel instance, world, character)
// reads a vec3 at ik+1864 (hand chain A) or ik+1892 (chain B) when the flag word at ik+0 has 0x00100000 /
// 0x00200000 set, and solves the two-bone arm so the hand's grip bone lands there, keeping the animation's rotation.
// The game sets those targets itself with sub_821BF880: vec3 to +1864, flags |= 0x100000 | 0x400000, a blend time
// at +1876/+1880, a constant at +1884; the same for B at +1892 / 0x200000 | 0x800000 / +1904..+1912.
//
// This hook sits on sub_821BF988's ENTRY (r3 = the IK object) and, when ik.on is set through the bridge, writes a
// target of ours first, exactly as sub_821BF880 would. Two sources (ik.src):
//   0  a test point: the newest camera position plus ik.fwd / ik.right / ik.up along the camera's rows (world units)
//      [verified-live 2026-10-28, simulator: the hand reaches for it and follows it]
//   1  the motion controllers (SDK patch 10, sampled with every head sample in vr_xr_head.cpp): each controller's
//      grip position relative to the head, turned into the head's own axes, laid along the (head-turned) camera's
//      rows from the camera position, times ik.scale (world units per metre; 1 unit ~ 1 inch, so ~39.37
//      [inferred-static, dossier: "ONE WORLD UNIT IS ABOUT ONE INCH"]). ik.right_chain says which chain the RIGHT
//      controller drives (the other drives the left); only a controller whose position is valid is fed.
// DK_HANDS=1 (environment) starts with ik.on=1 ik.src=1. ik.only limits it to one IK object; ik.vtable to the objects whose ClientData vtable (*(ik-4384)) matches (the
// reader's table: 0x82062190 most likely the playable player). ik.snap=1 also sets the hand's blend state to "held"
// with full weight (+1448/+1450 = 3, +1452/+1456 = 1.0), skipping the game's 0.2 s blend-in [untried].
// Counters and the seen-list are behind one mutex: the hook runs on several game threads at once.
// [compile-verified] at most until it has run.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "vr_heads.h"
#include "vr_body.h"
#include "vr_solids.h"
#include "vr_body_touch.h"
#include "vr_hand_pose.h"
#include "vr_shot_aim.h"
#include "vr_hand_poser_link.h"
#include "vr_xr_head.h"
#include "vr_begone.h"
#include "vr_ctl.h"
#include "vr_one_gun.h"
#include "vr_lean.h"
#include "vr_gun_aim.h"
#include "vr_shot_clock.h"

namespace {

constexpr uint32_t kFlags = 0u;          // ik+0: the flag word
constexpr uint32_t kTarget[2] = {1864u, 1892u};      // vec3 per chain (A, B)
constexpr uint32_t kTime1[2] = {1876u, 1904u}, kTime2[2] = {1880u, 1908u}, kConst[2] = {1884u, 1912u};
constexpr uint32_t kOn[2] = {0x00100000u, 0x00200000u}, kFresh[2] = {0x00400000u, 0x00800000u};
constexpr uint32_t kState[2] = {1448u, 1450u};       // per-hand blend state byte: 0 off, 1 in, 2 out, 3 held
constexpr uint32_t kWeight[2] = {1452u, 1456u};      // per-hand blend weight
constexpr uint8_t kStateHeld = 3;
constexpr uint32_t kDarknessWord = 0x1DF0u;          // ClientData + this: bits 0x00300000 while the Darkness is out (2026-11-14)
constexpr uint32_t kRightGunModel = 9760u + 42u;    // ClientData + this (u16): the model in held-item record A, the right hand's (vr_one_gun.cpp); 0 = none
constexpr uint32_t kHeldGun = 0x1BE8u;              // ClientData + this: 0 = empty hands, a number = guns out (vr_hand_pose.cpp)
constexpr uint32_t kClientDataBack = 4384u;          // IK object = ClientData + 4384; ClientData+0 = its vtable
constexpr uint32_t kRowRight = 0u, kRowDown = 16u, kRowFwd = 32u, kRowPos = 48u;   // dossier 6d
constexpr uint32_t kPosValid[2] = {0x02u, 0x20u};    // DK_XR_HAND_L_POS, DK_XR_HAND_R_POS (SDK patch 10)
constexpr uint32_t kRotValid[2] = {0x01u, 0x10u};    // the same hands' rotation valid
constexpr float kUnitsPerMetre = 39.37f;             // 1 world unit ~ 1 inch [inferred-static]
constexpr int kSeenMax = 32;   // 2026-11-12: 8 -> 32 (a street scene has more hand IK objects than 8: 16,020 "new object" lines in one 10 min wear)
// 2026-11-12 (Tefa, b025 worn: "when i get close to npc's, their hands copy mine, but crossed"): the pick's fallback fed
// every object whose shoulders were within ik.same of the player's distance from the camera, so a person standing
// within ~1.3 m got the controller targets too (crossed: they face the player). The two kinds of character have their
// own ClientData vtables [measured, that wear's log: 2,313 objects 0x82061FE0 = the player's two, 13,707 objects
// 0x82064FD0 = everyone else; a third, 0x820647C0, 16 times]. Now only the player's kind is picked and fed.
constexpr uint32_t kPlayerVtable = 0x82061FE0u;
// 2026-10-29 (Tefa: "when i move my hands then still the other characters hands move with mine, same in a cutscene"):
// only the player's hands are fed. The player is the character whose shoulders are nearest the camera: bones 18 (arm
// A) and 13 (arm B) from the skeleton instance's bone matrices (*(SI+36), 64 bytes a bone, position at +48; dossier 6e).
// Nobody within kPlayerNear (the camera is not in anyone's head, a cutscene from outside) = nobody is fed.
constexpr uint32_t kSiBones = 36u, kBoneBytes = 64u, kBonePos = 48u;
constexpr uint32_t kShoulderBone[2] = {18u, 13u};
// 2026-10-30: 30 -> 80. In the headset the player's shoulders sat 45 units from the camera, so after a minute nobody
// was picked and the hands stopped following [verified-live 2026-10-30, headset, n=1]; the nearest other character
// was 445 units away.
constexpr float kPlayerNear = 80.f;                  // world units (~2 m) from the camera to the shoulders' middle
constexpr uint32_t kPickFresh = 64u;                 // an object not met in this many calls is left out of the pick
// The player has TWO IK objects on one skeleton (the same distance to the hundredth); only one of them moves the
// arms on screen [verified-live 2026-10-29, simulator: 8.56 vs 0.04 mean picture change], so both are fed: every
// object on the same skeleton instance as the nearest, and (fallback) every object as near as it to within this.
// 2026-11-06: 1.0 -> 8.0. In the headset the two objects' distances, each measured on its own call while the head
// moved, differed by 1-4 units, so the pick swapped between them ~60 times in 90 s and the hands and gun jumped
// (Tefa: "guns and hands as well they teleport around every now and then randomly") [verified-live 2026-11-06,
// headset, n=1]; feeding both (ik.pick=0 ik.vtable=0x82061FE0) stopped it ("hands are steady now"). Other
// characters were 445+ units away.
// 2026-12-28 (DRK-088, F-722, worn by Tefa on b115: "my gun teleport jumps around when going up on stairs"): the two objects are
// two COPIES of him: the drawn one (bit kDrawnCopy in IK word +0, smoothed like the camera) and one stepped 30 times a second
// that is never drawn. Climbing, the stepped one runs ahead and comes nearer to the camera; more than 8 units nearer it was
// picked alone and the drawn arms went without their hands [the reader, kept logs: feeds lost only going up]. Now the drawn
// copy is picked whenever it passes, and the other may be 25 units off.
constexpr uint32_t kDrawnCopy = 0x00020000u;
float g_same = 25.0f;             // ik.same: units the two copies may be apart (8 until b127)
int32_t g_prefer_drawn = 1;       // ik.prefer_drawn: 1 = the drawn copy is picked whenever it passes
uint32_t g_drawn_calls = 0, g_drawn_missed = 0;   // the drawn copy's solves near the camera, and those left without our hands
constexpr uint32_t kReportEvery = 3000;              // hook calls between [IK] summary lines while on
constexpr uint32_t kNoGameIk = 1856u, kNoGameIkBit = 0x20000000u;   // IK + this: set = the game leaves its own hand IK (sub_821B8300) out

std::mutex g_mu;
int32_t g_on = 0;                 // ik.on
int32_t g_src = 0;                // ik.src: 0 test point, 1 controllers
int32_t g_hand = 0;               // ik.hand (src 0): 0 = A, 1 = B, 2 = both
int32_t g_right_chain = 1;        // ik.right_chain (src 1): the chain the RIGHT controller drives (1 since 2026-10-29: 0 crossed the hands in the headset)
float g_fwd = 24.f, g_right = 8.f, g_up = -6.f;   // ik.fwd / ik.right / ik.up (src 0)
float g_scale = kUnitsPerMetre;   // ik.scale (src 1): world units per metre
float g_time = 0.25f, g_const = 0.75f;            // what sub_821BF880 stores at +1876.. / +1884
int32_t g_snap = 0;               // ik.snap
int32_t g_pick = 1;               // ik.pick: 1 = only the character nearest the camera (the player), 0 = everyone
uint32_t g_only = 0;              // ik.only
uint32_t g_vtable = 0;            // ik.vtable
uint32_t g_calls = 0, g_set = 0, g_no_hands = 0;  // ik.calls / ik.set / ik.no_hands
uint32_t g_seen[kSeenMax], g_seen_vt[kSeenMax], g_seen_call[kSeenMax], g_seen_si[kSeenMax];
float g_seen_dist[kSeenMax];
bool g_seen_drawn[kSeenMax] = {};
// 2026-11-28 (Tefa, port b036 worn: in the talk view with Frankie "i could move hands of Jackie ... when camera was close
// to him, Frankie's when camera was close to him, and both moved when camera was close to both"): nearness alone lets
// anyone through whom an outside camera stands close to, and in that view the others are the player's kind too. What
// tells the player's own eyes from an outside camera is WHERE the shoulders are: seen from outside they are in FRONT
// of the camera at about its own height; in the player's own view they are straight below it. Measured in the player's
// own view (simulator, the street, 2026-11-28, n=1): 42.7 units away = 41.5 below, 9.7 behind, 3.2 to the side. The
// camera's own axes cannot be used for the test (they turn with the head: looking down at your hands would put the
// shoulders "in front"), so it is made in the world's axes, where up is the third: with ik.own_view=1 only an object
// whose shoulders are at most ik.own_flat units away on the ground plan AND at least ik.own_drop below the camera is
// picked or fed. Every refusal is counted and one a second is logged with its numbers, so a wear's log says what the
// talk view and the car ride look like.
float g_seen_right[kSeenMax], g_seen_down[kSeenMax], g_seen_fwd[kSeenMax];
int32_t g_own_view = [] { const char* e = std::getenv("DK_HANDS_OWN_VIEW"); return e ? std::atoi(e) : 1; }();
float g_seen_flat[kSeenMax], g_seen_drop[kSeenMax];
float g_own_flat = [] { const char* e = std::getenv("DK_HANDS_OWN_FLAT"); return e ? float(std::atof(e)) : 45.0f; }();   // 25 until port b039 was worn: standing in the headset measured 35.0 (2026-11-28)
float g_own_drop = [] { const char* e = std::getenv("DK_HANDS_OWN_DROP"); return e ? float(std::atof(e)) : 20.0f; }();
uint32_t g_own_refused = 0;       // ik.own_refused: picks or feeds refused because the shoulders were in front
bool OwnView(int i) {
  return g_own_view != 1 || (g_seen_flat[i] <= g_own_flat && g_seen_drop[i] >= g_own_drop);
}
int g_seen_n = 0;
uint32_t g_player = 0;            // ik.player: the IK object picked as the player's, 0 = none
uint32_t g_player_si = 0;         // its skeleton instance: every IK object on it is the player's
uint32_t g_player_vt = 0;         // its ClientData vtable: only objects of this kind are fed (2026-11-12)
float g_player_dist = 0.f;        // its shoulders' distance from the camera
char g_dist_text[kSeenMax * 60 + 8] = "none yet";
char g_seen_text[kSeenMax * 22 + 8] = "none yet";
char g_last_text[400] = "none yet";              // ik.last: the newest controller points written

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

void RegisterVars() {
  static bool done = false;
  if (done) return;
  done = true;
  // DK_HANDS=1 starts with the controllers driving the hands (ik.on=1, ik.src=1), for headset runs with no bridge.
  if (const char* v = std::getenv("DK_HANDS")) {
    if (v[0] == '1') { g_on = 1; g_src = 1; }
    REXGPU_INFO("[IK] DK_HANDS={}: hands from the controllers {}", v, g_on ? "ON" : "off");
  }
  bridge_var("ik.on", BRIDGE_I32, &g_on, 1, "1 = feed the game's hand IK a target of ours");
  bridge_var("ik.src", BRIDGE_I32, &g_src, 1, "0 = test point (camera + fwd/right/up), 1 = the motion controllers");
  bridge_var("ik.hand", BRIDGE_I32, &g_hand, 1, "src 0: 0 = hand chain A, 1 = chain B, 2 = both");
  bridge_var("ik.right_chain", BRIDGE_I32, &g_right_chain, 1, "src 1: the chain (0 = A, 1 = B) the RIGHT controller drives");
  bridge_var("ik.fwd", BRIDGE_F32, &g_fwd, 1, "src 0: world units along the camera's forward");
  bridge_var("ik.right", BRIDGE_F32, &g_right, 1, "src 0: world units along the camera's right");
  bridge_var("ik.up", BRIDGE_F32, &g_up, 1, "src 0: world units along the camera's up");
  bridge_var("ik.scale", BRIDGE_F32, &g_scale, 1, "src 1: world units per metre of controller movement");
  bridge_var("ik.time", BRIDGE_F32, &g_time, 1, "the blend time stored at +1876/+1880");
  bridge_var("ik.const", BRIDGE_F32, &g_const, 1, "the value stored at +1884 (the game uses 0.75)");
  bridge_var("ik.snap", BRIDGE_I32, &g_snap, 1, "1 = set the hand's blend to held, full weight (skip the blend-in)");
  bridge_var("ik.only", BRIDGE_U32, &g_only, 1, "feed only this IK object (guest address from ik.seen); 0 = all");
  bridge_var("ik.vtable", BRIDGE_U32, &g_vtable, 1, "feed only IK objects whose ClientData vtable is this; 0 = all");
  bridge_var("ik.pick", BRIDGE_I32, &g_pick, 1, "1 = feed only the character nearest the camera (the player); 0 = all");
  bridge_var("ik.player", BRIDGE_U32, &g_player, 0, "the IK object picked as the player's (0 = nobody near the camera)");
  bridge_var_str("ik.dist", g_dist_text, sizeof(g_dist_text), 0, "each IK object met: address, shoulders to camera (units), then on the ground plan and how far below the camera");
  bridge_var("ik.same", BRIDGE_F32, &g_same, 1, "units the player's two copies may be apart and both be fed (8 until b127)");
  bridge_var("ik.prefer_drawn", BRIDGE_I32, &g_prefer_drawn, 1, "1 = of the player's two copies the drawn one is picked; 0 = the nearer one");
  bridge_var("ik.drawn_calls", BRIDGE_U32, &g_drawn_calls, 0, "arm solves of the copy that is drawn");
  bridge_var("ik.drawn_missed", BRIDGE_U32, &g_drawn_missed, 0, "of them, left without our hands (the hand and gun jump to the game's own pose)");
  bridge_var("ik.own_view", BRIDGE_I32, &g_own_view, 1, "1 = hands are fed only in the player's own view (shoulders straight below the camera)");
  bridge_var("ik.own_flat", BRIDGE_F32, &g_own_flat, 1, "own view: the shoulders may be at most this far from the camera on the ground plan (units)");
  bridge_var("ik.own_drop", BRIDGE_F32, &g_own_drop, 1, "own view: the shoulders must be at least this far below the camera (units)");
  bridge_var("ik.own_refused", BRIDGE_U32, &g_own_refused, 0, "picks refused because the camera was not in that character's head");
  bridge_var("ik.calls", BRIDGE_U32, &g_calls, 0, "calls of the explicit-target hand IK (sub_821BF988)");
  bridge_var("ik.set", BRIDGE_U32, &g_set, 0, "calls where a target of ours was written");
  bridge_var("ik.no_hands", BRIDGE_U32, &g_no_hands, 0, "src 1: calls with no controller position to feed");
  bridge_var_str("ik.seen", g_seen_text, sizeof(g_seen_text), 0, "the first IK objects met: address/ClientData vtable");
  bridge_var_str("ik.last", g_last_text, sizeof(g_last_text), 0, "src 1: the newest controller points written");
}

// Called with g_mu held.
int NoteObject(uint8_t* base, uint32_t ik) {
  for (int i = 0; i < g_seen_n; ++i)
    if (g_seen[i] == ik) {
      // 2026-12-24 (DC-007): is an address ever given to another kind of object? Only told, nothing acts on it.
      const uint32_t now_vt = REX_LOAD_U32(ik - kClientDataBack);
      static uint32_t told[kSeenMax] = {};
      if (now_vt != g_seen_vt[i] && told[i] != now_vt) {
        told[i] = now_vt;
        REXGPU_INFO("[HANDS] the object at {:08X} changed its kind: {:08X} -> {:08X} (DC-007)", ik, g_seen_vt[i], now_vt);
      }
      return i;
    }
  int slot = g_seen_n;
  if (g_seen_n >= kSeenMax) {   // full: the one met longest ago makes room (objects die at a level change)
    slot = 0;
    for (int i = 1; i < kSeenMax; ++i)
      if (g_seen_call[i] < g_seen_call[slot]) slot = i;
  } else {
    ++g_seen_n;
  }
  const uint32_t vt = REX_LOAD_U32(ik - kClientDataBack);
  g_seen[slot] = ik;
  g_seen_vt[slot] = vt;
  g_seen_call[slot] = g_calls;
  g_seen_dist[slot] = 1e9f;
  g_seen_right[slot] = 0.f; g_seen_down[slot] = 0.f; g_seen_fwd[slot] = 1e9f;
  g_seen_flat[slot] = 1e9f; g_seen_drop[slot] = 0.f;
  g_seen_si[slot] = 0u;
  int p = 0;
  for (int i = 0; i < g_seen_n && p < static_cast<int>(sizeof(g_seen_text)) - 22; ++i)
    p += std::snprintf(g_seen_text + p, sizeof(g_seen_text) - p, "%s%08X/%08X", i ? " " : "", g_seen[i], g_seen_vt[i]);
  REXGPU_INFO("[IK] hand IK object #{} at 0x{:08X}, ClientData vtable 0x{:08X}, flags 0x{:08X}", slot + 1, ik, vt,
              REX_LOAD_U32(ik + kFlags));
  return slot;
}

// Called with g_mu held: how far this object's shoulders are from the camera, then who is nearest now.
void UpdatePick(uint8_t* base, int slot, uint32_t si) {
  float rows[16];
  const uint32_t bones = si ? REX_LOAD_U32(si + kSiBones) : 0u;
  float d = 1e9f;
  if (bones != 0u && dkxr::LastGameView(rows)) {   // his shoulders do not lean
    float mid[3] = {0, 0, 0};
    for (uint32_t b : kShoulderBone)
      for (int i = 0; i < 3; ++i) mid[i] += 0.5f * GuestFloat(base, bones + kBoneBytes * b + kBonePos + 4u * i);
    float s = 0, r = 0, dn = 0, f = 0;
    for (int i = 0; i < 3; ++i) {
      const float v = mid[i] - rows[kRowPos / 4 + i];
      s += v * v;
      r += v * rows[kRowRight / 4 + i];
      dn += v * rows[kRowDown / 4 + i];
      f += v * rows[kRowFwd / 4 + i];
    }
    d = std::sqrt(s);
    g_seen_right[slot] = r; g_seen_down[slot] = dn; g_seen_fwd[slot] = f;
    const float vx = mid[0] - rows[kRowPos / 4], vy = mid[1] - rows[kRowPos / 4 + 1];
    g_seen_flat[slot] = std::sqrt(vx * vx + vy * vy);
    g_seen_drop[slot] = rows[kRowPos / 4 + 2] - mid[2];
  }
  g_seen_dist[slot] = d;
  g_seen_drawn[slot] = (REX_LOAD_U32(g_seen[slot]) & kDrawnCopy) != 0u;
  g_seen_call[slot] = g_calls;
  g_seen_si[slot] = si;
  int best = -1;
  // Only the player's kind is ever picked. (A first version fell back to "anyone" when none of it was near: in the opening
  // car ride, with the camera 53-70 units from Jackie, it then picked a passenger 15 units away [verified-live
  // 2026-11-12, simulator]. The player is this kind in New York and in the otherworld alike [measured, logs of 11-11].)
  for (int i = 0; i < g_seen_n; ++i)
    if (g_calls - g_seen_call[i] <= kPickFresh && g_seen_dist[i] < kPlayerNear && g_seen_vt[i] == kPlayerVtable) {
      if (!OwnView(i)) {   // an outside camera standing close to someone
        ++g_own_refused;
        static uint32_t last_logged = 0;
        if (g_calls - last_logged > 4000u) {
          last_logged = g_calls;
          REXGPU_INFO("[IK] own view: 0x{:08X} is {:.1f} units from the camera but not under it (ground plan {:.1f}, "
                      "below {:.1f}): its hands are not fed", g_seen[i], g_seen_dist[i], g_seen_flat[i], g_seen_drop[i]);
        }
        continue;
      }
      const bool drawn_first = g_prefer_drawn == 1 && best >= 0 && g_seen_drawn[i] != g_seen_drawn[best] &&
                               std::fabs(g_seen_dist[i] - g_seen_dist[best]) <= g_same;
      if (best < 0 || (drawn_first ? g_seen_drawn[i] : g_seen_dist[i] < g_seen_dist[best])) best = i;
    }
  const uint32_t player = best < 0 ? 0u : g_seen[best];
  const uint32_t player_si = best < 0 ? 0u : g_seen_si[best];
  // Logged when the player changes CHARACTER (not between the player's two tied objects) or goes.
  // (2026-11-12: by kind and nearness; the skeleton-instance test called the player's two objects two characters and
  // wrote 36,000 lines in one wear)
  const uint32_t player_vt = best < 0 ? 0u : g_seen_vt[best];
  const bool same_character = best >= 0 && player_vt == g_player_vt &&
                              std::fabs(g_seen_dist[best] - g_player_dist) <= g_same;
  if (player != 0u && (g_player == 0u || !same_character))
    REXGPU_INFO("[IK] the player's hands: IK object 0x{:08X}, kind 0x{:08X} (shoulders {:.1f} units from the camera)", player,
                player_vt, g_seen_dist[best]);
  else if (player == 0u && g_player != 0u)
    REXGPU_INFO("[IK] the player's hands: nobody near the camera, no hand is fed");
  g_player = player;
  g_player_si = player_si;
  g_player_vt = player_vt;
  if (best >= 0) g_player_dist = g_seen_dist[best];
  if (g_calls % kPickFresh == 0) {
    int p = 0;
    for (int i = 0; i < g_seen_n && p < static_cast<int>(sizeof(g_dist_text)) - 60; ++i)
      p += std::snprintf(g_dist_text + p, sizeof(g_dist_text) - p, "%s%08X:%.1f(plan %.1f below %.1f)", i ? " " : "", g_seen[i],
                         g_seen_dist[i] > 1e8f ? -1.f : g_seen_dist[i], g_seen_flat[i], g_seen_drop[i]);
  }
}

// Called with g_mu held: is this object one we feed?
bool Fed(uint8_t* base, uint32_t ik) {
  if (g_only != 0u) return g_only == ik;
  if (g_vtable != 0u && g_vtable != REX_LOAD_U32(ik - kClientDataBack)) return false;
  if (g_pick != 1) return true;
  if (g_player == 0u) return false;
  for (int i = 0; i < g_seen_n; ++i)
    if (g_seen[i] == ik)
      return g_calls - g_seen_call[i] <= kPickFresh && g_seen_vt[i] == g_player_vt && OwnView(i) &&
             ((g_player_si != 0u && g_seen_si[i] == g_player_si) || g_seen_dist[i] <= g_player_dist + g_same);
  return false;
}

void WriteChain(uint8_t* base, uint32_t ik, int chain, const float t[3], uint32_t& flags) {
  for (int i = 0; i < 3; ++i) StoreGuestFloat(base, ik + kTarget[chain] + 4u * i, t[i]);
  StoreGuestFloat(base, ik + kTime1[chain], g_time);
  StoreGuestFloat(base, ik + kTime2[chain], g_time);
  StoreGuestFloat(base, ik + kConst[chain], g_const);
  flags |= kOn[chain] | kFresh[chain];
  if (g_snap == 1) {
    REX_STORE_U8(ik + kState[chain], kStateHeld);
    StoreGuestFloat(base, ik + kWeight[chain], 1.0f);
  }
}

// Head rotation (OpenXR quaternion) as a 3x3 whose columns are the head's right, up and back axes.
void QuatToRot(const float q[4], float m[3][3]) {
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  m[0][0] = 1 - 2 * (y * y + z * z); m[0][1] = 2 * (x * y - z * w);     m[0][2] = 2 * (x * z + y * w);
  m[1][0] = 2 * (x * y + z * w);     m[1][1] = 1 - 2 * (x * x + z * z); m[1][2] = 2 * (y * z - x * w);
  m[2][0] = 2 * (x * z - y * w);     m[2][1] = 2 * (y * z + x * w);     m[2][2] = 1 - 2 * (x * x + y * y);
}

// A controller's grip, relative to the head, as a world point: laid along the head-turned camera's rows.
void AxesAsTracked(const dkxr::HandSample& h, int hand, const float rows[16], float out[3][3]);   // below, with the rotation hook

void ControllerPoint(const dkxr::HandSample& h, int hand, const float rows[16], float out[3]) {
  float m[3][3];
  QuatToRot(h.head_q, m);
  float d[3], dh[3];
  for (int i = 0; i < 3; ++i) d[i] = h.grip[hand][i] - h.head_p[i];
  for (int j = 0; j < 3; ++j) dh[j] = m[0][j] * d[0] + m[1][j] * d[1] + m[2][j] * d[2];   // into the head's axes
  for (int i = 0; i < 3; ++i)
    out[i] = rows[kRowPos / 4 + i] + g_scale * (dh[0] * rows[kRowRight / 4 + i] - dh[1] * rows[kRowDown / 4 + i] -
                                                dh[2] * rows[kRowFwd / 4 + i]);
  // 2026-12-11 (DRK-039, the Weapon tab's aim, vr_gun_aim.h): the right controller's place as aimed, here where it is
  // made, so the hand, the dock, the touch and the shot all ride on the same place
  if (hand == 1 && dkaim::Moves() && (h.flags & kRotValid[1])) {
    float ax[3][3];
    AxesAsTracked(h, 1, rows, ax);
    dkaim::MovePoint(ax, g_scale, out);
  }
}

void ControllerAxes(const dkxr::HandSample& h, int hand, const float rows[16], float out[3][3]);   // below, with the rotation hook

void Feed(uint8_t* base, uint32_t ik) {
  float rows[16];
  if (!dkxr::LastView(rows)) return;
  uint32_t flags = REX_LOAD_U32(ik + kFlags);
  bool wrote = false;
  if (g_src == 0) {
    float t[3];
    for (int i = 0; i < 3; ++i)
      t[i] = rows[kRowPos / 4 + i] + g_fwd * rows[kRowFwd / 4 + i] + g_right * rows[kRowRight / 4 + i] -
             g_up * rows[kRowDown / 4 + i];
    std::snprintf(g_last_text, sizeof(g_last_text), "test point (%.1f %.1f %.1f) cam(%.1f %.1f %.1f)", t[0], t[1], t[2],
                  rows[kRowPos / 4], rows[kRowPos / 4 + 1], rows[kRowPos / 4 + 2]);
    if (g_hand == 0 || g_hand == 2) { WriteChain(base, ik, 0, t, flags); wrote = true; }
    if (g_hand == 1 || g_hand == 2) { WriteChain(base, ik, 1, t, flags); wrote = true; }
  } else {
    dkxr::HandSample h;
    if (!dkxr::LastHands(&h)) { ++g_no_hands; return; }
    float pts[2][3] = {};
    bool have[2] = {false, false};
    for (int hand = 0; hand < 2; ++hand) {   // 0 left, 1 right
      if (!(h.flags & kPosValid[hand])) continue;
      ControllerPoint(h, hand, rows, pts[hand]);
      have[hand] = true;
    }
    {   // 2026-11-29 (DRK-004): the left grip docks the left hand on the gun in the right hand (vr_one_gun.cpp)
      float ax[2][3][3] = {};
      const bool both = have[0] && have[1] && (h.flags & kRotValid[0]) && (h.flags & kRotValid[1]);
      if (both) {
        ControllerAxes(h, 0, rows, ax[0]);
        ControllerAxes(h, 1, rows, ax[1]);
      }
      // a controller lost = no gun for the dock: the hand is let go, never left on a stale spot
      // 2026-11-29 (/lm, simulator): the pose number (kHeldGun) read 0 with the pistols out in NY3_Mansion, so "a gun
      // is out" is the right hand's held-item record holding a model [verified-live 2026-11-29, n=1 run]
      const uint32_t right_gun = REX_LOAD_U16(ik - kClientDataBack + kRightGunModel);
      dkgun::NoteHand(g_scale, right_gun);   // 2026-11-30: for the Grip Zones link (metres, the gun in hand)
      // 2026-12-03 (DRK-024): a long gun docked on its front grip points from the right hand to the left controller
      // (before the body touch moves the left hand); the dock, the touch and the rotation hook all take the turned axes
      if (both && right_gun != 0u) {
        float two_ax[3][3];
        if (dkgun::TwoHandAim(pts[1], ax[1], pts[0], two_ax)) std::memcpy(ax[1], two_ax, sizeof(two_ax));
      }
      // 2026-12-28 (DRK-039, the Timings tab, vr_shot_clock.cpp): the recoil kick, on the gun as aimed, before the touch and
      // the dock, so the gun, its hand and a docked left hand ride it; the shot and the two-hand aim never see it
      if (ik == g_player) dkkick::Sample(h.serial, both ? right_gun : 0u);
      if (both && right_gun != 0u) dkkick::LayOn(g_scale, pts[1], ax[1]);
      // 2026-12-02 (idea 1, Tefa: "make Jackies body collide with itself and the guns"): the right hand out of the
      // head and chest first, so the gun and the dock ride on where it is drawn; then the free left hand out of the
      // body, the right hand and the gun (vr_body_touch.cpp)
      dktouch::Touch(rows, have, pts, false, right_gun != 0u, both ? ax[1] : nullptr, false);
      dksolids::Push(1, have[1], rows, h, pts[1]);   // 2026-12-28 (DRK-039): and out of the app's shapes on the body and in the world
      const bool docked = dkgun::DockStep(both && right_gun != 0u, h.serial, pts[1], ax[1], ax[0], pts[0]);
      dktouch::Touch(rows, have, pts, true, right_gun != 0u, both ? ax[1] : nullptr, docked);
      dksolids::Push(0, have[0] && !docked, rows, h, pts[0]);
    }
    for (int hand = 0; hand < 2; ++hand) {
      if (!have[hand]) continue;
      // BeG0nE: where the hand is meant to be: the controller, or for a docked left hand the dock spot on the gun
      if (ik == g_player) dkbg::HandReal(hand, true, pts[hand]);
      if (ik == g_player) dkheads::NoteHand(hand, pts[hand]);   // 2026-12-02 (DRK-022): the Darkness heads bend away from it
      const int chain = hand == 1 ? (g_right_chain & 1) : 1 - (g_right_chain & 1);
      WriteChain(base, ik, chain, pts[hand], flags);
      wrote = true;
    }
    if (!wrote) { ++g_no_hands; return; }
    std::snprintf(g_last_text, sizeof(g_last_text),
                  "L(%.1f %.1f %.1f) R(%.1f %.1f %.1f) flags=0x%08X n=%u | head(%.3f %.3f %.3f) gripL(%.3f %.3f %.3f) "
                  "gripR(%.3f %.3f %.3f) cam(%.1f %.1f %.1f)",
                  pts[0][0], pts[0][1], pts[0][2], pts[1][0], pts[1][1], pts[1][2], h.flags, h.serial, h.head_p[0],
                  h.head_p[1], h.head_p[2], h.grip[0][0], h.grip[0][1], h.grip[0][2], h.grip[1][0], h.grip[1][1],
                  h.grip[1][2], rows[kRowPos / 4], rows[kRowPos / 4 + 1], rows[kRowPos / 4 + 2]);
  }
  if (wrote) {
    REX_STORE_U32(ik + kFlags, flags);
    ++g_set;
  }
}

}  // namespace

// 2026-12-28 (DRK-039, the Body tab): the skeleton instance whose hand step on THIS thread ends in the Hand Poser link's
// BodyStep, 0 = none. Decided once, at the hand step's entry, and used by all three hooks below: the arm solve is told
// a body's lengths only when the bones are stretched after it, and the other way round. The pick may change meanwhile.
// The step itself [inferred-static 2026-12-28, sub_821CED18]: sub_821BF988; then, only when that placed no hand (its
// return byte is 0) and kNoGameIkBit is clear, the game's own hand IK sub_821B8300, through the same arm solve.
static thread_local uint32_t t_body_si = 0u;

DECLARE_REX_FUNC(sub_821BF988);

REX_HOOK_RAW(sub_821BF988) {
  RegisterVars();
  dkposer::Start();   // 2026-11-15: the Hand Poser window's link (vr_hand_poser_link.cpp); idle unless poser.on / DK_POSER=1
  const uint32_t ik = ctx.r3.u32;
  const uint32_t skel = ctx.r4.u32, si_in = ctx.r5.u32;   // kept for the poser link, after the original
  t_body_si = 0u;
  if (ik != 0u) {
    std::lock_guard<std::mutex> lock(g_mu);
    ++g_calls;
    UpdatePick(base, NoteObject(base, ik), ctx.r5.u32);
    if (REX_LOAD_U32(ik - kClientDataBack) == kPlayerVtable) dkgun::NotePlayerKind(ik - kClientDataBack);   // one gun: whose left-hand gun is not drawn
    const bool fed = g_on == 1 && Fed(base, ik);
    if (g_on == 1 && g_player != 0u && (REX_LOAD_U32(ik) & kDrawnCopy) != 0u && REX_LOAD_U32(ik - kClientDataBack) == kPlayerVtable) {
      ++g_drawn_calls;
      if (!fed) ++g_drawn_missed;
    }
    // 2026-12-28 (DRK-095): the drawn body goes along with the lean; not tied to `fed`, or it would jump when the hands are not
    if (ik == g_player && (REX_LOAD_U32(ik) & kDrawnCopy) != 0u && REX_LOAD_U32(ik - kClientDataBack) == kPlayerVtable)
      dklean::MoveBody(ctx, base, ik, skel, si_in, ctx.r6.u32, ctx.r7.u32);
    if (fed) Feed(base, ik);
    if (g_on == 1 && g_calls % kReportEvery == 0)
      REXGPU_INFO("[IK] calls={} set={} no_hands={} src={} last: {}", g_calls, g_set, g_no_hands, g_src, g_last_text);
    if (si_in != 0u && si_in == g_player_si) t_body_si = si_in;
  }
  __imp__sub_821BF988(ctx, base);
  if (t_body_si == 0u) return;
  const bool placed = (ctx.r3.u32 & 0xFFu) != 0u;
  dkposer::AfterIk(ctx, base, skel, si_in);   // held finger / hand joints, after the game's IK
  if (placed || (REX_LOAD_U32(ik + kNoGameIk) & kNoGameIkBit) != 0u) {
    dkposer::BodyStep(ctx, base, skel, si_in);
    t_body_si = 0u;
  }   // else the game's own hand IK comes next and the Body step waits for it (below)
}

// 2026-12-28 (DRK-039): the game's own hand IK, run when no hand was fed. Until now the Body step ran before it, and its
// solve started from scaled bones: with widths of 1.25 the hand was up to 7.8 units off in the sums.
DECLARE_REX_FUNC(sub_821B8300);

REX_HOOK_RAW(sub_821B8300) {
  const uint32_t skel = ctx.r4.u32, si = ctx.r5.u32;
  __imp__sub_821B8300(ctx, base);
  if (t_body_si != 0u && t_body_si == si) dkposer::BodyStep(ctx, base, skel, si);
  t_body_si = 0u;
}

// ---- the controller's ROTATION into the hand (2026-10-28, from the reader's static pass) -------------------------
// sub_821BF988 builds the hand's 64-byte target on its stack (rotation rows from the animated hand bone, position from
// IK+1864/+1892) and hands it to the two-bone solver sub_821EE4E0(r3 = IK+32, ..., r6 = &target). The solver makes
// the target's rows the hand bone's world rotation. So on the solver's ENTRY, for chain 0 (A, right hand) or 1 (B,
// left) of an object whose explicit-target flag is on, the rows are rewritten from the controller:
//   C = the controller's axes in the game world: X right, Y up (out of the top), F pointing (OpenXR grip -Z), from the
//       grip quaternion taken into the head's axes and laid along the head-turned camera rows;
//   O = a fixed 3x3 per hand that maps the controller's axes to the hand bone's axes, from the hand poser
//       (vr_hand_pose.cpp, 2026-10-29: lined up on purpose and saved; it replaced the line-up at the first solve,
//       which took whatever way the controllers were held then, from whichever character solved first);
//   rows = O * C: turning the controller turns the hand by the same turn. Only the player's hands (Fed()).
// ik.rot=1 (or DK_HANDS_ROT=1) switches it on; off by default. Position is untouched (the solver's own +48 row).
// [compile-verified] at most until it has run.
namespace {

constexpr uint32_t kSolverChain = 8u;   // the chain byte at IK+40 = r3+8
constexpr uint32_t kSolverBack = 32u;   // r3 = IK+32

int32_t g_rot = 0;                      // ik.rot
int32_t g_calib = 0;                    // ik.calib: 1 = take a new calibration at the next solve of each hand
uint32_t g_rot_set = 0;                 // ik.rot_set

void RegisterRotVars() {
  static bool done = false;
  if (done) return;
  done = true;
  if (const char* v = std::getenv("DK_HANDS_ROT")) g_rot = v[0] == '1' ? 1 : 0;
  dkpose::Start();
  bridge_var("ik.rot", BRIDGE_I32, &g_rot, 1, "1 = the hands also take the controllers' rotation (src 1)");
  bridge_var("ik.calib", BRIDGE_I32, &g_calib, 1, "1 = line both hands up now (the poser's pose.lineup=3)");
  bridge_var("ik.rot_set", BRIDGE_U32, &g_rot_set, 0, "solves whose hand rotation was written from a controller");
  dkaim::RegisterVars();   // 2026-12-11 (DRK-039): gunaim.*
}

// The controller's axes in the world, as rows: out[0] = X (right), out[1] = Y (up), out[2] = F (pointing).
// (On the gun, vr_gun_parts.h: X = its right, Y = along the barrel toward the player, F = its up.)
void AxesAsTracked(const dkxr::HandSample& h, int hand, const float rows[16], float out[3][3]) {
  float mh[3][3], mg[3][3];
  QuatToRot(h.head_q, mh);
  QuatToRot(h.grip[hand] + 3, mg);
  for (int j = 0; j < 3; ++j) {
    float c[3];   // the controller's axis j in the head's axes: Rh^T * Rg[:, j]
    for (int k = 0; k < 3; ++k) c[k] = mh[0][k] * mg[0][j] + mh[1][k] * mg[1][j] + mh[2][k] * mg[2][j];
    const float sign = j == 2 ? -1.f : 1.f;   // F = -(back axis)
    for (int i = 0; i < 3; ++i)
      out[j][i] = sign * (c[0] * rows[kRowRight / 4 + i] - c[1] * rows[kRowDown / 4 + i] - c[2] * rows[kRowFwd / 4 + i]);
  }
}

// What every user of a controller's axes gets: as tracked, and for the right hand turned by the Weapon tab's aim
// (2026-12-11, DRK-039, vr_gun_aim.h): made here once, so the hand, the dock, the two-hand aim and the shot agree.
void ControllerAxes(const dkxr::HandSample& h, int hand, const float rows[16], float out[3][3]) {
  AxesAsTracked(h, hand, rows, out);
  if (hand == 1) dkaim::TurnAxes(out);
}

}  // namespace

DECLARE_REX_FUNC(sub_821EE4E0);

REX_HOOK_RAW(sub_821EE4E0) {
  RegisterRotVars();
  const uint32_t block = ctx.r3.u32, target = ctx.r6.u32;
  if (g_rot == 1 && g_on == 1 && g_src == 1 && block != 0u && target != 0u) {
    const uint32_t chain = REX_LOAD_U8(block + kSolverChain);
    const uint32_t ik = block - kSolverBack;
    if (chain <= 1u && (REX_LOAD_U32(ik + kFlags) & kOn[chain])) {
      std::lock_guard<std::mutex> lock(g_mu);
      const bool picked = Fed(base, ik);
      const int hand = (static_cast<int>(chain) == (g_right_chain & 1)) ? 1 : 0;   // 1 right, 0 left
      dkxr::HandSample h;
      float rows[16];
      if (picked && dkxr::LastHands(&h) && dkxr::LastView(rows) && (h.flags & (hand ? 0x10u : 0x01u))) {
        float c[3][3];
        ControllerAxes(h, hand, rows, c);
        if (hand == 1) {   // 2026-12-03 (DRK-024): a long gun in both hands: the right hand turned to aim at the left
          float two_ax[3][3];
          if (dkgun::TwoHandAxes(two_ax)) std::memcpy(c, two_ax, sizeof(two_ax));
        }
        if (hand == 1 && ik == g_player) dkctl::NoteGunDir(c[2]);   // aiming by the gun: where the right controller points
        if (ik == g_player) {   // the shot follows the controller (vr_shot_aim.cpp): both hands, direction and place
          float at[3];
          ControllerPoint(h, hand, rows, at);
          dkshot::NoteHand(hand, c[2], at);
        }
        if (hand == 1 && REX_LOAD_U16(ik - kClientDataBack + kRightGunModel) != 0u) dkkick::TurnOn(c);   // 2026-12-28: the kick, after the shot has its line
        if (ik == g_player) { dkpose::NoteHeld(REX_LOAD_U32(ik - kClientDataBack + kHeldGun)); dkposer::NoteGun(REX_LOAD_U32(ik - kClientDataBack + kHeldGun)); }   // 2026-11-10: the slot follows the gun (the player's own data only)
        if (ik == g_player) dkpose::NoteDarkness(REX_LOAD_U32(ik - kClientDataBack + kDarknessWord));   // 2026-11-14: the left trigger's gate
        if (g_calib == 1) { dkpose::RequestLineUp(3u); g_calib = 0; }
        if (hand == 0) {   // 2026-11-29 (DRK-004): a docked left hand turns with the gun, not with its own controller
          float dock_ax[3][3];
          if (dkgun::DockAxes(dock_ax)) std::memcpy(c, dock_ax, sizeof(dock_ax));
        }
        float hm[3][3], out[3][3];
        for (int k = 0; k < 3; ++k)
          for (int i = 0; i < 3; ++i) hm[k][i] = GuestFloat(base, target + 16u * k + 4u * i);
        if (ik == g_player) {   // BeG0nE: where the game's hand solver puts the hand (the matrix's position row)
          const float gp[3] = {GuestFloat(base, target + 48u), GuestFloat(base, target + 52u), GuestFloat(base, target + 56u)};
          dkbg::HandGame(hand, gp);
        }
        if (dkpose::HandRows(hand, hm, c, out)) {
          for (int k = 0; k < 3; ++k)
            for (int i = 0; i < 3; ++i) StoreGuestFloat(base, target + 16u * k + 4u * i, out[k][i]);
          ++g_rot_set;
        }
      }
    }
  }
  // 2026-12-28 (DRK-039): the Body tab's lengths and hand size (vr_body.cpp), with the target's turn final and its place
  // still the game's; round the original, only where a Body step follows
  const bool body = block != 0u && t_body_si != 0u && t_body_si == ctx.r5.u32;
  dklimbs::Lent lent;
  if (body) dklimbs::BeforeSolve(ctx, base, ctx.r4.u32, ctx.r5.u32, target, REX_LOAD_U8(block + kSolverChain), ctx.r8.u32, &lent);
  __imp__sub_821EE4E0(ctx, base);
  if (body) dklimbs::AfterSolve(base, lent);
}
