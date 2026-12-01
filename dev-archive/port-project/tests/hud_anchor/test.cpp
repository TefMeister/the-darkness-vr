// Tests for vr_hud_anchor.cpp (2026-11-30). See README.txt.
#include <cmath>
#include <cstdio>

#include "../../src/vr_hud_anchor.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
}  // namespace

int main() {
  using namespace dkhud;
  AnchorSettings s;
  const float dt = 1.0f / 90.0f;
  {  // the default since 2026-12-01: follow all the time (Tefa: "smoothy just lag behind all the time")
    Check(s.hop_deg == 0.0f, "the default is the follow (no still zone)");
    Anchor a;
    a.Step(0.0f, dt, s);
    float y = a.Step(10.0f, dt, s);
    Check(y > 0.0f && y < 10.0f, "follow: a 10 degree turn moves the panel part of the way at once (no still zone)");
    float prev = y;
    bool smooth = true, behind = true;
    for (int i = 0; i < 90; ++i) {
      y = a.Step(10.0f, dt, s);
      if (y - prev > 1.0f || y < prev) smooth = false;
      if (y > 10.0f + 1e-4f) behind = false;
      prev = y;
    }
    Check(smooth && behind, "follow: it closes in steadily, under 1 degree a frame, never overshooting");
    Check(std::fabs(y - 10.0f) < 0.5f, "follow: within half a degree of a still head after 1 s");
    float lag = 0.0f;
    for (int i = 1; i <= 90; ++i) { const float h = 10.0f + 45.0f * i * dt; y = a.Step(h, dt, s); lag = h - y; }
    std::printf("  a steady 45 deg/s turn: the panel trails %.1f degrees\n", lag);
    Check(lag > 5.0f && lag < 20.0f, "follow: a steady turn leaves the panel trailing a little behind, not stuck");
    Anchor b;
    b.Step(170.0f, dt, s);
    for (int i = 0; i < 400; ++i) y = b.Step(-150.0f, dt, s);
    Check(std::fabs(WrapDeg(y - (-150.0f))) < 0.01f, "follow: across the back, the short way round");
  }
  s.hop_deg = 30.0f;   // the old hop, kept behind hud.hop > 0
  s.tau_s = 0.07f;
  {
    Anchor a;
    Check(std::fabs(a.Step(17.0f, dt, s) - 17.0f) < 1e-4f, "the first step puts the panel straight ahead");
    float y = 0;
    for (int i = 0; i < 90; ++i) y = a.Step(17.0f + 29.0f * i / 89.0f, dt, s);
    Check(std::fabs(y - 17.0f) < 1e-4f && !a.hopping(), "the head turns 29 degrees right: the panel stays put");
    y = a.Step(17.0f - 29.0f, dt, s);
    Check(std::fabs(y - 17.0f) < 1e-4f, "and 29 degrees left: still put");
  }
  {
    Anchor a;
    a.Step(0.0f, dt, s);
    float y = a.Step(31.0f, dt, s);
    Check(a.hopping() && y > 0.0f && y < 31.0f, "31 degrees right: the hop starts, part of the way in the first frame");
    int frames = 1;
    while (a.hopping() && frames < 200) { y = a.Step(31.0f, dt, s); ++frames; }
    std::printf("  the hop to a still head took %d frames (%.2f s)\n", frames, frames * dt);
    Check(!a.hopping() && std::fabs(y - 31.0f) < 1e-4f, "it locks exactly on the head");
    Check(frames * dt < 0.6f, "quickly: under 0.6 s");
    y = a.Step(31.0f + 25.0f, dt, s);
    Check(std::fabs(y - 31.0f) < 1e-4f && !a.hopping(), "locked again: a 25 degree turn moves nothing");
  }
  {
    Anchor a;
    a.Step(0.0f, dt, s);
    float prev = 0.0f, y = 0.0f;
    bool smooth = true;
    for (int i = 1; i <= 120; ++i) {   // a slow steady turn of 60 degrees a second
      y = a.Step(60.0f * i * dt, dt, s);
      if (std::fabs(y - prev) > 6.0f) smooth = false;
      prev = y;
    }
    Check(smooth, "a steady turn: the panel never jumps more than 6 degrees in a frame");
    Check(std::fabs(WrapDeg(120.0f * dt * 60.0f - y)) < 31.0f, "and it never trails more than 30 degrees behind for long");
  }
  {
    Anchor a;
    a.Step(170.0f, dt, s);
    float y = 0;
    for (int i = 0; i < 200; ++i) y = a.Step(-150.0f, dt, s);
    Check(std::fabs(WrapDeg(y - (-150.0f))) < 1e-3f, "across the back (170 -> -150): the short way round, locks on the head");
  }
  Check(std::fabs(WrapDeg(190.0f) - (-170.0f)) < 1e-4f && std::fabs(WrapDeg(-180.0f) - 180.0f) < 1e-4f, "WrapDeg");
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
