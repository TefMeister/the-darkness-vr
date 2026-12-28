// The Darkness VR: Jackie does not play with his pistols while he stands still (2026-12-28, F-752, DRK-096).
//
// The game's own GUNPLAY: standing still with a pistol he spins it, checks the safety, works the slide, shifts his grip or cocks the
// hammer, one of the five at random, 12 to 13 seconds after the last. With the hand on the controller only the gun's own bone
// still plays it: the gun turned 9 to 18 degrees in a hand that did not move [measured 2026-12-28, simulator, dk_still.py], and a
// shot leaves along the drawn barrel. The reading: engine-research/2026-12-28-reader-idle-gun-move.md [inferred-static].
// One timer starts it (sub_8211FC10): now - wait - the last time must be over 0. The wait, read nowhere else, is set far too
// long; no animation and no bone is touched, so drawing, reloading and the melee keep theirs. idle.gunplay 1 = the game's own.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdlib>

#include "vr_gunplay.h"

namespace {

constexpr uint32_t kMoves = 1640u, kLastTime = 1652u, kWait = 1656u;   // the character's: its list of moves, the clock, the wait (ticks)
constexpr uint32_t kListCount = 4u;
constexpr uint32_t kCharClientData = 396u, kNowTick = 32u;
constexpr uint32_t kNever = 0x3FFFFFFFu;
constexpr int32_t kAhead = 30;                 // ticks (a second): the clock set this far ahead of now = a move was started

int32_t g_gunplay = [] { const char* e = std::getenv("DK_VR_GUNPLAY"); return e ? std::atoi(e) : 0; }();
uint32_t g_own_wait = 0, g_moves = 0, g_started = 0, g_stopped = 0, g_last = 0;
int32_t g_next = 0;

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("idle.gunplay", BRIDGE_I32, &g_gunplay, 1, "1 = Jackie plays with his pistols while he stands still (the game's own), 0 = he holds them still");
  bridge_var("idle.moves", BRIDGE_U32, &g_moves, 0, "how many such moves he has (5 in the game)");
  bridge_var("idle.own_wait", BRIDGE_U32, &g_own_wait, 0, "the game's own wait before one, ticks");
  bridge_var("idle.started", BRIDGE_U32, &g_started, 0, "times the clock was set ahead: a move of his started");
  bridge_var("idle.next", BRIDGE_I32, &g_next, 0, "ticks from now to the clock's time (under 0 = that long ago)");
  bridge_var("idle.stopped", BRIDGE_U32, &g_stopped, 0, "times the wait was set too long (once a level for each Jackie)");
}

}  // namespace

namespace dkidle {

void GameTick(uint8_t* base, uint32_t character) {
  RegisterVars();
  const uint32_t cd = REX_LOAD_U32(character + kCharClientData);
  const uint32_t list = REX_LOAD_U32(character + kMoves);
  if (cd == 0u || list == 0u) return;
  g_moves = REX_LOAD_U32(list + kListCount);
  const uint32_t last = REX_LOAD_U32(character + kLastTime), wait = REX_LOAD_U32(character + kWait);
  g_next = static_cast<int32_t>(last - REX_LOAD_U32(cd + kNowTick));
  if (last != g_last) {
    if (g_next > kAhead) ++g_started;
    g_last = last;
  }
  if (g_gunplay == 0 && wait != kNever) {       // the template sets it again at every spawn
    g_own_wait = wait;
    REX_STORE_U32(character + kWait, kNever);
    ++g_stopped;
    REXGPU_INFO("[IDLE] Jackie holds his pistols still: the wait before he plays with one was {} ticks", wait);
  } else if (g_gunplay != 0 && wait == kNever && g_own_wait != 0u) {
    REX_STORE_U32(character + kWait, g_own_wait);
  }
}

}  // namespace dkidle
