// vr_hand_reload.cpp -- the hand reload of the one gun in the right hand (2026-11-30, DRK-015; Tefa 2026-11-07: "manual
// reloading if possible, but simplified"; 2026-11-30: the magazine from the LEFT HIP with the left grip, an empty
// closed hand until there is a model). The rules: vr_reload_logic.h. Not run yet.
//
// 1. THE LAST ROUND IS HELD BACK: the shot's count `sub_82325CA8(r3 = item, r4 = rounds used, ...)` (dossier 6o, the
//    reader's plan of 2026-11-29). For the item in the right hand, when the shot would leave 0 rounds, the original
//    runs with r4 = 0 (the shot itself, its animation and its counter still happen) and the gun is "empty" (ours): the
//    game never sees 0, so neither its automatic reload nor its automatic swap starts.
//    2026-12-23 (port b094): ONLY for a gun this reload really covers (Covered below). Until then it was every gun: a rifle
//    shot empty never saw 0, so its own reload never started, and it stayed dead until another weapon was taken
//    [measured in a log of 2026-12-02, n=1]; and B took a magazine out of a revolver that could never go back in.
// 2. THE TRIGGER IS HELD BACK while empty or while a rack is due (vr_bridge.cpp: the right trigger is not handed on).
// 3. A MAGAZINE: the left grip squeezed at the left hip (vr_holsters.cpp has the spot) gives one, while a spare pistol
//    is carried (inventory 0 holds another of the held number). With it, only the magazine well catches the hand.
// 3b. B EJECTS THE MAGAZINE (2026-12-03, DRK-025; the shared gun rules of 2026-10-31, vr_reload_logic.h): the press
//    on the pad thread (NoteB), the catch decided on the hand thread at the press (vr_one_gun.cpp: LG held and the left
//    hand docked on the well, or free within kCatchScale x the well's reach: Village's lesson of 2026-11-07, where a
//    catch decided only at the LG press made B drop the magazine on the floor), the eject itself on the game thread
//    (GameTick: it needs the gun's count). Caught: the magazine sits half out in the palm at the well; pulled down it
//    comes away (vr_gun_parts.cpp, pull_out), pushed up it goes back with its own rounds. Not caught: it falls.
// 4. PUSHED HOME in the well (vr_gun_parts.cpp "well"): on the game thread the magazine's rounds come out of the
//    fullest spare pistol of the same number: the held gun is topped up to its magazine size (from 0 when it was
//    empty: the held-back round is not counted), the spare loses as many. Was empty = a rack is due; the slide zone's
//    full rack clears it. A spare left with 0 rounds is the game's to clear away (sub_82329ED8 removes empty
//    throwawayonempty items that are not selected [inferred-static 2026-11-29]).
//    First tried 2026-11-30 22:10 (port b053, simulator): the held item's rounds written to 0, for the game's own swap:
//    the game did NOT swap, not by itself, not on a trigger pull, not on its reload button (B) [measured, n=1 each]:
//    its swap has conditions not read yet (dossier 6o, sub_82193C90 0x82194EF0..; sub_8218C4E0).
//
// 2026-12-26 (port b107, DRK-069; Tefa: "each of the guns in the game can be manually reloaded, has a mag in the pouch and
// the racking works"): EVERY GUN OF THE TABLE (vr_gun_table.h, Load), by the plan of 2026-12-23
// (engine-research/2026-12-23-reader-long-gun-reserve-and-reload.md, section 5):
// - which guns: dkgt::HandLoaded by the drawn model; a gun not drawn yet counts by its number as before (the pistols).
// - a MAGAZINE gun (pistols, SMG, both rifles, the riot shotgun's drum): B ejects, the hip gives, the well seats.
//   a ROUNDS gun (combat shotgun, WW1 rifle, revolver, Mauser): nothing comes out; shells / a clip / rounds from the hip
//   go in the moment the hand reaches the loading zone (vr_one_gun.cpp); B stays the game's own reload.
// - the reserve (vr_reserve_logic.h): the swap kind fills from another gun of its kind as before; the magazine kind from
//   item + 872 (spare magazines), written here together with + 396, with our own bank for rounds taken out early.
// - a rack is due after an empty reload only on a gun the hand can rack (dkgt::RackLive: slide, handle, bolt or pump).
// - the state is kept PER ITEM (an emptied 1911 put away and taken again is still empty), and it is thrown away when the
//   game's count rises without us (the game's own reload on B, a pickup).
// - a magazine dropped with no spare left: the hip hands its rounds back (they never left the count).
// - never writes a count of 0 (the game would start its own reload or swap).

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "vr_gun_model.h"
#include "vr_gun_table.h"
#include "vr_hand_reload.h"
#include "vr_fire_rate.h"
#include "vr_gun_sounds.h"
#include "vr_reload_logic.h"
#include "vr_reserve_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kItemNumber = 320u;        // the item's number
constexpr uint32_t kItemRounds = 396u;        // s16: rounds in the item (dossier 6o)
constexpr uint32_t kItemSize = 398u;          // s16: magazine size; 0xFFFF = never drawn from
constexpr uint32_t kItemFlags2 = 584u;        // bit 0x2 = the swap kind
constexpr uint32_t kItemUid = 628u;           // the item's own number in its inventory
constexpr uint32_t kItemMags = 872u;          // s32: spare magazines (the magazine kind)
constexpr uint16_t kNoLimit = 0xFFFFu;
constexpr int kLogMax = 400;
constexpr uint32_t kPistolNumber = 1u;        // the pistols' item number (+ 320) [measured 2026-11-30, holster readout]
constexpr int64_t kEjectDecideMs = 300;       // an eject the hand thread has not decided by then falls (no hand feed)
constexpr int kSlots = 16;                    // guns whose reload state is remembered
constexpr int kNumbers = 64;                  // gun numbers with a bank

int32_t g_on = [] { const char* e = std::getenv("DK_VR_HAND_RELOAD"); return e ? std::atoi(e) : 1; }();
// 2026-12-01 (Tefa: "can you load me into the level with more ammo?"): the reserve is never used up by a hand reload, so
// the left hip always has a magazine while a spare is carried. Testing only (DK_VR_ENDLESS_AMMO=1).
int32_t g_endless = [] { const char* e = std::getenv("DK_VR_ENDLESS_AMMO"); return e ? std::atoi(e) : 0; }();
// 2026-12-03 (DRK-025): B ejects the magazine (DK_VR_EJECT=0 gives B back to the game's own reload).
int32_t g_eject_on = [] { const char* e = std::getenv("DK_VR_EJECT"); return e ? std::atoi(e) : 1; }();
std::atomic<bool> g_b_was{false};
std::atomic<int> g_eject_ask{0};              // 1 = B pressed, waiting for the hand thread's decision
std::atomic<int> g_eject_do{0};               // 1 = falls, 2 = into the hand: waiting for the game thread
std::atomic<int64_t> g_eject_ask_ms{0};
uint32_t g_ejects = 0, g_caught = 0;
float g_eject_well_dist = -1.0f;
std::mutex g_mu;

// the state per item: found again by its address and its own number
struct Slot { uint32_t item = 0; int32_t uid = 0; uint32_t used = 0; dkrl::Reload r; };
Slot g_slot[kSlots];
int g_cur = 0;
uint32_t g_use = 0;
dkrl::Reload& R() { return g_slot[g_cur].r; }   // with g_mu held

uint32_t g_item = 0, g_number = 0, g_spare_item = 0;
uint32_t g_sync_item = 0;                     // the item the current slot was taken for
int g_seen_rounds = 0;                        // its count at the last look (a rise without us = the game reloaded it)
int g_spare_keeps = 0;   // rounds the spare never gives away: 1 for the hidden left gun (DRK-066)
int32_t g_spares = 0;
int g_bank[kNumbers] = {};
std::atomic<bool> g_hip_has{false};           // the left hip has something for the held gun
std::atomic<bool> g_size_ok{true};
std::atomic<int> g_goes_in{0};                // rounds the held ammunition puts in (GoesIn)
int32_t g_goes_in_shown = 0;
int32_t g_empty_shown = 0, g_rack_shown = 0, g_mag_shown = 0, g_own_shown = 0, g_chamber_shown = 1;
int32_t g_kind_shown = 0, g_rounds_shown = 0, g_size_shown = 0, g_mags_shown = 0, g_bank_shown = 0, g_covered_shown = 0;
int32_t g_load_shown = 0, g_hip_shown = 0, g_set_mags = -1;
uint32_t g_held_back = 0, g_swaps = 0, g_mags = 0, g_refused = 0, g_moved = 0, g_resyncs = 0, g_not_ours = 0;
char g_text[200] = "not started";
int g_log = 0;

// The gun in the right hand as the table knows it (-1 = not drawn in the last half second, or not in the table).
int Gun() { return dkgunmodel::HeldGun(nullptr); }
// Is the gun in the right hand one this reload covers? A gun of the table by how it loads; one not seen drawn by its
// number, as before (the pistols' class). Never a gun with an endless magazine.
bool Covered(uint32_t number) {
  if (number == 0u || !g_size_ok.load(std::memory_order_relaxed)) return false;
  const int gun = Gun();
  return gun >= 0 ? dkgt::HandLoaded(gun) : number == kPistolNumber;
}
// How it loads: a gun not seen drawn that is covered is a magazine pistol.
dkgt::Load LoadNow() {
  const int gun = Gun();
  return gun >= 0 ? dkgt::LoadOf(gun) : dkgt::kLoadMagazine;
}
bool RackNow() {
  const int gun = Gun();
  return gun < 0 || dkgt::RackLive(gun);
}
const char* Ammo() {
  const int gun = Gun();
  return gun >= 0 && dkgt::At(gun).ammo != nullptr ? dkgt::At(gun).ammo : "magazine";
}

void Show() {   // with g_mu held
  g_empty_shown = R().Empty() ? 1 : 0;
  g_rack_shown = R().RackDue() ? 1 : 0;
  g_mag_shown = R().MagazineInHand() ? 1 : 0;
  g_own_shown = R().OwnMagazineInHand() ? 1 : 0;
  g_chamber_shown = R().Chambered() ? 1 : 0;
}

void Say(const char* what) {   // with g_mu held
  std::snprintf(g_text, sizeof(g_text), "%s (empty %d, rack due %d, in the left hand %d, spare guns %d, magazines %d, bank %d)", what,
                R().Empty() ? 1 : 0, R().RackDue() ? 1 : 0, R().MagazineInHand() ? 1 : 0, g_spares, g_mags_shown, g_bank_shown);
  if (g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[RELOAD] {}", g_text);
  }
}

int64_t NowMsR() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// With g_mu held, on a thread that may read the game's memory: the state that belongs to the item in the right hand, and
// whether the game changed its count behind us.
void Sync(uint8_t* base) {
  const uint32_t item = g_item;
  if (item == 0u) return;
  const int32_t uid = static_cast<int32_t>(REX_LOAD_U32(item + kItemUid));
  const int rounds = static_cast<int16_t>(REX_LOAD_U16(item + kItemRounds));
  const int size = static_cast<int16_t>(REX_LOAD_U16(item + kItemSize));
  g_size_ok.store(dkres::SizeOk(size), std::memory_order_relaxed);
  if (item != g_sync_item || g_slot[g_cur].uid != uid) {
    if (R().MagazineInHand()) R().DropMagazine();   // what the left hand held belonged to the other gun
    int found = -1, oldest = 0;
    for (int i = 0; i < kSlots; ++i) {
      if (g_slot[i].item == item && g_slot[i].uid == uid) found = i;
      if (g_slot[i].used < g_slot[oldest].used) oldest = i;
    }
    const bool known = found >= 0;
    g_cur = known ? found : oldest;
    if (!known) g_slot[g_cur] = Slot{item, uid, 0u, dkrl::Reload{}};
    g_slot[g_cur].used = ++g_use;
    // an "empty" gun holds exactly its one held-back round: anything else and the state is not this gun's any more
    if (known && R().Empty() && R().HeldRound() && rounds != 1) R().WeaponChanged();
    g_sync_item = item;
    g_seen_rounds = rounds;
    Show();
    Say(known ? "a gun taken again: its reload state as it was left" : "another gun in the right hand: its reload state starts clean");
    return;
  }
  if (rounds > g_seen_rounds && (R().Empty() || R().RackDue() || !R().MagazineInGun())) {
    R().WeaponChanged();
    ++g_resyncs;
    Show();
    Say("the gun's count rose without us (the game's own reload, or a pickup): its reload state starts clean");
  }
  g_seen_rounds = rounds;
}

}  // namespace

namespace dkreload {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("reload.on", BRIDGE_I32, &g_on, 1, "1 = the hand reload: the last round held back, ammunition from the left hip, pushed home in the gun");
  bridge_var("reload.empty", BRIDGE_I32, &g_empty_shown, 0, "1 while the gun's last round is held back (the trigger held)");
  bridge_var("reload.rack_due", BRIDGE_I32, &g_rack_shown, 0, "1 while a rack is due after an empty reload (the trigger held)");
  bridge_var("reload.mag", BRIDGE_I32, &g_mag_shown, 0, "1 while a magazine (or shells, a clip, rounds) is in the left hand");
  bridge_var("reload.spares", BRIDGE_I32, &g_spares, 0, "spare guns of the held kind carried (the swap kind's reserve)");
  bridge_var("reload.item", BRIDGE_U32, &g_item, 0, "the item in the right hand (guest address)");
  bridge_var("reload.not_ours", BRIDGE_U32, &g_not_ours, 0, "last rounds left to the game: guns the hand reload does not cover");
  bridge_var("reload.held_back", BRIDGE_U32, &g_held_back, 0, "shots whose last round was held back");
  bridge_var("reload.mags", BRIDGE_U32, &g_mags, 0, "magazines (shells, clips) taken from the left hip");
  bridge_var("reload.refused", BRIDGE_U32, &g_refused, 0, "left grips at the hip that gave nothing (no reserve)");
  bridge_var("reload.swaps", BRIDGE_U32, &g_swaps, 0, "magazines pushed home and filled from the reserve");
  bridge_var("reload.endless", BRIDGE_I32, &g_endless, 1, "test: 1 = a hand reload never uses the reserve up (DK_VR_ENDLESS_AMMO)");
  bridge_var("reload.moved", BRIDGE_U32, &g_moved, 0, "rounds put into the held gun by hand reloads, all told");
  bridge_var("reload.eject", BRIDGE_I32, &g_eject_on, 1, "1 = B ejects a magazine gun's magazine (DRK-025); 0 = B is the game's reload again");
  bridge_var("reload.ejects", BRIDGE_U32, &g_ejects, 0, "magazines ejected with B");
  bridge_var("reload.caught", BRIDGE_U32, &g_caught, 0, "of them, caught in the left palm");
  bridge_var("reload.eject_dist", BRIDGE_F32, &g_eject_well_dist, 0, "the left controller's distance from the well at the last B (world units)");
  bridge_var("reload.own", BRIDGE_I32, &g_own_shown, 0, "1 while the left hand holds the gun's own magazine (put back, it keeps its rounds)");
  bridge_var("reload.chamber", BRIDGE_I32, &g_chamber_shown, 0, "with the magazine out: 1 = a round still in the chamber");
  bridge_var("reload.kind", BRIDGE_I32, &g_kind_shown, 0, "the held gun's reserve: 0 none (not ours), 1 other guns of its kind, 2 spare magazines in the gun item");
  bridge_var("reload.load", BRIDGE_I32, &g_load_shown, 0, "how the held gun loads by hand: 0 not ours, 1 a magazine (B ejects), 2 loose ammunition at the loading zone");
  bridge_var("reload.covered", BRIDGE_I32, &g_covered_shown, 0, "1 while the hand reload covers the gun in the right hand");
  bridge_var("reload.rounds", BRIDGE_I32, &g_rounds_shown, 0, "rounds in the held gun as the game counts them");
  bridge_var("reload.size", BRIDGE_I32, &g_size_shown, 0, "its magazine size");
  bridge_var("reload.game_mags", BRIDGE_I32, &g_mags_shown, 0, "its spare magazines (item + 872)");
  bridge_var("reload.bank", BRIDGE_I32, &g_bank_shown, 0, "loose rounds of its number from magazines taken out early (ours)");
  bridge_var("reload.hip", BRIDGE_I32, &g_hip_shown, 0, "1 while the left hip has something for the held gun");
  bridge_var("reload.goes_in", BRIDGE_I32, &g_goes_in_shown, 0, "rounds the ammunition from the hip would put into the gun now");
  bridge_var("reload.resyncs", BRIDGE_U32, &g_resyncs, 0, "times the game changed the count behind us and the state was started clean");
  bridge_var("reload.set_mags", BRIDGE_I32, &g_set_mags, 1, "test: write this many spare magazines to the held gun (item + 872); -1 = nothing to write");
  bridge_var_str("reload.text", g_text, sizeof(g_text), 0, "the hand reload's last event");
}

void NoteHeld(uint32_t item, uint32_t number, int spares, uint32_t spare_item, int spare_keeps) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  g_item = number != 0u ? item : 0u;
  g_spare_item = spare_item;
  g_spare_keeps = spare_keeps;
  g_number = number;
  g_spares = spares;
}

namespace {

// The eject, on the game thread (it reads the gun's count).
void EjectNow(uint8_t* base) {   // with g_mu held
  int what = g_eject_do.exchange(0);
  if (what == 0 && g_eject_ask.load() == 1 && NowMsR() - g_eject_ask_ms.load() > kEjectDecideMs &&
      g_eject_ask.exchange(0) == 1)
    what = 1;                      // nobody decided (no hand feed): it falls
  if (what == 0) return;
  if (g_item == 0u || !Covered(g_number) || LoadNow() != dkgt::kLoadMagazine) { Say("B: no magazine gun in the right hand, nothing ejected"); return; }
  const int counted = static_cast<int16_t>(REX_LOAD_U16(g_item + kItemRounds));
  const dkrl::Reload::EjectResult r = R().Eject(counted, what == 2);
  if (r == dkrl::Reload::kNoMagazine) { Say("B: no magazine in the gun to eject"); return; }
  ++g_ejects;
  dksound::Want(dksound::kOut);
  if (r == dkrl::Reload::kToHand) ++g_caught;
  Show();
  char what_text[120];
  if (r == dkrl::Reload::kToHand)
    std::snprintf(what_text, sizeof(what_text), "B: the %s into the left palm (%d rounds in it, %s)", Ammo(), R().OwnRounds(),
                  R().Chambered() ? "one in the chamber" : "the chamber empty");
  else
    std::snprintf(what_text, sizeof(what_text), "B: the %s falls to the floor (%s)", Ammo(),
                  R().Chambered() ? "one in the chamber" : "the chamber empty");
  Say(what_text);
}

// A fresh magazine (shells, a clip) went home: the rounds, on the game thread. With g_mu held.
void FillNow(uint8_t* base) {
  const uint32_t item = g_item;
  if (item == 0u) { Say("pushed home, but no gun in the right hand"); return; }
  const int size = static_cast<int16_t>(REX_LOAD_U16(item + kItemSize));
  const int counted = static_cast<int16_t>(REX_LOAD_U16(item + kItemRounds));
  const int have = R().HeldRoundAtSeat() ? 0 : (counted > 0 ? counted : 0);
  const dkres::Kind kind = dkres::KindOf(REX_LOAD_U32(item + kItemFlags2), size);
  char what[160];
  if (kind == dkres::kNone) { Say("pushed home: this gun has no magazine of its own to fill"); return; }
  if (kind == dkres::kSwap) {
    const uint32_t spare = g_spare_item;
    if (spare == 0u || spare == item) {
      // nothing carried to fill it from: the rounds the count still holds are the gun's again (a dropped magazine's)
      if (have <= 0) R().ShotWouldEmpty();
      Show();
      Say(have > 0 ? "pushed home: no spare gun, the rounds it still had are back in it" : "pushed home, but nothing to fill it from: still empty");
      return;
    }
    const int in_all = static_cast<int16_t>(REX_LOAD_U16(spare + kItemRounds));
    const int in_spare = in_all > g_spare_keeps ? in_all - g_spare_keeps : 0;   // DRK-066: the hidden left gun keeps a round
    const int room = size - have;
    const int take = room < in_spare ? room : in_spare;
    if (take <= 0) {
      if (have <= 0) R().ShotWouldEmpty();
      Show();
      Say("pushed home: nothing to move (full, or an empty spare)");
      return;
    }
    REX_STORE_U16(item + kItemRounds, static_cast<uint16_t>(have + take));
    if (g_endless != 1) REX_STORE_U16(spare + kItemRounds, static_cast<uint16_t>(in_all - take));
    g_seen_rounds = have + take;
    ++g_swaps;
    g_moved += static_cast<uint32_t>(take);
    std::snprintf(what, sizeof(what), "pushed home: %d rounds from the spare gun, the gun now %d of %d", take, have + take, size);
    Say(what);
    return;
  }
  const uint32_t n = REX_LOAD_U32(item + kItemNumber);
  int* bank = n < static_cast<uint32_t>(kNumbers) ? &g_bank[n] : nullptr;
  const int mags = static_cast<int32_t>(REX_LOAD_U32(item + kItemMags));
  const dkres::Fill f = dkres::PushHome(have, size, mags, bank != nullptr ? *bank : 0);
  if (f.rounds <= 0) {             // never a count of 0
    R().ShotWouldEmpty();
    Show();
    Say("pushed home, but there was nothing to fill it with: still empty");
    return;
  }
  REX_STORE_U16(item + kItemRounds, static_cast<uint16_t>(f.rounds));
  if (g_endless != 1) {
    REX_STORE_U32(item + kItemMags, static_cast<uint32_t>(f.mags));
    if (bank != nullptr) *bank = f.bank;
  }
  g_seen_rounds = f.rounds;
  ++g_swaps;
  g_moved += static_cast<uint32_t>(f.rounds - have > 0 ? f.rounds - have : 0);
  std::snprintf(what, sizeof(what), "pushed home: the gun now %d of %d, spare magazines %d -> %d, loose rounds %d%s", f.rounds, size,
                mags, g_endless == 1 ? mags : f.mags, g_endless == 1 ? (bank ? *bank : 0) : f.bank, f.used ? "" : " (no spare used)");
  Say(what);
}

}  // namespace

void GameTick(uint8_t* base) {
  if (g_on != 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  Sync(base);
  const uint32_t item = g_item;
  if (item != 0u) {
    if (g_set_mags >= 0) {         // the test value
      REX_STORE_U32(item + kItemMags, static_cast<uint32_t>(g_set_mags));
      g_set_mags = -1;
    }
    const int size = static_cast<int16_t>(REX_LOAD_U16(item + kItemSize));
    const int rounds = static_cast<int16_t>(REX_LOAD_U16(item + kItemRounds));
    const int mags = static_cast<int32_t>(REX_LOAD_U32(item + kItemMags));
    const uint32_t n = REX_LOAD_U32(item + kItemNumber);
    const dkres::Kind kind = dkres::KindOf(REX_LOAD_U32(item + kItemFlags2), size);
    const int bank = n < static_cast<uint32_t>(kNumbers) ? g_bank[n] : 0;
    const bool covered = Covered(g_number);
    const bool out = !R().MagazineInGun() && !R().MagazineInHand();
    const int beyond = R().HeldRound() ? 0 : rounds - (R().Chambered() ? 1 : 0);
    g_kind_shown = kind;
    g_rounds_shown = rounds;
    g_size_shown = size;
    g_mags_shown = mags;
    g_bank_shown = bank;
    g_covered_shown = covered ? 1 : 0;
    g_load_shown = covered ? static_cast<int32_t>(LoadNow()) : 0;
    {   // what is missing (the round held back counts as none), or what the spare gun can give when that is less
      int missing = size - (R().HeldRound() ? 0 : rounds);
      if (kind == dkres::kSwap && g_spare_item != 0u) {
        const int spare = static_cast<int16_t>(REX_LOAD_U16(g_spare_item + kItemRounds)) - g_spare_keeps;
        if (spare < missing) missing = spare;
      }
      g_goes_in_shown = missing > 0 ? missing : 0;
      g_goes_in.store(g_goes_in_shown, std::memory_order_relaxed);
    }
    const bool hip = covered && dkres::HipHasOne(kind, g_spares, mags, bank, out, beyond);
    g_hip_has.store(hip, std::memory_order_relaxed);
    g_hip_shown = hip ? 1 : 0;
  } else {
    g_hip_has.store(false, std::memory_order_relaxed);
    g_hip_shown = g_covered_shown = g_load_shown = 0;
  }
  EjectNow(base);
  if (R().TakeSwapRequest()) FillNow(base);
}

void LeftGripAtHip() {
  RegisterVars();
  if (g_on != 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_number == 0u || R().MagazineInHand() || !Covered(g_number)) return;
  // a rounds gun keeps what is in it while more is fetched; a magazine gun's old magazine drops out
  const bool drops_old = LoadNow() == dkgt::kLoadMagazine;
  const bool was_in = R().MagazineInGun();
  char what[120];
  if (R().TakeMagazine(g_hip_has.load(std::memory_order_relaxed), drops_old)) {
    ++g_mags;
    if (drops_old && was_in) dksound::Want(dksound::kOut);
    Show();
    std::snprintf(what, sizeof(what), "the left grip at the left hip: %s in the left hand", Ammo());
    Say(what);
  } else {
    ++g_refused;
    std::snprintf(what, sizeof(what), "the left grip at the left hip: nothing in reserve, no %s", Ammo());
    Say(what);
  }
}

void LeftGripReleased() {
  std::lock_guard<std::mutex> lock(g_mu);
  if (!R().MagazineInHand()) return;
  R().DropMagazine();
  Show();
  Say("the left grip let go: what the left hand held is dropped");
}

void Seated() {
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_on != 1) return;
  const bool own = R().OwnMagazineInHand();
  if (R().Seat(RackNow())) {
    dksound::Want(dksound::kIn);
    Show();
    Say(own ? "the gun's own magazine pushed back in: its rounds kept, no fill from the reserve" : "pushed home");
  }
}

void Racked() {
  std::lock_guard<std::mutex> lock(g_mu);
  const bool was = R().RackDue();
  R().Rack();
  Show();
  if (was) Say("racked: the gun fires again");
}

bool MagazineInHand() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_on == 1 && R().MagazineInHand();
}

int GoesIn() { return g_goes_in.load(std::memory_order_relaxed); }

bool LooseAmmoInHand() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_on == 1 && R().MagazineInHand() && LoadNow() == dkgt::kLoadRounds;
}

bool HoldFire() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_on == 1 && Covered(g_number) && R().HoldFire();
}

bool SlideLocked() { return HoldFire(); }

bool EjectOwnsB() {
  return g_on == 1 && g_eject_on == 1 && Covered(g_number) && LoadNow() == dkgt::kLoadMagazine;
}

void NoteB(bool down) {
  const bool was = g_b_was.exchange(down);
  if (!down || was || !EjectOwnsB()) return;
  g_eject_ask_ms.store(NowMsR());
  g_eject_ask.store(1);
}

bool TakeEjectAsk() { return g_eject_ask.exchange(0) == 1; }

void EjectDecided(bool catch_it, float well_dist) {
  g_eject_well_dist = well_dist;
  g_eject_do.store(catch_it ? 2 : 1);
}

void Look(bool* magazine_in_gun, unsigned* drops, bool* magazine_in_hand) {
  std::lock_guard<std::mutex> lock(g_mu);
  *magazine_in_gun = g_on != 1 || R().MagazineInGun();
  *drops = R().Drops();
  *magazine_in_hand = g_on == 1 && R().MagazineInHand();
}

}  // namespace dkreload

// sub_82325CA8(r3 = the item, r4 = rounds the shot uses, r7 = the owner's object number, r8 = play the fire animation).
DECLARE_REX_FUNC(sub_82325CA8);

REX_HOOK_RAW(sub_82325CA8) {
  const uint32_t item = ctx.r3.u32;
  const bool real_shot = static_cast<int32_t>(ctx.r4.u32) > 0 && ctx.r8.u32 != 0u && item != 0u && item == g_item;
  bool hold = false;
  if (g_on == 1 && item != 0u) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (item == g_item) {
      Sync(base);
      const int16_t rounds = static_cast<int16_t>(REX_LOAD_U16(item + kItemRounds));
      const uint16_t size = REX_LOAD_U16(item + kItemSize);
      const int32_t used = static_cast<int32_t>(ctx.r4.u32);
      const bool last = size != kNoLimit && rounds > 0 && used > 0 && rounds - used <= 0;
      if (last && !Covered(g_number)) {
        ++g_not_ours;
        Say("the last round fired: this gun's reload is the game's own");
      } else if (last) {
        hold = true;
        ++g_held_back;
        R().ShotWouldEmpty();
        Show();
        Say("the last round held back: the gun is empty, the trigger held");
      } else if (used > 0 && size != kNoLimit && Covered(g_number)) {   // a counted shot (DRK-025: the chamber)
        const bool was = R().Chambered() && !R().MagazineInGun();
        R().Shot();
        if (was) { Show(); Say("the chamber round fired with the magazine out: the slide locks back"); }
      }
    }
  }
  if (hold) ctx.r4.u64 = 0;
  __imp__sub_82325CA8(ctx, base);
  if (real_shot) dkrate::AfterShot(base, item);   // 2026-12-28 (DRK-081)
}
