// Number test of the rate picture (SDK patch 27). No graphics, no game.
// Build and run, from the SDK root (after apply.py):
//   clang++ -std=c++20 -O2 -Iinclude tests/dk_foveate_test.cpp -o dk_foveate_test.exe
//   dk_foveate_test.exe
// The ground truth is made another way than the header makes its answer: the header looks at a tile's nearest
// point to the middle; here every pixel centre of the tile is measured by itself, in the game's pixels.
#include <rex/graphics/dk_foveate.h>

#include <cmath>
#include <cstdio>
#include <vector>

using namespace rex::graphics;

static int g_checks = 0;
static int g_failed = 0;
#define CHECK(what)                                              \
  do {                                                           \
    ++g_checks;                                                  \
    if (!(what)) {                                               \
      ++g_failed;                                                \
      std::printf("FAIL line %d: %s\n", __LINE__, #what);        \
    }                                                            \
  } while (0)

// The street's inner picture: the game's 1280 x 720 at 2 x 3 host pixels each.
static const uint32_t kGameW = 1280, kGameH = 720, kScaleX = 2, kScaleY = 3;
static const uint32_t kW = kGameW * kScaleX, kH = kGameH * kScaleY;
static const float kAspect = float(kGameW) / float(kGameH);
static const double kPi = 3.14159265358979323846;

static DkFoveateShape Shape(float cx, float cy, float r1, float r2, uint8_t ring, uint8_t outer,
                            bool additional = true) {
  const float v[6] = {cx, cy, r1, r2, float(ring), float(outer)};
  return DkFoveateMakeShape(v, additional);
}

// A host pixel centre's distance from the middle, in half-heights of the game's picture, worked out in the
// game's own pixels.
static double PixelDistance(uint32_t x, uint32_t y, const DkFoveateShape& shape) {
  const double game_x = (double(x) + 0.5) / kScaleX, game_y = (double(y) + 0.5) / kScaleY;
  const double dx = game_x - double(shape.cx) / DkFoveateShape::kSteps * kGameW;
  const double dy = game_y - double(shape.cy) / DkFoveateShape::kSteps * kGameH;
  return std::sqrt(dx * dx + dy * dy) / (kGameH / 2.0);
}

// Every tile against every one of its pixels. Counts what it checked.
static void CheckAgainstPixels(uint32_t tile, const DkFoveateShape& shape) {
  const uint32_t tiles_x = DkFoveateTiles(kW, tile), tiles_y = DkFoveateTiles(kH, tile);
  const double r1 = double(shape.r1) / DkFoveateShape::kSteps, r2 = double(shape.r2) / DkFoveateShape::kSteps;
  const double slack = 1e-4;
  int cut_into_middle = 0, outer_too_near = 0, full_but_all_far = 0;
  for (uint32_t ty = 0; ty < tiles_y; ++ty) {
    for (uint32_t tx = 0; tx < tiles_x; ++tx) {
      const uint8_t rate = DkFoveateTileRate(tx, ty, tile, kW, kH, kAspect, shape);
      double least = 1e9;
      for (uint32_t y = ty * tile; y < (ty + 1) * tile && y < kH; ++y) {
        for (uint32_t x = tx * tile; x < (tx + 1) * tile && x < kW; ++x) {
          least = std::min(least, PixelDistance(x, y, shape));
        }
      }
      if (rate != kDkRate1x1 && least < r1 - slack) ++cut_into_middle;
      if (rate == shape.outer && shape.outer != shape.ring && least < r2 - slack) ++outer_too_near;
      // A tile whose every pixel is a whole tile's diagonal beyond r1 must not have stayed full.
      const double diagonal = std::sqrt(double(tile * tile) / (kScaleX * kScaleX) +
                                        double(tile * tile) / (kScaleY * kScaleY)) / (kGameH / 2.0);
      if (rate == kDkRate1x1 && least > r1 + diagonal) ++full_but_all_far;
    }
  }
  CHECK(cut_into_middle == 0);
  CHECK(outer_too_near == 0);
  CHECK(full_but_all_far == 0);
}

int main() {
  // --- the rates' codes are Direct3D's -------------------------------------------------------------------------
  CHECK(kDkRate1x1 == 0 && kDkRate1x2 == 1 && kDkRate2x1 == 4 && kDkRate2x2 == 5);
  CHECK(kDkRate2x4 == 6 && kDkRate4x2 == 9 && kDkRate4x4 == 10);
  CHECK(DkFoveateRateCost(kDkRate1x1) == 1.0f);
  CHECK(DkFoveateRateCost(kDkRate2x1) == 0.5f && DkFoveateRateCost(kDkRate1x2) == 0.5f);
  CHECK(DkFoveateRateCost(kDkRate2x2) == 0.25f);
  CHECK(DkFoveateRateCost(kDkRate4x4) == 0.0625f && DkFoveateRateCost(kDkRate2x4) == 0.125f);

  // --- numbers from the game program are made safe ---------------------------------------------------------------
  CHECK(DkFoveateSafeRate(5.0f, false) == kDkRate2x2);
  CHECK(DkFoveateSafeRate(10.0f, true) == kDkRate4x4);
  CHECK(DkFoveateSafeRate(10.0f, false) == kDkRate2x2);   // a card without the big rates
  CHECK(DkFoveateSafeRate(6.0f, false) == kDkRate2x2 && DkFoveateSafeRate(9.0f, false) == kDkRate2x2);
  CHECK(DkFoveateSafeRate(2.0f, true) == kDkRate1x1);     // 2, 3, 7, 8 are no rates at all
  CHECK(DkFoveateSafeRate(3.0f, true) == kDkRate1x1 && DkFoveateSafeRate(7.0f, true) == kDkRate1x1);
  CHECK(DkFoveateSafeRate(8.0f, true) == kDkRate1x1 && DkFoveateSafeRate(99.0f, true) == kDkRate1x1);
  CHECK(DkFoveateSafeRate(-4.0f, true) == kDkRate1x1);
  {
    const DkFoveateShape s = Shape(0.5f, 0.5f, 0.75f, 1.5f, kDkRate2x2, kDkRate4x4);
    CHECK(s.cx == 64 && s.cy == 64 && s.r1 == 96 && s.r2 == 192 && s.ring == 5 && s.outer == 10);
    const DkFoveateShape backwards = Shape(0.5f, 0.5f, 1.0f, 0.5f, kDkRate2x2, kDkRate2x2);
    CHECK(backwards.r2 == backwards.r1);                  // an outer radius inside the inner one is pulled out to it
    const DkFoveateShape wild = Shape(-3.0f, 7.0f, -1.0f, 1000.0f, kDkRate2x2, kDkRate2x2);
    CHECK(wild.cx == 0 && wild.cy == 128 && wild.r1 == 0 && wild.r2 == 8 * 128);
    const float nan = std::nanf("");
    const float bad[6] = {nan, nan, nan, nan, nan, nan};
    const DkFoveateShape from_nan = DkFoveateMakeShape(bad, true);
    CHECK(from_nan.cx == 0 && from_nan.r1 == 0 && from_nan.r2 == 0);
    CHECK(from_nan.ring == kDkRate1x1 && from_nan.outer == kDkRate1x1);   // and so nothing is coarse
    // Two sets of numbers less than a step apart are one shape (one rate picture, not two).
    CHECK(Shape(0.5f, 0.5f, 0.750f, 1.5f, 5, 5) == Shape(0.501f, 0.499f, 0.752f, 1.501f, 5, 5));
    CHECK(!(Shape(0.5f, 0.5f, 0.75f, 1.5f, 5, 5) == Shape(0.5f, 0.5f, 0.80f, 1.5f, 5, 5)));
  }

  // --- how many tiles ----------------------------------------------------------------------------------------
  CHECK(DkFoveateTiles(2560, 16) == 160 && DkFoveateTiles(2160, 16) == 135);
  CHECK(DkFoveateTiles(2560, 32) == 80 && DkFoveateTiles(2160, 32) == 68);   // 67.5 rounds up
  CHECK(DkFoveateTiles(1, 8) == 1 && DkFoveateTiles(0, 8) == 0 && DkFoveateTiles(100, 0) == 0);

  // --- single tiles, by hand -----------------------------------------------------------------------------------
  {
    const DkFoveateShape s = Shape(0.5f, 0.5f, 0.75f, 1.5f, kDkRate2x2, kDkRate4x4);
    CHECK(DkFoveateTileRate(80, 67, 16, kW, kH, kAspect, s) == kDkRate1x1);   // the middle
    CHECK(DkFoveateTileRate(0, 0, 16, kW, kH, kAspect, s) == kDkRate4x4);     // a corner: 2.04 half-heights out
    CHECK(DkFoveateTileRate(159, 134, 16, kW, kH, kAspect, s) == kDkRate4x4);
    // Straight up from the middle the edge is 1.0 half-heights away: inside the ring (0.75 to 1.5).
    CHECK(DkFoveateTileRate(80, 0, 16, kW, kH, kAspect, s) == kDkRate2x2);
    // Straight left the edge is 1.78 half-heights away: the outer part.
    CHECK(DkFoveateTileRate(0, 67, 16, kW, kH, kAspect, s) == kDkRate4x4);
    // 0.75 half-heights to the right of the middle is game pixel 640 + 270 = 910, host pixel 1820, tile 113.75:
    // tile 113 still reaches inside the circle (full), tile 114 starts at 1824 (just outside: the ring).
    CHECK(DkFoveateTileRate(113, 67, 16, kW, kH, kAspect, s) == kDkRate1x1);
    CHECK(DkFoveateTileRate(114, 67, 16, kW, kH, kAspect, s) == kDkRate2x2);
    // 0.75 half-heights down is game row 360 + 270 = 630, host row 1890, tile 118.1: 118 full, 119 the ring.
    CHECK(DkFoveateTileRate(80, 118, 16, kW, kH, kAspect, s) == kDkRate1x1);
    CHECK(DkFoveateTileRate(80, 119, 16, kW, kH, kAspect, s) == kDkRate2x2);
    CHECK(DkFoveateTileRate(80, 67, 0, kW, kH, kAspect, s) == kDkRate1x1);    // no tile size: nothing coarse
  }

  // --- every tile against every one of its pixels, three tile sizes, a middle off to one side --------------------
  for (uint32_t tile : {8u, 16u, 32u}) {
    CheckAgainstPixels(tile, Shape(0.5f, 0.5f, 0.75f, 1.5f, kDkRate2x2, kDkRate4x4));
    CheckAgainstPixels(tile, Shape(0.42f, 0.55f, 0.6f, 1.0f, kDkRate2x1, kDkRate2x2));
  }

  // --- the picture is the same left and right, up and down, with the middle in the middle -------------------------
  {
    const DkFoveateShape s = Shape(0.5f, 0.5f, 0.6f, 1.2f, kDkRate2x2, kDkRate4x4);
    const uint32_t tiles_x = DkFoveateTiles(kW, 16);
    int differ = 0;
    for (uint32_t y = 0; y < 67; ++y) {   // 2160 is 135 tiles of 16: the middle row is 67, rows 0..66 mirror 134..68
      for (uint32_t x = 0; x < tiles_x / 2; ++x) {
        const uint8_t a = DkFoveateTileRate(x, y, 16, kW, kH, kAspect, s);
        differ += a != DkFoveateTileRate(tiles_x - 1 - x, y, 16, kW, kH, kAspect, s);
        differ += a != DkFoveateTileRate(x, 134 - y, 16, kW, kH, kAspect, s);
      }
    }
    CHECK(differ == 0);
  }

  // --- the work left, against the circle's area worked out on paper ------------------------------------------------
  {
    // A circle of r half-heights covers pi r^2 of a picture that is 2 * aspect by 2 half-heights.
    const float r = 0.75f;
    const double full_share = kPi * r * r / (4.0 * kAspect);                  // 0.2485
    const double on_paper = full_share + (1.0 - full_share) * 0.25;            // the rest at 2 x 2: 0.436
    const float left = DkFoveateWorkLeft(16, kW, kH, kAspect, Shape(0.5f, 0.5f, r, 8.0f, kDkRate2x2, kDkRate2x2));
    std::printf("work left, r1 0.75, ring 2x2: %.4f (on paper %.4f)\n", left, on_paper);
    CHECK(left > on_paper && left < on_paper + 0.02);   // a little more: tiles on the rim stay full
    const float left8 = DkFoveateWorkLeft(8, kW, kH, kAspect, Shape(0.5f, 0.5f, r, 8.0f, kDkRate2x2, kDkRate2x2));
    CHECK(left8 > on_paper && left8 < left);            // smaller tiles hug the circle closer
    CHECK(DkFoveateWorkLeft(16, kW, kH, kAspect, Shape(0.5f, 0.5f, 8.0f, 8.0f, 5, 5)) == 1.0f);   // nothing coarse
    CHECK(DkFoveateWorkLeft(16, kW, kH, kAspect, Shape(0.5f, 0.5f, 0.0f, 8.0f, 5, 5)) == 0.25f);  // all of it 2 x 2
    CHECK(DkFoveateWorkLeft(16, kW, kH, kAspect, Shape(0.5f, 0.5f, 0.0f, 0.0f, 5, 10)) == 0.0625f);
    CHECK(DkFoveateWorkLeft(0, kW, kH, kAspect, Shape(0.5f, 0.5f, 0.0f, 0.0f, 5, 10)) == 1.0f);
  }

  // --- filling a buffer whose rows are longer than the tiles ---------------------------------------------------------
  {
    const uint32_t tile = 16, tiles_x = DkFoveateTiles(kW, tile), tiles_y = DkFoveateTiles(kH, tile);
    const size_t pitch = 256;   // Direct3D rounds a row of an upload up to 256 bytes
    const uint8_t untouched = 0xEE;
    std::vector<uint8_t> buffer(pitch * tiles_y, untouched);
    const DkFoveateShape s = Shape(0.5f, 0.5f, 0.75f, 1.5f, kDkRate2x2, kDkRate4x4);
    DkFoveateFill(buffer.data(), pitch, tile, kW, kH, kAspect, s);
    int wrong = 0, padding_touched = 0;
    for (uint32_t y = 0; y < tiles_y; ++y) {
      for (uint32_t x = 0; x < pitch; ++x) {
        const uint8_t got = buffer[y * pitch + x];
        if (x < tiles_x) {
          wrong += got != DkFoveateTileRate(x, y, tile, kW, kH, kAspect, s);
        } else {
          padding_touched += got != untouched;
        }
      }
    }
    CHECK(wrong == 0);
    CHECK(padding_touched == 0);
    CHECK(buffer[67 * pitch + 80] == kDkRate1x1 && buffer[0] == kDkRate4x4);
  }

  // --- which draws may use it --------------------------------------------------------------------------------------
  {
    const uint32_t colour = 0xF, none = 0;
    CHECK(DkFoveateDrawWanted(kDkDrawIsScene, colour, true, 1280.0f, 1280, 1280));        // a lit draw of the scene
    CHECK(DkFoveateDrawWanted(kDkDrawIsScene | 1, colour, true, 1280.0f, 1280, 1280));    // other bits do not matter
    CHECK(DkFoveateDrawWanted(kDkDrawIsScene, colour, false, 0.0f, 1280, 1280));          // the glow: no viewport of its own
    CHECK(!DkFoveateDrawWanted(0, colour, true, 1280.0f, 1280, 1280));                    // the HUD, a menu, a film
    CHECK(!DkFoveateDrawWanted(1, colour, true, 1280.0f, 1280, 1280));                    // a HUD draw that was moved
    CHECK(!DkFoveateDrawWanted(kDkDrawIsScene, none, true, 1280.0f, 1280, 1280));         // a shadow pass: depth only
    CHECK(!DkFoveateDrawWanted(kDkDrawIsScene, colour, true, 512.0f, 1280, 1280));        // the water's mirror picture
    CHECK(!DkFoveateDrawWanted(kDkDrawIsScene, colour, true, 1024.0f, 1024, 1280));       // a smaller surface
    CHECK(!DkFoveateDrawWanted(kDkDrawIsScene, colour, false, 0.0f, 324, 1280));          // the glow's small strip
    CHECK(!DkFoveateDrawWanted(kDkDrawIsScene, colour, true, 1280.0f, 1280, 0));          // the game program gave no size
    CHECK(DkFoveateDrawWanted(kDkDrawIsScene, colour, true, 1279.5f, 1280, 1280));        // a viewport a hair short
    CHECK(DkFoveateDrawWanted(kDkDrawIsScene, colour, true, 1280.0f, 2560, 1280));        // a wider surface holds it too
  }

  std::printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed ? 1 : 0;
}
