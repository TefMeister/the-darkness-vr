// vr_snake_watch.cpp -- DRK-019 probe: why our hook on the Creeping Dark's camera loses the ride after ~1.1 s
// (2026-11-29, /pd, static; nothing here has been run). WATCH ONLY: it reads memory and writes log lines, it never
// changes a register or a byte the game uses.
//
// The 2026-11-28 simulator run (port b045): sub_82699568 (the snake's camera) answered for ~1.1 s, the ride went on
// ~45 s. The reader found sub_82699568 answers 1 on every ride state, so it is its only caller sub_821DC6F8 (the
// character's camera, r3 = the character, r4 = the server, r5 = the message) that stops asking. The gates there
// [inferred-static 2026-11-28, read again 2026-11-29]:
//   - message size (+44) must be 64, client data (char + 396) non-zero, else return 0;
//   - CD + 8300 non-zero: message 569 to that object, its answer is the camera, early return 1;
//   - the "r22" object: the character itself, or sub_8211B688(char) (it walks char + 584 while the linked object's
//     client data + 20 has bit 0x08000000) on one branch (the call returns to 0x821DCB60);
//   - r22's client data + 7664 bit 0x200 and the object numbered r22 CD + 7676 (the server's lookup, slot 104):
//     only then is sub_82699568 asked (the call returns to 0x821DCEB4);
//   - after it: char + 364 bit 0x04000000 -> CD + 8396, or CD + 7265 low bits == 2 ...; CD + 10302 non-zero
//     overrides; unless CD + 7468 bit 0x08000000, that object gets message 32 (or 4350) and its answer replaces the view.
// The snake's own data is *(snake + 396) (sub_82697E80); its byte + 345 is the ride state (3 / 4 = special states).
//
// What it logs, one [SNAKEW] line per sub_821DC6F8 call:
//   ctl.snake_watch (DK_VR_SNAKE_WATCH) 0 = off; 1 (default) = every call while the Creeping Dark is out (either
//   client data's + 7664 bit 0x200) or within kAroundMs of a ride starting or ending, otherwise only a call whose
//   readout differs from the last one; 2 = every call. At most snake.watch_cap lines a run.
// Outcomes the next ride answers: which field flips at ~1.1 s (8300 non-zero = a scripted camera takes over; 7664 bit
// gone or r22 changing = the snake is no longer the character's; 10302 / 8396 set = another object's message 32
// answer replaces the view; the call stopping altogether = our view hook no longer goes through the character).

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>

#include "vr_snake_view.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kCharClient = 396;      // object -> its client data
constexpr uint32_t kCharFlags = 364;       // object flags; bit 0x04000000 picks CD + 8396
constexpr uint32_t kCharState = 420;       // (>> 12) & 0xF = the character's state (3 = a branch that copies r22's matrix)
constexpr uint32_t kMsgSize = 44;          // the message's size, must be 64
constexpr uint32_t kCd569Obj = 8300;       // u16: object asked with message 569 (scripted camera), early return
constexpr uint32_t kCdSnakeFlags = 7664;   // u16: bit 0x200 = the Creeping Dark is out
constexpr uint32_t kCdSnakeObj = 7676;     // u16: the snake object's number
constexpr uint32_t kCdObjA = 8396;         // u16: object forwarded message 32 when char + 364 bit 0x04000000
constexpr uint32_t kCdObjB = 10302;        // u16: object forwarded message 32, overrides the one above
constexpr uint32_t kCdMode = 7265;         // u8: low 2 bits == 2 is another branch
constexpr uint32_t kCdNoFwd = 7468;        // u32: bit 0x08000000 = no forwarding
constexpr uint32_t kSnakeState = 345;      // i8 in the snake's data: the ride state
constexpr uint32_t kSnakeOwner = 144;      // u16 in the snake's data: the owner's object number
constexpr uint32_t kRetB688 = 0x821DCB60;  // sub_8211B688's return address inside sub_821DC6F8
constexpr uint32_t kRetSnake = 0x821DCEB4; // sub_82699568's return address (its only caller)
constexpr uint16_t kSnakeOutBit = 0x200;
constexpr uint32_t kFlagObjA = 0x04000000u;
constexpr uint32_t kFlagNoFwd = 0x08000000u;
constexpr int64_t kAroundMs = 4000;        // every call this long after a ride starts or ends

int32_t g_mode = [] { const char* e = std::getenv("DK_VR_SNAKE_WATCH"); return e ? std::atoi(e) : 1; }();
uint32_t g_cap = 20000;
uint32_t g_calls = 0, g_lines = 0, g_asked = 0, g_answered = 0;
uint32_t g_last_7664 = 0, g_last_r22 = 0;
int32_t g_last_345 = -1;
std::atomic<int64_t> g_edge_ms{-1000000};  // the last ride start or end
std::atomic<bool> g_riding{false};

// One sub_821DC6F8 call, on the thread that runs it.
struct Call {
  bool in = false, b688 = false, asked = false;
  uint32_t r22 = 0, snake = 0, snake_cd = 0, answer = 0;
};
thread_local Call t_call;

struct Readout {
  uint32_t ch, cd, size, state, objA_flag, c8300, c7664, c7676, c8396, c10302, c7265, nofwd;
  uint32_t r22, r22cd, r22_7664, r22_7676;
  uint32_t asked, snake, sd, owner, answer, ret;
  int32_t s345;
  bool operator!=(const Readout& o) const {
    // the call number and the character pointer aside, any field
    return cd != o.cd || size != o.size || state != o.state || objA_flag != o.objA_flag || c8300 != o.c8300 ||
           c7664 != o.c7664 || c7676 != o.c7676 || c8396 != o.c8396 || c10302 != o.c10302 || c7265 != o.c7265 ||
           nofwd != o.nofwd || r22 != o.r22 || r22_7664 != o.r22_7664 || r22_7676 != o.r22_7676 || asked != o.asked ||
           snake != o.snake || s345 != o.s345 || owner != o.owner || answer != o.answer || ret != o.ret;
  }
};
Readout g_prev{};

int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

namespace dksnake {

void RegisterWatchVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("ctl.snake_watch", BRIDGE_I32, &g_mode, 1, "test (DRK-019): 0 = off, 1 = a [SNAKEW] line per camera call while the Creeping Dark is out (else on change), 2 = every call");
  bridge_var("snake.watch_cap", BRIDGE_U32, &g_cap, 1, "test: at most this many [SNAKEW] lines a run");
  bridge_var("snake.watch_calls", BRIDGE_U32, &g_calls, 0, "calls of the character's camera sub_821DC6F8 seen");
  bridge_var("snake.watch_lines", BRIDGE_U32, &g_lines, 0, "[SNAKEW] lines written");
  bridge_var("snake.asked", BRIDGE_U32, &g_asked, 0, "calls in which the character's camera asked the snake's camera");
  bridge_var("snake.answered", BRIDGE_U32, &g_answered, 0, "of those, the snake's camera answered 'use my view'");
  bridge_var("snake.gate7664", BRIDGE_U32, &g_last_7664, 0, "the last call's r22 client data + 7664 (bit 0x200 = the Creeping Dark is out)");
  bridge_var("snake.r22", BRIDGE_U32, &g_last_r22, 0, "the last call's r22 object (the character, or the one sub_8211B688 walked to)");
  bridge_var("snake.state345", BRIDGE_I32, &g_last_345, 0, "the snake data's + 345 at the last ask (-1 = not asked)");
}

// Called from the sub_82699568 hook (vr_snake_view.cpp) with what that call was handed and answered.
void WatchSnakeCall(uint32_t lr, uint32_t snake, uint32_t cd_plus_8316, uint32_t answer) {
  if (!t_call.in || lr != kRetSnake) return;
  t_call.asked = true;
  t_call.snake = snake;
  t_call.snake_cd = cd_plus_8316 - 8316u;
  t_call.answer = answer;
}

}  // namespace dksnake

// sub_8211B688(r3 = an object): walks + 584. Watched only, and only its call from inside sub_821DC6F8.
DECLARE_REX_FUNC(sub_8211B688);

REX_HOOK_RAW(sub_8211B688) {
  const uint32_t lr = static_cast<uint32_t>(ctx.lr);
  __imp__sub_8211B688(ctx, base);
  if (t_call.in && lr == kRetB688) {
    t_call.b688 = true;
    t_call.r22 = ctx.r3.u32;
  }
}

// sub_821DC6F8(r3 = the character, r4 = the server, r5 = the message): the character's camera. Watched only.
DECLARE_REX_FUNC(sub_821DC6F8);

REX_HOOK_RAW(sub_821DC6F8) {
  dksnake::RegisterWatchVars();
  if (g_mode <= 0) { __imp__sub_821DC6F8(ctx, base); return; }
  const uint32_t ch = ctx.r3.u32, msg = ctx.r5.u32;
  const bool nested = t_call.in;   // not expected; kept honest in the line
  const Call outer = t_call;
  t_call = Call{};
  t_call.in = true;
  __imp__sub_821DC6F8(ctx, base);
  const Call c = t_call;
  t_call = outer;
  ++g_calls;

  Readout r{};
  r.ch = ch;
  r.ret = ctx.r3.u32 & 0xFFu;
  r.size = msg ? REX_LOAD_U32(msg + kMsgSize) : 0u;
  r.cd = ch ? REX_LOAD_U32(ch + kCharClient) : 0u;
  if (ch) {
    r.state = (REX_LOAD_U32(ch + kCharState) >> 12) & 0xFu;
    r.objA_flag = (REX_LOAD_U32(ch + kCharFlags) & kFlagObjA) ? 1u : 0u;
  }
  if (r.cd) {
    r.c8300 = REX_LOAD_U16(r.cd + kCd569Obj);
    r.c7664 = REX_LOAD_U16(r.cd + kCdSnakeFlags);
    r.c7676 = REX_LOAD_U16(r.cd + kCdSnakeObj);
    r.c8396 = REX_LOAD_U16(r.cd + kCdObjA);
    r.c10302 = REX_LOAD_U16(r.cd + kCdObjB);
    r.c7265 = REX_LOAD_U8(r.cd + kCdMode) & 3u;
    r.nofwd = (REX_LOAD_U32(r.cd + kCdNoFwd) & kFlagNoFwd) ? 1u : 0u;
  }
  r.r22 = c.b688 ? c.r22 : ch;
  r.r22cd = r.r22 ? REX_LOAD_U32(r.r22 + kCharClient) : 0u;
  if (r.r22cd) {
    r.r22_7664 = REX_LOAD_U16(r.r22cd + kCdSnakeFlags);
    r.r22_7676 = REX_LOAD_U16(r.r22cd + kCdSnakeObj);
  }
  r.asked = c.asked ? 1u : 0u;
  r.snake = c.snake;
  r.answer = c.answer;
  r.s345 = -1;
  if (c.snake) {
    r.sd = REX_LOAD_U32(c.snake + kCharClient);
    if (r.sd) {
      r.s345 = static_cast<int8_t>(REX_LOAD_U8(r.sd + kSnakeState));
      r.owner = REX_LOAD_U16(r.sd + kSnakeOwner);
    }
  }
  if (r.asked) ++g_asked;
  if (r.answer) ++g_answered;
  g_last_7664 = r.r22_7664;
  g_last_r22 = r.r22;
  if (r.asked) g_last_345 = r.s345;

  const int64_t now = NowMs();
  const bool out = ((r.c7664 | r.r22_7664) & kSnakeOutBit) != 0u;
  if (out != g_riding.exchange(out)) {
    g_edge_ms.store(now);
    REXGPU_INFO("[SNAKEW] the Creeping Dark {} (call {}, r22 {:08X}, client data + 7664 {:04X} / r22's {:04X})",
                out ? "is out" : "is put away", g_calls, r.r22, r.c7664, r.r22_7664);
  }
  const bool around = now - g_edge_ms.load() < kAroundMs;
  const bool changed = r != g_prev;
  g_prev = r;
  if (g_lines >= g_cap) return;
  if (!(g_mode >= 2 || out || around || changed)) return;
  ++g_lines;
  REXGPU_INFO("[SNAKEW] n={} t={} ch={:08X}{} size={} cd={:08X} st={} f364={} 8300={} 7664={:04X} 7676={} 8396={} "
              "10302={} 7265={} nofwd={} | b688={} r22={:08X} r22cd={:08X} r22.7664={:04X} r22.7676={} | asked={} "
              "snake={:08X} snake_cd={:08X} sd={:08X} 345={} owner={} ans={} | ret={}{}",
              g_calls, now - g_edge_ms.load(), ch, nested ? " NESTED" : "", r.size, r.cd, r.state, r.objA_flag, r.c8300,
              r.c7664, r.c7676, r.c8396, r.c10302, r.c7265, r.nofwd, c.b688 ? 1 : 0, r.r22, r.r22cd, r.r22_7664,
              r.r22_7676, r.asked, r.snake, c.snake_cd, r.sd, r.s345, r.owner, r.answer, r.ret,
              g_lines == g_cap ? " (cap reached: no more lines this run)" : "");
}
