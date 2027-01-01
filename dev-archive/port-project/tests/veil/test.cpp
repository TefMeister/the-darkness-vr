// Tests for vr_veil_logic.h (2027-01-01, DRK-105). See README.txt. With a folder as its argument it also writes
// veil_full.bmp and veil_half.bmp there (over a bright checker, so the see-through parts show) to look at.
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "../../src/vr_veil_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
int Alpha(const std::vector<uint8_t>& px, int side, int x, int y) { return px[(static_cast<size_t>(y) * side + x) * 4 + 3]; }

void WriteBmp(const std::string& path, const std::vector<uint8_t>& px, int side) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return;
  const int row = side * 3, pad = (4 - row % 4) % 4, size = 54 + (row + pad) * side;
  unsigned char h[54] = {'B', 'M'};
  auto put = [&](int at, int v) { h[at] = v & 255; h[at + 1] = (v >> 8) & 255; h[at + 2] = (v >> 16) & 255; h[at + 3] = (v >> 24) & 255; };
  put(2, size); put(10, 54); put(14, 40); put(18, side); put(22, side);
  h[26] = 1; h[28] = 24;
  std::fwrite(h, 1, 54, f);
  const unsigned char zero[3] = {0, 0, 0};
  for (int y = side - 1; y >= 0; --y) {
    for (int x = 0; x < side; ++x) {
      const uint8_t* p = px.data() + (static_cast<size_t>(y) * side + x) * 4;
      const int back = ((x / 32 + y / 32) & 1) ? 230 : 170;   // a bright checker behind it
      const int k = 255 - p[3];
      const unsigned char bgr[3] = {static_cast<unsigned char>(p[2] + back * k / 255), static_cast<unsigned char>(p[1] + back * k / 255),
                                    static_cast<unsigned char>(p[0] + back * k / 255)};
      std::fwrite(bgr, 1, 3, f);
    }
    std::fwrite(zero, 1, pad, f);
  }
  std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
  using namespace dkveil;
  {  // the fade's levels
    Check(LevelFor(0.0f) == 0 && LevelFor(-1.0f) == 0 && LevelFor(0.0005f) == 0, "no amount = hidden");
    Check(LevelFor(0.01f) == 1, "the smallest amount shows at the first strength");
    Check(LevelFor(1.0f) == kLevels && LevelFor(5.0f) == kLevels, "a full amount (or more) = full strength");
    bool up = true;
    for (int i = 1; i <= 100; ++i) up = up && LevelFor(i / 100.0f) >= LevelFor((i - 1) / 100.0f);
    Check(up, "the strength never drops while the amount rises");
    Check(std::fabs(ScaleFor(1.0f, 1.7f) - 1.0f) < 1e-5f && std::fabs(ScaleFor(0.0f, 1.7f) - 1.7f) < 1e-5f, "it comes in from 1.7 times its size to its own");
    Check(ScaleFor(0.5f, 1.7f) < 1.35f, "and most of the way in by half the fade");
  }
  {  // the frame's own fade
    float v = 0.0f;
    int steps = 0;
    while (v < 1.0f && steps < 1000) { v = Ease(v, true, 1.0f / 90.0f, 0.6f, 1.0f); ++steps; }
    Check(steps >= 53 && steps <= 55, "it comes in over 0.6 s");
    steps = 0;
    while (v > 0.0f && steps < 1000) { v = Ease(v, false, 1.0f / 90.0f, 0.6f, 1.0f); ++steps; }
    Check(steps >= 89 && steps <= 91, "and goes over 1 s");
    Check(Ease(0.5f, true, 0.0f, 0.6f, 1.0f) == 0.5f && Ease(1.0f, true, 1.0f, 0.6f, 1.0f) == 1.0f && Ease(0.0f, false, 1.0f, 0.6f, 1.0f) == 0.0f, "no time = no change, and it never leaves 0 to 1");
  }
  const int side = 512;
  Look look;
  std::vector<float> cov;
  DrawTentacles(look, side, &cov);
  std::vector<uint8_t> full, half, one;
  DrawVeil(look, side, cov, kLevels, &full);
  DrawVeil(look, side, cov, kLevels / 2, &half);
  DrawVeil(look, side, cov, 1, &one);
  {  // the picture
    const int mid = Alpha(full, side, side / 2, side / 2);
    Check(std::abs(mid - static_cast<int>(look.dim * 255.0f + 0.5f)) <= 1, "the middle is dimmed by `dim` and no more");
    Check(Alpha(full, side, 2, 2) >= 230 && Alpha(full, side, side - 3, side - 3) >= 230, "the corners are as dark as `rim`");
    Check(Alpha(full, side, side / 2, 4) >= 225, "so is the middle of an edge (the frame closes all the way round)");
    bool pre = true, less = true, least = true;
    for (size_t i = 0; i < full.size(); i += 4) {
      if (full[i] > full[i + 3] || full[i + 1] > full[i + 3] || full[i + 2] > full[i + 3]) pre = false;
      if (half[i + 3] > full[i + 3]) less = false;
      if (one[i + 3] > half[i + 3]) least = false;
    }
    Check(pre, "no colour is brighter than its alpha (premultiplied)");
    Check(less && least, "a weaker strength is nowhere darker than a stronger one");
    Check(std::abs(Alpha(half, side, side / 2, side / 2) * 2 - mid) <= 2, "half strength dims the middle half as much");
    // tentacles: some darkness well inside the solid rim, none in the clear middle
    int in_ring = 0, in_hole = 0;
    const float h = side * 0.5f;
    for (int y = 0; y < side; ++y) {
      for (int x = 0; x < side; ++x) {
        const float r = std::sqrt((x + 0.5f - h) * (x + 0.5f - h) + (y + 0.5f - h) * (y + 0.5f - h)) / h;
        if (cov[static_cast<size_t>(y) * side + x] > 0.5f) {
          if (r < look.solid - 0.05f) ++in_ring;
          if (r < look.solid - look.reach - 0.08f) ++in_hole;
        }
      }
    }
    Check(in_ring > 1500, "the tentacles reach in from the rim");
    Check(in_hole == 0, "and leave the middle of the view clear");
    Look plain = look;
    plain.tentacles = 0;
    std::vector<float> none;
    DrawTentacles(plain, side, &none);
    bool empty = true;
    for (float c : none) empty = empty && c == 0.0f;
    Check(empty, "no tentacles asked = a plain vignette");
    std::vector<float> again;
    DrawTentacles(look, side, &again);
    Check(again == cov, "the same seed draws the same tentacles");
  }
  {  // where it hangs
    float pose[7], m = 0.0f;
    Place(2.0f, 1.8f, 1.0f, 0.0f, pose, &m);
    Check(pose[2] == -2.0f && pose[0] == 0.0f && pose[1] == 0.0f, "it hangs straight ahead, at its distance");
    Check(std::fabs(m - 7.2f) < 1e-4f, "2 m away with its edge at tangent 1.8 it is 7.2 m across");
    Check(pose[3] == 0.0f && pose[4] == 0.0f && pose[5] == 0.0f && pose[6] == 1.0f, "no roll = no turn");
    Place(2.0f, 1.8f, 1.5f, 90.0f, pose, &m);
    Check(std::fabs(pose[5] * pose[5] + pose[6] * pose[6] - 1.0f) < 1e-5f && std::fabs(pose[5] - pose[6]) < 1e-5f, "a quarter roll is a quarter turn about the line of sight");
    Check(std::fabs(m - 10.8f) < 1e-4f, "and the scale makes it larger");
  }
  if (argc > 1) {
    WriteBmp(std::string(argv[1]) + "/veil_full.bmp", full, side);
    WriteBmp(std::string(argv[1]) + "/veil_half.bmp", half, side);
  }
  std::printf("PASSED=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
