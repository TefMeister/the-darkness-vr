// Tests for vr_cores_logic.h (2027-01-02, DRK-099 / F-758). See README.txt.
#include <cstdio>
#include <vector>

#include "../../src/vr_cores_logic.h"

using namespace dkcores;

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}

// `fast` cores with `per_fast` threads each (class 1 when there are small cores too), then `small` cores of one thread.
std::vector<Cpu> Chip(int fast, int per_fast, int small) {
  std::vector<Cpu> out;
  uint32_t id = 256;   // Windows' ids do not start at 0
  for (int c = 0; c < fast; ++c)
    for (int t = 0; t < per_fast; ++t) out.push_back({id++, static_cast<uint32_t>(c), small ? 1u : 0u});
  for (int c = 0; c < small; ++c) out.push_back({id++, static_cast<uint32_t>(fast + c), 0u});
  return out;
}

bool Has(const std::vector<uint32_t>& v, uint32_t id) { return std::find(v.begin(), v.end(), id) != v.end(); }

void Shapes() {
  std::printf("shapes\n");
  const Shape k = ShapeOf(Chip(6, 2, 8));   // a 14600K
  Check(k.cores == 14 && k.logical == 20 && k.fast_cores == 6 && k.small_cores == 8, "14600K: 6 fast, 8 small, 20 logical");
  Check(k.two_kinds && k.fast_pairs && k.may_act, "14600K: two kinds, paired fast cores, may act");
  Check(k.fast.size() == 12 && k.small.size() == 8 && k.fast.front() == 256 && k.small.front() == 268, "14600K: the ids fall in the right lists");

  const Shape four = ShapeOf(Chip(4, 2, 0));
  Check(!four.may_act && !four.two_kinds, "4 cores / 8 threads: may not act");
  const Shape six_plain = ShapeOf(Chip(6, 1, 0));
  Check(!six_plain.may_act, "6 cores without second threads (6 logical): may not act");
  const Shape six = ShapeOf(Chip(6, 2, 0));
  Check(six.may_act && !six.two_kinds && six.fast_pairs && six.fast_cores == 6, "6 cores / 12 threads of one kind: may act, one kind");
  const Shape eight_plain = ShapeOf(Chip(8, 1, 0));
  Check(eight_plain.may_act && !eight_plain.fast_pairs, "8 cores without second threads: may act, no pairs");
  const Shape big = ShapeOf(Chip(8, 2, 8));
  Check(big.may_act && big.two_kinds && big.fast_cores == 8 && big.small_cores == 8, "8 fast + 8 small");
  const Shape few = ShapeOf(Chip(2, 2, 8));
  Check(few.may_act && few.two_kinds && few.fast_cores == 2, "2 fast + 8 small: may act");
  Check(!ShapeOf({}).may_act, "an empty list: may not act");

  // three classes (a chip with two sizes of small cores): only the top class is fast
  std::vector<Cpu> three = Chip(4, 2, 4);
  for (int i = 0; i < 4; ++i) three.push_back({900u + i, 20u + i, 0u});
  for (Cpu& c : three) if (c.id < 264) c.eff = 2;
  const Shape t = ShapeOf(three);
  Check(t.fast.size() == 8 && t.small.size() == 8 && t.fast_cores == 4, "three classes: only the top one is fast");
}

void Packs() {
  std::printf("the pack\n");
  const Shape k = ShapeOf(Chip(6, 2, 8));
  const auto p3 = PackSet(k, 3, 3);
  Check(p3.size() == 6 && !Has(p3, 256) && !Has(p3, 257) && Has(p3, 262) && Has(p3, 267), "14600K, 3 cores: both threads of the LAST three fast cores");
  Check(PackSet(k, 2, 3).size() == 4, "14600K, 2 cores for 3 heavy threads: 4 places, one to spare");
  Check(PackSet(k, 2, 4).size() == 6, "14600K, 2 cores asked but 4 heavy threads: grows to 3 cores");
  Check(PackSet(k, 2, 10).empty(), "14600K, 10 heavy threads: no pack (would need every fast core)");
  Check(PackSet(k, 5, 3).size() == 10, "14600K, 5 cores: the most there is (one stays free)");
  Check(PackSet(k, 6, 3).empty(), "14600K, 6 cores asked: no pack, one fast core must stay free");
  Check(PackSet(k, 0, 3).empty(), "pack 0: no pack");
  Check(PackSet(ShapeOf(Chip(4, 2, 0)), 2, 2).empty(), "4 cores: never a pack");
  Check(PackSet(ShapeOf(Chip(8, 1, 0)), 3, 3).empty(), "8 cores without second threads: never a pack");
  Check(PackSet(ShapeOf(Chip(8, 2, 0)), 3, 3).size() == 6, "8 cores / 16 threads of one kind: a pack of 3 cores");
  Check(PackSet(ShapeOf(Chip(2, 2, 8)), 1, 1).size() == 2, "2 fast + 8 small, one heavy thread: one core's pair");
  Check(PackSet(ShapeOf(Chip(2, 2, 8)), 1, 3).empty(), "2 fast + 8 small, three heavy threads: no pack");
}

void Sorting() {
  std::printf("sorting by load\n");
  const Tuning t;
  Sorted s;
  Check(s.group == kHeavy, "a new thread starts heavy");
  for (int i = 0; i < t.calm_passes - 1; ++i) Step(s, 0.01f);
  Check(s.group == kHeavy, "four calm passes: still heavy");
  Step(s, 0.01f);
  Check(s.group == kMid, "the fifth: mid (one group at a time)");
  for (int i = 0; i < t.calm_passes; ++i) Step(s, 0.01f);
  Check(s.group == kLight, "five more: light");
  Step(s, 0.20f);
  Check(s.group == kMid, "one busy pass: mid at once");
  Step(s, 0.90f);
  Check(s.group == kHeavy, "one full pass: heavy at once");
  for (int i = 0; i < 4; ++i) Step(s, 0.10f);
  Step(s, 0.50f);
  for (int i = 0; i < 4; ++i) Step(s, 0.10f);
  Check(s.group == kHeavy, "a busy pass in between starts the count again");
  for (int i = 0; i < 50; ++i) Step(s, 0.40f);
  Check(s.group == kHeavy, "0.40 for ever: stays heavy (between the two lines)");
  Sorted m{kMid, 0};
  for (int i = 0; i < 50; ++i) Step(m, 0.40f);
  Check(m.group == kMid, "0.40 for ever from mid: stays mid");
  // the flip-flop the scaling prevents: 0.35 of a fast core is 0.58 of a small one
  Sorted f{kMid, 0};
  for (int i = 0; i < 50; ++i) Step(f, FastLoad(0.58, 1.0, true));
  Check(f.group == kMid, "0.58 of a small core reads as 0.35 of a fast one: stays mid");
  Check(FastLoad(0.5, 1.0, false) == 0.5f && FastLoad(0.5, 0.0, false) == 0.0f && FastLoad(-1.0, 1.0, false) == 0.0f, "the load: plain, no time, never below 0");
}

void Wants() {
  std::printf("what each switch asks for\n");
  const Shape k = ShapeOf(Chip(6, 2, 8)), four = ShapeOf(Chip(4, 2, 0)), six = ShapeOf(Chip(6, 2, 0));
  const Want none;
  Switches all;
  all.light = all.mid = all.eco_fast = 1;
  all.pack = 3;
  for (int kind = kForeign; kind <= kGame; ++kind)
    for (int g = kLight; g <= kHeavy; ++g) {
      if (WantFor(static_cast<Kind>(kind), static_cast<Group>(g), Switches{}, k, true) != none) Check(false, "every switch off: nothing asked");
      if (WantFor(static_cast<Kind>(kind), static_cast<Group>(g), all, four, true) != none) Check(false, "4 cores: nothing asked, whatever the switches");
    }
  Check(true, "every switch off, and 4 cores with every switch on: nothing asked of any thread");
  Check(WantFor(kForeign, kLight, all, k, true) == none && WantFor(kExempt, kHeavy, all, k, true) == none, "foreign and exempt threads: never touched");

  Switches light;
  light.light = 1;
  Check(WantFor(kGame, kLight, light, k, false) == (Want{kSmallCores, true}), "light: a light game thread -> small cores, marked");
  Check(WantFor(kHelper, kHeavy, light, k, false) == (Want{kSmallCores, true}), "light: a helper is light whatever its load");
  Check(WantFor(kGame, kMid, light, k, false) == none && WantFor(kGame, kHeavy, light, k, false) == none, "light: mid and heavy untouched");
  Check(WantFor(kGame, kLight, light, six, false) == (Want{kAnywhere, true}), "light, one kind of core: marked only, no cores chosen");

  Switches mid;
  mid.mid = 1;
  Check(WantFor(kGame, kMid, mid, k, false) == (Want{kSmallCores, false}), "mid: a mid thread -> small cores, not marked");
  Check(WantFor(kGame, kHeavy, mid, k, false) == none && WantFor(kGame, kLight, mid, k, false) == none, "mid: heavy and light untouched");
  Check(WantFor(kGame, kMid, mid, six, false) == none, "mid, one kind of core: nothing");

  Switches pack;
  pack.pack = 3;
  Check(WantFor(kGame, kHeavy, pack, k, true) == (Want{kPackCores, false}), "pack: a heavy thread -> the pack");
  Check(WantFor(kGame, kMid, pack, k, true) == (Want{kPackCores, false}), "pack: a mid thread joins the pack when mid is off");
  Check(WantFor(kGame, kHeavy, pack, k, false) == none, "pack, but no set could be made: nothing");
  Check(WantFor(kGame, kLight, pack, k, true) == none, "pack: light threads untouched");
  pack.mid = 1;
  Check(WantFor(kGame, kMid, pack, k, true) == (Want{kSmallCores, false}), "pack + mid: the mid thread goes small instead");

  Switches eco;
  eco.eco_fast = 1;
  Check(WantFor(kGame, kHeavy, eco, k, false) == (Want{kFastCores, true}), "eco_fast: heavy -> marked, held on the fast cores");
  Check(WantFor(kGame, kHeavy, eco, six, false) == (Want{kAnywhere, true}), "eco_fast, one kind of core: marked only");
  eco.pack = 3;
  Check(WantFor(kGame, kHeavy, eco, k, true) == (Want{kPackCores, true}), "eco_fast + pack: marked, in the pack");
  Check(Switches{}.Any() == false && eco.Any(), "Any(): off and on");
}
}  // namespace

int main() {
  Shapes();
  Packs();
  Sorting();
  Wants();
  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
