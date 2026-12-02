// vr_hand_reload.cpp -- the hand reload of the one gun in the right hand (2026-11-30, DRK-015; Tefa 2026-11-07: "manual
// reloading if possible, but simplified"; 2026-11-30: the magazine from the LEFT HIP with the left grip, an empty
// closed hand until there is a model). The rules: vr_reload_logic.h. Not run yet.
//
// 1. THE LAST ROUND IS HELD BACK: the shot's count `sub_82325CA8(r3 = item, r4 = rounds used, ...)` (dossier 6o, the
//    reader's plan of 2026-11-29). For the item in the right hand, when the shot would leave 0 rounds, the original
//    runs with r4 = 0 (the shot itself, its animation and its counter still happen) and the gun is "empty" (ours): the
//    game never sees 0, so neither its automatic reload nor its automatic swap starts.
// 2. THE TRIGGER IS HELD BACK while empty or while a rack is due (vr_bridge.cpp: the right trigger is not handed on).
// 3. A MAGAZINE: the left grip squeezed at the left hip (vr_holsters.cpp has the spot) gives one, while a spare pistol
//    is carried (inventory 0 holds another of the held number). With it, only the magazine well catches the hand.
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
#include <cstdio>
#include <cstdlib>
#include <mutex>

#include "vr_hand_reload.h"
#include "vr_reload_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kItemRounds = 396u;        // s16: rounds in the item (dossier 6o)
constexpr uint32_t kItemSize = 398u;          // s16: magazine size; 0xFFFF = never drawn from
constexpr uint16_t kNoLimit = 0xFFFFu;
constexpr int kLogMax = 200;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_HAND_RELOAD"); return e ? std::atoi(e) : 1; }();
// 2026-12-01 (Tefa: "can you load me into the level with more ammo?"): the spare pistol is never emptied by a hand
// reload, so the left hip always has a magazine while a spare is carried. Testing only (DK_VR_ENDLESS_AMMO=1).
int32_t g_endless = [] { const char* e = std::getenv("DK_VR_ENDLESS_AMMO"); return e ? std::atoi(e) : 0; }();
std::mutex g_mu;
dkrl::Reload g_r;
uint32_t g_item = 0, g_number = 0, g_last_number = 0, g_spare_item = 0;
int32_t g_spares = 0;
int32_t g_empty_shown = 0, g_rack_shown = 0, g_mag_shown = 0;
uint32_t g_held_back = 0, g_swaps = 0, g_mags = 0, g_refused = 0, g_moved = 0;
char g_text[160] = "not started";
int g_log = 0;

void Show() {   // with g_mu held
  g_empty_shown = g_r.Empty() ? 1 : 0;
  g_rack_shown = g_r.RackDue() ? 1 : 0;
  g_mag_shown = g_r.MagazineInHand() ? 1 : 0;
}

void Say(const char* what) {   // with g_mu held
  std::snprintf(g_text, sizeof(g_text), "%s (empty %d, rack due %d, magazine in hand %d, spares %d)", what,
                g_r.Empty() ? 1 : 0, g_r.RackDue() ? 1 : 0, g_r.MagazineInHand() ? 1 : 0, g_spares);
  if (g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[RELOAD] {}", g_text);
  }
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
  bridge_var("reload.held_back", BRIDGE_U32, &g_held_back, 0, "shots whose last round was held back");
  bridge_var("reload.mags", BRIDGE_U32, &g_mags, 0, "magazines taken from the left hip");
  bridge_var("reload.refused", BRIDGE_U32, &g_refused, 0, "left grips at the hip that gave no magazine (no spare carried)");
  bridge_var("reload.swaps", BRIDGE_U32, &g_swaps, 0, "magazines pushed home and filled from a spare");
  bridge_var("reload.endless", BRIDGE_I32, &g_endless, 1, "test: 1 = a hand reload never empties the spare (DK_VR_ENDLESS_AMMO)");
  bridge_var("reload.moved", BRIDGE_U32, &g_moved, 0, "rounds moved from spares into the held gun, all told");
  bridge_var_str("reload.text", g_text, sizeof(g_text), 0, "the hand reload's last event");
}

void NoteHeld(uint32_t item, uint32_t number, int spares, uint32_t spare_item) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  g_item = number != 0u ? item : 0u;
  g_spare_item = spare_item;
  g_number = number;
  g_spares = spares;
  if (number != 0u && g_last_number != 0u && number != g_last_number) {
    g_r.WeaponChanged();
    Show();
    Say("another weapon in the right hand: its reload state starts clean");
  }
  if (number != 0u) g_last_number = number;
}

void GameTick(uint8_t* base) {
  if (g_on != 1) return;
  std::lock_guard<std::mutex> lock(g_mu);
  if (!g_r.TakeSwapRequest()) return;
  const uint32_t item = g_item, spare = g_spare_item;
  if (item == 0u || spare == 0u || spare == item) { Say("a magazine pushed home but no spare to fill it from"); return; }
  const int16_t size = static_cast<int16_t>(REX_LOAD_U16(item + kItemSize));
  const int16_t have = g_r.WasEmptyAtSeat() ? 0 : static_cast<int16_t>(REX_LOAD_U16(item + kItemRounds));
  const int16_t in_spare = static_cast<int16_t>(REX_LOAD_U16(spare + kItemRounds));
  const int16_t room = static_cast<int16_t>(size - (have > 0 ? have : 0));
  const int16_t take = room < in_spare ? room : in_spare;
  if (size <= 0 || take <= 0) { Say("a magazine pushed home: nothing to move (full, or an empty spare)"); return; }
  REX_STORE_U16(item + kItemRounds, static_cast<uint16_t>(have + take));
  if (g_endless != 1) REX_STORE_U16(spare + kItemRounds, static_cast<uint16_t>(in_spare - take));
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
  if (g_r.Seat()) {
    Show();
    Say("a magazine pushed home");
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
  return g_on == 1 && g_number != 0u && g_r.HoldFire();
}

bool SlideLocked() { return HoldFire(); }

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
      if (size != kNoLimit && rounds > 0 && used > 0 && rounds - used <= 0) {
        hold = true;
        ++g_held_back;
        g_r.ShotWouldEmpty();
        Show();
        Say("the last round held back: the gun is empty, the trigger held");
      }
    }
  }
  if (hold) ctx.r4.u64 = 0;
  __imp__sub_82325CA8(ctx, base);
}
