// Tests for vr_shot_clock_logic.cpp (2026-12-28, DRK-039). See README.txt.
#include <cmath>
#include <cstdio>
#include <string>

#include "../../src/vr_shot_clock_logic.h"

namespace {
using namespace dkkick;
int g_fail = 0;
void Check(bool ok, const char* what) { std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what); g_fail += ok ? 0 : 1; }
bool Near(float a, float b, float tol = 1e-3f) { return std::fabs(a - b) <= tol; }
constexpr unsigned kGun = 25;
constexpr double kF = 1.0 / 60.0;
Said Fire(double seq, float frame, float slow = 0.0f) { Said s; s.fire = true; s.seq = seq; s.frame = frame; s.slow = slow; return s; }
}  // namespace

int main() {
  Guns g;
  const Keys& built = KeysFor(g, kGun);
  Check(Near(At(built, 2).back, 2.5f) && Near(At(built, 2).up, 0.6f) && Near(At(built, 2).pitch, 7.0f), "no file: Village's built-in kick, all of it at frame 2");
  Check(Near(At(built, 1).back, 1.25f) && Near(At(built, 6).pitch, 3.5f), "straight lines between keys");
  Check(Near(At(built, 10).back, 0) && Near(At(built, 50).back, 0), "past the last key the gun is back");

  const char* text = "{\"default\": {\"keys\": [[0,0,0,0],[4,1,0,2],[8,0,0,0]]}, \"25\": {\"keys\": [[30,0,0,0],[3,99,-99,99],[0,0,0,0]]}, \"26\": {}}";
  Check(Parse(text, &g), "kick.json parses");
  Check(Near(At(KeysFor(g, 25), 3).back, kBackMax) && Near(At(KeysFor(g, 25), 3).up, -kUpMax) && Near(At(KeysFor(g, 25), 3).pitch, kPitchMax), "a gun's own keys, sorted, held to the app's ends");
  Check(Near(At(KeysFor(g, 26), 4).back, 1.0f), "a gun reset in the app (no keys) uses default");
  Check(Near(Length(KeysFor(g, 25)), 32.0f) && Near(Length(built), kFramesMin), "the shot is long enough for its last key");
  Guns keep = g;
  Check(!Parse("{\"default\": {\"keys\": [[0,0", &g) && g.size() == keep.size(), "a half-written file is refused and changes nothing");
  Guns one;
  Check(Parse("{\"default\":{\"keys\":[[2,3,0,0]]}}", &one) && Near(At(KeysFor(one, 1), 2).back, 3.0f), "a single key counts on its own frame");

  Check(Near(Length(built, 24.0f), 26.0f) && Near(Length(built, 4.0f), kFramesMin), "and long enough for the gun's own slide to be home");

  {  // an ordinary shot
    Clock c;
    Check(c.Step(1.0, kGun, built).state == kIdle && !c.Step(1.0, kGun, built).in_shot, "nothing fired: idle, no kick");
    c.Shot(1.0, kGun);
    Now n = c.Step(1.0 + 2 * kF, kGun, built);
    Check(n.in_shot && n.state == kIdle && Near(n.frame, 2, 0.01f) && Near(n.kick.pitch, 7.0f, 0.05f), "two frames after a shot: the whole kick");
    Check(!c.Step(1.0 + 21 * kF, kGun, built).in_shot, "the shot ends by itself");
    c.Shot(2.0, 0);
    Check(!c.Step(2.0, 0, built).in_shot, "no gun in the hand: no shot");
  }
  {  // a burst
    Clock c;
    c.Shot(1.0, kGun);
    const Now a = c.Step(1.0 + 4 * kF, kGun, built);
    c.Shot(1.0 + 4 * kF, kGun);
    const Now b = c.Step(1.0 + 4 * kF, kGun, built);
    Check(Near(a.kick.back, b.kick.back) && a.kick.back > 1.0f, "a second shot during the kick starts where the gun is: no snap home");
    Check(Near(c.Step(1.0 + 6 * kF, kGun, built).kick.back, 2.5f, 0.02f), "and two frames on it is the plain kick, not the two added up");
  }
  {  // FIRE held
    Clock c;
    c.Say(Fire(1, 0), 1.0);
    Check(c.Step(1.0, kGun, built).state == kArmed, "FIRE: armed");
    c.Shot(1.1, kGun);
    Now n = c.Step(1.5, kGun, built);
    Check(n.state == kHeld && n.in_shot && Near(n.frame, 0), "the next shot is held on its first frame");
    c.Say(Fire(1, 2), 1.6);
    n = c.Step(9.0, kGun, built);
    Check(n.state == kHeld && Near(n.kick.pitch, 7.0f), "the slider's frame shows its kick, for as long as it is held");
    c.Shot(9.1, kGun);
    Check(c.Step(9.2, kGun, built).state == kHeld, "another round fired does not end the hold");
    c.Say(Fire(1, 500), 9.3);
    Check(Near(c.Step(9.3, kGun, built).frame, Length(built)), "a frame past the end is the last one");
    c.Say(Fire(1, 6), 9.4);
    c.Step(9.4, kGun, built);
    c.Say(Said{}, 10.0);
    n = c.Step(10.0 + 2 * kF, kGun, built);
    Check(n.state == kIdle && n.in_shot && Near(n.frame, 8, 0.02f), "LET GO: it runs out from the frame it stood on");
    Check(!c.Step(10.5, kGun, built).in_shot, "and is over");
    c.Shot(11.0, kGun);
    Check(c.Step(11.0, kGun, built).state == kIdle, "the shot after it is an ordinary one");
  }
  {  // held, armed again, the gun put away, the app gone
    Clock c;
    c.Say(Fire(1, 3), 1.0);
    c.Shot(1.0, kGun);
    c.Step(1.0, kGun, built);
    c.Say(Fire(2, 0), 2.0);
    Check(c.Step(2.0, kGun, built).state == kArmed, "FIRE again while held: armed for a new shot");
    c.Shot(2.5, kGun);
    Check(c.Step(2.5, kGun, built).state == kHeld, "which is held");
    Check(!c.Step(3.0, 0, built).in_shot && c.Step(3.0, 0, built).state == kIdle, "the gun put away ends the hold");
    c.Say(Fire(3, 0), 4.0);
    c.Say(Said{}, 6.0);
    c.Shot(6.1, kGun);
    Check(c.Step(6.1, kGun, built).state == kIdle, "the app gone while armed: nothing is held");
  }
  {  // PLAY SLOW
    Clock c;
    c.Say(Fire(1, 0, 20), 1.0);
    c.Shot(1.0, kGun);
    Now n = c.Step(1.0 + 10 * kF, kGun, built);
    Check(n.state == kSlow && Near(n.frame, 2, 0.01f), "PLAY SLOW at 20 %: ten frames of time are two of the shot");
    c.Shot(1.0 + 10 * kF, kGun);
    Check(Near(c.Step(1.0 + 15 * kF, kGun, built).frame, 3, 0.01f), "a burst's next round does not restart it");
    Check(c.Step(1.0 + 101 * kF, kGun, built).state == kIdle, "it ends by itself");
  }
  {  // PLAY SLOW with the whole game slowed: now_s crawls, the clock keeps its pace
    Clock c;
    Said s = Fire(1, 0, 20);
    s.whole = true;
    c.Say(s, 1.0);
    c.Shot(1.0, kGun);
    const Now n = c.Step(1.0 + 2 * kF, kGun, built);
    Check(n.state == kSlow && Near(n.frame, 2, 0.01f), "the game's time slowed: two frames of its time are two of the shot");
    Check(Near(c.Step(1.0 + 22 * kF, kGun, built, 24.0f).frame, 22, 0.02f), "a gun whose slide needs 24 frames is still in its shot at 22");
  }
  {  // the kick laid on the gun, and taken off for the shot's line
    Pose aimed{{10, 20, 30}, {{0, 1, 0}, {-1, 0, 0}, {0, 0, 1}}};   // right = +y, back = -x (the muzzle to +x), up = +z
    Pose kicked = aimed;
    Lay({2.0f, 1.0f, 10.0f}, 0.4f, &kicked);
    Check(Near(kicked.pt[0], 10 - 0.8f) && Near(kicked.pt[2], 30.4f) && Near(kicked.pt[1], 20), "the grip goes 2 cm back and 1 cm up");
    Check(-kicked.ax[1][2] > 0.17f && -kicked.ax[1][0] > 0.98f && kicked.ax[2][0] < -0.17f, "the muzzle tips up, the gun's top toward the player");
    float d[3] = {-kicked.ax[1][0], -kicked.ax[1][1], -kicked.ax[1][2]};
    UndoDir(aimed, kicked, d);
    Check(Near(d[0], 1) && Near(d[1], 0) && Near(d[2], 0), "the shot's direction is the aimed barrel again");
    float m[3];
    for (int i = 0; i < 3; ++i) m[i] = kicked.pt[i] - 6.0f * kicked.ax[1][i] + 1.0f * kicked.ax[2][i];
    UndoPoint(aimed, kicked, m);
    Check(Near(m[0], 16) && Near(m[1], 20) && Near(m[2], 31), "and it starts at the aimed muzzle");
  }
  std::printf("FAILS=%d\n", g_fail);
  return g_fail ? 1 : 0;
}
