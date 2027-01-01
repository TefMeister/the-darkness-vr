// DK (SDK patch 27, The Darkness VR, DRK-103): the outer part of the eye's picture shaded more coarsely.
//
// Direct3D 12's variable rate shading takes a small "rate picture": one byte for every tile of the render target
// (the card says how big a tile is: 8, 16 or 32 pixels), and each byte says how many pixels share one run of the pixel
// shader there. Depth and coverage stay at full size; only the shading gets coarser.
//
// This file is the part with no graphics API and no game in it: which tile gets which rate, which draws may use the
// rate picture at all, and how the numbers the game program hands over are made safe. tests/dk_foveate_test.cpp
// checks it by numbers.
//
// The shape: round the middle (cx, cy, as fractions of the picture) everything nearer than r1 is shaded fully, from r1
// to r2 at the ring's rate, from r2 outward at the outer rate. The radii are in HALF-HEIGHTS of the game's picture
// and measured in the game's own pixels, which are square (the inner picture may be 2 x 3 host pixels per game pixel,
// so the shape is an ellipse in host pixels and a circle in the view). A tile is coarse only if EVERY point of it is
// at or beyond the radius: the circle of r1 is never cut into.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace rex::graphics {

// Direct3D 12's own codes for a shading rate (D3D12_SHADING_RATE): (log2 of the width) << 2 | log2 of the height.
constexpr uint8_t kDkRate1x1 = 0x0;
constexpr uint8_t kDkRate1x2 = 0x1;
constexpr uint8_t kDkRate2x1 = 0x4;
constexpr uint8_t kDkRate2x2 = 0x5;
constexpr uint8_t kDkRate2x4 = 0x6;  // these three only where the card says "additional shading rates"
constexpr uint8_t kDkRate4x2 = 0x9;
constexpr uint8_t kDkRate4x4 = 0xA;

// The bit of dk_layer_switches that asks for it, and the bit of dk_draw_ndc's answer that marks a draw of the scene.
constexpr uint32_t kDkSwitchFoveate = 16u;
constexpr int kDkDrawIsScene = 2;

// How many values dk_layer_foveate fills: cx, cy, r1, r2, ring rate, outer rate, the picture's width and height in
// the game's pixels.
constexpr uint32_t kDkFoveateValues = 8;

struct DkFoveateShape {
  // In steps of 1 / kSteps, so two sets of numbers that differ by less than a step share one rate picture.
  static constexpr int32_t kSteps = 128;
  static constexpr float kRadiusMost = 8.0f;  // far beyond any corner: "nothing is coarse"
  int16_t cx = kSteps / 2;
  int16_t cy = kSteps / 2;
  int16_t r1 = 0;
  int16_t r2 = 0;
  uint8_t ring = kDkRate1x1;
  uint8_t outer = kDkRate1x1;

  bool operator==(const DkFoveateShape& o) const {
    return cx == o.cx && cy == o.cy && r1 == o.r1 && r2 == o.r2 && ring == o.ring && outer == o.outer;
  }
  float cx_f() const { return float(cx) / float(kSteps); }
  float cy_f() const { return float(cy) / float(kSteps); }
  float r1_f() const { return float(r1) / float(kSteps); }
  float r2_f() const { return float(r2) / float(kSteps); }
};

// A rate the card takes: an unknown code becomes "full", one of the three big ones becomes 2 x 2 on a card without them.
inline uint8_t DkFoveateSafeRate(float asked, bool additional_rates) {
  const int code = int(asked + 0.5f);
  switch (code) {
    case kDkRate1x1:
    case kDkRate1x2:
    case kDkRate2x1:
    case kDkRate2x2:
      return uint8_t(code);
    case kDkRate2x4:
    case kDkRate4x2:
    case kDkRate4x4:
      return additional_rates ? uint8_t(code) : kDkRate2x2;
    default:
      return kDkRate1x1;
  }
}

// The game program's numbers (v[0..5] of dk_layer_foveate) made safe and put on the steps.
inline DkFoveateShape DkFoveateMakeShape(const float* v, bool additional_rates) {
  auto step = [](float value, float least, float most) {
    if (!(value >= least)) {  // also catches a not-a-number
      value = least;
    }
    value = std::min(value, most);
    return int16_t(std::lround(value * float(DkFoveateShape::kSteps)));
  };
  DkFoveateShape shape;
  shape.cx = step(v[0], 0.0f, 1.0f);
  shape.cy = step(v[1], 0.0f, 1.0f);
  shape.r1 = step(v[2], 0.0f, DkFoveateShape::kRadiusMost);
  shape.r2 = std::max(shape.r1, step(v[3], 0.0f, DkFoveateShape::kRadiusMost));
  shape.ring = DkFoveateSafeRate(v[4], additional_rates);
  shape.outer = DkFoveateSafeRate(v[5], additional_rates);
  return shape;
}

// How many tiles cover so many pixels.
inline uint32_t DkFoveateTiles(uint32_t pixels, uint32_t tile) { return tile ? (pixels + tile - 1) / tile : 0; }

// The rate of one tile. width and height are the picture's size in host pixels, aspect the GAME picture's width
// over its height (its pixels are square; the host's need not be).
inline uint8_t DkFoveateTileRate(uint32_t tile_x, uint32_t tile_y, uint32_t tile, uint32_t width,
                                 uint32_t height, float aspect, const DkFoveateShape& shape) {
  if (!tile || !width || !height) {
    return kDkRate1x1;
  }
  // The tile's edges in half-heights from the middle; the part of a tile beyond the picture's edge does not count.
  auto edge_x = [&](uint32_t px) {
    return (float(std::min(px, width)) / float(width) - shape.cx_f()) * 2.0f * aspect;
  };
  auto edge_y = [&](uint32_t px) {
    return (float(std::min(px, height)) / float(height) - shape.cy_f()) * 2.0f;
  };
  const float x0 = edge_x(tile_x * tile), x1 = edge_x((tile_x + 1) * tile);
  const float y0 = edge_y(tile_y * tile), y1 = edge_y((tile_y + 1) * tile);
  // The tile's point nearest to the middle.
  const float nx = std::clamp(0.0f, x0, x1);
  const float ny = std::clamp(0.0f, y0, y1);
  const float nearest = std::sqrt(nx * nx + ny * ny);
  if (nearest >= shape.r2_f()) {
    return shape.outer;
  }
  if (nearest >= shape.r1_f()) {
    return shape.ring;
  }
  return kDkRate1x1;
}

// The whole rate picture, row by row; row_pitch bytes from one row's start to the next (the bytes past the last
// tile of a row are left alone).
inline void DkFoveateFill(uint8_t* out, size_t row_pitch, uint32_t tile, uint32_t width, uint32_t height,
                          float aspect, const DkFoveateShape& shape) {
  const uint32_t tiles_x = DkFoveateTiles(width, tile), tiles_y = DkFoveateTiles(height, tile);
  for (uint32_t y = 0; y < tiles_y; ++y) {
    uint8_t* row = out + size_t(y) * row_pitch;
    for (uint32_t x = 0; x < tiles_x; ++x) {
      row[x] = DkFoveateTileRate(x, y, tile, width, height, aspect, shape);
    }
  }
}

// How many pixel-shader runs a rate spares: 1 x 1 shades every pixel (1.0), 2 x 2 a quarter (0.25).
inline float DkFoveateRateCost(uint8_t rate) {
  const uint32_t across = 1u << ((rate >> 2) & 3u), down = 1u << (rate & 3u);
  return 1.0f / float(across * down);
}

// The share of the picture's shading work that is left with this shape (1.0 = nothing saved), counted over the
// tiles. What the log says when the switch goes on; the card's real saving is measured, not this.
inline float DkFoveateWorkLeft(uint32_t tile, uint32_t width, uint32_t height, float aspect,
                               const DkFoveateShape& shape) {
  const uint32_t tiles_x = DkFoveateTiles(width, tile), tiles_y = DkFoveateTiles(height, tile);
  if (!tiles_x || !tiles_y) {
    return 1.0f;
  }
  double left = 0.0;
  for (uint32_t y = 0; y < tiles_y; ++y) {
    for (uint32_t x = 0; x < tiles_x; ++x) {
      left += DkFoveateRateCost(DkFoveateTileRate(x, y, tile, width, height, aspect, shape));
    }
  }
  return float(left / (double(tiles_x) * double(tiles_y)));
}

// May this draw use the rate picture? Only a draw the game program marked as the scene's, that writes colour,
// into a surface at least as wide as the eye's picture, and whose viewport (when it has one of its own) is not a
// smaller side picture (the water's mirror image is a 512 x 512 viewport in the same surface).
inline bool DkFoveateDrawWanted(int draw_kind, uint32_t color_mask, bool has_viewport, float viewport_width,
                                uint32_t surface_pitch, uint32_t picture_width) {
  constexpr float kNearlyWhole = 0.95f;  // a viewport this share of the picture's width counts as the picture
  if (!(draw_kind & kDkDrawIsScene) || color_mask == 0 || picture_width == 0) {
    return false;
  }
  if (surface_pitch < picture_width) {
    return false;
  }
  if (has_viewport && viewport_width < kNearlyWhole * float(picture_width)) {
    return false;
  }
  return true;
}

}  // namespace rex::graphics
