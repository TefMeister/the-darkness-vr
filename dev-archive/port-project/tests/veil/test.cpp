// Tests for vr_veil_logic.h (2027-01-01, DRK-105). See README.txt. With a folder as its argument it also writes
// veil_full.bmp, veil_half.bmp and veil_start.bmp there (over a bright checker, so the see-through parts show).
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
  {  // the growth's stages and the closing in
    Check(StageFor(0.0f) == 0 && StageFor(-1.0f) == 0, "nothing shown = hidden");
    Check(StageFor(0.05f) == 1, "the first moment shows the first stage");
    Check(StageFor(1.0f) == kStages && StageFor(5.0f) == kStages, "fully shown (or more) = fully grown");
    bool up = true, one = true;
    for (int i = 1; i <= 1000; ++i) {
      const int d = StageFor(i / 1000.0f) - StageFor((i - 1) / 1000.0f);
      up = up && d >= 0;
      one = one && d <= 1;
    }
    Check(up, "the growth never goes back while it closes in");
    Check(one, "and never skips a stage (no jump in the picture)");
    Check(std::fabs(ScaleFor(1.0f, 1.9f) - 1.0f) < 1e-5f && std::fabs(ScaleFor(0.0f, 1.9f) - 1.9f) < 1e-5f, "it closes in from 1.9 times its size to its own");
    Check(ScaleFor(0.02f, 1.9f) > 1.89f && ScaleFor(0.98f, 1.9f) < 1.01f, "starting and arriving without a jerk");
  }
  {  // the frame's own clock
    float v = 0.0f;
    int steps = 0;
    while (v < 1.0f && steps < 1000) { v = Ease(v, true, 1.0f / 90.0f, 2.5f, 0.6f); ++steps; }
    Check(steps >= 224 && steps <= 226, "it closes in over 2.5 s");
    steps = 0;
    while (v > 0.0f && steps < 1000) { v = Ease(v, false, 1.0f / 90.0f, 2.5f, 0.6f); ++steps; }
    Check(steps >= 53 && steps <= 55, "and pulls back over 0.6 s");
    Check(Ease(0.5f, true, 0.0f, 2.5f, 0.6f) == 0.5f && Ease(1.0f, true, 1.0f, 2.5f, 0.6f) == 1.0f && Ease(0.0f, false, 1.0f, 2.5f, 0.6f) == 0.0f, "no time = no change, and it never leaves 0 to 1");
  }
  const int side = 512;
  Look look;
  Maps maps;
  MakeMaps(look, side, &maps);
  std::vector<uint8_t> full, half, start;
  DrawStage(look, maps, kStages, &full);
  DrawStage(look, maps, kStages / 2, &half);
  DrawStage(look, maps, 1, &start);
  {  // the picture
    const int mid = Alpha(full, side, side / 2, side / 2);
    Check(std::abs(mid - static_cast<int>(look.dim * 255.0f + 0.5f)) <= 1, "fully grown, the middle is dimmed by `dim` and no more");
    Check(Alpha(start, side, side / 2, side / 2) <= 3, "at the start the middle is as bright as the game draws it");
    Check(Alpha(full, side, 2, 2) == 255 && Alpha(full, side, side - 3, side - 3) == 255 && Alpha(full, side, side / 2, 4) == 255 && Alpha(full, side, 4, side / 2) == 255,
          "the rim is COMPLETELY black, corners and edges");
    Check(Alpha(start, side, 2, 2) == 255 && Alpha(start, side, side / 2, 4) == 255, "and is so from the first stage on (the pose brings it into view)");
    const float h = side * 0.5f;
    bool wall = true, pure = true, grows = true;
    int out_full = 0, out_half = 0, out_start = 0, in_hole = 0, grey_roots = 0;
    for (int y = 0; y < side; ++y) {
      for (int x = 0; x < side; ++x) {
        const size_t i = static_cast<size_t>(y) * side + x;
        const float r = std::sqrt((x + 0.5f - h) * (x + 0.5f - h) + (y + 0.5f - h) * (y + 0.5f - h)) / h;
        if (r >= look.solid + 0.005f && full[i * 4 + 3] != 255) wall = false;
        if (full[i * 4] || full[i * 4 + 1] || full[i * 4 + 2]) pure = false;
        if (start[i * 4 + 3] > half[i * 4 + 3] || half[i * 4 + 3] > full[i * 4 + 3]) grows = false;
        if (maps.cov[i] > 0.5f && r < look.solid - 0.03f) {   // tentacle outside the black
          ++out_full;
          if (maps.when[i] <= 0.5f) ++out_half;
          if (maps.when[i] <= 1.0f / kStages) ++out_start;
          if (r < look.solid - look.reach - 0.08f) ++in_hole;
        }
        // a root would show as a tentacle's edge against something lighter than black, at or beyond the wall
        if (r >= look.solid + 0.005f && maps.cov[i] > 0.0f && full[i * 4 + 3] < 255) ++grey_roots;
      }
    }
    Check(wall, "from `solid` outward every pixel is black: a tunnel's wall");
    Check(grey_roots == 0, "no root of a tentacle can be seen: they lie inside the black");
    Check(pure, "the frame is pure black (no colour of its own)");
    Check(grows, "a later stage is nowhere lighter than an earlier one");
    Check(out_full > 1500, "fully grown, the tentacles reach out of the black toward the middle");
    Check(out_start * 4 < out_full && out_half > out_start && out_half < out_full, "they GROW: little of them at the start, more at half, all at the end");
    Check(in_hole == 0, "and they leave the middle of the view clear");
    Look plain = look;
    plain.tentacles = 0;
    Maps none;
    MakeMaps(plain, side, &none);
    bool empty = true;
    for (float c : none.cov) empty = empty && c == 0.0f;
    Check(empty, "no tentacles asked = a plain tunnel");
    Maps again;
    MakeMaps(look, side, &again);
    Check(again.cov == maps.cov && again.when == maps.when, "the same seed draws the same tentacles");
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
    WriteBmp(std::string(argv[1]) + "/veil_start.bmp", start, side);
  }
  std::printf("PASSED=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
