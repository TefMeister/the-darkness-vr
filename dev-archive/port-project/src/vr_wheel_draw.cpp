// See vr_wheel_draw.h. Kept still on purpose (no animation): helper pictures in the headset cost frames when they move.
#include "vr_wheel_draw.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <cmath>
#include <cstring>

namespace dkwheel {
namespace {

// ---- the look (one table) ----
constexpr float kOuter = 0.98f;       // the ring's outer edge, share of half the picture
constexpr float kInner = 0.34f;       // its inner edge (the middle shows the lit name)
constexpr float kGapPx = 3.0f;        // the dark gap between slices
struct Rgba { float r, g, b, a; };
constexpr Rgba kBack = {0.05f, 0.04f, 0.06f, 0.55f};     // the middle disc
constexpr Rgba kGapBack = {0.02f, 0.02f, 0.03f, 0.88f};  // under the ring: the gaps between slices
constexpr Rgba kSlice = {0.13f, 0.12f, 0.16f, 0.82f};    // a slice
constexpr Rgba kGrey = {0.09f, 0.09f, 0.10f, 0.60f};     // a slice that cannot be picked
constexpr Rgba kLit = {0.86f, 0.62f, 0.16f, 0.95f};      // the slice pointed at: the Darkness' gold
constexpr Rgba kNow = {0.55f, 0.40f, 0.12f, 1.00f};      // the thin ring on what is in hand
constexpr float kNowRingPx = 5.0f;
constexpr float kPi = 3.14159265f;

float Clamp01(float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; }

// Over: premultiplied `src` (colour, coverage) onto the premultiplied pixel.
void Over(uint8_t* p, Rgba c, float cover) {
  const float a = c.a * cover;
  if (a <= 0.0f) return;
  const float k = 1.0f - a;
  p[0] = static_cast<uint8_t>(Clamp01(c.r * a + p[0] / 255.0f * k) * 255.0f + 0.5f);
  p[1] = static_cast<uint8_t>(Clamp01(c.g * a + p[1] / 255.0f * k) * 255.0f + 0.5f);
  p[2] = static_cast<uint8_t>(Clamp01(c.b * a + p[2] / 255.0f * k) * 255.0f + 0.5f);
  p[3] = static_cast<uint8_t>(Clamp01(a + p[3] / 255.0f * k) * 255.0f + 0.5f);
}

bool Usable(const Look& l, int i) { return !l.any_usable_given || l.usable[i]; }

// White text drawn by GDI on black, its brightness used as the coverage of `c`.
struct Text {
  HDC dc = nullptr;
  HBITMAP bmp = nullptr, old = nullptr;
  uint32_t* bits = nullptr;
  int side = 0;
  bool ok = false;
  explicit Text(int s) : side(s) {
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(bi.bmiHeader);
    bi.bmiHeader.biWidth = s;
    bi.bmiHeader.biHeight = -s;   // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    dc = CreateCompatibleDC(nullptr);
    if (!dc) return;
    void* b = nullptr;
    bmp = CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &b, nullptr, 0);
    if (!bmp) return;
    bits = static_cast<uint32_t*>(b);
    old = static_cast<HBITMAP>(SelectObject(dc, bmp));
    std::memset(bits, 0, size_t(s) * s * 4);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(255, 255, 255));
    ok = true;
  }
  ~Text() {
    if (dc && old) SelectObject(dc, old);
    if (bmp) DeleteObject(bmp);
    if (dc) DeleteDC(dc);
  }
  // Centred text in a box around (cx, cy), wrapped to its width.
  void Put(const char* s, float cx, float cy, float box_w, int px_high, bool bold) {
    if (!ok || !s || !*s) return;
    HFONT f = CreateFontA(-px_high, 0, 0, 0, bold ? FW_BOLD : FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
                          CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH, "Segoe UI");
    HGDIOBJ was = SelectObject(dc, f);
    RECT r = {static_cast<LONG>(cx - box_w / 2), 0, static_cast<LONG>(cx + box_w / 2), 0};
    DrawTextA(dc, s, -1, &r, DT_CENTER | DT_WORDBREAK | DT_CALCRECT);
    const LONG h = r.bottom - r.top;
    r.left = static_cast<LONG>(cx - box_w / 2);
    r.right = static_cast<LONG>(cx + box_w / 2);
    r.top = static_cast<LONG>(cy - h / 2.0f);
    r.bottom = r.top + h;
    DrawTextA(dc, s, -1, &r, DT_CENTER | DT_WORDBREAK);
    SelectObject(dc, was);
    DeleteObject(f);
  }
  void Onto(std::vector<uint8_t>& px, Rgba c) const {
    if (!ok) return;
    GdiFlush();
    for (int i = 0; i < side * side; ++i) {
      const uint32_t v = bits[i];
      const float cover = (((v >> 16) & 0xFF) + ((v >> 8) & 0xFF) + (v & 0xFF)) / (3.0f * 255.0f);
      if (cover > 0.0f) Over(&px[size_t(i) * 4], c, cover);
    }
  }
};

}  // namespace

bool DrawWheel(const Look& l, int side, std::vector<uint8_t>* out) {
  std::vector<uint8_t>& px = *out;
  px.assign(size_t(side) * side * 4, 0);
  const int n = l.count < 0 ? 0 : l.count > kMaxSlices ? kMaxSlices : l.count;
  const float half = side * 0.5f;
  const float ro = kOuter * half, ri = kInner * half;
  const float step = n > 0 ? 2.0f * kPi / n : 2.0f * kPi;
  for (int y = 0; y < side; ++y) {
    for (int x = 0; x < side; ++x) {
      const float dx = x + 0.5f - half, dy = half - (y + 0.5f);
      const float rad = std::sqrt(dx * dx + dy * dy);
      uint8_t* p = &px[(size_t(y) * side + x) * 4];
      // the middle disc
      Over(p, kBack, Clamp01(ri - rad + 0.5f));
      if (n == 0) continue;
      const float ring = Clamp01(ro - rad + 0.5f) * Clamp01(rad - ri + 0.5f);
      if (ring <= 0.0f) continue;
      Over(p, kGapBack, ring);
      float a = std::atan2(dx, dy);
      if (a < 0.0f) a += 2.0f * kPi;
      const int k = static_cast<int>(std::floor(a / step + 0.5f)) % n;
      // distance to the nearest slice edge, in pixels along the arc
      float off = a - k * step;
      if (off > kPi) off -= 2.0f * kPi;
      const float edge = (step * 0.5f - std::fabs(off)) * rad;
      const float cover = ring * (n > 1 ? Clamp01(edge - kGapPx * 0.5f + 0.5f) : 1.0f);
      Rgba c = !Usable(l, k) ? kGrey : (k == l.lit ? kLit : kSlice);
      Over(p, c, cover);
      if (k == l.current && k != l.lit) {   // a thin ring along the outer edge of what is in hand
        const float band = Clamp01(ro - rad + 0.5f) * Clamp01(rad - (ro - kNowRingPx) + 0.5f);
        Over(p, kNow, band * cover);
      }
    }
  }
  Text t(side);
  for (int k = 0; k < n; ++k) {
    const float a = k * step, mid = (ro + ri) * 0.5f;
    const float cx = half + std::sin(a) * mid, cy = half - std::cos(a) * mid;
    float box = n <= 4 ? (ro - ri) * 1.5f : (ro - ri) * 1.05f;
    const float room = 2.0f * std::fmin(cx - 6.0f, side - 6.0f - cx);   // never past the picture's edge
    if (box > room) box = room;
    t.Put(l.names[k], cx, cy, box, side / (n <= 6 ? 16 : 18), k == l.lit);
  }
  const char* middle = (l.lit >= 0 && l.lit < n) ? l.names[l.lit] : l.title;
  t.Put(middle, half, half, ri * 1.7f, side / (l.lit >= 0 ? 14 : 18), true);
  Rgba white = {0.96f, 0.95f, 0.92f, 1.0f};
  t.Onto(px, white);
  return t.ok;
}

}  // namespace dkwheel
