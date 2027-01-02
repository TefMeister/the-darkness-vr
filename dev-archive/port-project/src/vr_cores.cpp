// vr_cores.cpp -- the game's threads told which cores to use, from inside the mod (2027-01-02, DRK-099 / F-758).
// Tefa, 2027-01-01: "for this mod to actually be released, this has to be dealt with. if it is possible to share the work
// load between processor cores and bring the temperature down ... we have to get this fixed before launching the mod."
//
// The rules are in vr_cores_logic.h (number test tests/cores); this file is the Windows part. Four switches, ALL OFF BY
// DEFAULT, each to be measured with dev-archive/build-scripts/dk_heat.py against the PC-wide limit's 64 W:
//   cores.light     DRK-115  light threads -> the small cores, marked efficient        (DK_CORES_LIGHT=1)
//   cores.mid       DRK-116  threads that fit on a small core -> the small cores       (DK_CORES_MID=1)
//   cores.pack      DRK-117  the other threads -> both threads of N fast cores         (DK_CORES_PACK=N)
//   cores.eco_fast  DRK-118  the other threads marked efficient, kept on fast cores    (DK_CORES_ECO_FAST=1)
// With every switch at 0 the watcher sleeps and no thread is opened, read or changed.
//
// WHICH STEP RUNS LAST: threads are born all through a level's loading and get their names a moment after, so nothing is
// set once at the start. A watcher looks once a second (new threads every second look), sorts each thread by the processor
// time it used, and sets a thread only when what it should have differs from what it was given. A switch turned off is
// undone the same way on the next look. It reads back what Windows took (cores.failed) and shows the groups with their
// load (cores.n_* / cores.load_*; cores.dump 1 writes every thread with its name to the log).
//
// The calls, as Microsoft's pages give them [read 2027-01-02]: SetThreadSelectedCpuSets (a SOFT choice of cores; NULL, 0
// clears it), GetSystemCpuSetInformation (EfficiencyClass: higher = faster), SetThreadInformation with ThreadPowerThrottling
// (ControlMask and StateMask = EXECUTION_SPEED: "EcoQoS"; both 0: Windows decides again). No hard affinity mask anywhere.
// What Windows does with a thread that is marked efficient AND held on the fast cores (cores.eco_fast) is NOT on those
// pages [hypothesis: the fast core runs it at an efficient clock]; only the measuring can tell.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <windows.h>

#include <tlhelp32.h>

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cwchar>
#include <string>
#include <thread>
#include <vector>

#include "vr_cores.h"
#include "vr_cores_logic.h"
#include "vr_rest.h"

namespace {

using namespace dkcores;

constexpr DWORD kLookMs = 1000;                 // one look
constexpr int kFindEvery = 2;                   // new threads are looked for every this many looks
constexpr int kKindLooks = 2;                   // a thread's kind is asked again this often (its name comes after its birth)
constexpr int32_t kMostPack = 16;
constexpr size_t kHelperSlots = 32;
constexpr double kHundredNsPerS = 1e7;          // Windows counts thread time in 100 ns
constexpr ULONG kStartAddressClass = 9;         // NtQueryInformationThread: ThreadQuerySetWin32StartAddress
constexpr size_t kNameChars = 48;
constexpr DWORD kThreadRights = THREAD_SET_INFORMATION | THREAD_QUERY_INFORMATION;
// Ours, but tied to the clock: a name holding one of these is never touched.
const char* const kExemptNames[] = {"Audio", "XMA", "VSync", "Tick"};
// Threads that start inside one of these belong to the game or its drawing layer.
const wchar_t* const kOurModules[] = {L"darknessrecomp", L"rex"};

int32_t FromEnv(const char* name) {
  const char* e = std::getenv(name);
  return e && e[0] ? std::atoi(e) : 0;
}

int32_t g_light = FromEnv("DK_CORES_LIGHT");
int32_t g_mid = FromEnv("DK_CORES_MID");
int32_t g_pack = FromEnv("DK_CORES_PACK");
int32_t g_eco_fast = FromEnv("DK_CORES_ECO_FAST");
int32_t g_dump = 0;
int32_t g_may_act = 0, g_fast_cores = 0, g_small_cores = 0, g_logical = 0;
uint32_t g_looks = 0, g_sets = 0, g_failed = 0, g_pack_places = 0;
uint32_t g_n[3] = {}, g_n_left = 0;             // threads per group, and those never touched
float g_load[3] = {}, g_load_left = 0.0f;       // their load, in fast cores

std::atomic<uint32_t> g_helpers[kHelperSlots];

struct Known {
  DWORD tid = 0;
  HANDLE handle = nullptr;
  Kind kind = kForeign;
  int kind_looks = 0;
  Sorted sorted;
  Want has;                   // what it was given last
  uint32_t has_pack = 0;      // which pack (the pack's version) it was given
  uint64_t ran = 0;           // processor time so far, 100 ns
  float load = 0.0f;
  bool seen = false;
  std::string name;
};

Shape ReadShape() {
  ULONG bytes = 0;
  GetSystemCpuSetInformation(nullptr, 0, &bytes, GetCurrentProcess(), 0);
  std::vector<uint8_t> buf(bytes);
  std::vector<Cpu> cpus;
  if (!bytes || !GetSystemCpuSetInformation(reinterpret_cast<PSYSTEM_CPU_SET_INFORMATION>(buf.data()), bytes, &bytes, GetCurrentProcess(), 0)) return {};
  for (ULONG at = 0; at + sizeof(SYSTEM_CPU_SET_INFORMATION) <= bytes;) {
    const auto* info = reinterpret_cast<const SYSTEM_CPU_SET_INFORMATION*>(buf.data() + at);
    if (!info->Size) break;
    // the core's number alone repeats in each processor group: the group goes in front of it
    if (info->Type == CpuSetInformation) cpus.push_back({info->CpuSet.Id, (static_cast<uint32_t>(info->CpuSet.Group) << 8) | info->CpuSet.CoreIndex, info->CpuSet.EfficiencyClass});
    at += info->Size;
  }
  return ShapeOf(std::move(cpus));
}

bool IsHelper(DWORD tid) {
  for (const auto& h : g_helpers)
    if (h.load(std::memory_order_relaxed) == tid) return true;
  return false;
}

std::string NameOf(HANDLE thread) {
  PWSTR wide = nullptr;
  std::string out;
  if (SUCCEEDED(GetThreadDescription(thread, &wide)) && wide) {
    for (const wchar_t* p = wide; *p && out.size() < kNameChars; ++p) out.push_back(*p < 128 ? static_cast<char>(*p) : '?');
    LocalFree(wide);
  }
  return out;
}

bool StartsInOurs(HANDLE thread) {
  using Query = LONG(WINAPI*)(HANDLE, ULONG, PVOID, ULONG, PULONG);
  static const Query query = reinterpret_cast<Query>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"), "NtQueryInformationThread")));
  void* start = nullptr;
  if (!query || query(thread, kStartAddressClass, &start, sizeof(start), nullptr) < 0 || !start) return false;
  HMODULE mod = nullptr;
  if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, static_cast<LPCWSTR>(start), &mod) || !mod) return false;
  wchar_t path[MAX_PATH] = {};
  if (!GetModuleFileNameW(mod, path, MAX_PATH)) return false;
  const wchar_t* base = std::wcsrchr(path, L'\\');
  base = base ? base + 1 : path;
  for (const wchar_t* ours : kOurModules)
    if (_wcsnicmp(base, ours, std::wcslen(ours)) == 0) return true;
  return false;
}

Kind KindOf(Known& k) {
  if (IsHelper(k.tid)) return kHelper;
  k.name = NameOf(k.handle);
  for (const char* part : kExemptNames)
    if (k.name.find(part) != std::string::npos) return kExempt;
  return StartsInOurs(k.handle) ? kGame : kForeign;
}

void Find(std::vector<Known>& known) {
  const DWORD pid = GetCurrentProcessId();
  HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
  if (snap == INVALID_HANDLE_VALUE) return;
  THREADENTRY32 e = {};
  e.dwSize = sizeof(e);
  for (BOOL more = Thread32First(snap, &e); more; more = Thread32Next(snap, &e)) {
    if (e.th32OwnerProcessID != pid) continue;
    if (std::any_of(known.begin(), known.end(), [&](const Known& k) { return k.tid == e.th32ThreadID; })) continue;
    Known k;
    k.tid = e.th32ThreadID;
    k.handle = OpenThread(kThreadRights, FALSE, k.tid);
    if (k.handle) known.push_back(std::move(k));
  }
  CloseHandle(snap);
}

bool Ran(HANDLE thread, uint64_t* total) {
  FILETIME made, ended, kernel, user;
  DWORD code = 0;
  if (!GetThreadTimes(thread, &made, &ended, &kernel, &user) || !GetExitCodeThread(thread, &code) || code != STILL_ACTIVE) return false;
  *total = ((static_cast<uint64_t>(kernel.dwHighDateTime) << 32) | kernel.dwLowDateTime) + ((static_cast<uint64_t>(user.dwHighDateTime) << 32) | user.dwLowDateTime);
  return true;
}

// Gives the thread what it should have and reads back what Windows took.
void Give(Known& k, const Want& want, const Shape& shape, const std::vector<uint32_t>& pack, uint32_t pack_version) {
  const std::vector<uint32_t>* ids = want.where == kSmallCores ? &shape.small : want.where == kFastCores ? &shape.fast : want.where == kPackCores ? &pack : nullptr;
  static_assert(sizeof(ULONG) == sizeof(uint32_t), "CPU set ids are 32 bits");
  const ULONG count = ids ? static_cast<ULONG>(ids->size()) : 0u;
  bool ok = SetThreadSelectedCpuSets(k.handle, count ? reinterpret_cast<const ULONG*>(ids->data()) : nullptr, count) != 0;
  ULONG got = 0;
  GetThreadSelectedCpuSets(k.handle, nullptr, 0, &got);   // with no room given it only says how many are set
  ok = ok && got == count;
  THREAD_POWER_THROTTLING_STATE state = {};
  state.Version = THREAD_POWER_THROTTLING_CURRENT_VERSION;
  state.ControlMask = want.eco ? THREAD_POWER_THROTTLING_EXECUTION_SPEED : 0u;
  state.StateMask = want.eco ? THREAD_POWER_THROTTLING_EXECUTION_SPEED : 0u;
  ok = SetThreadInformation(k.handle, ThreadPowerThrottling, &state, sizeof(state)) && ok;
  ++g_sets;
  if (!ok) ++g_failed;
  k.has = want;
  k.has_pack = pack_version;
}

void Dump(const std::vector<Known>& known) {
  static const char* const kKinds[] = {"foreign", "exempt", "helper", "game"};
  static const char* const kGroups[] = {"light", "mid", "heavy"};
  static const char* const kWheres[] = {"anywhere", "small", "fast", "pack"};
  std::vector<const Known*> order;
  for (const Known& k : known) order.push_back(&k);
  std::sort(order.begin(), order.end(), [](const Known* a, const Known* b) { return a->load > b->load; });
  for (const Known* k : order)
    REXGPU_INFO("[CORES] thread {:6} {:5.1f} % {:7} {:5} {}{} '{}'", k->tid, k->load * 100.0f, kKinds[k->kind], k->kind == kGame ? kGroups[k->sorted.group] : "-",
                kWheres[k->has.where], k->has.eco ? " eco" : "", k->name);
}

void Watcher() {
  dkcores::ThisThreadIsAHelper();
  const Shape shape = ReadShape();
  g_may_act = shape.may_act ? 1 : 0;
  g_fast_cores = shape.fast_cores;
  g_small_cores = shape.small_cores;
  g_logical = shape.logical;
  REXGPU_INFO("[CORES] this processor: {} fast cores{}, {} small cores, {} logical; {}", shape.fast_cores, shape.fast_pairs ? " (two threads each)" : "",
              shape.small_cores, shape.logical, shape.may_act ? "the switches may act (all off unless set)" : "too small: the switches do nothing here");
  std::vector<Known> known;
  std::vector<uint32_t> pack;
  uint32_t pack_version = 0;
  Switches said;
  LARGE_INTEGER freq, last = {}, now;
  QueryPerformanceFrequency(&freq);
  int look = 0;
  for (;; Sleep(kLookMs)) {
    dkrest::Sync();                                // 2027-01-02 (DRK-121, DRK-122): the engine layer's two waits
    Switches sw;
    sw.light = g_light != 0;
    sw.mid = g_mid != 0;
    sw.pack = std::clamp(g_pack, 0, kMostPack);
    sw.eco_fast = g_eco_fast != 0;
    const bool want_dump = g_dump != 0;
    if (!sw.Any() && !want_dump && known.empty()) continue;   // everything off and undone: asleep
    ++g_looks;
    if (look++ % kFindEvery == 0) Find(known);
    QueryPerformanceCounter(&now);
    const double wall_s = last.QuadPart ? static_cast<double>(now.QuadPart - last.QuadPart) / static_cast<double>(freq.QuadPart) : 0.0;
    last = now;
    uint32_t n[3] = {}, n_left = 0;
    float load[3] = {}, load_left = 0.0f;
    int heavy = 0;
    for (size_t i = 0; i < known.size();) {
      Known& k = known[i];
      uint64_t ran = 0;
      if (!Ran(k.handle, &ran)) {                 // the thread has ended
        CloseHandle(k.handle);
        known.erase(known.begin() + static_cast<std::ptrdiff_t>(i));
        continue;
      }
      if (k.kind_looks < kKindLooks) {
        ++k.kind_looks;
        k.kind = KindOf(k);
      }
      k.load = k.seen ? FastLoad(static_cast<double>(ran - k.ran) / kHundredNsPerS, wall_s, k.has.where == kSmallCores) : 0.0f;
      k.ran = ran;
      if (k.kind == kGame && k.seen) Step(k.sorted, k.load);
      k.seen = true;
      const int group = k.kind == kHelper ? kLight : k.sorted.group;
      if (k.kind == kForeign || k.kind == kExempt) {
        ++n_left;
        load_left += k.load;
      } else {
        ++n[group];
        load[group] += k.load;
        if (k.kind == kGame && group == kHeavy) ++heavy;
      }
      ++i;
    }
    std::vector<uint32_t> new_pack = PackSet(shape, sw.pack, heavy);
    if (new_pack != pack) {
      pack = std::move(new_pack);
      ++pack_version;
    }
    g_pack_places = static_cast<uint32_t>(pack.size());
    for (Known& k : known) {
      const Want want = WantFor(k.kind, k.sorted.group, sw, shape, !pack.empty());
      if (want != k.has || (want.where == kPackCores && k.has_pack != pack_version)) Give(k, want, shape, pack, pack_version);
    }
    for (int g = 0; g < 3; ++g) {
      g_n[g] = n[g];
      g_load[g] = load[g];
    }
    g_n_left = n_left;
    g_load_left = load_left;
    const bool changed = sw.light != said.light || sw.mid != said.mid || sw.pack != said.pack || sw.eco_fast != said.eco_fast;
    const bool dump_now = want_dump && wall_s > 0.0;   // the first look of a fresh start has no loads yet
    if (changed || dump_now) {
      REXGPU_INFO("[CORES] light={} mid={} pack={} ({} places) eco_fast={} | heavy {} ({:.2f} cores) mid {} ({:.2f}) light {} ({:.2f}) never touched {} ({:.2f}) | set {} failed {}",
                  sw.light, sw.mid, sw.pack, pack.size(), sw.eco_fast, n[kHeavy], load[kHeavy], n[kMid], load[kMid], n[kLight], load[kLight], n_left, load_left, g_sets, g_failed);
      said = sw;
    }
    if (dump_now) {
      Dump(known);
      g_dump = 0;
    }
    if (!sw.Any() && (!want_dump || dump_now)) {   // everything has just been undone above: let go of the threads
      for (Known& k : known) CloseHandle(k.handle);
      known.clear();
      last.QuadPart = 0;
      look = 0;
    }
  }
}

}  // namespace

namespace dkcores {

void ThisThreadIsAHelper() {
  const uint32_t tid = GetCurrentThreadId();
  for (auto& h : g_helpers) {
    uint32_t none = 0;
    if (h.load(std::memory_order_relaxed) == tid || h.compare_exchange_strong(none, tid)) return;
  }
}

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("cores.light", BRIDGE_I32, &g_light, 1, "DRK-115, heat: 1 = light threads go to the small cores and are marked efficient (0 = off, the default)");
  bridge_var("cores.mid", BRIDGE_I32, &g_mid, 1, "DRK-116, heat: 1 = threads that fit on a small core go there (0 = off, the default)");
  bridge_var("cores.pack", BRIDGE_I32, &g_pack, 1, "DRK-117, heat: the busy threads share both threads of this many fast cores (0 = off, the default)");
  bridge_var("cores.eco_fast", BRIDGE_I32, &g_eco_fast, 1, "DRK-118, heat: 1 = the busy threads are marked efficient and kept on the fast cores (0 = off, the default)");
  bridge_var("cores.dump", BRIDGE_I32, &g_dump, 1, "1 = write every thread with its load, kind and name to the log once");
  bridge_var("cores.may_act", BRIDGE_I32, &g_may_act, 0, "1 = this processor is big enough for the switches (6 cores and 8 logical at least)");
  bridge_var("cores.fast_cores", BRIDGE_I32, &g_fast_cores, 0, "fast cores of this processor");
  bridge_var("cores.small_cores", BRIDGE_I32, &g_small_cores, 0, "small cores of this processor");
  bridge_var("cores.logical", BRIDGE_I32, &g_logical, 0, "logical processors");
  bridge_var("cores.looks", BRIDGE_U32, &g_looks, 0, "looks the watcher took so far (it sleeps with every switch off)");
  bridge_var("cores.sets", BRIDGE_U32, &g_sets, 0, "times a thread was given something new");
  bridge_var("cores.failed", BRIDGE_U32, &g_failed, 0, "of those, times Windows did not take it");
  bridge_var("cores.pack_places", BRIDGE_U32, &g_pack_places, 0, "logical processors in the pack now (0 = no pack could be made)");
  bridge_var("cores.n_heavy", BRIDGE_U32, &g_n[kHeavy], 0, "busy threads of the game");
  bridge_var("cores.n_mid", BRIDGE_U32, &g_n[kMid], 0, "threads that fit on a small core");
  bridge_var("cores.n_light", BRIDGE_U32, &g_n[kLight], 0, "light threads, our helpers among them");
  bridge_var("cores.n_left", BRIDGE_U32, &g_n_left, 0, "threads never touched (the driver's, the headset's, sound)");
  bridge_var("cores.load_heavy", BRIDGE_F32, &g_load[kHeavy], 0, "the busy threads' load over the last second, in fast cores");
  bridge_var("cores.load_mid", BRIDGE_F32, &g_load[kMid], 0, "the same for the mid threads");
  bridge_var("cores.load_light", BRIDGE_F32, &g_load[kLight], 0, "the same for the light threads");
  bridge_var("cores.load_left", BRIDGE_F32, &g_load_left, 0, "the same for the threads never touched");
  static std::thread watcher(Watcher);
  watcher.detach();
}

}  // namespace dkcores
