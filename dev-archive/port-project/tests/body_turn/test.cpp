// Tests for vr_body_turn_logic.cpp (2026-12-07, DRK-028). A pretend game: it turns at the stick's push times a full
// rate, and walks along its camera's right / forward at the left stick's push. No game, no SDK. See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_body_turn_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
bool g_walk = false;   // DRK-082: the player's left stick is walking
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
constexpr float kPi = 3.14159265f;
constexpr float kDt = 1.0f / 60.0f;

struct Game {
  float yaw = 30.0f;        // degrees, atan2(fx, fy)
  float pos[3] = {100.0f, 200.0f, 50.0f};
  float rate = 150.0f;      // degrees a second at a full stick (the logic starts by guessing 180)
  float walk = 120.0f;      // world units a second at a full stick
  void Fwd(float f[2], float r[2]) const {
    const float a = yaw * kPi / 180.0f;
    f[0] = std::sin(a); f[1] = std::cos(a);   // atan2(fx, fy) = yaw
    r[0] = std::cos(a); r[1] = -std::sin(a);  // turning right grows the yaw: right = fwd turned a quarter that way
  }
  void Play(const dkbt::Out& o, float user_rx) {
    yaw = dkbt::Wrap(yaw + (o.rx + user_rx) * rate * kDt);
    float f[2], r[2];
    Fwd(f, r);
    for (int i = 0; i < 2; ++i) pos[i] += (o.lx * r[i] + o.ly * f[i]) * walk * kDt;
  }
};

dkbt::In Make(const Game& g, const dkbt::Body& b, float head_room_deg, float neck_x, float neck_z, bool user_turn) {
  dkbt::In in{};
  in.dt = kDt;
  in.in_level = true;
  in.game_yaw_deg = g.yaw;
  for (int i = 0; i < 3; ++i) in.game_pos[i] = g.pos[i];
  g.Fwd(in.fwd, in.right);
  in.head_ok = true;
  in.head_off_deg = dkbt::Wrap(head_room_deg - b.Turned());   // the turned-back head (vr_xr_head.cpp)
  in.neck[0] = neck_x;
  in.neck[1] = neck_z;
  in.user_turn = user_turn;
  in.user_walk = g_walk;
  return in;
}
}  // namespace

int main() {
  dkbt::Settings s;
  std::printf("the turn\n");
  {
    Game g;
    dkbt::Body b;
    const float view0 = g.yaw + 20.0f;
    int pushed = 0;
    for (int i = 0; i < 60; ++i) { const dkbt::Out o = b.Step(Make(g, b, 20.0f, 0, 0, false), s); g.Play(o, 0); pushed += o.rx != 0.0f; }
    Check(pushed == 0, "head 20 degrees off (inside the dead zone): the body stays");
    Check(std::fabs(g.yaw + dkbt::Wrap(20.0f - b.Turned()) - view0) < 0.01f, "  and the view is where the head looks");
  }
  {
    Game g;
    dkbt::Body b;
    const float view0 = g.yaw + 80.0f;
    float worst_view = 0.0f;
    int frames = 0;
    for (; frames < 180; ++frames) {
      const dkbt::Out o = b.Step(Make(g, b, 80.0f, 0, 0, false), s);
      g.Play(o, 0);
      const float view = g.yaw + dkbt::Wrap(80.0f - b.Turned());
      // the room's turn is counted one step late (the game turns after the logic): that frame's turn shows
      const float err = std::fabs(dkbt::Wrap(view - view0));
      if (frames > 0 && err > worst_view) worst_view = err;
      if (!o.following && frames > 5) break;
    }
    // one more step books the last frame's turn
    b.Step(Make(g, b, 80.0f, 0, 0, false), s);
    const float off = dkbt::Wrap(80.0f - b.Turned());
    std::printf("    (head 80: caught up in %d frames, %.2f s; left off %.2f deg; learned rate %.0f; view moved at most %.2f deg in a frame)\n",
                frames, frames * kDt, off, b.Rate(), worst_view);
    Check(std::fabs(off) < s.stop_deg + 1.0f, "head 80 degrees off (past the 70 of standing still): the body turns all the way to the head");
    Check(frames * kDt < 1.0f, "  within a second (lag 0.18 s, the push saturates at a full stick)");
    Check(std::fabs(dkbt::Wrap(g.yaw + off - view0)) < 0.01f, "  the view ends where it started (the room took the turn)");
    Check(worst_view < 3.5f, "  and never strays more than one frame's turn on the way");
    Check(b.Rate() > 140.0f && b.Rate() < 160.0f, "  the game's turn rate is learned (150 a second at full stick)");
  }
  {
    Game g;
    dkbt::Body b;
    for (int i = 0; i < 120; ++i) { const dkbt::Out o = b.Step(Make(g, b, -90.0f, 0, 0, false), s); g.Play(o, 0); }
    Check(std::fabs(dkbt::Wrap(-90.0f - b.Turned())) < s.stop_deg + 1.0f, "head 90 degrees LEFT: the body turns left all the way");
  }
  {
    Game g;
    dkbt::Body b;
    const float yaw0 = g.yaw;
    int pushed = 0;
    for (int i = 0; i < 60; ++i) { const dkbt::Out o = b.Step(Make(g, b, 60.0f, 0, 0, true), s); g.Play(o, 0.5f); pushed += o.rx != 0.0f; }
    Check(pushed == 0 && b.Turned() == 0.0f, "the player's own stick turn: no push, the room does not take it");
    Check(std::fabs(dkbt::Wrap(g.yaw - yaw0) - 75.0f) < 0.5f, "  the view turns with the stick as before (0.5 x 150 for 1 s)");
  }
  std::printf("the step\n");
  {
    Game g;
    dkbt::Body b;
    for (int i = 0; i < 10; ++i) b.Step(Make(g, b, 0, 0, 0, false), s);
    float f0[2], r0[2];
    g.Fwd(f0, r0);
    const float p0[2] = {g.pos[0], g.pos[1]};
    bool small_moved = false;
    for (int i = 0; i < 30; ++i) { const dkbt::Out o = b.Step(Make(g, b, 0, 0.10f, 0, false), s); g.Play(o, 0); small_moved |= o.lx != 0 || o.ly != 0; }
    Check(!small_moved, "the neck 10 cm to the right (inside 12): no step");
    bool pushed = false, first_right = false;
    int frames = 0;
    for (; frames < 200; ++frames) {
      const dkbt::Out o = b.Step(Make(g, b, 0, 0.30f, 0, false), s);
      if (o.stepping && !pushed) { pushed = true; first_right = o.lx > 0.39f && std::fabs(o.ly) < 0.01f; }
      g.Play(o, 0);
      if (pushed && !o.stepping) break;
    }
    const float moved_r = ((g.pos[0] - p0[0]) * r0[0] + (g.pos[1] - p0[1]) * r0[1]) / s.units_per_m;
    std::printf("    (step: %d frames; Jackie went %.3f m right; the neck is %.3f m from the anchor)\n", frames, moved_r, b.StepOff());
    Check(pushed && first_right, "the neck 30 cm to the right: the left stick pushes right (0.4)");
    Check(moved_r > 0.22f && moved_r < 0.30f, "  Jackie walks right until within 6 cm of the neck");
    Check(frames * kDt < 1.5f, "  and stops by itself (did not give up)");
  }
  {
    Game g;
    dkbt::Body b;
    // turn the body 90 right first (head 90 right), then step to the ROOM's right: that is the body's forward now
    for (int i = 0; i < 120; ++i) { const dkbt::Out o = b.Step(Make(g, b, 90.0f, 0, 0, false), s); g.Play(o, 0); }
    float f0[2], r0[2];
    g.Fwd(f0, r0);
    const float p0[2] = {g.pos[0], g.pos[1]};
    bool fwd_push = false;
    for (int i = 0; i < 120; ++i) {
      const dkbt::Out o = b.Step(Make(g, b, 90.0f, 0.30f, 0, false), s);
      if (o.stepping && !fwd_push) fwd_push = o.ly > 0.15f && std::fabs(o.lx) < 0.05f;
      g.Play(o, 0);
    }
    const float moved_f = ((g.pos[0] - p0[0]) * f0[0] + (g.pos[1] - p0[1]) * f0[1]) / s.units_per_m;
    std::printf("    (turned %.1f; Jackie went %.3f m forward)\n", b.Turned(), moved_f);
    Check(fwd_push, "body turned 90 right, a step to the room's right: the push is forward");
    Check(moved_f > 0.2f, "  and Jackie walks forward");
  }
  {
    Game g;
    dkbt::Body b;
    for (int i = 0; i < 10; ++i) b.Step(Make(g, b, 0, 0, 0, false), s);
    int frames = 0;
    bool gave_up = false;
    Game stuck = g;
    stuck.walk = 0.0f;   // a wall: the game does not move him
    for (; frames < 200; ++frames) {
      const dkbt::Out o = b.Step(Make(stuck, b, 0, 0, -0.40f, false), s);
      stuck.Play(o, 0);
      if (frames > 2 && !o.stepping) { gave_up = true; break; }
    }
    Check(gave_up && std::fabs(frames * kDt - s.give_up_s) < 0.1f, "a step into a wall gives up after 1.5 s");
    const dkbt::Out o = b.Step(Make(stuck, b, 0, 0, -0.40f, false), s);
    Check(!o.stepping, "  and the anchor came to the neck (no new step at once)");
  }
  {
    dkbt::Body b;
    Game g;
    dkbt::In in = Make(g, b, 0, 0.5f, 0, false);
    in.in_level = false;
    const dkbt::Out o = b.Step(in, s);
    Check(o.rx == 0 && o.lx == 0 && o.ly == 0, "not in a level: nothing is pushed");
  }
  std::printf("standing still and walking (DRK-082)\n");
  {
    Game g;
    dkbt::Body b;
    int pushed = 0;
    for (int i = 0; i < 120; ++i) { const dkbt::Out o = b.Step(Make(g, b, 60.0f, 0, 0, false), s); g.Play(o, 0); pushed += o.rx != 0.0f; }
    Check(pushed == 0 && b.Turned() == 0.0f, "standing still, head 60 degrees off: the body stays (a look at the snakes)");
    g_walk = true;
    int frames = 0;
    for (; frames < 180; ++frames) {
      const dkbt::Out o = b.Step(Make(g, b, 60.0f, 0, 0, false), s);
      g.Play(o, 0);
      if (!o.following && frames > 5) break;
    }
    b.Step(Make(g, b, 60.0f, 0, 0, false), s);
    g_walk = false;
    Check(std::fabs(dkbt::Wrap(60.0f - b.Turned())) < s.stop_deg + 1.0f, "then walking: the body turns all the way to the head");
    Check(frames * kDt < 0.6f, "  quickly (60 degrees in under 0.6 s at the pretend game's 150 a second)");
  }
  {
    Game g;
    dkbt::Body b;
    g_walk = true;
    int pushed = 0;
    for (int i = 0; i < 60; ++i) { const dkbt::Out o = b.Step(Make(g, b, 5.0f, 0, 0, false), s); g.Play(o, 0); pushed += o.rx != 0.0f; }
    Check(pushed == 0, "walking, head 5 degrees off (inside the walking dead zone of 8): no push");
    for (int i = 0; i < 60; ++i) { const dkbt::Out o = b.Step(Make(g, b, 20.0f, 0, 0, false), s); g.Play(o, 0); }
    g_walk = false;
    Check(std::fabs(dkbt::Wrap(20.0f - b.Turned())) < s.stop_deg + 1.0f, "walking, head 20 degrees off: the body follows (standing it would stay)");
  }
  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
