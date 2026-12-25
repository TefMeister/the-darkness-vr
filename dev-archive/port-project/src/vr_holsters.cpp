// vr_holsters.cpp -- the four weapon spots on the body: the right grip at a spot takes that spot's weapon out
// (2026-11-30, static; Tefa 2026-11-30: "holster spots ... and RG to take out a weapon from the 4 holster spots").
// `[ID DRK-015]`. Not run yet.
//
// 1. WHERE THE HAND IS (pad thread): vr_holster_logic.cpp, with the head and right controller from the newest sample
//    (vr_xr_head.cpp). A right grip squeezed inside a spot asks for that spot's weapon (holster.id0..3).
// 2. TAKING IT OUT (game thread): the game's own "equip the item of this number" `sub_8217FF98(character, number)`
//    [inferred-static 2026-11-30]: the character message handler sub_8214D938 calls it with msg + 4 (0x82151680), and
//    so does sub_8214B7C0; it finds the item by number (number >> 8 = the inventory; sub_8232A168) and equips it through
//    sub_8217FE10 -> sub_823238D0 / sub_82323678 (CRPG_Object_Char's select, the same one sub_82114C70 uses with the
//    item's own + 320). The number is the item's + 320: the pistols are 1, the left-hand clone 513 (0x200 = inventory 2;
//    dossier 6o). We call it right after the character's own button handling (sub_8211C540, r3 = the character,
//    [character + 396] = its ClientData), only for a character whose ClientData is the player's kind.
// 3. THE READOUT (game thread, the same hook): every item of inventory 0 and 2 (number + 320, + 628, class + 328,
//    flags2 + 584, rounds + 396, magazine + 398, spare magazines + 872 and + 876) in holster.inv, and a [HOLSTER] line
//    when the list changes, an [AMMO] line when a held gun's rounds or spares change: the DRK-015 readout too.
// 4. PUTTING IT AWAY: the right grip at the held weapon's own spot equips the empty hands (#0, class 0, carried in
//    inventory 0 [measured 2026-11-30, simulator]).
//
// Run 2026-11-30 21:43 (port b051, simulator, NY3_Mansion, n=1): empty hands, right grip at the right hip -> the game
// answered 1 and one pistol came into the right hand (picture); again -> "already in hand"; left hip and right shoulder
// -> "an empty spot"; holster.want=7 -> the Darkness gun replaced the pistol (picture) [verified-live 2026-11-30, n=1].
// Inventory 0 there: #1 x2 (the pistols, class 3, flags2 0x49017 = throwawayonempty + nolastthrowaway: the SWAP kind
// of reload), #0 (empty hands), #7 x2 (the Darkness guns).
//
// The spot -> weapon table is the shared Visceral one (Silent Hill 2: right hip pistol, right shoulder shotgun, left
// shoulder rifle, left hip the fourth weapon); only the pistols' number is known (1); the others are 0 (= empty spot)
// until one run reads them (giveall, then holster.inv).

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include "vr_holster_logic.h"
#include "vr_holsters.h"
#include "vr_give.h"
#include "vr_hand_reload.h"
#include "vr_one_gun.h"
#include "vr_wide_view.h"
#include "vr_xr_head.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kRightGrip = 0x0200u;          // the raw button bit (SDK patch 11: the right grip past half)
constexpr uint32_t kLeftGrip = 0x0100u;           // the left grip: at the left hip it takes a magazine (vr_hand_reload.cpp)
constexpr uint32_t kCharClientData = 396u;        // character + this: its ClientData
constexpr uint32_t kCharRpg = 656u;               // character + this: its RPG object (inventories)
constexpr uint32_t kPlayerVtable = 0x82061FE0u;   // a ClientData of the player's kind (vr_hand_ik.cpp, vr_one_gun.cpp)
constexpr uint32_t kRpgInvList = 24u;             // RPG object + this: the inventory list (+ 4 count, + 24 array)
constexpr uint32_t kInvItems = 24u;               // inventory + this: its item list (+ 4 count, + 24 array)
constexpr uint32_t kInvMode = 60u, kInvSelNow = 56u, kInvSelNext = 68u;   // sub_82324460: the selected item's + 628
constexpr uint32_t kItemNumber = 320u, kItemClass = 328u, kItemFlags2 = 584u, kItemRounds = 396u, kItemMag = 398u;
constexpr uint32_t kItemSpare = 872u, kItemSpareMax = 876u, kItemUid = 628u;
constexpr uint32_t kMaxItems = 48u, kMaxInvs = 8u;   // sanity limits for the list walk
constexpr int64_t kReadEveryMs = 250;             // the readout's pace
constexpr int kLogMax = 120;                      // [HOLSTER] / [AMMO] lines per run at most
constexpr int kReadoutInvs[2] = {0, 2};           // the right hand's inventory and the left-hand clone's

int32_t g_on = [] { const char* e = std::getenv("DK_VR_HOLSTERS"); return e ? std::atoi(e) : 1; }();
// spot -> item number (+ 320). 0 = an empty spot. Right hip = the pistols (1), the rest from the first readout.
int32_t g_id[dkhol::kSpots] = {1, 0, 0, 0};
int32_t g_inside_shown = -1;
uint32_t g_presses = 0, g_equips = 0, g_refused = 0;
uint32_t g_held = 0;                              // the selected item of inventory 0: its + 320
uint32_t g_char = 0;                              // the player character last met by the button hook
float g_dist_shown[dkhol::kSpots] = {};
char g_text[200] = "not started";                 // holster.text
char g_inv[900] = "";                             // holster.inv

dkhol::Settings g_set;
dkhol::Holsters g_hol;
bool g_left_grip_was = false;
float g_left_yaw = 0.0f;
float g_left_hip_shown = 0.0f;
std::mutex g_mu;                                  // g_hol and the texts
std::atomic<int32_t> g_want{-1};                  // an item number asked for, waiting for the game thread (-1 = none)
std::atomic<int32_t> g_want_spot{-1};
// 2026-12-25 (DRK-054): the magazine size of the kind asked for by the wheel, written BEFORE g_want (kAnyMag = by number
// alone: a spot or the bridge; vr_carried_logic.h says why a number is not enough).
constexpr int32_t kAnyMag = INT32_MIN;
std::atomic<int32_t> g_want_mag{kAnyMag};
// 2026-12-22 (DRK-027): one exact carried item asked for by its uid (+ 628), for the guns that share a number
// (every pistol-class gun is #1, and the number route always finds the first one). -1 = none.
std::atomic<int32_t> g_want_uid{-1};
uint32_t g_uid_equips = 0;
int32_t g_uid_answer = -1;
int g_log = 0;                                    // readout lines
int g_log_ev = 0;                                 // event lines (kept apart, so the readout never uses them up)
int64_t g_read_ms = 0;
std::string g_last_key, g_last_ammo;
dkcar::Item g_items[kMaxItems];                  // 2026-12-25 (DRK-054): inventory 0 as the last readout saw it (g_mu to change it)
int g_items_n = -1;                               // -1 = no readout yet
dkcar::LastKinds g_last_kinds;                    // game thread: the kind of each number last in hand, for the hip

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void SetText(const char* fmt, int a, int b) {
  std::snprintf(g_text, sizeof(g_text), fmt, a, b);
}

// A guest list (count at + 4, array pointer at + 24): its i-th entry, or 0.
uint32_t ListAt(uint8_t* base, uint32_t list, uint32_t i, uint32_t limit) {
  if (list == 0u) return 0u;
  const uint32_t n = REX_LOAD_U32(list + 4u);
  if (n > limit || i >= n) return 0u;
  const uint32_t arr = REX_LOAD_U32(list + 24u);
  return arr == 0u ? 0u : REX_LOAD_U32(arr + 4u * i);
}

uint32_t Inventory(uint8_t* base, uint32_t chr, uint32_t n) {
  const uint32_t rpg = REX_LOAD_U32(chr + kCharRpg);
  if (rpg == 0u) return 0u;
  return ListAt(base, REX_LOAD_U32(rpg + kRpgInvList), n, kMaxInvs);
}

// The selected item's + 628 the way sub_82324460 reads it (-1 = none).
int32_t SelectedUid(uint8_t* base, uint32_t inv) {
  const int32_t mode = static_cast<int32_t>(REX_LOAD_U32(inv + kInvMode));
  if (mode == -2) return -1;
  return static_cast<int32_t>(REX_LOAD_U32(inv + (mode == -1 ? kInvSelNow : kInvSelNext)));
}

// Walks inventories 0 and 2. Fills holster.inv; says whether `want` (+ 320) and the empty hands (#0) are carried in
// inventory 0.
struct Carried { bool want = false, empty_hands = false; };
struct Held { uint32_t item = 0, number = 0; int spares = 0; uint32_t spare = 0; int16_t spare_rounds = 0; };   // the right hand's item; the others of its number with rounds
Carried Readout(uint8_t* base, uint32_t chr, int32_t want) {
  Carried c;
  Held h;
  std::string ids, key, ammo, text;
  uint32_t items[kMaxItems] = {};
  dkcar::Item seen[kMaxItems];
  uint32_t inv0_n = 0;
  int held_i = -1;
  for (int r = 0; r < 2; ++r) {
    const uint32_t inv = Inventory(base, chr, static_cast<uint32_t>(kReadoutInvs[r]));
    if (inv == 0u) continue;
    const int32_t sel = SelectedUid(base, inv);
    const uint32_t list = REX_LOAD_U32(inv + kInvItems);
    const uint32_t n = list ? REX_LOAD_U32(list + 4u) : 0u;
    char head[48];
    std::snprintf(head, sizeof(head), "inv%d(%u):", kReadoutInvs[r], n);
    text += head;
    ids += head;
    key += head;
    for (uint32_t i = 0; i < n && i < kMaxItems; ++i) {
      const uint32_t it = ListAt(base, list, i, kMaxItems);
      if (it == 0u) continue;
      const uint32_t num = REX_LOAD_U32(it + kItemNumber);
      const int32_t uid = static_cast<int32_t>(REX_LOAD_U32(it + kItemUid));
      const bool held = uid == sel;
      if (r == 0 && static_cast<int32_t>(num) == want) c.want = true;
      if (r == 0 && num == 0u) c.empty_hands = true;
      if (r == 0 && held) { g_held = num; h.item = it; h.number = num; }
      if (r == 0 && inv0_n < kMaxItems) {
        if (held) held_i = static_cast<int>(inv0_n);
        seen[inv0_n] = {static_cast<int32_t>(num), static_cast<int16_t>(REX_LOAD_U16(it + kItemMag)),
                        static_cast<int16_t>(REX_LOAD_U16(it + kItemRounds)), uid, held};
        items[inv0_n++] = it;
      }
      char one[160];
      std::snprintf(one, sizeof(one), " %s#%u uid %d class %u f2 0x%X", held ? "*" : "", num, uid,
                    REX_LOAD_U32(it + kItemClass), REX_LOAD_U32(it + kItemFlags2));
      ids += one;
      key += held ? " *" : " ";     // the flags change by themselves several times a second: not part of the key
      key += std::to_string(num) + "/" + std::to_string(uid);
      char am[96];
      std::snprintf(am, sizeof(am), " [%d/%d +%d/%d]", static_cast<int16_t>(REX_LOAD_U16(it + kItemRounds)),
                    static_cast<int16_t>(REX_LOAD_U16(it + kItemMag)), static_cast<int32_t>(REX_LOAD_U32(it + kItemSpare)),
                    static_cast<int32_t>(REX_LOAD_U32(it + kItemSpareMax)));
      text += one;
      text += am;
      if (held && num != 0u) { ammo += one; ammo += am; }   // #0 = the empty hands, not a weapon
    }
    text += " | ";
  }
  for (uint32_t i = 0; i < inv0_n; ++i) {
    // 2026-12-25 (DRK-054): a spare is another gun of the same KIND; by number alone the .50's rounds filled the 1911
    if (h.number == 0u || held_i < 0 || !dkcar::Same(seen[i], seen[held_i]) || items[i] == h.item) continue;
    const int16_t rounds = seen[i].rounds;
    if (rounds <= 0) continue;
    ++h.spares;
    if (rounds > h.spare_rounds) { h.spare_rounds = rounds; h.spare = items[i]; }
  }
  dkreload::NoteHeld(h.item, h.number, h.spares, h.spare);   // the spares: the others of its number with rounds
  // 2026-12-03 (DRK-024): its class decides whether it is a long gun, held in both hands
  dkgun::NoteHeldItem(h.item ? REX_LOAD_U32(h.item) : 0u, h.item ? REX_LOAD_U32(h.item + kItemClass) : 0u, h.number);
  g_last_kinds.Note(seen, static_cast<int>(inv0_n));
  std::lock_guard<std::mutex> lock(g_mu);
  g_items_n = static_cast<int>(inv0_n);
  for (uint32_t i = 0; i < inv0_n; ++i) g_items[i] = seen[i];
  std::snprintf(g_inv, sizeof(g_inv), "%s", text.c_str());
  if (key != g_last_key && g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[HOLSTER] the player's items (* = in hand; #number uid class flags2): {}", ids);
  }
  if (ammo != g_last_ammo && g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[AMMO] in hand (#number ... [rounds/magazine +spare/most]): {}", ammo);
  }
  g_last_key = key;
  g_last_ammo = ammo;
  return c;
}

}  // namespace

namespace dkhol {

int SpotsRoom(const float head_p[3], const float head_q[4], float out[4][3], const char* keys[4], float* reach_m) {
  static const char* const kKeys[dkhol::kSpots] = {"rhip", "rshoulder", "lshoulder", "lhip"};
  for (int k = 0; k < dkhol::kSpots; ++k) {
    dkhol::ToRoom(head_p, head_q, g_set.spot[k], out[k]);
    keys[k] = kKeys[k];
  }
  *reach_m = g_set.enter_m;
  return dkhol::kSpots;
}

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("holster.on", BRIDGE_I32, &g_on, 1, "1 = the right grip at a body spot takes that spot's weapon out");
  // 2026-12-11 (DRK-039, the Enhanced VR Presence port, step 2): the four spots' places and the reach, tunable (the app's
  // Game tab keeps what is changed and puts it back at the next start). Metres from the head, turning with its left / right.
  static const char* const kSpotVar[dkhol::kSpots] = {"rhip", "rshoulder", "lshoulder", "lhip"};
  static const char* const kSpotSay[dkhol::kSpots] = {"the right hip spot", "the right shoulder spot", "the left shoulder spot", "the left hip spot (also the magazine pouch)"};
  static char names[dkhol::kSpots][3][40], helps[dkhol::kSpots][3][120];
  for (int k = 0; k < dkhol::kSpots; ++k) {
    float* v[3] = {&g_set.spot[k].right_m, &g_set.spot[k].up_m, &g_set.spot[k].forward_m};
    const char* axis[3] = {"right", "up", "fwd"};
    const char* say[3] = {"to the right of the head (minus = left)", "above the head (minus = below: a hip is about -0.35)", "in front of the head (minus = behind)"};
    for (int a = 0; a < 3; ++a) {
      std::snprintf(names[k][a], sizeof(names[k][a]), "holster.%s_%s", kSpotVar[k], axis[a]);
      std::snprintf(helps[k][a], sizeof(helps[k][a]), "%s: metres %s", kSpotSay[k], say[a]);
      bridge_var(names[k][a], BRIDGE_F32, v[a], 1, helps[k][a]);
    }
  }
  bridge_var("holster.enter", BRIDGE_F32, &g_set.enter_m, 1, "the hand counts as in a spot this near it, metres");
  bridge_var("holster.leave", BRIDGE_F32, &g_set.leave_m, 1, "and stays in it until this far, metres");
  bridge_var("holster.id0", BRIDGE_I32, &g_id[0], 1, "the right hip's weapon: the item's number (+ 320; pistols = 1; 0 = empty)");
  bridge_var("holster.id1", BRIDGE_I32, &g_id[1], 1, "the right shoulder's weapon (item number; 0 = empty)");
  bridge_var("holster.id2", BRIDGE_I32, &g_id[2], 1, "the left shoulder's weapon (item number; 0 = empty)");
  bridge_var("holster.id3", BRIDGE_I32, &g_id[3], 1, "the left hip's weapon (item number; 0 = empty)");
  bridge_var("holster.inside", BRIDGE_I32, &g_inside_shown, 0, "the spot the right hand is in: 0 right hip, 1 right shoulder, 2 left shoulder, 3 left hip, -1 none");
  bridge_var("holster.d0", BRIDGE_F32, &g_dist_shown[0], 0, "the right hand's distance from the right hip spot (m)");
  bridge_var("holster.d1", BRIDGE_F32, &g_dist_shown[1], 0, "... from the right shoulder spot (m)");
  bridge_var("holster.d2", BRIDGE_F32, &g_dist_shown[2], 0, "... from the left shoulder spot (m)");
  bridge_var("holster.d3", BRIDGE_F32, &g_dist_shown[3], 0, "... from the left hip spot (m)");
  bridge_var("holster.presses", BRIDGE_U32, &g_presses, 0, "right grip squeezes inside a spot");
  bridge_var("holster.equips", BRIDGE_U32, &g_equips, 0, "times the game was asked to equip a spot's weapon");
  bridge_var("holster.refused", BRIDGE_U32, &g_refused, 0, "asks not sent: the spot empty, the weapon not carried or already in hand");
  bridge_var("holster.held", BRIDGE_U32, &g_held, 0, "the weapon in hand: its item number (+ 320)");
  bridge_var("holster.char", BRIDGE_U32, &g_char, 0, "the player character the button hook last met");
  bridge_var("holster.want", BRIDGE_I32, &g_want, 1, "test: an item number to equip on the next game tick, as if its spot was squeezed (-1 = none)");
  bridge_var("holster.want_uid", BRIDGE_I32, &g_want_uid, 1, "test: the uid (holster.inv) of one carried item of inventory 0 to equip on the next game tick (-1 = none)");
  bridge_var("holster.uid_equips", BRIDGE_U32, &g_uid_equips, 0, "times the game was asked to equip an item by its uid");
  bridge_var("holster.uid_answer", BRIDGE_I32, &g_uid_answer, 0, "what the game answered to the last one (-1 = none yet, -2 = that uid is not carried)");
  bridge_var("holster.left_hip", BRIDGE_F32, &g_left_hip_shown, 0, "the LEFT hand's distance from the left hip spot (m): the magazine pouch");
  bridge_var_str("holster.text", g_text, sizeof(g_text), 0, "the last holster event");
  bridge_var_str("holster.inv", g_inv, sizeof(g_inv), 0, "inventories 0 and 2: #number uid class flags2 [rounds/magazine +spare/most], * = in hand");
}

int CarriedKinds(dkcar::Kind* out, int max) {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_items_n < 0 ? -1 : dkcar::Kinds(g_items, g_items_n, out, max);
}

bool WantKind(const dkcar::Kind& kind) {
  if (kind.number < 0) return false;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    for (int i = 0; i < g_items_n; ++i)
      if (g_items[i].held && g_items[i].number == kind.number && g_items[i].mag == kind.mag) return false;
  }
  g_want_spot.store(-1);
  g_want_mag.store(kind.mag);
  g_want.store(kind.number);
  return true;
}

void NotePad(uint32_t b) {
  RegisterVars();
  dkxr::HandSample h;
  if (g_on != 1 || !dkview::InLevelNow() || !dkxr::LastHands(&h) || (h.flags & 0x20u) == 0u) {
    std::lock_guard<std::mutex> lock(g_mu);
    g_inside_shown = -1;
    return;
  }
  In in{};
  for (int i = 0; i < 3; ++i) { in.head_p[i] = h.head_p[i]; in.hand_p[i] = h.grip[1][i]; }
  for (int i = 0; i < 4; ++i) in.head_q[i] = h.head_q[i];
  in.grip = (b & kRightGrip) != 0u;
  // the left hand at the left hip: the magazine pouch (Tefa 2026-11-30); the same spot and size as the right hand's
  const bool lg = (b & kLeftGrip) != 0u;
  if ((h.flags & 0x02u) != 0u) {
    const Place lp = FromHead(h.head_p, h.head_q, h.grip[0], &g_left_yaw);
    const Place& hip = g_set.spot[kLeftHip];
    const float a = lp.right_m - hip.right_m, c = lp.up_m - hip.up_m, d = lp.forward_m - hip.forward_m;
    g_left_hip_shown = std::sqrt(a * a + c * c + d * d);
    if (lg && !g_left_grip_was && g_left_hip_shown <= g_set.enter_m) dkreload::LeftGripAtHip();
  }
  if (!lg && g_left_grip_was) dkreload::LeftGripReleased();
  g_left_grip_was = lg;
  std::lock_guard<std::mutex> lock(g_mu);
  const Out o = g_hol.Step(in, g_set);
  g_inside_shown = o.inside;
  for (int k = 0; k < kSpots; ++k) g_dist_shown[k] = o.dist_m[k];
  if (o.pressed != kNoSpot) {
    ++g_presses;
    const int32_t id = g_id[o.pressed];
    if (id == 0) {
      ++g_refused;
      SetText("right grip at spot %d: an empty spot (number %d)", o.pressed, id);
      if (g_log_ev < kLogMax) { ++g_log_ev; REXGPU_INFO("[HOLSTER] right grip at the {}: an empty spot", SpotName(o.pressed)); }
    } else {
      g_want_spot.store(o.pressed);
      g_want_mag.store(kAnyMag);
      g_want.store(id);
    }
  }
}

}  // namespace dkhol

// sub_8211C540(r3 = the character): its button handling, every tick. Ours runs after it, on the game thread.
DECLARE_REX_FUNC(sub_8211C540);
DECLARE_REX_FUNC(sub_8217FF98);
// sub_8217FE10(r3 = the character, r4 = an ITEM): the second half of sub_8217FF98, which only turns the number into
// the FIRST item of that number (sub_8232A168 -> sub_823299E8) and then calls this. It selects the item by its own
// uid: sub_823238D0([character + 656], [item + 628], number >> 8, 1, 1, 0, 1), and only when that answers 0 by its
// number (sub_82323678) [inferred-static 2026-12-22, darknessrecomp_recomp.4 / .5]. So any carried item can be
// put in the hand, whatever number it shares.
DECLARE_REX_FUNC(sub_8217FE10);

namespace {
// Game thread. The item of inventory 0 with this uid (0 = not carried).
uint32_t ItemByUid(uint8_t* base, uint32_t chr, int32_t uid) {
  const uint32_t inv = Inventory(base, chr, 0u);
  if (inv == 0u) return 0u;
  const uint32_t list = REX_LOAD_U32(inv + kInvItems);
  const uint32_t n = list ? REX_LOAD_U32(list + 4u) : 0u;
  for (uint32_t i = 0; i < n && i < kMaxItems; ++i) {
    const uint32_t it = ListAt(base, list, i, kMaxItems);
    if (it != 0u && static_cast<int32_t>(REX_LOAD_U32(it + kItemUid)) == uid) return it;
  }
  return 0u;
}

void EquipUid(PPCContext& ctx, uint8_t* base, uint32_t chr, int32_t uid, const char* who) {
  if (uid < 0) return;
  const uint32_t item = ItemByUid(base, chr, uid);
  if (item == 0u) {
    g_uid_answer = -2;
    ++g_refused;
    std::lock_guard<std::mutex> lock(g_mu);
    SetText("uid %d: not carried in inventory 0 (%d)", uid, 0);
    return;
  }
  const uint64_t saved_r3 = ctx.r3.u64, saved_lr = ctx.lr;
  ctx.r3.u64 = chr;
  ctx.r4.u64 = item;
  sub_8217FE10(ctx, base);
  const uint32_t answered = ctx.r3.u32 & 0xFFu;
  ctx.r3.u64 = saved_r3;
  ctx.lr = saved_lr;
  ++g_uid_equips;
  g_uid_answer = static_cast<int32_t>(answered);
  g_read_ms = 0;   // the readout at once: holster.held and the held item follow
  {
    std::lock_guard<std::mutex> lock(g_mu);
    SetText("equipped the item of uid %d (the game answered %d)", uid, static_cast<int>(answered));
  }
  if (g_log_ev < kLogMax) {
    ++g_log_ev;
    REXGPU_INFO("[HOLSTER] {}: the game was asked to equip the item of uid {} (#{}, magazine {}); it answered {}", who, uid,
                REX_LOAD_U32(item + kItemNumber), static_cast<int16_t>(REX_LOAD_U16(item + kItemMag)), answered);
  }
}
}  // namespace

REX_HOOK_RAW(sub_8211C540) {
  const uint32_t chr = ctx.r3.u32;
  __imp__sub_8211C540(ctx, base);
  if (chr == 0u || g_on != 1) return;
  const uint32_t cd = REX_LOAD_U32(chr + kCharClientData);
  if (cd == 0u || REX_LOAD_U32(cd) != kPlayerVtable) return;
  dkhol::RegisterVars();
  g_char = chr;
  dkreload::GameTick(base);   // a magazine pushed home: the game's own swap
  dkgive::GameTick(ctx, base, chr);   // 2026-12-03 (DRK-024): the test switch that gives items by name
  EquipUid(ctx, base, chr, g_want_uid.exchange(-1), "the bridge");   // 2026-12-22 (DRK-027): the test switch that equips one exact item
  const int32_t want = g_want.load();
  const int64_t now = NowMs();
  if (want < 0 && now - g_read_ms < kReadEveryMs) return;
  g_read_ms = now;
  const Carried carried = Readout(base, chr, want);
  if (want < 0) return;
  g_want.store(-1);
  const int spot = g_want_spot.exchange(-1);
  const int32_t mag = g_want_mag.exchange(kAnyMag);
  const char* where = spot >= 0 ? dkhol::SpotName(spot) : "the wheel or the bridge";
  // 2026-12-25 (DRK-054): guns that share a number are asked for as the exact item: the kind the wheel named, or for a
  // spot the one last in hand. A number with one kind only keeps the game's own call below.
  bool kind_gone = false, kind_held = false;
  if (want > 0 && (mag != kAnyMag || static_cast<int32_t>(g_held) != want)) {
    const int32_t uid = mag != kAnyMag ? dkcar::UidOf(g_items, g_items_n, want, static_cast<int16_t>(mag))
                                       : g_last_kinds.Pick(g_items, g_items_n, want);
    for (int i = 0; i < g_items_n; ++i) kind_held = kind_held || (g_items[i].held && g_items[i].uid == uid);
    if (uid >= 0 && !kind_held) { EquipUid(ctx, base, chr, uid, where); return; }
    kind_gone = mag != kAnyMag && uid < 0;   // thrown away since the wheel opened: never another gun of its number instead
  }
  // The held gun's own spot puts it away (the empty hands, #0), as the other Visceral mods' holsters do.
  const bool put_away = static_cast<int32_t>(g_held) == want && want != 0 && mag == kAnyMag;
  const int32_t target = put_away ? 0 : want;
  const bool there = carried.want && !kind_gone;
  const bool ok = put_away ? carried.empty_hands : (there && !kind_held && static_cast<int32_t>(g_held) != want);
  if (!ok) {
    ++g_refused;
    {
      std::lock_guard<std::mutex> lock(g_mu);
      SetText(put_away ? "number %d: no empty hands to put it away into (spot %d)"
                       : there ? "number %d: already in hand (spot %d)" : "number %d: not carried (spot %d)",
              want, spot);
    }
    if (g_log_ev < kLogMax) {
      ++g_log_ev;
      REXGPU_INFO("[HOLSTER] {}: weapon number {} {}", where, want,
                  put_away ? "cannot be put away (no empty hands item)" : there ? "is already in hand" : "is not carried");
    }
    return;
  }
  const uint64_t saved_r3 = ctx.r3.u64, saved_lr = ctx.lr;
  ctx.r3.u64 = chr;
  ctx.r4.u64 = static_cast<uint32_t>(target);
  sub_8217FF98(ctx, base);
  const uint32_t answered = ctx.r3.u32;
  ctx.r3.u64 = saved_r3;
  ctx.lr = saved_lr;
  ++g_equips;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    SetText(put_away ? "put number %d away (the game answered %d)" : "equipped number %d (the game answered %d)", want,
            static_cast<int>(answered & 0xFFu));
  }
  if (g_log_ev < kLogMax) {
    ++g_log_ev;
    REXGPU_INFO("[HOLSTER] {}: the game was asked to {} weapon number {} (it answered {}); held before: {}", where,
                put_away ? "put away (equip the empty hands, #0)" : "equip", want, answered & 0xFFu, g_held);
  }
}
