// vr_one_gun.cpp -- one gun held in the right hand, the left hand free to dock on it (2026-11-29, /pd, static;
// Tefa: "just getting one gun to be held in hand, and the left hand to dock on it with LG"). `[ID DRK-004]`.
// Run on the simulator 2026-11-29 (/lm, port b049): one pistol in the right hand, the dock catches and rides; not worn.
// The body that is DRAWN is a second ClientData of the player's kind (see kDrawerAsk below); record B = the left gun,
// bone 23; record A = the right gun, bone 22 [verified-live 2026-11-29, simulator].
//
// 1. THE LEFT PISTOL IS NOT DRAWN.
//    What was known: the two pistols are one weapon in the data; the character flag `dualwieldsupported` is not what
//    puts the second one in the hand [disproved 2026-11-14, live]. Found now [inferred-static 2026-11-29]: both
//    character renderers (sub_82165D20 and sub_82129D90) draw the held items from "attach model" records in the
//    character's ClientData: record A at CD + 9760 (model number u16 at CD + 9802, flags byte CD + 10064) and record B
//    at CD + 9872 (model CD + 9914, flags CD + 10104); a third at CD + 10128. In a record: + 42 the model number,
//    + 50 the attach point on the body, + 59 the bone (the item's + 474 and + 483, dossier 6j). For each they call
//    sub_821D4BC8(r3 = the record, ...) and skip the drawing when it answers 0, which is what it answers by itself
//    when the record's model number names no model (an empty hand): it stores 0 through the pointer its caller left
//    at 84(r1) and returns 0. This hook gives that same answer for record B of a ClientData of the player's kind, when
//    record A holds a model too. So to every caller the left hand is simply empty; nothing in the game's data is
//    changed. Record A is drawn first and tested with the first hide bit, record B second: B = the second, left-hand
//    item [inferred-static]; gun.entry switches to A if a run shows otherwise (the [GUN] line names both bones; the
//    right hand's weapon bone is expected to be 22, the bone sub_821D4660 treats specially through bone 16 = "R_").
//    With gun.one on, the left grip + left trigger no longer fires the left gun (vr_quest_controls.cpp).
// 2. THE LEFT HAND DOCKS ON THE GUN WITH THE LEFT GRIP (vr_gun_dock.cpp, pure logic, tested).
//    While the left grip is held with the left controller within dock.reach of the dock spot (a point beside the
//    right hand, dock.x / .y / .z along the right controller's right / up / pointing axes), the left hand's IK
//    target is that spot and the hand keeps the turn it had against the gun when it docked, until the grip is let
//    go. The numbers are first guesses (a support hand beside the right hand); they are to be set in the headset.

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
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "vr_gun_model.h"
#include "vr_left_mag.h"
#include "vr_left_rounds.h"
#include "vr_gun_model_logic.h"
#include "vr_gun_parts.h"
#include "vr_gun_table.h"
#include "vr_hand_reload.h"
#include "vr_one_gun.h"
#include "vr_gun_sounds.h"
#include "vr_hand_still.h"
#include "vr_part_move_logic.h"
#include "vr_pump_logic.h"
#include "vr_two_hand_logic.h"
#include "vr_zone_shapes_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kEntry[2] = {9760u, 9872u};   // ClientData + this: the held-item records A and B
constexpr uint32_t kRecModel = 42u;              // u16 in a record: the model number (0 = nothing held)
constexpr uint32_t kRecAttach = 50u;             // u8: the attach point on the body
constexpr uint32_t kRecBone = 59u;               // u8: the bone the item rides on
constexpr uint32_t kCallerOutModel = 84u;        // the caller's stack slot holding the pointer the model is stored through
constexpr uint32_t kLeftGrip = 0x0100u;          // the raw button bit (SDK patch 11)
constexpr int64_t kPlayerFreshMs = 1000;         // a player ClientData not met by the hand hook for this long is forgotten
constexpr int kPlayersMax = 4;                   // the player has two tied hand-IK objects; room for a level change

int32_t g_one = [] { const char* e = std::getenv("DK_VR_ONE_GUN"); return e ? std::atoi(e) : 1; }();
int32_t g_entry = 1;                             // gun.entry: which record is the left-hand gun (1 = B)
int32_t g_dock_on = [] { const char* e = std::getenv("DK_VR_DOCK"); return e ? std::atoi(e) : 1; }();
// The dock spot, built in. 2026-11-30: Tefa wore port b049: "the left hand when docked sits wrong, about 5cm too high"
// [reported 2026-11-29, n=1 wear]: up from -0.6 to -2.57 (5 cm = 1.97 units). The Grip Zones window moves it from here.
// 2026-11-30 (DRK-015): two more zones beside the front grip, the slide and the magazine well (vr_gun_parts.h has their
// first-guess spots); the dock is now vr_gun_parts.cpp, which keeps the front grip's behaviour step for step.
constexpr float kEjectCatchScale = 2.5f;   // B with LG held catches a free hand this many well reaches away (Village's RELOAD_B_CATCH_SCALE)
const dkparts::Settings kBuiltIn{};
dkparts::Settings g_set = kBuiltIn;
constexpr float kTriggerClosed = 0.5f;          // the left trigger past this closes the docked hand
std::atomic<float> g_lt{0.0f};
std::atomic<float> g_rt{0.0f};                   // 2026-12-11: the right trigger (the Hand poses tab's spot)
int32_t g_zone_shown = -1, g_closed_shown = 0;
float g_back_shown = 0.0f, g_well_in_shown = -1.0f;
uint32_t g_racks = 0, g_seats = 0;
float g_units_per_m = 39.37f;                    // the hand hook's ik.scale, handed over by NoteHand
uint32_t g_right_gun = 0;                        // record A's model in the hand hook's player object (0 = no gun out)
uint32_t g_hidden = 0, g_docks = 0;
int32_t g_docked_shown = 0, g_grip_shown = 0;
float g_dist_shown[dkparts::kZones] = {};
uint32_t g_bone[2] = {0, 0}, g_model[2] = {0, 0};

std::atomic<uint32_t> g_pad{0};
std::mutex g_mu;                                 // the player list and the dock: the hand hook runs on several threads
uint32_t g_player[kPlayersMax] = {};
int64_t g_player_ms[kPlayersMax] = {};
dkparts::Parts g_dock;
float g_dock_ax[3][3] = {};
bool g_docked = false;

// ---- 2026-12-03 (DRK-024): a long gun held in both hands (vr_two_hand_logic.h) ----
int32_t g_two_on = [] { const char* e = std::getenv("DK_VR_TWO_HAND"); return e ? std::atoi(e) : 1; }();
int32_t g_two_gun = 0;                           // two.gun: 1 = CRPG_Object_Gun counts as long too (the SMGs / rifles may be that class)
dktwo::Settings g_two;
uint32_t g_held_vt = 0, g_held_class = 0, g_held_num = 0;   // the right hand's item, from the holster readout
int32_t g_long_shown = 0, g_two_active = 0;
uint32_t g_two_frames = 0;
float g_two_ax[3][3] = {};
bool g_two_valid = false;

// Called with g_mu held.
// 2026-12-22 (Tefa: the SMG "two hands like the rifles"): the SMG is of the pistols' class, so it is told by the gun
// table's kind (the drawn model), which g_smg_now carries from the last dock step.
bool g_smg_now = false;
int32_t g_live_shown = 0;                        // guns.live
// the SMG's front grip sits about 4 units ahead of the right hand: nearer than the long guns' 6 (measured 2026-12-22,
// port b090: docked there, no aim, the hands 4.07 apart)
float g_smg_min_sep = 2.5f;
bool LongHeld() { return g_two_on == 1 && (dktwo::LongKind(g_held_vt, g_two_gun == 1) || g_smg_now); }

// ---- 2026-12-07 (DRK-027): every gun its own zones, on its own model (vr_gun_table.h) ----
int32_t g_guns_on = [] { const char* e = std::getenv("DK_VR_GUN_ZONES"); return e ? std::atoi(e) : 1; }();
constexpr int64_t kHandFreshMs = 100;            // the hand solve the draw learns from is at most this old
constexpr float kHandStill = 0.5f;               // and the right controller moved less than this since the one before (world units, ~1 cm)
bool g_own_spot[dkparts::kZones] = {}, g_own_r[dkparts::kZones] = {};
bool g_on_file[dkparts::kZones] = {true, true, true};
std::atomic<int> g_app_zone{dkparts::kNone};      // 2026-12-11 (DRK-039): the zone the app holds the left hand on
std::atomic<bool> g_app_lg{false};
uint32_t g_app_solves = 0;                       // dock.app_solves
dkparts::Settings g_eff = kBuiltIn;              // the zones as the last DockStep used them (the window and the two-hand aim read these)
bool g_eff_on[dkparts::kZones] = {true, true, true};
bool g_eff_live[dkparts::kZones] = {true, true, true};   // the zone takes the hand on the gun in hand (a move is offered only then)
const char* g_eff_label[dkparts::kZones] = {"", "", ""};
float g_model_spot[dkparts::kZones][3] = {};     // a placed gun's zones from its model alone (what RESET gives in the window)
float g_model_r[dkparts::kZones] = {};
bool g_placed = false;                           // the gun in hand has its zones on its model now
int32_t g_gun_shown = -1, g_placed_shown = 0;
float g_last_pt[3] = {}, g_last_ax[3][3] = {};
dkgun::HandStill g_still;          // the right hand against the last controller reading (vr_hand_still.h)
int64_t g_last_ms = -1;
bool g_last_still = false;

// ---- 2026-12-22 (DRK-039 Moves): a part played frame by frame with the hand keyed along it (vr_one_gun.h) ----
int32_t g_moves_on = [] { const char* e = std::getenv("DK_VR_MOVES"); return e ? std::atoi(e) : 1; }();
float g_pump_travel = 3.0f;                      // moves.pump_travel: a pump's stroke (world units, about 7.5 cm; a first guess)
dkmove::Track g_track[dkgun::kMoveTracks];       // the gun in hand's tracks, from the app's tracks.json
std::atomic<int> g_app_move{-1};                 // the move the app plays (dkgun::Move), -1 = none
std::atomic<float> g_app_step{0.0f};
int32_t g_part_which = -1, g_part_by = 0, g_part_zone = -1, g_part_steps = 0;
float g_part_p = 0.0f, g_part_step = 0.0f;
float g_key_shown[3] = {}, g_key_turn_shown = 0.0f;   // the keys' place at the frame (metres, the gun's left / up / forward) and turn (degrees)
uint32_t g_move_solves = 0;
float g_hand_off_shown[3] = {};                  // where the move put the hand from its zone's middle: right, back, up (world units)
int g_kind_now = dkgt::kUnknown;                 // the gun in hand's kind (kUnknown = not in the table: the pistols' rules)
// 2026-12-26 (DRK-069): a pump gun racked by a stroke of its pump (vr_pump_logic.h); loose ammunition seated on reach
dkpump::Pump g_pump;
uint32_t g_pump_racks = 0, g_reach_seats = 0;
bool g_loose_was_in = false;

// ---- 2027-01-01 (DRK-039, Enhanced VR Presence step E): zones shaped with nodes, the grip animation zone (vr_one_gun.h) ----
int32_t g_near_on = [] { const char* e = std::getenv("DK_VR_NEAR"); return e ? std::atoi(e) : 1; }();
dkshape::Row g_shape[dkparts::kZones];           // each row's two shapes, from zones.json (vr_zones_link.cpp)
evph::Shape g_plain[dkparts::kZones];            // a row with no nodes as a shape (one ball of its reach), for the approach only
float g_plain_r[dkparts::kZones] = {-1.0f, -1.0f, -1.0f};
float g_part_mid[dkparts::kZones][3] = {};       // where each row's PART is on the gun, whatever zones.json moved the row to
dkmove::Track g_near[dkparts::kZones];           // the gun in hand's "near-<row>" tracks
std::atomic<bool> g_app_near{false};             // the app plays its zone's approach
float g_app_near_dir[3] = {1.0f, 0.0f, 0.0f};    // from this side (the file's axes)
int32_t g_near_zone = -1, g_near_by = 0, g_near_keyed = 0, g_shape_nodes[dkparts::kZones] = {1, 1, 1}, g_shape_anim = 0;
float g_near_depth = 0.0f, g_near_off_shown[3] = {};
uint32_t g_near_solves = 0, g_shape_asks = 0;
bool g_near_turned = false;                      // the approach turned the free hand at the last solve (DockAxes)

// Called with g_mu held: does the row ride a moving part (its animation zone's middle is then the part's)
bool OnPart(int z) {
  return z == dkparts::kSlide || (z == dkparts::kGrip && std::strcmp(g_eff_label[dkparts::kGrip], "pump") == 0);
}
// vr_gun_parts.cpp asks it for a zone with nodes (inside DockStep, g_mu held)
bool ShapeHolds(int zone, const float local[3], const void*) {
  ++g_shape_asks;
  return dkshape::Holds(g_shape[zone].grip, local, g_units_per_m);
}

// ---- who asks (a test readout, 2026-11-29 /lm: both pistols were still drawn in the first run) ----
struct Caller { uint32_t lr; uint32_t n[3]; };   // n: record A, record B, anything else
constexpr int kCallersMax = 24;
Caller g_ask[kCallersMax] = {};
int32_t g_dump = 0;                              // gun.dump: 1 = write the three tables to the log once
uint32_t g_noask = 0;                            // gun.noask: bit k = g_ask's row k is answered 'nothing held'

// Called with g_mu held.
int CallerRow(Caller* t, uint32_t lr) {
  for (int i = 0; i < kCallersMax; ++i) {
    if (t[i].lr == lr) return i;
    if (t[i].lr == 0u) { t[i].lr = lr; return i; }
  }
  return -1;
}

void DumpCallers(const char* what, Caller* t) {
  for (int i = 0; i < kCallersMax && t[i].lr != 0u; ++i) {
    REXGPU_INFO("[GUNWHO] {} row {}: called from {:08X}: record A {}, record B {}, other {}", what, i, t[i].lr, t[i].n[0],
                t[i].n[1], t[i].n[2]);
    t[i].n[0] = t[i].n[1] = t[i].n[2] = 0;
  }
}

// The body that is DRAWN is a second ClientData, not the one the hand hook meets [verified-live 2026-11-29, simulator,
// n=2 runs: the drawer asked about records 9760 / 9872 of another object, same model and bones]. So a call from one of
// the two character drawers is taken by where it is called from: the record is ClientData + 9760 / + 9872 there by
// the code itself, and the ClientData is the player's when its vtable is the player's kind.
constexpr uint32_t kPlayerVtable = 0x82061FE0u;  // the same number as in vr_hand_ik.cpp
constexpr uint32_t kDrawerAsk[2][2] = {{0x821680D0u, 0x8212ADFCu},    // record A: sub_82165D20, sub_82129D90
                                       {0x82168284u, 0x8212AF50u}};   // record B
uint32_t g_drawn_cd = 0;                         // gun.drawn_cd: the drawn player ClientData last met

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Called with g_mu held: which record of a fresh player ClientData this address is (0 = A, 1 = B), or -1.
int PlayerEntry(uint32_t record, uint32_t* cd_out) {
  const int64_t now = NowMs();
  for (int i = 0; i < kPlayersMax; ++i) {
    if (g_player[i] == 0u || now - g_player_ms[i] > kPlayerFreshMs) continue;
    for (int e = 0; e < 2; ++e)
      if (record == g_player[i] + kEntry[e]) {
        *cd_out = g_player[i];
        return e;
      }
  }
  return -1;
}

}  // namespace

namespace dkgun {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("gun.one", BRIDGE_I32, &g_one, 1, "1 = one gun: the player's left-hand gun is not drawn and never fired");
  bridge_var("gun.entry", BRIDGE_I32, &g_entry, 1, "which held-item record is the left-hand gun: 1 = B (ClientData + 9872), 0 = A (+ 9760)");
  bridge_var("gun.hidden", BRIDGE_U32, &g_hidden, 0, "times the left-hand gun's record was answered 'nothing held'");
  bridge_var("gun.bone_a", BRIDGE_U32, &g_bone[0], 0, "the bone record A's item rides on (the right hand's weapon bone is expected to be 22)");
  bridge_var("gun.bone_b", BRIDGE_U32, &g_bone[1], 0, "the bone record B's item rides on");
  bridge_var("gun.model_a", BRIDGE_U32, &g_model[0], 0, "record A's model number (0 = nothing held)");
  bridge_var("gun.model_b", BRIDGE_U32, &g_model[1], 0, "record B's model number (0 = nothing held)");
  bridge_var("gun.drawn_cd", BRIDGE_U32, &g_drawn_cd, 0, "the drawn body's ClientData of the player's kind, last met by a character drawer");
  bridge_var("gun.dump", BRIDGE_I32, &g_dump, 1, "test: 1 = write who asks for the held items to the log once ([GUNWHO])");
  bridge_var("gun.noask", BRIDGE_U32, &g_noask, 1, "test: bit k = every call of [GUNWHO] ask row k is answered 'nothing held'");
  bridge_var("dock.app_solves", BRIDGE_U32, &g_app_solves, 0, "hand solves where Enhanced VR Presence held the left hand on a zone");
  bridge_var("dock.on", BRIDGE_I32, &g_dock_on, 1, "1 = the left grip docks the left hand on the gun in the right hand");
  bridge_var("dock.x", BRIDGE_F32, &g_set.spot[dkparts::kGrip][0], 1, "the front-grip spot from the right grip, to the gun's right (world units, about inches; minus = left)");
  bridge_var("dock.y", BRIDGE_F32, &g_set.spot[dkparts::kGrip][1], 1, "the front-grip spot along the barrel (+ = back toward you)");
  bridge_var("dock.z", BRIDGE_F32, &g_set.spot[dkparts::kGrip][2], 1, "the front-grip spot along the gun's up (the handle's axis; + = toward the slide)");
  bridge_var("dock.reach", BRIDGE_F32, &g_set.reach[dkparts::kGrip], 1, "the left controller must be this near the spot to dock (world units)");
  bridge_var("dock.docked", BRIDGE_I32, &g_docked_shown, 0, "1 while the left hand is docked");
  bridge_var("dock.grip", BRIDGE_I32, &g_grip_shown, 0, "1 while the left grip is squeezed");
  bridge_var("dock.dist", BRIDGE_F32, &g_dist_shown[dkparts::kGrip], 0, "the left controller's distance from the front-grip spot at the last hand solve");
  bridge_var("dock.zone", BRIDGE_I32, &g_zone_shown, 0, "the zone the left hand is docked on: 0 front grip, 1 slide, 2 magazine well, -1 none");
  bridge_var("dock.closed", BRIDGE_I32, &g_closed_shown, 0, "1 while the docked hand is closed on the slide or in the well (left trigger)");
  bridge_var("slide.x", BRIDGE_F32, &g_set.spot[dkparts::kSlide][0], 1, "the slide spot to the gun's right (world units)");
  bridge_var("slide.y", BRIDGE_F32, &g_set.spot[dkparts::kSlide][1], 1, "the slide spot along the barrel (+ = back)");
  bridge_var("slide.z", BRIDGE_F32, &g_set.spot[dkparts::kSlide][2], 1, "the slide spot along the gun's up");
  bridge_var("slide.reach", BRIDGE_F32, &g_set.reach[dkparts::kSlide], 1, "the left controller must be this near the slide spot to dock");
  bridge_var("slide.travel", BRIDGE_F32, &g_set.travel, 1, "how far the slide goes back (world units)");
  bridge_var("slide.dist", BRIDGE_F32, &g_dist_shown[dkparts::kSlide], 0, "the left controller's distance from the slide spot");
  bridge_var("slide.back", BRIDGE_F32, &g_back_shown, 0, "how far the slide is pulled back now (world units)");
  bridge_var("slide.racks", BRIDGE_U32, &g_racks, 0, "full racks by hand");
  bridge_var("well.x", BRIDGE_F32, &g_set.spot[dkparts::kWell][0], 1, "the magazine well spot to the gun's right");
  bridge_var("well.y", BRIDGE_F32, &g_set.spot[dkparts::kWell][1], 1, "the magazine well spot along the barrel (+ = back)");
  bridge_var("well.z", BRIDGE_F32, &g_set.spot[dkparts::kWell][2], 1, "the magazine well spot along the gun's up");
  bridge_var("well.reach", BRIDGE_F32, &g_set.reach[dkparts::kWell], 1, "the left controller must be this near the well to dock");
  bridge_var("well.push", BRIDGE_F32, &g_set.push, 1, "how far a closed hand pushes up the handle to seat a magazine");
  bridge_var("well.dist", BRIDGE_F32, &g_dist_shown[dkparts::kWell], 0, "the left controller's distance from the well spot");
  bridge_var("well.seats", BRIDGE_U32, &g_seats, 0, "magazines pushed home by hand (nothing happens to the gun yet)");
  bridge_var("dock.count", BRIDGE_U32, &g_docks, 0, "times the left hand docked");
  bridge_var("well.out", BRIDGE_F32, &g_set.mag_out, 1, "how far below the well spot the hand holds a magazine 'half way in' (world units)");
  bridge_var("well.in", BRIDGE_F32, &g_well_in_shown, 0, "a magazine's way into the well: 0 half way .. 1 home, -1 none there");
  bridge_var("two.on", BRIDGE_I32, &g_two_on, 1, "1 = a long gun docked with the left grip aims from the right hand to the left (DRK-024)");
  bridge_var("two.gun", BRIDGE_I32, &g_two_gun, 1, "1 = guns of the pistols' class (CRPG_Object_Gun) count as long too: for SMGs / rifles of that class");
  bridge_var("two.smg_min_sep", BRIDGE_F32, &g_smg_min_sep, 1, "the same for the SMG, whose front grip is nearer the right hand (world units)");
  bridge_var("two.min_sep", BRIDGE_F32, &g_two.min_sep, 1, "the hands nearer than this: no two-hand aim (world units)");
  bridge_var("two.back_min", BRIDGE_F32, &g_two.back_min, 1, "the furthest ahead the left hand sits on a long gun (the gun's back coordinate, minus = ahead)");
  bridge_var("two.back_max", BRIDGE_F32, &g_two.back_max, 1, "the nearest it sits");
  bridge_var("two.reach", BRIDGE_F32, &g_two.reach, 1, "how near the barrel line the left controller must be to catch a long gun");
  bridge_var("two.vt", BRIDGE_U32, &g_held_vt, 0, "the right hand's item: its class (vtable); 8206DFF0 shotgun, 8206C490 rifle, 8206F578 pistol class");
  bridge_var("two.long", BRIDGE_I32, &g_long_shown, 0, "1 while the gun in hand counts as long");
  bridge_var("two.active", BRIDGE_I32, &g_two_active, 0, "1 while the gun is aimed by both hands");
  bridge_var("two.frames", BRIDGE_U32, &g_two_frames, 0, "hand solves aimed by both hands");
  bridge_var("guns.on", BRIDGE_I32, &g_guns_on, 1, "1 = every gun its own zones, on its own model (vr_gun_table.cpp, DRK-027); 0 = the one set for every gun, as before");
  bridge_var("guns.gun", BRIDGE_I32, &g_gun_shown, 0, "the gun in hand in vr_gun_table.cpp's list, as the dock last used it (-1 = none of them)");
  bridge_var("guns.placed", BRIDGE_I32, &g_placed_shown, 0, "1 while the gun in hand has its zones placed on its model");
  bridge_var("guns.grip_x", BRIDGE_F32, &g_eff.spot[dkparts::kGrip][0], 0, "the front grip as used now, to the gun's right (world units)");
  bridge_var("guns.grip_y", BRIDGE_F32, &g_eff.spot[dkparts::kGrip][1], 0, "the front grip as used now, along the barrel (+ = back)");
  bridge_var("guns.grip_z", BRIDGE_F32, &g_eff.spot[dkparts::kGrip][2], 0, "the front grip as used now, along the gun's up");
  // 2026-12-22 (DRK-027): the other two zones as used now, and which zones take the hand (the test aims the left hand at them)
  bridge_var("guns.part_x", BRIDGE_F32, &g_eff.spot[dkparts::kSlide][0], 0, "the slide / handle / bolt zone as used now, to the gun's right (world units)");
  bridge_var("guns.part_y", BRIDGE_F32, &g_eff.spot[dkparts::kSlide][1], 0, "... along the barrel (+ = back)");
  bridge_var("guns.part_z", BRIDGE_F32, &g_eff.spot[dkparts::kSlide][2], 0, "... along the gun's up");
  bridge_var("guns.well_x", BRIDGE_F32, &g_eff.spot[dkparts::kWell][0], 0, "the magazine / drum / port zone as used now, to the gun's right (world units)");
  bridge_var("guns.well_y", BRIDGE_F32, &g_eff.spot[dkparts::kWell][1], 0, "... along the barrel (+ = back)");
  bridge_var("guns.well_z", BRIDGE_F32, &g_eff.spot[dkparts::kWell][2], 0, "... along the gun's up");
  bridge_var("guns.live", BRIDGE_I32, &g_live_shown, 0, "which zones take the hand on the gun in hand: bit 0 front grip, bit 1 slide / handle, bit 2 magazine");
  bridge_var("pump.racks", BRIDGE_U32, &g_pump_racks, 0, "racks by a stroke of the pump (LG on the pump, LT closed, pulled back and let go)");
  bridge_var("well.reach_seats", BRIDGE_U32, &g_reach_seats, 0, "shells / clips / rounds that went in on reaching the loading zone");
  bridge_var("moves.on", BRIDGE_I32, &g_moves_on, 1, "1 = a part's move (Enhanced VR Presence's slider, or a real pull) keys the hand along it (DRK-039)");
  bridge_var("moves.pump_travel", BRIDGE_F32, &g_pump_travel, 1, "how far a pump's stroke takes the hand back (world units)");
  bridge_var("moves.which", BRIDGE_I32, &g_part_which, 0, "the move in use at the last hand solve: 0 rack, 1 the magazine's pull, 2 a hold key, -1 none");
  bridge_var("moves.by", BRIDGE_I32, &g_part_by, 0, "who pulls the part: 0 nobody, 1 the app, 2 the hand");
  bridge_var("moves.zone", BRIDGE_I32, &g_part_zone, 0, "the zone the move's hand is on: 0 front grip, 1 slide, 2 well, -1 none");
  bridge_var("moves.p", BRIDGE_F32, &g_part_p, 0, "how far the part is pulled, 0..1");
  bridge_var("moves.step", BRIDGE_F32, &g_part_step, 0, "the frame of the move the keys were read at");
  bridge_var("moves.steps", BRIDGE_I32, &g_part_steps, 0, "that move's frames");
  bridge_var("moves.key_x", BRIDGE_F32, &g_key_shown[0], 0, "the keys' place for the hand at that frame, to the gun's left (metres)");
  bridge_var("moves.key_y", BRIDGE_F32, &g_key_shown[1], 0, "the same, up");
  bridge_var("moves.key_z", BRIDGE_F32, &g_key_shown[2], 0, "the same, forward along the barrel");
  bridge_var("moves.key_turn", BRIDGE_F32, &g_key_turn_shown, 0, "the keys' turn of the hand at that frame, degrees in all");
  bridge_var("moves.solves", BRIDGE_U32, &g_move_solves, 0, "hand solves with a move in use");
  bridge_var("moves.hand_right", BRIDGE_F32, &g_hand_off_shown[0], 0, "the move's whole shift of the hand (the part's travel and the keys), to the gun's right (world units)");
  bridge_var("moves.hand_back", BRIDGE_F32, &g_hand_off_shown[1], 0, "the same, back along the barrel");
  bridge_var("moves.hand_up", BRIDGE_F32, &g_hand_off_shown[2], 0, "the same, up the handle");
  bridge_var("near.on", BRIDGE_I32, &g_near_on, 1, "1 = a free left hand coming onto a row is moved by that row's near-<row> keys, by how deep it is in the row's animation zone (DRK-039, step E)");
  bridge_var("near.zone", BRIDGE_I32, &g_near_zone, 0, "the row the left hand is coming onto: 0 front grip, 1 slide, 2 well, -1 none");
  bridge_var("near.by", BRIDGE_I32, &g_near_by, 0, "whose hand: 0 nobody, 1 the app's, 2 the real one");
  bridge_var("near.keyed", BRIDGE_I32, &g_near_keyed, 0, "1 = that row has a near-<row> move in tracks.json");
  bridge_var("near.depth", BRIDGE_F32, &g_near_depth, 0, "how far in the hand is: 0 at the shape's edge .. 1 at its middle");
  bridge_var("near.solves", BRIDGE_U32, &g_near_solves, 0, "hand solves with the left hand coming onto a row");
  bridge_var("near.off_right", BRIDGE_F32, &g_near_off_shown[0], 0, "where the approach put the hand from the shape's middle (the app's hand) or from its controller (the real one), to the gun's right (world units)");
  bridge_var("near.off_back", BRIDGE_F32, &g_near_off_shown[1], 0, "the same, back along the barrel");
  bridge_var("near.off_up", BRIDGE_F32, &g_near_off_shown[2], 0, "the same, up the handle");
  bridge_var("shape.grip_nodes", BRIDGE_I32, &g_shape_nodes[dkparts::kGrip], 0, "the front grip zone's nodes from zones.json (1 = the plain sphere)");
  bridge_var("shape.part_nodes", BRIDGE_I32, &g_shape_nodes[dkparts::kSlide], 0, "the slide / handle / bolt zone's nodes");
  bridge_var("shape.well_nodes", BRIDGE_I32, &g_shape_nodes[dkparts::kWell], 0, "the magazine zone's nodes");
  bridge_var("shape.anim", BRIDGE_I32, &g_shape_anim, 0, "which rows have a grip animation zone: bit 0 front grip, bit 1 slide, bit 2 well");
  bridge_var("shape.asks", BRIDGE_U32, &g_shape_asks, 0, "times a zone with nodes was asked whether it holds the left controller");
  dkgunmodel::RegisterVars();   // 2026-12-02: the slide and the magazine seen (vr_gun_model.cpp)
  dkrounds::RegisterVars();
  dklend::RegisterVars();       // 2026-12-27: the left hand lent the gun's model (readouts must exist before the bridge starts)
  dkzones::Start();          // 2026-11-30: the Grip Zones window's link (vr_zones_link.cpp)
  dkevp::Start();            // 2026-12-06: Enhanced VR Presence's link (vr_evp_link.cpp)
}

bool OneGunOn() { return g_one == 1; }

void NoteHand(float units_per_metre, uint32_t right_gun_model) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (units_per_metre > 1.0f) g_units_per_m = units_per_metre;
  g_right_gun = right_gun_model;
}

bool ZoneSpot(int z, float spot_units[3], float* reach_units, float* units_per_metre) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (z < 0 || z >= dkparts::kZones || !g_eff_on[z]) return false;
  for (int i = 0; i < 3; ++i) spot_units[i] = g_eff.spot[z][i];
  *reach_units = g_eff.reach[z];
  *units_per_metre = g_units_per_m;
  return true;
}

void ZoneGet(int z, ZoneNow* out) {
  std::lock_guard<std::mutex> lock(g_mu);
  const float u = g_units_per_m;
  // 2026-12-07 (DRK-027): the zone where it is used (a placed gun's from its model), and whether the gun has it
  *out = ZoneNow{-g_eff.spot[z][dkparts::kRight] / u, g_eff.spot[z][dkparts::kUp] / u, -g_eff.spot[z][dkparts::kBack] / u,
                 g_eff.reach[z] / u, g_dist_shown[z] / u,
                 g_right_gun, g_docked && g_zone_shown == z, g_eff_on[z], g_eff_label[z]};
}

void ZoneBuiltIn(int z, ZoneNow* out) {
  std::lock_guard<std::mutex> lock(g_mu);
  const float u = g_units_per_m;
  if (g_placed) {   // 2026-12-07 (DRK-027): a gun placed on its model: RESET gives the model's place
    *out = ZoneNow{-g_model_spot[z][dkparts::kRight] / u, g_model_spot[z][dkparts::kUp] / u, -g_model_spot[z][dkparts::kBack] / u,
                   g_model_r[z] / u, 0.0f, g_right_gun, false, g_eff_on[z], g_eff_label[z]};
    return;
  }
  *out = ZoneNow{-kBuiltIn.spot[z][dkparts::kRight] / u, kBuiltIn.spot[z][dkparts::kUp] / u, -kBuiltIn.spot[z][dkparts::kBack] / u,
                 kBuiltIn.reach[z] / u, 0.0f,
                 g_right_gun, false, g_eff_on[z], g_eff_label[z]};
}

void ZoneSet(int z, float x_m, float y_m, float z_m, float r_m) {
  std::lock_guard<std::mutex> lock(g_mu);
  const float u = g_units_per_m;
  // the window's +x is the gun's LEFT, +y its UP, +z FORWARD along the barrel (2026-11-30 late: until port b055 y and z
  // were laid on the wrong rows, see vr_gun_parts.h)
  g_set.spot[z][dkparts::kRight] = -x_m * u;
  g_set.spot[z][dkparts::kUp] = y_m * u;
  g_set.spot[z][dkparts::kBack] = -z_m * u;
  g_set.reach[z] = r_m * u;
}

void ZoneOwn(int z, bool own_spot, bool own_r, bool on) {
  if (z < 0 || z >= dkparts::kZones) return;
  std::lock_guard<std::mutex> lock(g_mu);
  g_own_spot[z] = own_spot;
  g_own_r[z] = own_r;
  g_on_file[z] = on;
}

bool LastHandFrame(float pt[3], float ax[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_last_ms < 0 || NowMs() - g_last_ms > kHandFreshMs || !g_last_still) return false;
  for (int i = 0; i < 3; ++i) {
    pt[i] = g_last_pt[i];
    for (int j = 0; j < 3; ++j) ax[i][j] = g_last_ax[i][j];
  }
  return true;
}

bool HandFrameNow(float pt[3], float ax[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_last_ms < 0 || NowMs() - g_last_ms > kHandFreshMs) return false;
  std::memcpy(pt, g_last_pt, sizeof(g_last_pt));
  std::memcpy(ax, g_last_ax, sizeof(g_last_ax));
  return true;
}

void NoteLeftTrigger(float v) { g_lt.store(v, std::memory_order_relaxed); }
void NoteRightTrigger(float v) { g_rt.store(v, std::memory_order_relaxed); }
float RightTrigger() { return g_rt.load(std::memory_order_relaxed); }

void NotePad(uint32_t raw_buttons) { g_pad.store(raw_buttons, std::memory_order_relaxed); }

void NotePlayerKind(uint32_t cd) {
  if (cd == 0u) return;
  std::lock_guard<std::mutex> lock(g_mu);
  const int64_t now = NowMs();
  int slot = 0;
  for (int i = 0; i < kPlayersMax; ++i) {
    if (g_player[i] == cd) {
      g_player_ms[i] = now;
      return;
    }
    if (g_player_ms[i] < g_player_ms[slot]) slot = i;   // the one met longest ago makes room
  }
  g_player[slot] = cd;
  g_player_ms[slot] = now;
}

void AppHold(int zone, bool lg) {
  g_app_zone.store(zone >= 0 && zone < dkparts::kZones ? zone : dkparts::kNone, std::memory_order_relaxed);
  g_app_lg.store(lg, std::memory_order_relaxed);
}

int AppHoldZone() { return g_app_zone.load(std::memory_order_relaxed); }

void AppMove(int which, float step) {
  g_app_step.store(step, std::memory_order_relaxed);
  g_app_move.store(which >= 0 && which < kMoveTracks ? which : -1, std::memory_order_relaxed);
}

void SetTrack(int which, const void* dkmove_track) {
  if (which < 0 || which >= kMoveTracks || dkmove_track == nullptr) return;
  std::lock_guard<std::mutex> lock(g_mu);
  g_track[which] = *static_cast<const dkmove::Track*>(dkmove_track);
}

void ZoneShapes(int zone, const void* dkshape_row) {
  if (zone < 0 || zone >= dkparts::kZones || dkshape_row == nullptr) return;
  std::lock_guard<std::mutex> lock(g_mu);
  g_shape[zone] = *static_cast<const dkshape::Row*>(dkshape_row);
  g_shape_nodes[zone] = g_shape[zone].shaped ? static_cast<int32_t>(g_shape[zone].grip.nodes.size()) : 1;
  g_shape_anim = (g_shape_anim & ~(1 << zone)) | (g_shape[zone].has_anim ? 1 << zone : 0);
}

void ShapeGet(int z, ShapeNow* out) {
  std::lock_guard<std::mutex> lock(g_mu);
  *out = ShapeNow{};
  if (z < 0 || z >= dkparts::kZones) return;
  const float u = g_units_per_m;
  out->nodes = g_shape_nodes[z];
  out->anim = g_shape[z].has_anim;
  out->onpart = OnPart(z);
  float from[3] = {0, 0, 0};
  if (out->onpart) std::memcpy(from, g_part_mid[z], sizeof(from));
  const float rows[3] = {g_eff.spot[z][0] - from[0], g_eff.spot[z][1] - from[1], g_eff.spot[z][2] - from[2]};
  const evph::Vec3 at = dkshape::ToFile(rows, u);
  out->at_m[0] = static_cast<float>(at.x);
  out->at_m[1] = static_cast<float>(at.y);
  out->at_m[2] = static_cast<float>(at.z);
}

void SetNearTrack(int zone, const void* dkmove_track) {
  if (zone < 0 || zone >= dkparts::kZones || dkmove_track == nullptr) return;
  std::lock_guard<std::mutex> lock(g_mu);
  g_near[zone] = *static_cast<const dkmove::Track*>(dkmove_track);
}

void AppNear(bool on, const float dir_file[3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (on && dir_file != nullptr) std::memcpy(g_app_near_dir, dir_file, sizeof(g_app_near_dir));
  g_app_near.store(on, std::memory_order_relaxed);
}

int NearKeys(int zone, int* at, int max) {
  if (zone < 0 || zone >= dkparts::kZones) return 0;
  std::lock_guard<std::mutex> lock(g_mu);
  int n = 0;
  for (int i = 0; i < g_near[zone].n && n < max; ++i) at[n++] = static_cast<int>(std::lround(g_near[zone].keys[i].at));
  return n;
}

void NearGet(NearNow* out) {
  std::lock_guard<std::mutex> lock(g_mu);
  *out = NearNow{g_near_zone, g_near_by, g_near_keyed == 1, g_near_depth};
}

namespace {
// Called with g_mu held: the zone whose part racks on the gun in hand (the slide's, or a pump's front grip), or kNone.
int RackZone() {
  if (g_eff_live[dkparts::kSlide]) return dkparts::kSlide;
  if (g_eff_live[dkparts::kGrip] && std::strcmp(g_eff_label[dkparts::kGrip], "pump") == 0) return dkparts::kGrip;
  return dkparts::kNone;
}
// Called with g_mu held: the well's magazine can be played (a magazine pistol, or a gun not in the table: the pistols' rules)
bool MagZone() { return g_eff_live[dkparts::kWell] && (g_kind_now == dkgt::kPistol || g_kind_now == dkgt::kUnknown); }
const char* RackTitle(int zone) {
  if (zone == dkparts::kGrip) return "Pump action";
  return std::strcmp(g_eff_label[dkparts::kSlide], "bolt") == 0 ? "Bolt rack" : "Slide rack";
}
const char* RackJoint(int zone) {
  if (zone == dkparts::kGrip) return "pump";
  return g_eff_label[dkparts::kSlide][0] != 0 ? g_eff_label[dkparts::kSlide] : "slide";
}
}  // namespace

void PartGet(PartNow* out) {
  std::lock_guard<std::mutex> lock(g_mu);
  const bool gun = g_right_gun != 0u;
  const int rz = gun ? RackZone() : dkparts::kNone;
  *out = PartNow{};
  out->rack_row_part = rz == dkparts::kSlide;
  out->rack_row_grip = rz == dkparts::kGrip;
  out->mag_row_well = gun && MagZone();
  out->rack_title = RackTitle(rz);
  out->which = g_part_which;
  out->zone = g_part_zone;
  out->ok = g_part_which == kMoveRack || g_part_which == kMoveMag;
  out->joint = !out->ok ? "" : g_part_which == kMoveMag ? "magazine" : RackJoint(g_part_zone);
  out->p = g_part_p;
  out->by = g_part_which == kMoveNear && g_part_by == 2 ? 0 : g_part_by;   // a real hand coming onto a row pulls no part
  out->step = g_part_step;
  out->steps = g_part_steps;
}

int TrackKeys(int which, int* at, int max) {
  if (which < 0 || which >= kMoveTracks) return 0;
  std::lock_guard<std::mutex> lock(g_mu);
  int n = 0;
  for (int i = 0; i < g_track[which].n && n < max; ++i) at[n++] = static_cast<int>(std::lround(g_track[which].keys[i].at));
  return n;
}

bool DockStep(bool gun_held, uint32_t serial, const float right_pt[3], const float right_ax[3][3], const float left_ax[3][3], float left_pt[3]) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  // 2026-12-24 (DC-002, DRK-052): TwoHandAim runs only with a gun in hand and both controllers seen, so the last two-hand
  // direction stayed for good when the gun was put away with LG held, or a controller was lost. This runs on every feed.
  if (!gun_held && g_two_valid) {
    g_two_valid = false;
    g_two_active = 0;
    REXGPU_INFO("[TWO] no gun or a controller lost: the right hand turns with its controller again");
  }
  dkparts::In in{};
  // 2026-12-11 (DRK-039): the app holds the left hand on a zone: the zone's middle, as the last solve placed it on the
  // gun, IS the left controller's place for this solve (before anything below reads it), and the app's grip counts
  const int app_zone = g_app_zone.load(std::memory_order_relaxed);
  const bool app = gun_held && app_zone >= 0 && app_zone < dkparts::kZones && g_eff_on[app_zone];
  if (app) {
    for (int i = 0; i < 3; ++i)
      left_pt[i] = right_pt[i] + g_eff.spot[app_zone][0] * right_ax[0][i] + g_eff.spot[app_zone][1] * right_ax[1][i] +
                   g_eff.spot[app_zone][2] * right_ax[2][i];
    ++g_app_solves;
  }
  const bool grip_held = (g_pad.load(std::memory_order_relaxed) & kLeftGrip) != 0u || (app && g_app_lg.load(std::memory_order_relaxed));
  // only with one gun: with the pair out, the left hand holds its own pistol and the grip + trigger fires it
  // 2026-12-22 (Moves, first run): the app moved its hand from one row straight to another (the Grip zones tab does,
  // with no let-go between): a docked hand stays on its zone whatever the controller does, so the dock is opened for
  // this one solve and catches the new row at the next [measured 2026-12-22, simulator: part -> well stayed on part]
  const bool app_switch = app && g_dock.zone() != dkparts::kNone && g_dock.zone() != app_zone;
  in.grip = g_dock_on == 1 && g_one == 1 && grip_held && !app_switch;
  in.trigger = in.grip && g_lt.load(std::memory_order_relaxed) > kTriggerClosed;
  in.gun = gun_held;
  // 2027-01-01 (step E): a row with nodes is asked by its shape; a row with none by its reach, as always
  for (int z = 0; z < dkparts::kZones; ++z)
    if (g_shape[z].shaped) in.shaped |= 1u << z;
  in.holds = &ShapeHolds;
  // 2026-11-30 (Tefa: the magazine from the left hip): with a magazine in hand only the well catches; without one
  // the well does not (it would sit 2.5 units from the front grip's spot and take the support hand's place).
  in.magazine = dkreload::MagazineInHand();   // 2026-12-02: it goes into the well by itself, no left trigger
  in.slide_locked = dkreload::SlideLocked();  // and the slide sits back while empty or while a rack is due
  // 2026-12-03 (DRK-025, Tefa: "hand docked on the bottom of the mag + B ejects it into Jackies palm"): while the gun
  // still holds its magazine the well catches an empty hand too (the nearer spot wins, so the support hand at the front
  // grip stays there); with the well empty and no magazine in hand there is nothing there to hold.
  bool mag_in_gun = true, mag_in_hand = false;
  unsigned drops_seen = 0;
  dkreload::Look(&mag_in_gun, &drops_seen, &mag_in_hand);
  in.off = in.magazine ? ((1u << dkparts::kGrip) | (1u << dkparts::kSlide)) : mag_in_gun ? 0u : (1u << dkparts::kWell);
  for (int i = 0; i < 3; ++i) {
    in.right_pt[i] = right_pt[i];
    in.left_pt[i] = left_pt[i];
    for (int j = 0; j < 3; ++j) {
      in.right_ax[i][j] = right_ax[i][j];
      in.left_ax[i][j] = left_ax[i][j];
    }
  }
  // 2026-12-03 (DRK-024): on a long gun the front-grip spot slides along the fore-end with the left hand; the
  // pistol's slide and magazine well are not there
  dkparts::Settings s = g_set;
  // 2026-12-07 (DRK-027, vr_gun_table.h): the gun in hand by its skeleton. A gun in the table has only its own zones
  // (the rest neither show nor take the hand) and only its live ones take the hand; one placed on its model has them
  // where its parts are, carried by where the game draws it (its own zones.json entry still wins). A gun not in the
  // table, or one whose place in the hand did not come out sane: everything exactly as before.
  dktwo::Settings tw = g_two;
  float part_mid[dkparts::kZones][3];   // 2027-01-01 (step E): each row's place BEFORE zones.json's own entry: where its part is
  std::memcpy(part_mid, kBuiltIn.spot, sizeof(part_mid));
  dkgt::Rel rel;                // where the gun's model sits in the hand (the magazine's move below reads it too)
  bool rel_sane = false;
  {
    const int gi = (g_guns_on == 1 && gun_held) ? dkgunmodel::HeldGun(&rel) : -1;
    const dkgt::Gun* g = gi >= 0 ? &dkgt::At(gi) : nullptr;
    rel_sane = g != nullptr && dkgt::Sane(rel);
    g_kind_now = g != nullptr ? g->kind : dkgt::kUnknown;
    g_smg_now = g_kind_now == dkgt::kSmg;
    g_live_shown = 0;
    g_long_shown = LongHeld() ? 1 : 0;   // the SMG is known only once its model is drawn
    g_placed = g != nullptr && !g->hand_space && dkgt::Sane(rel);
    g_gun_shown = gi;
    g_placed_shown = g_placed ? 1 : 0;
    for (int z = 0; z < dkparts::kZones; ++z) {
      g_eff_on[z] = (g == nullptr || g->zone[z].on) && g_on_file[z];
      g_eff_label[z] = g != nullptr ? g->zone[z].label : "";
      g_eff_live[z] = g_eff_on[z] && (g == nullptr || g->zone[z].live);
      if (g_eff_live[z]) g_live_shown |= 1 << z;
      if (!g_eff_on[z] || (g != nullptr && !g->zone[z].live)) in.off |= 1u << z;
      // 2026-12-26 (DRK-069): a gun held like a pistol with a zone of its own around the right hand (the revolver's
      // cylinder, the Mauser's clip); zones.json's own entry still wins
      if (g != nullptr && g->hand_space && g->zone[z].on && g->zone[z].r > 0.0f) {
        if (!g_own_spot[z]) std::memcpy(s.spot[z], g->zone[z].at, sizeof(s.spot[z]));
        if (!g_own_r[z]) s.reach[z] = g->zone[z].r;
        std::memcpy(part_mid[z], g->zone[z].at, sizeof(part_mid[z]));
      }
      if (!g_placed || !g->zone[z].on) continue;
      dkgt::ToHand(rel, g->zone[z].at, g_model_spot[z]);
      std::memcpy(part_mid[z], g_model_spot[z], sizeof(part_mid[z]));
      g_model_r[z] = g->zone[z].r;
      if (!g_own_spot[z]) std::memcpy(s.spot[z], g_model_spot[z], sizeof(s.spot[z]));
      if (!g_own_r[z]) s.reach[z] = g->zone[z].r;
    }
    // 2026-12-26 (DRK-069): a rounds gun's loading zone takes no hand; what the hand brings goes in on reach (below)
    if (g != nullptr && g->load == dkgt::kLoadRounds) in.off |= 1u << dkparts::kWell;
    float bmin = 0.0f, bmax = 0.0f;
    if (g_placed && dkgt::ForeRange(*g, rel, &bmin, &bmax)) {
      // the fore-end the left hand slides along, from the model: its own spot moved by the window shifts it with it
      const float shift = s.spot[dkparts::kGrip][dkparts::kBack] - g_model_spot[dkparts::kGrip][dkparts::kBack];
      tw.back_min = bmin + shift;
      tw.back_max = bmax + shift;
    }
  }
  if (LongHeld() && gun_held) {
    const float side_up[3] = {s.spot[dkparts::kGrip][0], s.spot[dkparts::kGrip][1], s.spot[dkparts::kGrip][2]};
    dktwo::LongGripSpot(right_pt, right_ax, left_pt, side_up, tw, s.spot[dkparts::kGrip]);
    s.reach[dkparts::kGrip] = g_two.reach;
    // 2026-12-22 (Tefa: "switch them on"): a long gun placed on its model keeps its own handle / bolt and magazine
    // zones (the table's live flags above decide); one that is not placed has no such parts to stand on: off as before
    if (!g_placed) in.off |= (1u << dkparts::kSlide) | (1u << dkparts::kWell);
  }
  g_eff = s;
  std::memcpy(g_part_mid, part_mid, sizeof(g_part_mid));
  // the right controller this solve placed the gun from: the draw learns the model's place in the hand from it
  {
    for (int i = 0; i < 3; ++i) {
      g_last_pt[i] = right_pt[i];
      for (int j = 0; j < 3; ++j) g_last_ax[i][j] = right_ax[i][j];
    }
    g_last_still = g_still.Step(serial, right_pt, kHandStill);   // 2026-12-24 (DC-003): against the last READING, not the last feed
    g_last_ms = NowMs();
  }
  const dkparts::Out o = g_dock.Step(in, s);
  if (o.racked) dkreload::Racked();
  if (o.seated) dkreload::Seated();
  // 2026-12-26 (DRK-069): shells, a clip or loose rounds in the left hand: in the gun the moment the hand is within the
  // loading zone's reach (once per entry)
  {
    const bool loose_in = gun_held && g_eff_live[dkparts::kWell] && o.inside[dkparts::kWell] && dkreload::LooseAmmoInHand();   // 2027-01-01: its nodes when it has them
    if (loose_in && !g_loose_was_in) {
      dkreload::Seated();
      ++g_reach_seats;
      REXGPU_INFO("[DOCK] ammunition brought to the loading zone: in ({}; {:.1f} units from its middle)", g_reach_seats, o.dist[dkparts::kWell]);
    }
    g_loose_was_in = loose_in;
  }
  // the pump's stroke: LG docked on the pump, LT closed, the left hand nearer the right one along the barrel
  bool pump_on = false;
  {
    pump_on = gun_held && dkgt::PumpRacks(g_gun_shown) && o.zone == dkparts::kGrip && in.trigger;
    float back = 0.0f;
    for (int i = 0; i < 3; ++i) back += (in.left_pt[i] - right_pt[i]) * right_ax[dkparts::kBack][i];
    if (g_pump.Step(pump_on, back, g_pump_travel)) {
      dkreload::Racked();
      ++g_pump_racks;
      REXGPU_INFO("[DOCK] the pump racked by hand (rack {})", g_pump_racks);
    }
  }
  // 2026-12-03 (DRK-025): B pressed: the left hand catches the magazine when LG is held and the hand is docked on the
  // well, or free within kEjectCatchScale x the well's reach (decided now, at the press: Village 2026-11-07). Docked on
  // the front grip or the slide, or LG not held: it falls.
  if (dkreload::TakeEjectAsk()) {
    const bool near_free = o.zone == dkparts::kNone && o.dist[dkparts::kWell] <= kEjectCatchScale * s.reach[dkparts::kWell];
    const bool catch_it = in.grip && in.gun && (o.zone == dkparts::kWell || near_free);
    dkreload::EjectDecided(catch_it, o.dist[dkparts::kWell]);
    REXGPU_INFO("[EJECT] B: LG {}, the left hand {} ({:.1f} units from the well): {}", in.grip ? "held" : "not held",
                o.zone == dkparts::kNone ? "free" : dkparts::ZoneKey(o.zone), o.dist[dkparts::kWell],
                catch_it ? "caught in the palm" : "it falls");
  }
  if (o.pulled_out) REXGPU_INFO("[EJECT] the magazine pulled down out of the well: in the left hand");
  const bool docked = o.zone != dkparts::kNone;
  if (o.zone != g_zone_shown) {
    if (docked) ++g_docks;
    const int z = docked ? o.zone : (g_zone_shown >= 0 ? g_zone_shown : 0);
    REXGPU_INFO("[DOCK] the left hand {} {} (the left controller {:.1f} units from its spot; spot {:.1f} {:.1f} {:.1f}, reach {:.1f})",
                docked ? "docked on" : "let go of", dkparts::ZoneKey(z), o.dist[z], s.spot[z][0], s.spot[z][1],
                s.spot[z][2], s.reach[z]);
  }
  if ((o.closed ? 1 : 0) != g_closed_shown)
    REXGPU_INFO("[DOCK] the left hand {} on {}", o.closed ? "closed" : "opened", dkparts::ZoneKey(o.zone));
  if (o.racked) { ++g_racks; REXGPU_INFO("[DOCK] the slide racked by hand (rack {})", g_racks); }
  if (o.seated) { ++g_seats; REXGPU_INFO("[DOCK] a magazine pushed home by hand ({})", g_seats); }
  g_docked = docked;
  g_zone_shown = o.zone;
  g_closed_shown = o.closed ? 1 : 0;
  g_well_in_shown = o.well_in;
  // 2026-12-22 (DRK-039 Moves, vr_one_gun.h): THE PART'S MOVE. This runs LAST of the hand's place: after the dock decided
  // the zone and the pull, before the hand's target is handed back. Who pulls: the app (its hand on the move's own
  // zone: step / steps), else the hand (a real pull of the slide: how far it is back). Then the keys at that frame
  // shift and turn the hand on the part. With no keys in the file the shift is zero and the turn none.
  // a pump is drawn back by the app's move (b093) or by the hand's own stroke (b107)
  float slide_back = RackZone() == dkparts::kGrip ? (pump_on ? g_pump.pulled() : 0.0f) : o.slide_back;
  {   // 2026-12-28 (DRK-079): one stroke = one sound back, one home
    const float whole = RackZone() == dkparts::kGrip ? g_pump_travel : s.travel;
    dksound::Slide(gun_held, whole > 0.0f ? slide_back / whole : 0.0f, right_pt);
  }
  float hand_pt[3], hand_ax[3][3];
  for (int i = 0; i < 3; ++i) {
    hand_pt[i] = o.left_pt[i];
    for (int j = 0; j < 3; ++j) hand_ax[i][j] = o.left_ax[i][j];
  }
  int which = -1, by = 0, steps = 0;
  float p = 0.0f, frame = 0.0f, mag_off[3] = {0, 0, 0};
  bool mag_move = false;
  if (g_moves_on == 1 && gun_held && docked) {
    const int said = g_app_move.load(std::memory_order_relaxed);
    const int rz = RackZone();
    if (app && o.zone == app_zone && said >= 0 &&
        ((said == kMoveRack && rz == app_zone) || (said == kMoveMag && app_zone == dkparts::kWell && MagZone()) || said == kMoveSaid)) {
      which = said;
      by = 1;
      steps = g_track[which].ok ? g_track[which].steps : dkmove::kDefaultSteps;
      frame = std::fmin(std::fmax(g_app_step.load(std::memory_order_relaxed), 0.0f), static_cast<float>(steps));
      p = which == kMoveSaid ? 0.0f : frame / static_cast<float>(steps);
    } else if (!app && o.zone == dkparts::kSlide && o.closed && s.travel > 0.0f) {
      which = kMoveRack;
      by = 2;
      steps = g_track[which].ok ? g_track[which].steps : dkmove::kDefaultSteps;
      p = std::fmin(std::fmax(o.slide_back / s.travel, 0.0f), 1.0f);
      frame = p * static_cast<float>(steps);
    }
  }
  if (which >= 0) {
    float key_m[3], q[4], key_rows[3], shift[3] = {0, 0, 0};
    dkmove::At(g_track[which], frame, key_m, q);
    dkmove::ToRows(key_m, g_units_per_m, key_rows);
    if (by == 1) {
      // the app's hand: from the zone's own middle (the dock's spot rides a locked slide; the app says where the part is)
      for (int i = 0; i < 3; ++i)
        hand_pt[i] = right_pt[i] + s.spot[o.zone][0] * right_ax[0][i] + s.spot[o.zone][1] * right_ax[1][i] + s.spot[o.zone][2] * right_ax[2][i];
      if (which == kMoveRack) {
        const float travel = o.zone == dkparts::kGrip ? g_pump_travel : s.travel;
        shift[dkparts::kBack] = p * travel;
        slide_back = p * travel;
      } else if (which == kMoveMag) {
        // down the handle: the model's own line for the magazine when the gun's place in the hand is known, else straight down
        float down[3];
        float mag_len = 0.0f;
        dkgunmodel::MagWay(g_gun_shown, down, &mag_len);   // the gun in hand's own (2026-12-23, b093)
        const float len = std::sqrt(down[0] * down[0] + down[1] * down[1] + down[2] * down[2]);
        const float pull = p * mag_len;
        if (rel_sane && len > 1e-4f) {
          for (int k = 0; k < 3; ++k)
            shift[k] = pull * (rel.rot[k][0] * down[0] + rel.rot[k][1] * down[1] + rel.rot[k][2] * down[2]) / len;
          for (int a = 0; a < 3; ++a)   // the hand's whole shift (the travel and the keys) back into the model for the magazine
            mag_off[a] = (shift[0] + key_rows[0]) * rel.rot[0][a] + (shift[1] + key_rows[1]) * rel.rot[1][a] + (shift[2] + key_rows[2]) * rel.rot[2][a];
        } else {
          shift[dkparts::kUp] = -pull;
          for (int a = 0; a < 3; ++a) mag_off[a] = len > 1e-4f ? pull * down[a] / len : 0.0f;   // the magazine straight; the keys move the hand only
        }
        mag_move = true;
      }
    }
    for (int i = 0; i < 3; ++i)
      for (int k = 0; k < 3; ++k) hand_pt[i] += (shift[k] + key_rows[k]) * right_ax[k][i];
    float turned[3][3];
    dkmove::TurnRows(q, right_ax, hand_ax, turned);
    std::memcpy(hand_ax, turned, sizeof(hand_ax));
    for (int i = 0; i < 3; ++i) g_key_shown[i] = key_m[i];
    for (int k = 0; k < 3; ++k) g_hand_off_shown[k] = shift[k] + key_rows[k];
    g_key_turn_shown = 2.0f * std::acos(std::fmin(std::fabs(q[3]), 1.0f)) * 57.29578f;
    ++g_move_solves;
  }
  // 2027-01-01 (DRK-039, step E): THE GRIP ANIMATION ZONE. A left hand that is NOT docked, coming onto a row. This runs after the
  // dock and the part's move (neither has this hand: it is free) and is the LAST thing that places it. Measured: the left
  // controller's point as the dock took it (in.left_pt), never the hand this step shifts.
  int near_zone = -1, near_by = 0, near_steps = dkmove::kDefaultSteps;
  float near_depth = 0.0f, near_frame = 0.0f, near_off[3] = {0, 0, 0};
  bool near_keyed = false, near_turned = false;
  if (g_near_on == 1 && gun_held && !docked && which < 0) {
    const float lock_back = in.slide_locked ? dkparts::kLockShare * s.travel : 0.0f;
    dkshape::Near rows[dkparts::kZones];
    for (int z = 0; z < dkparts::kZones; ++z) {
      const bool anim = g_shape[z].has_anim;
      if (!anim && !g_shape[z].shaped && g_plain_r[z] != s.reach[z]) {
        g_plain[z] = evph::Ball(s.reach[z] / g_units_per_m);
        g_plain_r[z] = s.reach[z];
      }
      rows[z].on = g_eff_live[z] && (in.off >> z & 1u) == 0u;
      rows[z].shape = anim ? &g_shape[z].anim : g_shape[z].shaped ? &g_shape[z].grip : &g_plain[z];
      const float* mid = anim && OnPart(z) ? part_mid[z] : s.spot[z];
      for (int k = 0; k < 3; ++k) rows[z].mid[k] = mid[k];
      if (z == dkparts::kSlide) rows[z].mid[dkparts::kBack] += lock_back;
    }
    const bool app_near = app && g_app_near.load(std::memory_order_relaxed) && rows[app_zone].on;
    if (app_near) {
      near_zone = app_zone;
      near_by = 1;
      near_keyed = g_near[near_zone].ok;
      near_steps = near_keyed ? g_near[near_zone].steps : dkmove::kDefaultSteps;
      near_frame = std::fmin(std::fmax(g_app_step.load(std::memory_order_relaxed), 0.0f), static_cast<float>(near_steps));
      near_depth = near_frame / static_cast<float>(near_steps);
      dkshape::Walk(*rows[near_zone].shape, g_app_near_dir, near_depth, g_units_per_m, near_off);
      for (int i = 0; i < 3; ++i) {
        hand_pt[i] = right_pt[i];
        for (int k = 0; k < 3; ++k) hand_pt[i] += (rows[near_zone].mid[k] + near_off[k]) * right_ax[k][i];
      }
    } else if (!app) {
      float hand[3];
      for (int k = 0; k < 3; ++k)
        hand[k] = (in.left_pt[0] - right_pt[0]) * right_ax[k][0] + (in.left_pt[1] - right_pt[1]) * right_ax[k][1] + (in.left_pt[2] - right_pt[2]) * right_ax[k][2];
      near_zone = dkshape::Coming(rows, dkparts::kZones, hand, g_units_per_m, &near_depth);
      if (near_zone >= 0) {
        near_by = 2;
        near_keyed = g_near[near_zone].ok;
        near_steps = near_keyed ? g_near[near_zone].steps : dkmove::kDefaultSteps;
        near_frame = near_depth * static_cast<float>(near_steps);
      }
    }
    if (near_zone >= 0 && near_keyed) {   // the row's keys at that frame shift and turn the drawn hand; none: nothing moves
      float key_m[3], q[4], key_rows[3];
      dkmove::At(g_near[near_zone], near_frame, key_m, q);
      dkmove::ToRows(key_m, g_units_per_m, key_rows);
      for (int i = 0; i < 3; ++i)
        for (int k = 0; k < 3; ++k) hand_pt[i] += key_rows[k] * right_ax[k][i];
      float turned[3][3];
      dkmove::TurnRows(q, right_ax, hand_ax, turned);
      std::memcpy(hand_ax, turned, sizeof(hand_ax));
      near_turned = true;
      if (near_by == 2) std::memcpy(near_off, key_rows, sizeof(near_off));
      else for (int k = 0; k < 3; ++k) near_off[k] += key_rows[k];
    }
    if (near_zone >= 0) ++g_near_solves;
  }
  if (near_zone != g_near_zone || near_by != g_near_by)
    REXGPU_INFO("[NEAR] {}", near_zone < 0 ? std::string("the left hand is coming onto no row")
                                           : std::string(near_by == 1 ? "the app walks its hand onto " : "the left hand is coming onto ") + dkparts::ZoneKey(near_zone) +
                                                 (g_shape[near_zone].has_anim ? " (its animation zone" : g_shape[near_zone].shaped ? " (its grip zone's nodes" : " (its reach") +
                                                 (near_keyed ? ", keys in tracks.json)" : ", no keys: nothing moves)"));
  g_near_zone = near_zone;
  g_near_by = near_by;
  g_near_keyed = near_keyed ? 1 : 0;
  g_near_depth = near_depth;
  g_near_turned = near_turned;
  for (int k = 0; k < 3; ++k) g_near_off_shown[k] = near_off[k];
  if (g_part_which == kMoveNear) { g_part_which = -1; g_part_by = 0; }   // the approach is no part's move: said by [NEAR] above
  if (which != g_part_which || by != g_part_by)
    REXGPU_INFO("[MOVE] {} (the hand on {}, {} keys, {} frames)",
                which < 0 ? "no move now" : by == 1 ? (which == kMoveRack ? "the app plays the rack" : which == kMoveMag ? "the app plays the magazine's pull" : "the app's hold key")
                                                    : "a real pull reads the rack's keys",
                o.zone == dkparts::kNone ? "nothing" : dkparts::ZoneKey(o.zone), which >= 0 ? g_track[which].n : 0, steps);
  if (which < 0) g_hand_off_shown[0] = g_hand_off_shown[1] = g_hand_off_shown[2] = 0.0f;
  g_part_which = which;
  g_part_by = by;
  g_part_zone = which >= 0 ? o.zone : -1;
  g_part_p = p;
  g_part_step = frame;
  g_part_steps = steps;
  if (which < 0 && near_zone >= 0 && (near_keyed || near_by == 1)) {   // the approach as a move the finger keys can follow (no part pulled)
    g_part_which = kMoveNear;
    g_part_by = near_by;
    g_part_zone = near_zone;
    g_part_step = near_frame;
    g_part_steps = near_steps;
  }
  g_back_shown = slide_back;
  dkgunmodel::NoteParts(gun_held ? slide_back : 0.0f, o.well_in);
  dkgunmodel::NoteMagMove(mag_move, mag_off);
  g_docked_shown = docked ? 1 : 0;
  g_grip_shown = in.grip ? 1 : 0;
  for (int z = 0; z < dkparts::kZones; ++z) g_dist_shown[z] = o.dist[z];
  for (int i = 0; i < 3; ++i) {
    left_pt[i] = hand_pt[i];
    for (int j = 0; j < 3; ++j) g_dock_ax[i][j] = hand_ax[i][j];
  }
  return docked || near_by == 1;   // the app's walking hand is held in place like a docked one (nothing pushes it off its line)
}

void NoteHeldItem(uint32_t vtable, uint32_t cls, uint32_t number) {
  std::lock_guard<std::mutex> lock(g_mu);
  const bool changed = vtable != g_held_vt || number != g_held_num;
  g_held_vt = vtable;
  g_held_class = cls;
  g_held_num = number;
  g_long_shown = LongHeld() ? 1 : 0;
  if (changed && number != 0u)
    REXGPU_INFO("[TWO] in the right hand: item #{} class {} vtable {:08X}: {}", number, cls, vtable,
                g_long_shown ? "a LONG gun, held in both hands with LG" : "not a long gun");
}

bool TwoHandAim(const float right_pt[3], const float right_ax[3][3], const float left_pt[3], float out[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  const bool was = g_two_active == 1;
  dktwo::Settings tw = g_two;
  if (g_smg_now) tw.min_sep = g_smg_min_sep;
  g_two_valid = LongHeld() && g_docked && g_zone_shown == dkparts::kGrip && dktwo::Aim(right_pt, right_ax, left_pt, g_eff.spot[dkparts::kGrip], tw, g_two_ax);
  g_two_active = g_two_valid ? 1 : 0;
  if (g_two_valid) {
    ++g_two_frames;
    for (int i = 0; i < 3; ++i)
      for (int j = 0; j < 3; ++j) out[i][j] = g_two_ax[i][j];
  }
  if (was != g_two_valid) REXGPU_INFO("[TWO] the long gun is {} (item #{})", g_two_valid ? "now aimed by both hands" : "back in the right hand alone", g_held_num);
  return g_two_valid;
}

bool TwoHandAxes(float out[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (!g_two_valid) return false;
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) out[i][j] = g_two_ax[i][j];
  return true;
}

bool IsRightRecord(uint8_t* base, uint32_t record) {
  const int right = g_entry == 0 ? 1 : 0;
  std::lock_guard<std::mutex> lock(g_mu);
  uint32_t cd = 0;
  const int e = PlayerEntry(record, &cd);
  return e >= 0 ? e == right : REX_LOAD_U32(record - kEntry[right]) == kPlayerVtable;
}

bool IsPlayersRecord(uint8_t* base, uint32_t record) {
  std::lock_guard<std::mutex> lock(g_mu);
  uint32_t cd = 0;
  return PlayerEntry(record, &cd) >= 0 || REX_LOAD_U32(record - kEntry[0]) == kPlayerVtable || REX_LOAD_U32(record - kEntry[1]) == kPlayerVtable;
}

bool DockAxes(float out[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (!g_docked && !g_near_turned) return false;   // 2027-01-01: or a free hand turned by its approach's keys
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) out[i][j] = g_dock_ax[i][j];
  return true;
}

}  // namespace dkgun

// sub_821D4BC8(r3 = a held-item record, r4.., the model stored through the pointer at 84(r1)): 1 = draw it, 0 = nothing
// held. For the player's left-hand record it is answered 0 the way the function answers an empty hand.
DECLARE_REX_FUNC(sub_821D4BC8);

REX_HOOK_RAW(sub_821D4BC8) {
  const uint32_t record = ctx.r3.u32;
  bool hide = false;
  int role = dkgunmodel::kNoRole;             // 2026-12-02: the drawn player's records get their parts moved
  if (record != 0u) {
    std::lock_guard<std::mutex> lock(g_mu);
    uint32_t cd = 0;
    int e = PlayerEntry(record, &cd);
    if (e < 0) {
      const uint32_t lr = static_cast<uint32_t>(ctx.lr);
      for (int x = 0; x < 2 && e < 0; ++x)
        if ((lr == kDrawerAsk[x][0] || lr == kDrawerAsk[x][1]) && REX_LOAD_U32(record - kEntry[x]) == kPlayerVtable) {
          e = x;
          cd = record - kEntry[x];
          g_drawn_cd = cd;
        }
    }
    const int row = CallerRow(g_ask, static_cast<uint32_t>(ctx.lr));
    if (row >= 0) {
      if (g_ask[row].n[e >= 0 ? e : 2]++ == 0u)
        REXGPU_INFO("[GUNWHO] ask row {} first seen: from {:08X}, record {:08X} (player record {}): model {}, bone {}, attach point {}",
                    row, static_cast<uint32_t>(ctx.lr), record, e, static_cast<uint32_t>(REX_LOAD_U16(record + kRecModel)),
                    static_cast<uint32_t>(REX_LOAD_U8(record + kRecBone)), static_cast<uint32_t>(REX_LOAD_U8(record + kRecAttach)));
      if ((g_noask >> row & 1u) != 0u) hide = true;
    }
    if (g_dump == 1) {
      g_dump = 0;
      DumpCallers("ask", g_ask);
    }
    if (e >= 0) {
      const uint32_t from = static_cast<uint32_t>(ctx.lr);   // only what a character drawer sets up reaches the picture
      if (from == kDrawerAsk[e][0] || from == kDrawerAsk[e][1])
        role = e == (g_entry == 0 ? 0 : 1) ? dkgunmodel::kLeftMagazine : dkgunmodel::kRightGun;
      // 2026-12-27 (DRK-069): the left hand is lent the gun's model for its magazine, before the record is read below
      if (role != dkgunmodel::kNoRole && g_entry == 1) dklend::AtAsk(base, cd, e == 0, g_one == 1);
      if (role != dkgunmodel::kNoRole && e == 0) dkrounds::AtAsk(base, cd);   // 2026-12-28 (DRK-069): shells and clips, in the third record
      const uint32_t model = REX_LOAD_U16(record + kRecModel), bone = REX_LOAD_U8(record + kRecBone);
      if (model != g_model[e] || bone != g_bone[e]) {
        g_model[e] = model;
        g_bone[e] = bone;
        REXGPU_INFO("[GUN] the player's held-item record {} (ClientData {:08X} + {}): model {}, bone {}, attach point {}; "
                    "gun.one={} gun.entry={}",
                    e == 0 ? "A" : "B", cd, kEntry[e], model, bone, static_cast<uint32_t>(REX_LOAD_U8(record + kRecAttach)),
                    g_one, g_entry);
      }
      const int other = 1 - e;
      hide = hide || (g_one == 1 && e == (g_entry == 0 ? 0 : 1) && model != 0u &&
                      REX_LOAD_U16(cd + kEntry[other] + kRecModel) != 0u);   // never the only gun in the hands
      // the left-hand record is drawn after all while it stands in as the magazine in the left hand (the second
      // pistol with all but its magazine folded away, vr_gun_model.cpp); only for the drawn body, only with one gun
      const bool test_hidden = row >= 0 && (g_noask >> row & 1u) != 0u;   // gun.noask: the test readout's own hide
      if (hide && !test_hidden && g_one == 1 && role == dkgunmodel::kLeftMagazine && dkgunmodel::LeftDrawn())
        hide = false;
      else if (role == dkgunmodel::kLeftMagazine)
        role = dkgunmodel::kNoRole;           // the pair out (gun.one 0), or hidden: the left gun is left as it is
      if (hide) ++g_hidden;
    }
  }
  const uint32_t out_model = REX_LOAD_U32(ctx.r1.u32 + kCallerOutModel);
  if (hide) {
    if (out_model != 0u) REX_STORE_U32(out_model, 0u);
    ctx.r3.u64 = 0;
    return;
  }
  const uint32_t engine = ctx.r5.u32, state = ctx.r9.u32, item = ctx.r10.u32;
  const bool loose = record != 0u && role == dkgunmodel::kNoRole && dkrounds::IsOurs(base, record, static_cast<uint32_t>(ctx.lr));
  dkgunmodel::Begin(role);
  __imp__sub_821D4BC8(ctx, base);
  if (loose) dkrounds::Placed(ctx, base, engine, state, item);
  const bool changed = dkgunmodel::End();
  // a "magazine" whose other parts could not be folded away would be a whole second pistol: not drawn then
  if (role == dkgunmodel::kLeftMagazine && !changed && ctx.r3.u32 != 0u) {
    if (out_model != 0u) REX_STORE_U32(out_model, 0u);
    ctx.r3.u64 = 0;
    ++g_hidden;
  }
}
