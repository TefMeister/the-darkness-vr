// Tests for vr_give_logic.cpp (2026-12-03). See README.txt.
#include <cstdio>
#include <string>
#include <vector>

#include "../../src/vr_give_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
}  // namespace

int main() {
  using dkgive::Parse;
  Check(dkgive::Count() == 19, "the table has 19 names");
  Check(std::string(dkgive::Name(15)) == "weapon_gun_50cal" && std::string(dkgive::Name(18)) == "weapon_ww1_rifle_01",
        "the .50 is 15 and the WW1 rifle 18");
  Check(std::string(dkgive::Name(1)) == "weapon_ShgCombat" && std::string(dkgive::Name(4)) == "weapon_SMG", "names 1 and 4");
  Check(dkgive::Name(0) == nullptr && dkgive::Name(20) == nullptr && dkgive::Name(-3) == nullptr, "outside the table: none");

  std::vector<std::string> v = Parse("long");
  Check(v.size() == 5 && v[0] == "weapon_ShgCombat" && v[4] == "weapon_Tactical", "long = the five long guns, in order");
  v = Parse("all");
  Check(static_cast<int>(v.size()) == dkgive::Count(), "all = the whole table");
  v = Parse("3");
  Check(v.size() == 1 && v[0] == "Weapon_Automatic", "a number = that table entry");
  v = Parse("0,20,999,1234567890123");
  Check(v.empty(), "numbers outside the table are dropped");
  v = Parse("weapon_Custom_9");
  Check(v.size() == 1 && v[0] == "weapon_Custom_9", "a name passes as it is");
  v = Parse("long, 4 weapon_SMG;weapon_x");
  Check(v.size() == 6 && v[5] == "weapon_x", "a mix: no doubles, commas, spaces and semicolons");
  v = Parse("bad-name,we\"apon,../x,");
  Check(v.empty(), "names with other characters are dropped");
  v = Parse(std::string(64, 'a'));
  Check(v.empty(), "a 64-letter name is dropped");
  v = Parse(std::string(63, 'a'));
  Check(v.size() == 1, "a 63-letter name passes");
  Check(Parse("").empty() && Parse(" , ;").empty(), "nothing asked = nothing");
  Check(!dkgive::SafeName("") && dkgive::SafeName("a_1") && !dkgive::SafeName("a b"), "SafeName");

  dkgive::Queue q;
  std::string n;
  Check(!q.Next(1000, 250, &n) && q.Waiting() == 0, "an empty queue gives nothing");
  q.Push(Parse("long"));
  q.HoldUntil(5000);
  Check(!q.Next(4999, 250, &n) && q.Waiting() == 5, "held until its start time");
  Check(q.Next(5000, 250, &n) && n == "weapon_ShgCombat" && q.Waiting() == 4, "the first at the start time");
  Check(!q.Next(5100, 250, &n), "not a second one inside the gap");
  Check(q.Next(5250, 250, &n) && n == "weapon_ShgRiot", "the second after the gap");
  int got = 2;
  for (int64_t t = 5500; t < 9000; t += 250) if (q.Next(t, 250, &n)) ++got;
  Check(got == 5 && q.Waiting() == 0, "all five, then nothing more");
  q.Push({"weapon_SMG"});
  Check(q.Waiting() == 1 && q.Next(10000, 250, &n) && n == "weapon_SMG" && q.Waiting() == 0, "a later push starts a fresh list");

  // 2026-12-03 (b074): the first DK_GIVE run queued 4654 names: two player characters (Jackie and the game's drawn
  // copy) take turns at the tick, and each turn read as "a new character". Once per key, and a capped queue.
  dkgive::Once once;
  Check(once.First(0xA0) && !once.First(0xA0), "a key is first only once");
  Check(once.First(0xB0) && !once.First(0xA0) && !once.First(0xB0), "two keys taking turns: each first once, then never");
  Check(!once.First(0u), "key 0 (no inventory) is never first");
  once.Clear();
  Check(once.First(0xA0), "after a clear (out of the level) a key is first again");
  dkgive::Once full;
  for (uint32_t k = 1; k <= 40; ++k) full.First(k);
  Check(!full.First(40) && full.First(41), "many keys: the newest are still remembered");
  dkgive::Queue big;
  for (int k = 0; k < 100; ++k) big.Push(Parse("long"));
  Check(big.Waiting() == dkgive::kMaxWaiting, "the queue never holds more than kMaxWaiting");

  // 2026-12-03 (b075): the two Jackies take turns at the tick (A, B, A, B ..); each gets the whole list.
  dkgive::Queue two;
  two.Push(Parse("long"), 0xA0);
  two.Push(Parse("long"), 0xB0);
  int to_a = 0, to_b = 0, wrong = 0;
  for (int t = 0; t < 400; ++t) {
    const uint32_t key = (t % 2 == 0) ? 0xA0u : 0xB0u;
    std::string got_name;
    if (two.Next(1000 + t * 50, 250, key, &got_name)) {
      (key == 0xA0u ? to_a : to_b) += 1;
      if (got_name.empty()) ++wrong;
    }
  }
  Check(to_a == 5 && to_b == 5 && wrong == 0 && two.Waiting() == 0, "two characters taking turns: five to each, all given");
  dkgive::Queue one;
  one.Push({"weapon_SMG"}, 0xA0);
  Check(!one.Next(5000, 250, 0xB0, &n) && one.Waiting() == 1, "a name for A is not handed to B");
  Check(one.Next(5000, 250, 0xA0, &n) && n == "weapon_SMG", "... it waits for A's tick");
  {
    dkgive::Queue mix;   // 2026-12-22: a name for a character that never ticks again
    mix.Push({"weapon_SMG"}, 0xA0);
    mix.Push({"weapon_Tactical"}, 0xB0);
    Check(mix.Next(5000, 250, 0xB0, &n) && n == "weapon_Tactical" && mix.Waiting() == 1, "B's name is not held back by A's ahead of it");
    Check(!mix.Next(6000, 250, 0xB0, &n) && mix.Waiting() == 1, "A's name still waits a while");
    Check(!mix.Next(5000 + dkgive::kStaleMs + 1, 250, 0xB0, &n) && mix.Waiting() == 0, "... and is dropped when A does not come");
  }
  dkgive::Queue any;
  any.Push({"weapon_SMG"});
  Check(any.Next(5000, 250, 0xB0, &n), "target 0: any character's tick");

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
