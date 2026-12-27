// Tests for vr_mono_logic.h (2026-12-27, DRK-073 stage 1). See README.txt.
#include <cstdio>

#include "../../src/vr_mono_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
constexpr unsigned kMirror = (512u << 16) | 512u;
}  // namespace

int main() {
  using namespace dkmono;
  Settings on;
  on.on = true;
  {
    Pairs p;
    Check(p.Play(0, 100, on) == 0, "the first eye draws everything");
    Check(p.Play(1, 101, on) == kMirror, "the second eye right after it: the side picture is left out");
    Check(p.Play(1, 101, on) == kMirror, "the same packet played again (the game's extra pass): the same answer");
    Check(p.Play(0, 102, on) == 0, "the next pair's first eye draws everything again");
    Check(p.Play(1, 103, on) == kMirror, "and its second eye leaves it out");
  }
  {
    Pairs p;
    Check(p.Play(1, 101, on) == 0, "a second eye with nothing before it: drawn in full");
    p.Play(0, 102, on);
    Check(p.Play(1, 105, on) == 0, "the first eye's partner was dropped (the sequence jumps): drawn in full");
    p.Play(0, 106, on);
    p.Play(-1, 0, on);
    Check(p.Play(1, 107, on) == 0, "a filler played in between: drawn in full");
    p.Play(1, 109, on);
    Check(p.Play(1, 109, on) == 0, "a second eye after a second eye: drawn in full, also when played twice");
  }
  {
    Pairs p;
    Settings off;
    p.Play(0, 100, off);
    Check(p.Play(1, 101, off) == 0, "switched off: nothing is ever left out");
    Check(p.Play(1, 101, on) == kMirror, "switched on in the middle of a pair: from that frame");
    Settings other = on;
    other.size = 256;
    p.Play(0, 102, other);
    Check(p.Play(1, 103, other) == 256, "the size is the setting's");
    other.size = 0;
    p.Play(0, 104, other);
    Check(p.Play(1, 105, other) == 0, "size 0: nothing");
  }
  {   // b113: the picture for every second pair only
    Pairs p;
    Settings two = on;
    two.every = 2;
    int full = 0, left_out = 0;
    unsigned first = 0;
    for (unsigned k = 0; k < 8; ++k) {
      const unsigned a = p.Play(0, 200 + 2 * k, two), b = p.Play(1, 201 + 2 * k, two);
      if (k == 0) first = a;
      full += a == 0 ? 1 : 0;
      left_out += b == kMirror ? 1 : 0;
    }
    Check(first == 0, "every second pair: the very first frame draws the picture (nothing is kept yet)");
    Check(full == 4 || full == 5, "then the first eye draws it for every second pair");
    Check(left_out == 8, "and the second eye never does");
    p.Play(-1, 0, two);
    Check(p.Play(0, 300, two) == 0, "after a loading screen the next first eye draws it, whatever the count");
    Pairs q;
    Check(q.Play(1, 401, two) == 0, "a second eye before any full frame: drawn in full (no picture to read)");
  }
  {   // b114: the game's side (the side views not BUILT)
    Builds b;
    Check(!b.Skip(0, 10, true, on), "game side: the first eye builds its side views");
    b.Built(10, true);
    Check(b.Skip(1, 11, true, on), "game side: the second eye right after a first eye that built them leaves them out");
    Check(b.Skip(1, 11, true, on), "game side: a second call for the same packet (another scene) gets the same answer");
    Check(!b.Skip(0, 12, true, on), "game side: the next first eye builds again");
    b.Built(12, false);
    Check(!b.Skip(1, 13, true, on), "game side: the first eye built nothing (no water in sight): the second eye runs the game's own function");
    b.Skip(0, 14, true, on);
    b.Built(14, true);
    Check(!b.Skip(1, 16, true, on), "game side: a packet missing in between: the second eye builds");
    b.Skip(0, 18, true, on);
    b.Built(18, true);
    Check(!b.Skip(1, 19, false, on), "game side: nothing built has been played since a loading screen: the second eye builds");
    b.Skip(0, 20, true, on);
    b.Built(20, true);
    Settings off;
    Check(!b.Skip(1, 21, true, off), "game side: switched off: everything is built");
    b.Skip(1, 31, true, on);
    Check(!b.Skip(1, 32, true, on), "game side: a second eye after a second eye builds");
    b.Skip(0, 40, true, on);
    b.Built(41, true);
    Check(!b.Skip(1, 41, true, on), "game side: a built note for another packet does not count for this one");
  }
  {   // b114 with every second pair
    Builds b;
    Settings two = on;
    two.every = 2;
    int first_built = 0, second_left_out = 0;
    for (unsigned k = 0; k < 8; ++k) {
      const bool a = b.Skip(0, 500 + 2 * k, true, two);
      if (!a) { b.Built(500 + 2 * k, true); ++first_built; }
      second_left_out += b.Skip(1, 501 + 2 * k, true, two) ? 1 : 0;
    }
    Check(first_built == 4, "game side, every second pair: the first eye builds for every second pair");
    Check(second_left_out == 8, "game side, every second pair: the second eye never builds");
    Builds c;
    Check(!c.Skip(0, 601, false, two) && !c.Skip(0, 603, false, two), "game side, every second pair: nothing played yet: every first eye builds");
  }
  Check(Tag(0) != 0 && Tag(5) != Tag(5 + kSlots), "a slot's tag tells a frame from the one that reuses the slot");
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
