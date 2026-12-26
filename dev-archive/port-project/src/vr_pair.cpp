// The Darkness VR: the hidden left partner is a gun of the right gun's own kind (2026-12-26, DRK-066, port b102).
//
// Found on port b101's run: with the .50 in the right hand the SO2 was gone from the wheel. The game had taken it into
// inventory 2 as the left gun ("#513 [12/12]"), which gun.one hides [measured 2026-12-26, n=1]. The game's pairing,
// sub_8232D4E0(r3 = &right item + 896 (the remembered left uid), r4 = owner number, r5 = the RPG object, r7 = the right
// item) [inferred-static 2026-12-26, the reader's note engine-research 2026-12-26]:
//   2. a remembered uid (not -1) is looked up and taken, whatever kind it is;
//   3. else the first other item of the same NUMBER (sub_8232A2A8, + 320);
//   4. else a copy of the right gun.
// Ours runs in front of it, for the PLAYER's pistols and SMG while gun.one is on and inventory 2 is empty (other
// characters pair their guns through the same routine [measured 2026-12-26: calls with an SMG of uid 1]; theirs stay the game's): a spare of the
// same kind is named as the remembered uid (step 2 takes it); with none, the remembered uid is cleared and the other
// kinds of that number are out of sight for the length of the call (their + 320 changed and put back), so step 4
// copies the right gun, as the game always did for a lone pistol. The left record stays what the port needs it for:
// the magazine drawn in the left hand (vr_one_gun.cpp).
// pair.kind 0 = the game's own pairing again.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <cstdint>
#include <cstdlib>

#include "vr_holsters.h"
#include "vr_one_gun.h"
#include "vr_pair.h"
#include "vr_pair_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kLeftUidFromItem = 896u;       // right item + this: the remembered left uid (r3 points here)
constexpr uint32_t kRpgInvList = 24u;             // as vr_holsters.cpp
constexpr uint32_t kInvItems = 24u;
constexpr uint32_t kItemNumber = 320u, kItemRounds = 396u, kItemMag = 398u, kItemUid = 628u;
constexpr uint32_t kMaxItems = 48u, kMaxInvs = 8u;
constexpr uint32_t kOutOfSight = 0x4000u;         // or-ed into + 320 for the length of the call: no item number is that high
constexpr uint32_t kNoUid = 0xFFFFFFFFu;
constexpr int kLogMax = 40;

int32_t g_kind = [] { const char* e = std::getenv("DK_VR_PAIR_KIND"); return e ? std::atoi(e) : 1; }();
uint32_t g_same = 0, g_copy = 0, g_left = 0, g_odd = 0;
int32_t g_last_uid = -1;
int g_log = 0;
bool g_vars = false;

uint32_t ListAt(uint8_t* base, uint32_t list, uint32_t i, uint32_t limit) {
  if (list == 0u) return 0u;
  const uint32_t n = REX_LOAD_U32(list + 4u);
  if (n > limit || i >= n) return 0u;
  const uint32_t arr = REX_LOAD_U32(list + 24u);
  return arr == 0u ? 0u : REX_LOAD_U32(arr + 4u * i);
}

uint32_t Count(uint8_t* base, uint32_t inv) {
  const uint32_t list = inv ? REX_LOAD_U32(inv + kInvItems) : 0u;
  return list ? REX_LOAD_U32(list + 4u) : 0u;
}

}  // namespace

namespace dkpairhook {

void RegisterVars() {
  if (g_vars) return;
  g_vars = true;
  bridge_var("pair.kind", BRIDGE_I32, &g_kind, 1, "1 = the hidden left partner is a gun of the right gun's own kind, or the game's copy (0 = the game's own pairing)");
  bridge_var("pair.same", BRIDGE_U32, &g_same, 0, "pairings that took a carried gun of the same kind");
  bridge_var("pair.copy", BRIDGE_U32, &g_copy, 0, "pairings left to the game's copy of the right gun (no gun of its kind to spare)");
  bridge_var("pair.left", BRIDGE_U32, &g_left, 0, "pairings left to the game untouched (a partner already there, another number, gun.one off)");
  bridge_var("pair.odd", BRIDGE_U32, &g_odd, 0, "calls whose arguments were not as read from the code: left to the game");
  bridge_var("pair.uid", BRIDGE_I32, &g_last_uid, 0, "the uid named as partner at the last pairing (-1 = the copy)");
}

}  // namespace dkpairhook

DECLARE_REX_FUNC(sub_8232D4E0);

REX_HOOK_RAW(sub_8232D4E0) {
  dkpairhook::RegisterVars();
  const uint32_t at = ctx.r3.u32, rpg = ctx.r5.u32, right = ctx.r7.u32;
  if (g_kind != 1 || !dkgun::OneGunOn()) { __imp__sub_8232D4E0(ctx, base); return; }
  if (at == 0u || rpg == 0u || right == 0u || at != right + kLeftUidFromItem) {
    ++g_odd;
    __imp__sub_8232D4E0(ctx, base);
    return;
  }
  dkpair::Item r;
  r.number = static_cast<int32_t>(REX_LOAD_U32(right + kItemNumber));
  r.mag = static_cast<int16_t>(REX_LOAD_U16(right + kItemMag));
  r.uid = static_cast<int32_t>(REX_LOAD_U32(right + kItemUid));
  const uint32_t invs = REX_LOAD_U32(rpg + kRpgInvList);
  const uint32_t inv0 = ListAt(base, invs, 0u, kMaxInvs), inv2 = ListAt(base, invs, 2u, kMaxInvs);
  if (!dkhol::PlayerRpg(rpg) || !dkpair::Ours(r.number) || inv0 == 0u || Count(base, inv2) != 0u) {   // another character, another number,   // a partner already there: the game's own road
    ++g_left;
    __imp__sub_8232D4E0(ctx, base);
    return;
  }
  const uint32_t list = REX_LOAD_U32(inv0 + kInvItems);
  const uint32_t n = list ? REX_LOAD_U32(list + 4u) : 0u;
  dkpair::Item items[kMaxItems];
  uint32_t addr[kMaxItems] = {};
  int count = 0, right_i = -1;
  for (uint32_t i = 0; i < n && i < kMaxItems; ++i) {
    const uint32_t it = ListAt(base, list, i, kMaxItems);
    if (it == 0u) continue;
    if (it == right) right_i = count;
    items[count].number = static_cast<int32_t>(REX_LOAD_U32(it + kItemNumber));
    items[count].mag = static_cast<int16_t>(REX_LOAD_U16(it + kItemMag));
    items[count].rounds = static_cast<int16_t>(REX_LOAD_U16(it + kItemRounds));
    items[count].uid = static_cast<int32_t>(REX_LOAD_U32(it + kItemUid));
    addr[count++] = it;
  }
  if (right_i < 0) {            // the right gun is not in inventory 0: not the case this was read for
    ++g_odd;
    __imp__sub_8232D4E0(ctx, base);
    return;
  }
  const int32_t partner = dkpair::Partner(items, count, right_i);
  g_last_uid = partner;
  if (partner != dkpair::kNone) {
    REX_STORE_U32(at, static_cast<uint32_t>(partner));
    ++g_same;
    __imp__sub_8232D4E0(ctx, base);
  } else {
    REX_STORE_U32(at, kNoUid);
    for (int i = 0; i < count; ++i)
      if (i != right_i && dkpair::Hide(items[i], r)) REX_STORE_U32(addr[i] + kItemNumber, static_cast<uint32_t>(items[i].number) | kOutOfSight);
    ++g_copy;
    __imp__sub_8232D4E0(ctx, base);
    for (int i = 0; i < count; ++i)
      if (i != right_i && dkpair::Hide(items[i], r)) REX_STORE_U32(addr[i] + kItemNumber, static_cast<uint32_t>(items[i].number));
  }
  if (g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[PAIR] the left partner of #{} magazine {} (uid {}): {}", r.number, r.mag, r.uid,
                partner != dkpair::kNone ? "a carried gun of its kind" : "none of its kind to spare, the game's copy");
  }
}
