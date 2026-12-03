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
  Check(dkgive::Count() == 14, "the table has 14 names");
  Check(std::string(dkgive::Name(1)) == "weapon_ShgCombat" && std::string(dkgive::Name(4)) == "weapon_SMG", "names 1 and 4");
  Check(dkgive::Name(0) == nullptr && dkgive::Name(15) == nullptr && dkgive::Name(-3) == nullptr, "outside the table: none");

  std::vector<std::string> v = Parse("long");
  Check(v.size() == 5 && v[0] == "weapon_ShgCombat" && v[4] == "weapon_Tactical", "long = the five long guns, in order");
  v = Parse("all");
  Check(static_cast<int>(v.size()) == dkgive::Count(), "all = the whole table");
  v = Parse("3");
  Check(v.size() == 1 && v[0] == "Weapon_Automatic", "a number = that table entry");
  v = Parse("0,15,999,1234567890123");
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

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
