// The Darkness VR: the journal opens on the tab it was closed on (2026-12-28, DRK-087, port b138; Tefa: "and it must remember the tab
// that was closed").
//
// The reading: engine-research/2026-12-28-reader-journal-and-stick-presses.md [inferred-static]. The journal is three pages of the game's:
// Mission_Item (INVENTORY), Map, Darklings (DARKNESS). The game picks the first one from marks in the player's record: it finds
// INVENTORY and DARKNESS again, but the map page wipes the marks, and something new in the bag jumps the queue. So each page's own
// fill function tells us it is up, and the page's name in the command that opens the journal is swapped for the last one's.
// Nothing new is missed: the game keeps its "new" mark until that page is opened. journal.remember 0 = the game's own choice.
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

#include "vr_journal.h"

DECLARE_REX_FUNC(sub_823C14C0);   // fills INVENTORY
DECLARE_REX_FUNC(sub_823C6120);   // fills MAP
DECLARE_REX_FUNC(sub_823C7BB0);   // fills DARKNESS

namespace {

constexpr uint32_t kCharClientData = 396u, kCdPowers = 7660u, kFirstPower = 1u;
enum Tab : int32_t { kNone = 0, kItems = 1, kMap = 2, kDarkness = 3 };
const char* const kPage[4] = {"", "Mission_Item", "Map", "Darklings"};
const char kOpens[] = "cg_cubeseq('fromgame')";          // only the command that opens the journal out of the game holds this
const char kRoot[] = "cg_rootmenu('";

int32_t g_remember = [] { const char* e = std::getenv("DK_VR_JOURNAL"); return e ? std::atoi(e) : 1; }();
std::atomic<int32_t> g_last{kNone};
std::atomic<bool> g_power{false};
int32_t g_last_shown = 0;
uint32_t g_opened = 0, g_swapped = 0;
char g_text[160] = "not opened yet";

void Up(int32_t tab) {
  dkjournal::RegisterVars();
  g_last.store(tab);
  g_last_shown = tab;
}

}  // namespace

namespace dkjournal {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("journal.remember", BRIDGE_I32, &g_remember, 1, "1 = the journal opens on the tab it was closed on, 0 = the game's own choice");
  bridge_var("journal.last", BRIDGE_I32, &g_last_shown, 0, "the tab last up: 1 INVENTORY, 2 MAP, 3 DARKNESS (0 = none yet)");
  bridge_var("journal.opened", BRIDGE_U32, &g_opened, 0, "times it was opened out of the game");
  bridge_var("journal.swapped", BRIDGE_U32, &g_swapped, 0, "... with another tab than the game's choice");
  bridge_var_str("journal.text", g_text, sizeof(g_text), 0, "the last opening");
}

void NotePlayer(uint8_t* base, uint32_t character) {
  RegisterVars();
  const uint32_t cd = REX_LOAD_U32(character + kCharClientData);
  if (cd != 0u) g_power.store((REX_LOAD_U8(cd + kCdPowers) & kFirstPower) != 0u);
}

std::string Instead(const std::string& text) {
  if (text.find(kOpens) == std::string::npos) return "";
  const size_t root = text.find(kRoot);
  if (root == std::string::npos) return "";
  const size_t from = root + sizeof(kRoot) - 1u, to = text.find('\'', from);
  if (to == std::string::npos) return "";
  const std::string page = text.substr(from, to - from);
  if (page != kPage[kItems] && page != kPage[kDarkness] && page != kPage[kMap]) return "";
  const int32_t last = g_last.load();
  const bool want = g_remember == 1 && last != kNone && page != kPage[last] && (last != kDarkness || g_power.load());
  if (!want) {                               // ours comes through here a second time and ends here
    ++g_opened;
    std::snprintf(g_text, sizeof(g_text), "opened on %s", page.c_str());
    REXGPU_INFO("[JOURNAL] {}", g_text);
    return "";
  }
  ++g_swapped;
  REXGPU_INFO("[JOURNAL] the game chose {}, it was closed on {}", page, kPage[last]);
  return text.substr(0, from) + kPage[last] + text.substr(to);
}

}  // namespace dkjournal

REX_HOOK_RAW(sub_823C14C0) { __imp__sub_823C14C0(ctx, base); Up(kItems); }
REX_HOOK_RAW(sub_823C6120) { __imp__sub_823C6120(ctx, base); Up(kMap); }
REX_HOOK_RAW(sub_823C7BB0) { __imp__sub_823C7BB0(ctx, base); Up(kDarkness); }
