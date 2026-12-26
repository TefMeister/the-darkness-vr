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
#include "vr_reload_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kItemRounds = 396u;        // s16: rounds in the item (dossier 6o)
constexpr uint32_t kItemSize = 398u;          // s16: magazine size; 0xFFFF = never drawn from
constexpr uint16_t kNoLimit = 0xFFFFu;
constexpr int kLogMax = 200;
constexpr uint32_t kPistolNumber = 1u;        // the pistols' item number (+ 320) [measured 2026-11-30, holster readout]
constexpr int64_t kEjectDecideMs = 300;       // an eject the hand thread has not decided by then falls (no hand feed)

int32_t g_on = [] { const char* e = std::getenv("DK_VR_HAND_RELOAD"); return e ? std::atoi(e) : 1; }();
// 2026-12-01 (Tefa: "can you load me into the level with more ammo?"): the spare pistol is never emptied by a hand
// reload, so the left hip always has a magazine while a spare is carried. Testing only (DK_VR_ENDLESS_AMMO=1).
int32_t g_endless = [] { const char* e = std::getenv("DK_VR_ENDLESS_AMMO"); return e ? std::atoi(e) : 0; }();
// 2026-12-03 (DRK-025): B ejects the pistol's magazine (DK_VR_EJECT=0 gives B back to the game's own reload).
int32_t g_eject_on = [] { const char* e = std::getenv("DK_VR_EJECT"); return e ? std::atoi(e) : 1; }();
std::atomic<bool> g_b_was{false};
std::atomic<int> g_eject_ask{0};              // 1 = B pressed, waiting for the hand thread's decision
std::atomic<int> g_eject_do{0};               // 1 = falls, 2 = into the hand: waiting for the game thread
std::atomic<int64_t> g_eject_ask_ms{0};
uint32_t g_ejects = 0, g_caught = 0;
float g_eject_well_dist = -1.0f;
std::mutex g_mu;
dkrl::Reload g_r;
uint32_t g_item = 0, g_number = 0, g_last_number = 0, g_last_item = 0, g_spare_item = 0;
int g_spare_keeps = 0;   // rounds the spare never gives away: 1 for the hidden left gun (DRK-066)
int32_t g_spares = 0;
int32_t g_empty_shown = 0, g_rack_shown = 0, g_mag_shown = 0, g_own_shown = 0, g_chamber_shown = 1;
uint32_t g_held_back = 0, g_swaps = 0, g_mags = 0, g_refused = 0, g_moved = 0;
char g_text[160] = "not started";
int g_log = 0;

// Is the gun in the right hand one this reload covers? By its item number (the pistols' class) and by its drawn model
// (vr_gun_table.h, HandLoaded). A pistol-class gun not seen drawn in the last half second counts as covered, as before.
uint32_t g_not_ours = 0;
bool Covered(uint32_t number) {
  if (number != kPistolNumber) return false;
  const int gun = dkgunmodel::HeldGun(nullptr);
  return gun < 0 || dkgt::HandLoaded(gun);
}

void Show() {   // with g_mu held
  g_empty_shown = g_r.Empty() ? 1 : 0;
  g_rack_shown = g_r.RackDue() ? 1 : 0;
  g_mag_shown = g_r.MagazineInHand() ? 1 : 0;
  g_own_shown = g_r.OwnMagazineInHand() ? 1 : 0;
  g_chamber_shown = g_r.Chambered() ? 1 : 0;
}

void Say(const char* what) {   // with g_mu held
  std::snprintf(g_text, sizeof(g_text), "%s (empty %d, rack due %d, magazine in hand %d, spares %d)", what,
                g_r.Empty() ? 1 : 0, g_r.RackDue() ? 1 : 0, g_r.MagazineInHand() ? 1 : 0, g_spares);
  if (g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[RELOAD] {}", g_text);
  }
}

int64_t NowMsR() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

namespace dkreload {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("reload.on", BRIDGE_I32, &g_on, 1, "1 = the hand reload: the last round held back, a magazine from the left hip, pushed home in the well");
  bridge_var("reload.empty", BRIDGE_I32, &g_empty_shown, 0, "1 while the gun's last round is held back (the trigger held)");
  bridge_var("reload.rack_due", BRIDGE_I32, &g_rack_shown, 0, "1 while a rack is due after an empty reload (the trigger held)");
  bridge_var("reload.mag", BRIDGE_I32, &g_mag_shown, 0, "1 while a magazine is in the left hand");
  bridge_var("reload.spares", BRIDGE_I32, &g_spares, 0, "spare guns of the held kind carried (the game's reserve)");
  bridge_var("reload.item", BRIDGE_U32, &g_item, 0, "the item in the right hand (guest address)");
  bridge_var("reload.not_ours", BRIDGE_U32, &g_not_ours, 0, "last rounds left to the game: guns the hand reload does not cover");
  bridge_var("reload.held_back", BRIDGE_U32, &g_held_back, 0, "shots whose last round was held back");
  bridge_var("reload.mags", BRIDGE_U32, &g_mags, 0, "magazines taken from the left hip");
  bridge_var("reload.refused", BRIDGE_U32, &g_refused, 0, "left grips at the hip that gave no magazine (no spare carried)");
  bridge_var("reload.swaps", BRIDGE_U32, &g_swaps, 0, "magazines pushed home and filled from a spare");
  bridge_var("reload.endless", BRIDGE_I32, &g_endless, 1, "test: 1 = a hand reload never empties the spare (DK_VR_ENDLESS_AMMO)");
  bridge_var("reload.moved", BRIDGE_U32, &g_moved, 0, "rounds moved from spares into the held gun, all told");
  bridge_var("reload.eject", BRIDGE_I32, &g_eject_on, 1, "1 = B ejects the pistol's magazine (DRK-025); 0 = B is the game's reload again");
  bridge_var("reload.ejects", BRIDGE_U32, &g_ejects, 0, "magazines ejected with B");
  bridge_var("reload.caught", BRIDGE_U32, &g_caught, 0, "of them, caught in the left palm");
  bridge_var("reload.eject_dist", BRIDGE_F32, &g_eject_well_dist, 0, "the left controller's distance from the well at the last B (world units)");
  bridge_var("reload.own", BRIDGE_I32, &g_own_shown, 0, "1 while the left hand holds the gun's own magazine (put back, it keeps its rounds)");
  bridge_var("reload.chamber", BRIDGE_I32, &g_chamber_shown, 0, "with the magazine out: 1 = a round still in the chamber");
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
  // 2026-12-23 (port b095): another ITEM, not only another number. The 1911, the .50 and the SO2 all carry number 1, so a
  // full .50 taken after an empty 1911 came up "empty" and dead [measured on the simulator, port b094, n=1].
  if (number != 0u && g_last_number != 0u && (number != g_last_number || item != g_last_item)) {
    g_r.WeaponChanged();
    Show();
    Say("another weapon in the right hand: its reload state starts clean");
  }
  if (number != 0u) { g_last_number = number; g_last_item = item; }
}

// The eject, on the game thread (it reads the gun's count).
void EjectNow(uint8_t* base) {   // with g_mu held
  int what = g_eject_do.exchange(0);
  if (what == 0 && g_eject_ask.load() == 1 && NowMsR() - g_eject_ask_ms.load() > kEjectDecideMs &&
      g_eject_ask.exchange(0) == 1)
    what = 1;                      // nobody decided (no hand feed): it falls
  if (what == 0) return;
  if (g_item == 0u || !Covered(g_number)) { Say("B: no pistol in the right hand, nothing ejected"); return; }
  const int counted = static_cast<int16_t>(REX_LOAD_U16(g_item + kItemRounds));
  const dkrl::Reload::EjectResult r = g_r.Eject(counted, what == 2);
  if (r == dkrl::Reload::kNoMagazine) { Say("B: no magazine in the gun to eject"); return; }
  ++g_ejects;
  if (r == dkrl::Reload::kToHand) ++g_caught;
  Show();
  char what_text[120];
  if (r == dkrl::Reload::kToHand)
    std::snprintf(what_text, sizeof(what_text), "B: the magazine into the left palm (%d rounds in it, %s)", g_r.OwnRounds(),
                  g_r.Chambered() ? "one in the chamber" : "the chamber empty");
  else
    std::snprintf(what_text, sizeof(what_text), "B: the magazine falls to the floor (%s)",
                  g_r.Chambered() ? "one in the chamber" : "the chamber empty");
  Say(what_text);
}

void GameTick(uint8_t* base) {
  if (g_on != 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  EjectNow(base);
  if (!g_r.TakeSwapRequest()) return;
  const uint32_t item = g_item, spare = g_spare_item;
  if (item == 0u || spare == 0u || spare == item) { Say("a magazine pushed home but no spare to fill it from"); return; }
  const int16_t size = static_cast<int16_t>(REX_LOAD_U16(item + kItemSize));
  const int16_t have = g_r.HeldRoundAtSeat() ? 0 : static_cast<int16_t>(REX_LOAD_U16(item + kItemRounds));
  const int16_t in_all = static_cast<int16_t>(REX_LOAD_U16(spare + kItemRounds));
  const int16_t in_spare = static_cast<int16_t>(in_all > g_spare_keeps ? in_all - g_spare_keeps : 0);   // DRK-066: the hidden left gun keeps a round
  const int16_t room = static_cast<int16_t>(size - (have > 0 ? have : 0));
  const int16_t take = room < in_spare ? room : in_spare;
  if (size <= 0 || take <= 0) { Say("a magazine pushed home: nothing to move (full, or an empty spare)"); return; }
  REX_STORE_U16(item + kItemRounds, static_cast<uint16_t>(have + take));
  if (g_endless != 1) REX_STORE_U16(spare + kItemRounds, static_cast<uint16_t>(in_all - take));
  ++g_swaps;
  g_moved += static_cast<uint32_t>(take);
  char what[120];
  std::snprintf(what, sizeof(what), "a magazine pushed home: %d rounds from the spare, the gun now %d of %d", take,
                have + take, size);
  Say(what);
}

void LeftGripAtHip() {
  RegisterVars();
  if (g_on != 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_number == 0u || g_r.MagazineInHand()) return;
  const int gun = dkgunmodel::HeldGun(nullptr);
  if (gun >= 0 && dkgt::At(gun).parts.magazine < 0) return;   // no magazine on this gun (b094): none from the hip
  if (g_r.TakeMagazine(g_spares > 0)) {
    ++g_mags;
    Show();
    Say("the left grip at the left hip: a magazine in the left hand");
  } else {
    ++g_refused;
    Say("the left grip at the left hip: no spare carried, no magazine");
  }
}

void LeftGripReleased() {
  std::lock_guard<std::mutex> lock(g_mu);
  if (!g_r.MagazineInHand()) return;
  g_r.DropMagazine();
  Show();
  Say("the left grip let go: the magazine dropped");
}

void Seated() {
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_on != 1) return;
  const bool own = g_r.OwnMagazineInHand();
  if (g_r.Seat()) {
    Show();
    Say(own ? "the gun's own magazine pushed back in: its rounds kept, no fill from a spare" : "a magazine pushed home");
  }
}

void Racked() {
  std::lock_guard<std::mutex> lock(g_mu);
  const bool was = g_r.RackDue();
  g_r.Rack();
  Show();
  if (was) Say("racked: the gun fires again");
}

bool MagazineInHand() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_on == 1 && g_r.MagazineInHand();
}

bool HoldFire() {
  std::lock_guard<std::mutex> lock(g_mu);
  return g_on == 1 && Covered(g_number) && g_r.HoldFire();
}

bool SlideLocked() { return HoldFire(); }

bool EjectOwnsB() {
  return g_on == 1 && g_eject_on == 1 && Covered(g_number);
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
  *magazine_in_gun = g_on != 1 || g_r.MagazineInGun();
  *drops = g_r.Drops();
  *magazine_in_hand = g_on == 1 && g_r.MagazineInHand();
}

}  // namespace dkreload

// sub_82325CA8(r3 = the item, r4 = rounds the shot uses, r7 = the owner's object number, r8 = play the fire animation).
DECLARE_REX_FUNC(sub_82325CA8);

REX_HOOK_RAW(sub_82325CA8) {
  const uint32_t item = ctx.r3.u32;
  bool hold = false;
  if (g_on == 1 && item != 0u) {
    std::lock_guard<std::mutex> lock(g_mu);
    if (item == g_item) {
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
        g_r.ShotWouldEmpty();
        Show();
        Say("the last round held back: the gun is empty, the trigger held");
      }
    }
  }
  if (hold) ctx.r4.u64 = 0;
  else if (g_on == 1 && item != 0u && static_cast<int32_t>(ctx.r4.u32) > 0) {   // a counted shot (DRK-025: the chamber)
    std::lock_guard<std::mutex> lock(g_mu);
    if (item == g_item && Covered(g_number) && REX_LOAD_U16(item + kItemSize) != kNoLimit) {
      const bool was = g_r.Chambered() && !g_r.MagazineInGun();
      g_r.Shot();
      if (was) { Show(); Say("the chamber round fired with the magazine out: the slide locks back"); }
    }
  }
  __imp__sub_82325CA8(ctx, base);
}
