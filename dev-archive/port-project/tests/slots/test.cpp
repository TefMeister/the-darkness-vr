// Tests for vr_slots_logic.cpp (2026-12-25, DRK-063 / DRK-064). See README.txt.
#include <cstdio>
#include <cstring>
#include <string>

#include "../../src/vr_holster_logic.h"
#include "../../src/vr_slots_logic.h"

using namespace dkslot;
using dkcar::Item;
static int fails = 0;
static void Check(bool ok, const char* what) {
  std::printf("%s %s\n", ok ? "PASS" : "FAIL", what);
  if (!ok) ++fails;
}

constexpr int64_t kLong = 400;
constexpr int HIP = dkhol::kRightHip, RSH = dkhol::kRightShoulder, BACK = dkhol::kRightBack;

int main() {
  //            number mag rounds uid held
  Item bag[] = {{0, -1, 0, 1, true}, {1, 7, 3, 2, false}, {1, 8, 8, 3, false}, {1, 7, 7, 4, false}, {1, 12, 5, 5, false},
                {7, 40, 40, 6, false}, {21, 12, 12, 7, false}, {4, 30, 30, 8, false}};
  const int n = 8;
  dkcar::LastKinds last;

  std::printf("short and long\n");
  {
    Presser p;
    Check(p.Step({HIP, true, false, 0}, kLong).spot == HIP, "one gun at the spot: it comes at the press, no waiting");
    Check(p.Step({-1, false, false, 50}, kLong).spot == -1, "and nothing more when the grip is let go");
  }
  {
    Presser p;
    Check(p.Step({HIP, true, true, 0}, kLong).spot == -1, "two guns at the spot: the press alone decides nothing");
    Check(p.Step({-1, true, true, 390}, kLong).spot == -1, "still held after 0.39 s: nothing yet");
    const Press r = p.Step({-1, false, true, 395}, kLong);
    Check(r.spot == HIP && !r.is_long, "let go before 0.4 s: the short one");
    Check(p.Step({-1, false, true, 900}, kLong).spot == -1, "once only");
  }
  {
    Presser p;
    p.Step({BACK, true, true, 0}, kLong);
    const Press r = p.Step({-1, true, true, 400}, kLong);
    Check(r.spot == BACK && r.is_long, "held 0.4 s: the long one, while the grip is still held");
    Check(p.Step({-1, false, true, 600}, kLong).spot == -1, "letting go after it brings no short one too");
  }
  {
    Presser p;
    p.Step({HIP, true, true, 0}, kLong);
    p.Reset();
    Check(p.Step({-1, false, true, 100}, kLong).spot == -1, "a press forgotten (menu, tracking lost) never fires");
  }

  std::printf("what a slot gives\n");
  {
    Table t;
    Check(t.Find(Slot(HIP, false), bag, n, last) == 1 + 2, "untouched, the right hip gives a pistol: the fuller 1911, first carried");
    bag[0].held = false; bag[2].held = true; last.Note(bag, n); bag[2].held = false; bag[0].held = true;
    Check(t.Find(Slot(HIP, false), bag, n, last) == 2, "the .50 was in hand last: the untouched hip gives the .50");
    t.Place(Slot(HIP, true), 1, 8);
    Check(bag[t.Find(Slot(HIP, false), bag, n, last)].mag == 7, "the .50 has a slot of its own now: the untouched hip gives another pistol");
    Check(t.Find(Slot(HIP, true), bag, n, last) == 2, "and the hip's long slot gives the .50");
    Check(t.Find(Slot(RSH, false), bag, n, last) == -1, "an empty slot gives nothing");
  }
  {
    Table t;
    t.Place(Slot(RSH, false), 21, 12);
    t.Place(Slot(BACK, true), 7, 40);
    Check(t.Find(Slot(RSH, false), bag, n, last) == 6, "the combat shotgun put at the right shoulder comes out there");
    Check(t.Find(Slot(BACK, true), bag, n, last) == 5, "the Darkness Guns put at the right back come out there");
    bag[5].mag = 60;
    Check(t.Find(Slot(BACK, true), bag, n, last) == 5, "the Darkness Guns with another magazine size are still the Darkness Guns");
    bag[5].mag = 40;
    Check(t.Find(Slot(RSH, false), bag, 6, last) == -1, "the shotgun not carried: its slot gives nothing");
    Check(t.Find(Slot(RSH, false), bag, n, last) == 6, "and gives it again when one is found again");
  }

  std::printf("putting a gun in a slot\n");
  {
    Table t;
    Check(!t.Place(Slot(HIP, false), 0, -1), "the empty hands have no place in a holster");
    Check(!t.Place(-1, 21, 12) && !t.Place(kSlots, 21, 12), "no such slot: refused");
    t.Place(Slot(HIP, false), 4, 30);
    Check(t.Find(Slot(HIP, false), bag, n, last) == 7, "the SMG takes the hip's short slot");
    t.Place(Slot(HIP, false), 21, 12);
    Check(t.Find(Slot(HIP, false), bag, n, last) == 6 && t.SlotOf(4, 30) == -1, "the shotgun put over it: the SMG has no slot, it waits in the inventory");
    t.Place(Slot(RSH, true), 21, 12);
    Check(t.SlotOf(21, 12) == Slot(RSH, true) && t.Find(Slot(HIP, false), bag, n, last) == -1, "a gun lives in one slot: put elsewhere, the old one is empty");
    t.Place(Slot(HIP, false), 1, 7);
    t.Place(Slot(HIP, true), 1, 12);
    Check(t.SlotOf(1, 7) == Slot(HIP, false) && t.SlotOf(1, 12) == Slot(HIP, true) && t.SlotOf(1, 8) == -1,
          "two pistols at one hip, told apart; the third has none");
  }

  std::printf("the gun in hand at its own spot\n");
  {
    Table t;
    t.Place(Slot(HIP, true), 1, 8);
    Item held{1, 8, 8, 3, true};
    Check(t.LivesAt(HIP, held) && !t.LivesAt(RSH, held), "the .50 in hand lives at the right hip, not at the shoulder");
    Item other{1, 12, 5, 5, true};
    Check(t.LivesAt(HIP, other), "a pistol without a slot goes back into the untouched hip");
    t.Place(Slot(HIP, false), 1, 7);
    Check(!t.LivesAt(HIP, other), "not when both the hip's slots have their own gun");
    Item none{0, -1, 0, 1, true};
    Check(!t.LivesAt(HIP, none), "the empty hands live nowhere");
  }

  std::printf("kept between runs\n");
  {
    Table t;
    t.Place(Slot(HIP, false), 1, 7);
    t.Place(Slot(HIP, true), 1, 8);
    t.Place(Slot(BACK, false), 7, 40);
    const std::string text = t.Text();
    Table u;
    Check(u.Parse(text) && u.Text() == text, "written and read back: the same");
    Check(u.SlotOf(7, 40) == Slot(BACK, false) && u.SlotOf(1, 8) == Slot(HIP, true), "every gun in its slot");
    Table fresh;
    const std::string first = fresh.Text();
    Check(!u.Parse("") && !u.Parse("nonsense\nrhip.short = \nrhip.middle = 4 30\n"), "an empty or broken file is refused");
    Check(u.Text() == text, "and changes nothing");
    Table v;
    Check(v.Parse(first) && v.Text() == first, "the untouched table (any pistol at the right hip) reads back too");
    Check(v.Parse("rshoulder.short = 21 12\r\nlhip.long = 99 5\r\n") && v.SlotOf(21, 12) == Slot(RSH, false) && v.SlotOf(99, 5) == -1,
          "a number no gun has is left out, the good lines count (Windows line ends too)");
    Check(v.Parse("rshoulder.short = 21 12\nlhip.long = 21 12\n") && v.Find(Slot(RSH, false), bag, n, last) == -1 && v.SlotOf(21, 12) == Slot(dkhol::kLeftHip, true),
          "one gun named twice in the file: it still lives in one slot");
  }

  std::printf("a gun picked on the wheel, waiting for its place\n");
  {
    Waiting w;
    Check(!w.On(0, 10000), "nothing waits at the start");
    w.Set(21, 12, 1000);
    Check(w.On(1000, 10000) && w.On(10900, 10000) && w.number() == 21 && w.mag() == 12, "picked: it waits for a holster");
    Check(!w.On(11001, 10000), "ten seconds later it no longer does");
    w.Set(21, 12, 20000);
    w.Drop();
    Check(!w.On(20001, 10000), "a shot fired ends it");
    w.Set(0, -1, 30000);
    Check(!w.On(30001, 10000), "the empty hands never wait for a place");
  }
  std::printf("FAILS=%d\n", fails);
  return fails;
}
