// vr_rest.cpp -- a real rest in the game's own waiting loops (2026-12-31, DRK-099, F-758: the processor at 95 to 100 degrees).
//
// The 360 game waits for its graphics chip in one small step, sub_8285DEB8: 32 times "db16cyc" (rest 16 cycles), then a look at
// how far the chip has read the command ring. The recompiler turns db16cyc into nothing (SDK src/codegen/builders/system.cpp,
// build_db16cyc: "no effect in recompiled code"), so on the PC the step has no rest in it at all and one core runs flat out for
// as long as the wait lasts [inferred-static].
//
//   rest.mode 0   as it was: no rest
//   rest.mode 1   the processor's own pause instruction, rest.pauses times per step
//   rest.mode 2   sleep lightly until the chip's read position is WRITTEN, or rest.us microseconds at most (umonitor / umwait).
//                 The write itself wakes the thread, so nothing is lost by it. A processor without it gets mode 1.
//
// The game thread has a second wait of the same kind: with no free frame packet it asks the clock, gives its lock back, lets
// sub_822360B8 look for packets the chip has finished, takes the lock again, and round it goes (sub_825A4278, sub_825A3FD8) [read
// from the code; 38 % of that thread's samples stood in the lock steps of this loop, 2026-12-31, dk_waits.py, n=1]. It rests in
// front of sub_822360B8 only when called from those two places: there the lock is given back, so nobody waits for the sleeper.
//
//   rest.queue 0 / 1 / 2 / 3   the same ways for that wait; its light sleep always lasts rest.us (two threads can end the wait)
//
// Way 3, for both: like 2, but a wait already longer than rest.long_us becomes a real sleep of rest.nap_us at a time (Windows'
// fine timer), which frees the core altogether. The end of a long wait is then noticed up to one nap later.
//
//
// The step's own work (its 5-second "the chip hangs" check, the loop around it) runs unchanged after the rest.
// Start values: DK_REST=0..3 and DK_REST_QUEUE=0..3. Measured with dev-archive/build-scripts/dk_heat.py.
//
// Two waits of the same kind sit in the engine layer itself (SDK patch 31, 2027-01-02); their switches are shown here, both off:
//   rest.timer 1        DRK-121  the timer thread sleeps until its next tick instead of spinning first   (DK_REST_TIMER=1)
//   rest.gpu_spins N    DRK-122  the drawing thread, out of work, looks N times before it rests; 500 = as it was (DK_REST_GPU_SPINS=N)
#include "generated/default/darknessrecomp_pch.h"

extern "C" {
#include "bridge/bridge.h"
}

#include <windows.h>

#include <cpuid.h>
#include <immintrin.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>

#include "vr_rest.h"

namespace {

// The wait record (r3): the device it belongs to, the read position seen last. The device: where the read position is kept.
constexpr uint32_t kWaitDevice = 0u, kWaitSeen = 8u, kDeviceReadPtr = 10896u;
constexpr uint32_t kPollWhenFull = 0x825A4388u, kPollForFree = 0x825A4104u;   // where the packet wait calls sub_822360B8
constexpr uint32_t kLeafFeatures = 7u, kEcxWaitPkg = 1u << 5;
constexpr uint32_t kDeepRest = 0u;          // umwait's state: 0 = C0.2, the cooler one
constexpr int32_t kMaxPauses = 256, kMaxUs = 100;
constexpr uint64_t kTicksPerUs = 3500u;     // the 14600K's time stamp runs at 3.5 GHz; only the upper bound of a rest hangs on it

constexpr int32_t kMaxNapUs = 2000;
constexpr uint64_t kSameWaitTicks = 20u * kTicksPerUs;   // a gap longer than this between two rests: a new wait
constexpr int64_t kTimerUnitsPerUs = 10;                 // Windows counts timers in 100 ns

enum Mode : int32_t { kNone = 0, kPause = 1, kSleep = 2, kNap = 3 };

int32_t FromEnv(const char* name, int32_t otherwise) {
  const char* e = std::getenv(name);
  return e && e[0] ? std::atoi(e) : otherwise;
}

int32_t g_mode = FromEnv("DK_REST", kNap);
int32_t g_queue = FromEnv("DK_REST_QUEUE", kNap);
int32_t g_pauses = 32;
int32_t g_us = 20;
int32_t g_long_us = 200, g_nap_us = 500;
uint32_t g_steps = 0, g_rests = 0;          // the main thread only
uint32_t g_naps = 0, g_queue_naps = 0;      // the main thread, the game thread
uint32_t g_queue_rests = 0;                 // the game thread only

// SDK patch 31 (see Sync below).
constexpr int32_t kGpuSpinsAsItWas = 500;
int32_t g_timer = FromEnv("DK_REST_TIMER", 0);
int32_t g_gpu_spins = FromEnv("DK_REST_GPU_SPINS", kGpuSpinsAsItWas);
int32_t g_sdk_has_it = 0;                                            // 1 = both parts of the patch were found
uint32_t g_timer_looks = 0, g_timer_late_us = 0;
uint32_t g_gpu_idles = 0, g_gpu_looks = 0, g_gpu_rests = 0;

const bool g_can_sleep = [] {
  unsigned a = 0, b = 0, c = 0, d = 0;
  return __get_cpuid_count(kLeafFeatures, 0, &a, &b, &c, &d) && (c & kEcxWaitPkg);
}();
int32_t g_can_sleep_shown = g_can_sleep ? 1 : 0;

uint64_t RestTicks() { return kTicksPerUs * static_cast<uint64_t>(std::clamp(g_us, 1, kMaxUs)); }

__attribute__((target("waitpkg"))) void SleepUntilWritten(const volatile uint32_t* where, uint32_t seen, uint64_t ticks) {
  __builtin_ia32_umonitor(const_cast<uint32_t*>(where));
  if (__builtin_bswap32(*where) != seen) return;      // written between the look and the watch
  const uint64_t until = __rdtsc() + ticks;
  __builtin_ia32_umwait(kDeepRest, static_cast<uint32_t>(until >> 32), static_cast<uint32_t>(until));
}

__attribute__((target("waitpkg"))) void SleepFor(uint64_t ticks) {
  const uint64_t until = __rdtsc() + ticks;
  __builtin_ia32_tpause(kDeepRest, static_cast<uint32_t>(until >> 32), static_cast<uint32_t>(until));
}

void Pauses() {
  for (int32_t i = std::clamp(g_pauses, 1, kMaxPauses); i > 0; --i) _mm_pause();
}

// One per waiting thread: when did this wait begin, and the thread's own timer.
struct Waiter {
  uint64_t began = 0, last_end = 0;
  HANDLE timer = nullptr;

  bool Long() {
    const uint64_t now = __rdtsc();
    if (now - last_end > kSameWaitTicks) began = now;
    return now - began > kTicksPerUs * static_cast<uint64_t>(std::max(g_long_us, 0));
  }
  bool Nap() {
    if (!timer) timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    if (!timer) return false;
    LARGE_INTEGER due;
    due.QuadPart = -kTimerUnitsPerUs * std::clamp(g_nap_us, 1, kMaxNapUs);
    return SetWaitableTimer(timer, &due, 0, nullptr, nullptr, FALSE) && WaitForSingleObject(timer, kMaxNapUs) == WAIT_OBJECT_0;
  }
  void Done() { last_end = __rdtsc(); }
};
thread_local Waiter t_waiter;

void Rest(uint8_t* base, uint32_t wait) {
  ++g_steps;
  const int32_t mode = g_mode;
  if (mode == kNone || !wait) return;
  const uint32_t device = REX_LOAD_U32(wait + kWaitDevice);
  const uint32_t at = device ? REX_LOAD_U32(device + kDeviceReadPtr) : 0u;
  if (!at) return;
  const uint32_t seen = REX_LOAD_U32(wait + kWaitSeen);
  if (REX_LOAD_U32(at) != seen) return;               // the chip has moved on: no rest, look at once
  ++g_rests;
  if (mode == kNap && t_waiter.Long() && t_waiter.Nap()) {
    ++g_naps;
    t_waiter.Done();
    return;
  }
  if (mode >= kSleep && g_can_sleep) {
    SleepUntilWritten(reinterpret_cast<const volatile uint32_t*>(REX_RAW_ADDR(at)), seen, RestTicks());
  } else {
    Pauses();
  }
  t_waiter.Done();
}

void RestForPacket(uint32_t called_from) {
  const int32_t mode = g_queue;
  if (mode == kNone || (called_from != kPollWhenFull && called_from != kPollForFree)) return;
  ++g_queue_rests;
  if (mode == kNap && t_waiter.Long() && t_waiter.Nap()) {
    ++g_queue_naps;
  } else if (mode >= kSleep && g_can_sleep) {
    SleepFor(RestTicks());
  } else {
    Pauses();
  }
  t_waiter.Done();
}

}  // namespace

namespace dkrest {

void Sync() {
  // The engine layer's own arrays; what each place holds is written beside them in SDK patch 31.
  using Ints = int32_t*(__cdecl*)();
  const auto find = [](const wchar_t* dll, const char* name) -> int32_t* {
    const HMODULE mod = GetModuleHandleW(dll);
    const auto get = mod ? reinterpret_cast<Ints>(reinterpret_cast<void*>(GetProcAddress(mod, name))) : nullptr;
    return get ? get() : nullptr;
  };
  static int32_t* timer = nullptr;
  static int32_t* gpu = nullptr;
  if (!timer) timer = find(L"rexruntime.dll", "rex_dk_timer_rest");
  if (!gpu) gpu = find(L"rexgpu-xenos.dll", "rex_dk_gpu_idle");       // loaded later than the game itself
  g_sdk_has_it = timer && gpu ? 1 : 0;
  const auto at = [](int32_t* a, int i) { return std::atomic_ref<int32_t>(a[i]); };
  if (timer) {
    at(timer, 0).store(g_timer != 0 ? 1 : 0);
    g_timer_looks = static_cast<uint32_t>(at(timer, 1).load());
    g_timer_late_us = static_cast<uint32_t>(at(timer, 2).exchange(0));
  }
  if (gpu) {
    at(gpu, 0).store(std::max(g_gpu_spins, 0));
    g_gpu_idles = static_cast<uint32_t>(at(gpu, 1).load());
    g_gpu_looks = static_cast<uint32_t>(at(gpu, 2).load());
    g_gpu_rests = static_cast<uint32_t>(at(gpu, 3).load());
  }
}

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("rest.mode", BRIDGE_I32, &g_mode, 1, "waiting for the graphics chip: 0 = flat out (as before b151), 1 = short pauses, 2 = a light sleep until the chip writes its position, 3 = and a real sleep in a long wait");
  bridge_var("rest.queue", BRIDGE_I32, &g_queue, 1, "the game thread waiting for a free frame packet: 0 = flat out (as before b151), 1 = short pauses, 2 = a light sleep of rest.us, 3 = and a real sleep in a long wait");
  bridge_var("rest.queue_rests", BRIDGE_U32, &g_queue_rests, 0, "rests of that wait so far");
  bridge_var("rest.pauses", BRIDGE_I32, &g_pauses, 1, "mode 1: pauses per step");
  bridge_var("rest.us", BRIDGE_I32, &g_us, 1, "mode 2: the longest one rest may last, microseconds");
  bridge_var("rest.long_us", BRIDGE_I32, &g_long_us, 1, "way 3: a wait longer than this becomes a real sleep, microseconds");
  bridge_var("rest.nap_us", BRIDGE_I32, &g_nap_us, 1, "way 3: how long one real sleep lasts, microseconds");
  bridge_var("rest.naps", BRIDGE_U32, &g_naps, 0, "real sleeps of the main thread so far");
  bridge_var("rest.queue_naps", BRIDGE_U32, &g_queue_naps, 0, "real sleeps of the game thread so far");
  bridge_var("rest.steps", BRIDGE_U32, &g_steps, 0, "steps of the wait so far");
  bridge_var("rest.rests", BRIDGE_U32, &g_rests, 0, "of those, steps that rested");
  bridge_var("rest.timer", BRIDGE_I32, &g_timer, 1, "DRK-121, heat: 1 = the engine layer's timer thread sleeps between its ticks, 0 = it spins first (as it was, the default)");
  bridge_var("rest.gpu_spins", BRIDGE_I32, &g_gpu_spins, 1, "DRK-122, heat: looks of the drawing thread before it rests when it has nothing to draw; 500 = as it was, the default");
  bridge_var("rest.sdk", BRIDGE_I32, &g_sdk_has_it, 0, "1 = the engine layer has both switches (SDK patch 31)");
  bridge_var("rest.timer_looks", BRIDGE_U32, &g_timer_looks, 0, "times the timer thread looked so far");
  bridge_var("rest.timer_late_us", BRIDGE_U32, &g_timer_late_us, 0, "the latest a timer was called in the last second, microseconds");
  bridge_var("rest.gpu_idles", BRIDGE_U32, &g_gpu_idles, 0, "times the drawing thread ran out of work so far");
  bridge_var("rest.gpu_looks", BRIDGE_U32, &g_gpu_looks, 0, "looks it took while it waited");
  bridge_var("rest.gpu_rests", BRIDGE_U32, &g_gpu_rests, 0, "rests it took while it waited");
  bridge_var("rest.can_sleep", BRIDGE_I32, &g_can_sleep_shown, 0, "1 = this processor has the light sleep of mode 2");
}

}  // namespace dkrest

REX_EXTERN(__imp__sub_8285DEB8);
REX_EXTERN(__imp__sub_822360B8);

REX_HOOK_RAW(sub_8285DEB8) {
  Rest(base, ctx.r3.u32);
  __imp__sub_8285DEB8(ctx, base);
}

REX_HOOK_RAW(sub_822360B8) {
  RestForPacket(static_cast<uint32_t>(ctx.lr));
  __imp__sub_822360B8(ctx, base);
}
