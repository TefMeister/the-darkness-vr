// vr_give.cpp -- a test switch: items into Jackie's inventory by template name, through the game's own pickup
// (2026-12-03, `[ID DRK-024]`; run on the pretend headset 2026-12-03 as b073 / b075). Testing only: off unless DK_GIVE is set or give.* is written.
// This is also the game's "unlock everything" route (the standing rule).
//
// WHAT THE GAME HAS [inferred-static 2026-12-03, modding-notes/2026-12-03b-the-games-own-give-item.md]:
//   sub_8218B4C0(r3 character, r4 a, r5 b, r6 template name (char*), r7 sender's object number, r8 0, r9 0)
//     = the character's "pick up the item of this name". Its callers: the pickup object (sub_822BCD28, a = b = 1),
//     the character's message handler sub_8214D938 (two cases, the name from the message: the level scripts' way),
//     and the cheat `giveall` (control command 35 in sub_82126828 at 0x82127854: a = b = 0, sender = the character's
//     own number `(s16)[character + 368]`, for every name of the character's comma list at + 1432 and for
//     weapon_Ancient_1 / _2). It hands the name to the RPG character's pickup sub_82323198([character + 656], ..).
//   `giveall` gives nothing in the shipped game because every cheat first asks the character's table slot + 324,
//     which is sub_825B75B8 = "return 0" in every character class. We do not touch that check: we make giveall's
//     own call ourselves.
//   b != 0 also selects the picked-up item (the pickup object's way); a != 0 is the pickup's other flag (not read
//     further). give.select 0 = as giveall (0, 0), 1 = as a pickup (1, 1).
//
// The name is written on borrowed guest stack (as vr_devmenu_unlock.cpp does); giveall's own names are temporaries
// too, so the game does not keep the pointer [inferred-static].
//
// HOW TO USE: DK_GIVE=long (or all, numbers, names; vr_give_logic.h) gives that list once to each Jackie, a few
// seconds into a level. Live: give.item <n> gives the table's n-th name; give.set 1 = the five long guns, 2 = the
// whole table. Then holster.inv / the [HOLSTER] line name what Jackie carries, and the wheel offers it.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "vr_give.h"
#include "vr_give_logic.h"
#include "vr_wide_view.h"

DECLARE_REX_FUNC(sub_8218B4C0);  // the character's pick-up-by-name

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kCharObjectNumber = 368u;      // character + this: its object number (s16), giveall's "sender"
constexpr uint32_t kCharClientData = 396u;        // character + this: its ClientData (the game's own null check)
constexpr uint32_t kCharRpg = 656u;               // character + this: its RPG object (the inventories)
constexpr uint32_t kFrameBytes = 512u;            // guest stack borrowed for the name
constexpr uint32_t kNameOffset = 96u;             // above the PPC linkage area (retail uses + 80)
constexpr uint32_t kStackAlignMask = 0xFFFFFFF0u;
constexpr int64_t kGapMs = 250;                   // one item, then the game runs a while
constexpr int64_t kStartDelayMs = 4000;           // DK_GIVE: this long after a new character is first met in a level
constexpr int kLogMax = 60;
// The Darkness powers (2026-12-26, `[ID DRK-068]`): what the cheat `giveall` and `givedarknesslevel5` write, all in the
// character's ClientData [inferred-static 2026-12-26, sub_82126828 at 0x82127908 .. 0x821279A4 and 0x82127A90]:
constexpr uint32_t kCdDirty = 7076u;              // u32: the "send this again" bits of the fields below
constexpr uint32_t kCdPowersOff = 7164u;          // u8: giveall clears it when set (dirty bit 16); its meaning was not read
constexpr uint32_t kCdEnergy = 7656u;             // u8: giveall sets it to the byte at + 8553 (dirty bit 256)
constexpr uint32_t kCdPowersShown = 7659u;        // u8: giveall copies + 7660 into it (dirty bit 256)
constexpr uint32_t kCdPowersOwned = 7660u;        // u8: giveall ORs 63 into it = six powers (dirty bit 256)
constexpr uint32_t kCdLevelPoints = 7672u;        // u16 (the level object at + 7668, its + 4): 0 / 15 / 55 / 110 / 180 = level 1 .. 5
constexpr uint32_t kCdEnergyMax = 8553u;          // u8: (level + 1) * 20 with the level counted from 0 (dirty bit 16384)
constexpr uint8_t kAllPowers = 63u;
constexpr uint16_t kLevel5Points = 180u;
constexpr uint8_t kLevel5Energy = 100u;
constexpr uint32_t kDirtyOff = 16u, kDirtyPowers = 256u, kDirtyEnergyMax = 16384u;

const std::string g_env = [] { const char* e = std::getenv("DK_GIVE"); return std::string(e ? e : ""); }();
int32_t g_item = -1;                              // give.item: a table number to give (-1 = none)
int32_t g_set = 0;                                // give.set: 1 = the long guns, 2 = the whole table
int32_t g_select = 0;                             // give.select: 1 = as a pickup (selected), 0 = as giveall
int32_t g_given = 0, g_answer = -1, g_waiting = 0;
char g_text[160] = "nothing asked";
bool g_vars = false;
int g_log = 0;
dkgive::Once g_env_once;                          // the Jackies (RPG objects) met this level; DK_GIVE queued once for each
dkgive::Queue g_queue;
// give.powers: 1 = every Darkness power and Darkness level 5, kept so for each Jackie that ticks. Testing only (DK_POWERS=1).
int32_t g_powers = [] { const char* e = std::getenv("DK_POWERS"); return (e != nullptr && e[0] == '1') ? 1 : 0; }();
int32_t g_powers_writes = 0;
char g_powers_text[160] = "not asked";

// Writes only what differs, as the game's own cheat does, so a tick with nothing to do costs a few reads.
void PowersTick(uint8_t* base, uint32_t chr) {
  const uint32_t cd = REX_LOAD_U32(chr + kCharClientData);
  if (cd == 0u) return;
  uint32_t dirty = 0u;
  const uint8_t owned = static_cast<uint8_t>(REX_LOAD_U8(cd + kCdPowersOwned));
  const uint8_t all = static_cast<uint8_t>(owned | kAllPowers);
  if (owned != all) { REX_STORE_U8(cd + kCdPowersOwned, all); dirty |= kDirtyPowers; }
  if (static_cast<uint8_t>(REX_LOAD_U8(cd + kCdPowersShown)) != all) { REX_STORE_U8(cd + kCdPowersShown, all); dirty |= kDirtyPowers; }
  if (static_cast<uint16_t>(REX_LOAD_U16(cd + kCdLevelPoints)) < kLevel5Points) REX_STORE_U16(cd + kCdLevelPoints, kLevel5Points);
  if (static_cast<uint8_t>(REX_LOAD_U8(cd + kCdEnergyMax)) < kLevel5Energy) {
    REX_STORE_U8(cd + kCdEnergyMax, kLevel5Energy);
    REX_STORE_U8(cd + kCdEnergy, kLevel5Energy);   // filled once, when the top rises; after that the game spends it as always
    dirty |= kDirtyEnergyMax | kDirtyPowers;
  }
  if (static_cast<uint8_t>(REX_LOAD_U8(cd + kCdPowersOff)) != 0u) { REX_STORE_U8(cd + kCdPowersOff, 0u); dirty |= kDirtyOff; }
  if (dirty == 0u) return;
  REX_STORE_U32(cd + kCdDirty, REX_LOAD_U32(cd + kCdDirty) | dirty);
  ++g_powers_writes;
  std::snprintf(g_powers_text, sizeof(g_powers_text), "written %d times; last: owned %02X -> %02X, bits %X", g_powers_writes,
                owned, all, dirty);
  if (g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[GIVE] the Darkness powers: owned {:02X} -> {:02X}, level 5, dirty bits {:X} (client data {:08X})", owned, all, dirty, cd);
  }
}

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// The game's own call, with the name on borrowed stack. Returns what the game answered in r3.
uint32_t GiveOne(PPCContext& ctx, uint8_t* base, uint32_t chr, const std::string& name) {
  const uint64_t saved_r1 = ctx.r1.u64, saved_r3 = ctx.r3.u64, saved_lr = ctx.lr;
  const uint32_t old_sp = ctx.r1.u32;
  const uint32_t frame = (old_sp - kFrameBytes) & kStackAlignMask;
  REX_STORE_U32(frame, old_sp);   // back chain, as stwu would leave it
  ctx.r1.u64 = frame;
  const uint32_t chars = frame + kNameOffset;
  for (size_t i = 0; i < name.size(); ++i) REX_STORE_U8(chars + static_cast<uint32_t>(i), static_cast<uint8_t>(name[i]));
  REX_STORE_U8(chars + static_cast<uint32_t>(name.size()), 0u);

  const uint32_t pick = g_select == 1 ? 1u : 0u;
  ctx.r3.u64 = chr;
  ctx.r4.u64 = pick;
  ctx.r5.u64 = pick;
  ctx.r6.u64 = chars;
  ctx.r7.s64 = static_cast<int16_t>(REX_LOAD_U16(chr + kCharObjectNumber));
  ctx.r8.u64 = 0;
  ctx.r9.u64 = 0;
  sub_8218B4C0(ctx, base);
  const uint32_t answered = ctx.r3.u32;

  ctx.r1.u64 = saved_r1;
  ctx.r3.u64 = saved_r3;
  ctx.lr = saved_lr;
  return answered;
}

}  // namespace

namespace dkgive {

void RegisterVars() {
  if (g_vars) return;
  g_vars = true;
  bridge_var("give.item", BRIDGE_I32, &g_item, 1, "test: give the item table's n-th name on the next game tick (1 = weapon_ShgCombat .. ; -1 = none)");
  bridge_var("give.set", BRIDGE_I32, &g_set, 1, "test: 1 = give the five long guns, 2 = the whole item table");
  bridge_var("give.select", BRIDGE_I32, &g_select, 1, "0 = as the game's giveall (into the inventory), 1 = as a pickup (also selected)");
  bridge_var("give.given", BRIDGE_I32, &g_given, 0, "items handed to the game this run");
  bridge_var("give.answer", BRIDGE_I32, &g_answer, 0, "what the game answered to the last one (-1 = none yet)");
  bridge_var("give.waiting", BRIDGE_I32, &g_waiting, 0, "items still waiting their turn");
  bridge_var_str("give.text", g_text, sizeof(g_text), 0, "the last give event");
  bridge_var("give.powers", BRIDGE_I32, &g_powers, 1, "test: 1 = every Darkness power and Darkness level 5 (DRK-068); 0 = leave the game's own");
  bridge_var("give.powers_writes", BRIDGE_I32, &g_powers_writes, 0, "times the powers had to be written");
  bridge_var_str("give.powers_text", g_powers_text, sizeof(g_powers_text), 0, "the last powers write");
}

void GameTick(PPCContext& ctx, uint8_t* base, uint32_t chr) {
  RegisterVars();
  if (chr == 0u) return;
  const int64_t now = NowMs();
  // DK_GIVE: once for every new player inventory (a level jump makes a new one with the level's kit).
  // 2026-12-03 (b074): keyed by the RPG object, remembered in a set: b073 keyed "a character other than the last",
  // and Jackie and the game's drawn copy take turns at this tick, so every turn queued the list again (4654 waiting
  // after ~25 s, run 12:55). Out of a level the set is forgotten.
  // 2026-12-03 (b075): the b074 run gave the 10 names to whichever Jackie ticked next (half each). Every name now
  // carries its Jackie (the RPG object) and waits for that one's tick; the live give.* go to every Jackie met.
  const uint32_t key = REX_LOAD_U32(chr + kCharRpg);
  if (g_powers == 1 && dkview::InLevelNow()) PowersTick(base, chr);
  if (!dkview::InLevelNow()) {
    g_env_once.Clear();
  } else if (g_env_once.First(key) && !g_env.empty()) {
    g_queue.Push(Parse(g_env), key);
    g_queue.HoldUntil(now + kStartDelayMs);
  }
  std::vector<std::string> live;
  if (g_item >= 0) {
    const char* n = Name(g_item);
    if (n != nullptr) live.push_back(std::string(n));
    else std::snprintf(g_text, sizeof(g_text), "give.item %d: no such table entry (1 .. %d)", g_item, Count());
    g_item = -1;
  }
  if (g_set == 1 || g_set == 2) {
    live = Parse(g_set == 1 ? "long" : "all");
    g_set = 0;
  }
  if (!live.empty()) {
    if (g_env_once.Keys().empty()) g_queue.Push(live);
    for (uint32_t k : g_env_once.Keys()) g_queue.Push(live, k);
  }
  g_waiting = g_queue.Waiting();
  std::string name;
  if (!g_queue.Next(now, kGapMs, key, &name)) return;
  // the game's own null checks first: no ClientData or no RPG object = not a character that can carry anything
  if (REX_LOAD_U32(chr + kCharClientData) == 0u || REX_LOAD_U32(chr + kCharRpg) == 0u || !SafeName(name)) {
    std::snprintf(g_text, sizeof(g_text), "%s: not given (the character cannot carry now)", name.c_str());
    return;
  }
  const uint32_t answered = GiveOne(ctx, base, chr, name);
  ++g_given;
  g_answer = static_cast<int32_t>(answered & 0xFFu);
  g_waiting = g_queue.Waiting();
  std::snprintf(g_text, sizeof(g_text), "%s: the game answered %d (%d given, %d waiting)", name.c_str(), g_answer,
                g_given, g_waiting);
  if (g_log < kLogMax) {
    ++g_log;
    REXGPU_INFO("[GIVE] {}: the game's pickup answered {} (select {}) to Jackie {:08X} ({} met); {} given, {} waiting",
                name, g_answer, g_select, key, g_env_once.Keys().size(), g_given, g_waiting);
  }
}

}  // namespace dkgive
