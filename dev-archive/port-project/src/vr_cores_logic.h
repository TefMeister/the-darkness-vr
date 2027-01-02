// vr_cores_logic.h -- which thread may use which cores: the rules alone, no Windows in here (2027-01-02, DRK-099 / F-758,
// switches DRK-115 to DRK-118). Number test: tests/cores.
//
// Why: the game keeps the first thread of all six fast cores about half busy at their very top clock, and the top clock
// steps cost the most power for the least speed (a PC-wide limit of 4,800 MHz takes 27 W off for under 2 % of the frame
// rate, note 2027-01-01e). A program cannot set its own top clock. It can say which of its threads are background work
// (Windows then runs them the efficient way) and which cores each thread may use.
//
// A thread is one of four KINDS (who it is) and, when it is the game's, in one of three GROUPS (how busy it has been):
//   kForeign  not ours (the graphics driver, the headset's runtime, Windows' own pool): never touched
//   kExempt   ours but tied to the clock (sound, the screen's tick): never touched
//   kHelper   our own small helpers (file watchers, the bridge): always treated as light
//   kGame     the game's threads and the drawing layer's: sorted by load into light / mid / heavy
//
// THE RULE FOR EACH PROCESSOR SHAPE (Shape::may_act and Want() below):
//   under 6 cores or under 8 logical processors   nothing at all, whatever the switches say
//   one kind of core, 6 cores or more             marks only (light, eco_fast); cores are chosen only by `pack`, and that
//                                                 only where every core has two threads and one core stays free
//   two kinds of cores                            everything; the small cores take light and mid threads, heavy ones stay fast
// Only Windows' soft choice of cores is used (CPU sets), never a hard affinity mask.
#pragma once

#include <algorithm>
#include <cstdint>
#include <vector>

namespace dkcores {

// One logical processor as Windows lists it: its id for the calls, the core it sits on, its class (higher = faster).
struct Cpu {
  uint32_t id = 0;
  uint32_t core = 0;
  uint32_t eff = 0;
};

// Every number of the rules in one place.
struct Tuning {
  int min_cores = 6;             // fewer cores than this: do nothing
  int min_logical = 8;           // fewer logical processors than this: do nothing
  float light_below = 0.08f;     // a thread under this share of one fast core is light
  float heavy_from = 0.45f;      // from this share on a thread does not fit on a small core: heavy
  float heavy_leave = 0.36f;     // a heavy thread must fall under this to count as calmer (no flip-flop at the line)
  float small_per_fast = 0.60f;  // the work one small core does, in fast cores (its load is scaled by this before sorting)
  int calm_passes = 5;           // passes in a row under a line before a thread moves down a group; up is at once
  int pack_spare = 1;            // fast cores always left out of the pack
  int pack_room = 1;             // the pack has at least this many logical processors more than heavy threads
};

struct Shape {
  std::vector<uint32_t> fast, small;   // ids; fast sorted by core, then id
  std::vector<uint32_t> fast_core_of;  // for each entry of `fast`: its core
  int cores = 0, logical = 0, fast_cores = 0, small_cores = 0;
  bool two_kinds = false;   // fast and small cores
  bool fast_pairs = false;  // every fast core has two logical processors
  bool may_act = false;     // big enough for any of this
};

inline Shape ShapeOf(std::vector<Cpu> cpus, const Tuning& t = {}) {
  Shape s;
  s.logical = static_cast<int>(cpus.size());
  if (cpus.empty()) return s;
  std::sort(cpus.begin(), cpus.end(), [](const Cpu& a, const Cpu& b) { return a.core != b.core ? a.core < b.core : a.id < b.id; });
  uint32_t top = 0;
  for (const Cpu& c : cpus) top = std::max(top, c.eff);
  std::vector<uint32_t> all_cores, small_cores_seen;
  for (const Cpu& c : cpus) {
    if (std::find(all_cores.begin(), all_cores.end(), c.core) == all_cores.end()) all_cores.push_back(c.core);
    if (c.eff == top) {
      s.fast.push_back(c.id);
      s.fast_core_of.push_back(c.core);
    } else {
      s.small.push_back(c.id);
      if (std::find(small_cores_seen.begin(), small_cores_seen.end(), c.core) == small_cores_seen.end()) small_cores_seen.push_back(c.core);
    }
  }
  s.cores = static_cast<int>(all_cores.size());
  s.small_cores = static_cast<int>(small_cores_seen.size());
  s.fast_cores = s.cores - s.small_cores;
  s.two_kinds = !s.small.empty();
  s.fast_pairs = s.fast_cores > 0 && static_cast<int>(s.fast.size()) == 2 * s.fast_cores;
  s.may_act = s.cores >= t.min_cores && s.logical >= t.min_logical;
  return s;
}

// Both threads of the LAST `wanted` fast cores (core 0 is every other program's favourite and stays free), or nothing when
// the shape cannot carry a pack: no paired fast cores, no spare core left, or not enough room for the heavy threads.
inline std::vector<uint32_t> PackSet(const Shape& s, int wanted, int heavy_threads, const Tuning& t = {}) {
  std::vector<uint32_t> out;
  if (!s.may_act || wanted <= 0 || !s.fast_pairs) return out;
  const int most = s.fast_cores - t.pack_spare;
  int n = std::max(wanted, (heavy_threads + t.pack_room + 1) / 2);   // two logical processors a core
  if (most < 1 || n > most) return out;
  const size_t first = s.fast.size() - static_cast<size_t>(2 * n);
  out.assign(s.fast.begin() + static_cast<std::ptrdiff_t>(first), s.fast.end());
  return out;
}

enum Kind : int32_t { kForeign = 0, kExempt = 1, kHelper = 2, kGame = 3 };
enum Group : int32_t { kLight = 0, kMid = 1, kHeavy = 2 };

// A thread's place in the sorting. A new thread starts heavy: nothing is taken from it until it has shown it is calm.
struct Sorted {
  Group group = kHeavy;
  int calm = 0;
};

// One pass: `load` is the thread's share of one FAST core over the pass (a thread that ran on small cores: its share
// there times Tuning::small_per_fast). Up a group at once, down only after calm_passes in a row.
inline Group Step(Sorted& s, float load, const Tuning& t = {}) {
  const Group now = load >= t.heavy_from ? kHeavy : load >= t.light_below ? kMid : kLight;
  if (now > s.group) {
    s.group = now;
    s.calm = 0;
    return s.group;
  }
  const bool calmer = s.group == kHeavy ? load < t.heavy_leave : s.group == kMid ? load < t.light_below : false;
  if (!calmer) {
    s.calm = 0;
    return s.group;
  }
  if (++s.calm >= t.calm_passes) {
    s.group = static_cast<Group>(s.group - 1);   // one group at a time: heavy -> mid -> light
    s.calm = 0;
  }
  return s.group;
}

struct Switches {
  int32_t light = 0;     // DRK-115: light threads on the small cores, marked efficient
  int32_t mid = 0;       // DRK-116: threads that fit on a small core go there (not marked)
  int32_t pack = 0;      // DRK-117: the other threads on both threads of this many fast cores (0 = off)
  int32_t eco_fast = 0;  // DRK-118: the other threads marked efficient, kept on the fast cores
  bool Any() const { return light || mid || pack || eco_fast; }
};

enum Where : int32_t { kAnywhere = 0, kSmallCores = 1, kFastCores = 2, kPackCores = 3 };

struct Want {
  Where where = kAnywhere;
  bool eco = false;
  bool operator==(const Want& o) const { return where == o.where && eco == o.eco; }
  bool operator!=(const Want& o) const { return !(*this == o); }
};

// What one thread should be set to. `pack_ready` = PackSet() gave a set for the heavy threads there are now.
inline Want WantFor(Kind kind, Group group, const Switches& sw, const Shape& s, bool pack_ready) {
  Want w;
  if (!s.may_act || kind == kForeign || kind == kExempt) return w;
  if (kind == kHelper || group == kLight) {
    if (sw.light) {
      w.eco = true;
      w.where = s.two_kinds ? kSmallCores : kAnywhere;
    }
    return w;
  }
  if (group == kMid && sw.mid && s.two_kinds) {
    w.where = kSmallCores;
    return w;
  }
  // heavy, and mid threads that were not sent to the small cores: left roaming they would wake the cores outside the pack
  w.eco = sw.eco_fast != 0;
  if (sw.pack > 0 && pack_ready) {
    w.where = kPackCores;
  } else if (w.eco && s.two_kinds) {
    w.where = kFastCores;   // marked efficient, but not to be moved to a small core by it
  }
  return w;
}

// The share of one fast core a thread used: `ran_s` of processor time in `wall_s`, on small cores or not.
inline float FastLoad(double ran_s, double wall_s, bool on_small, const Tuning& t = {}) {
  if (wall_s <= 0.0) return 0.0f;
  const float share = static_cast<float>(ran_s / wall_s);
  return std::max(0.0f, on_small ? share * t.small_per_fast : share);
}

}  // namespace dkcores
