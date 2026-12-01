// Draws three wheels the way the headset gets them and writes them as raw RGBA files plus a .bmp each (on a grey
// background) to look at: draw_test.exe <out folder>. Checks only that the picture has the parts it should.
#include <cstdio>
#include <string>
#include <vector>

#include "../../src/vr_wheel_draw.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
void WriteBmp(const std::string& path, const std::vector<uint8_t>& px, int side) {
  FILE* f = std::fopen(path.c_str(), "wb");
  if (!f) return;
  const int row = side * 3, pad = (4 - row % 4) % 4, size = 54 + (row + pad) * side;
  unsigned char h[54] = {'B', 'M'};
  auto put = [&](int at, int v) { h[at] = v & 255; h[at + 1] = (v >> 8) & 255; h[at + 2] = (v >> 16) & 255; h[at + 3] = (v >> 24) & 255; };
  put(2, size); put(10, 54); put(14, 40); put(18, side); put(22, side);
  h[26] = 1; h[28] = 24;
  std::fwrite(h, 1, 54, f);
  for (int y = side - 1; y >= 0; --y) {
    for (int x = 0; x < side; ++x) {
      const uint8_t* p = &px[(size_t(y) * side + x) * 4];
      const int bg = ((x / 32 + y / 32) % 2) ? 70 : 110;   // a checker, to see what is see-through
      unsigned char c[3];
      for (int i = 0; i < 3; ++i) c[2 - i] = static_cast<unsigned char>(p[i] + bg * (255 - p[3]) / 255);
      std::fwrite(c, 1, 3, f);
    }
    const unsigned char z[3] = {0, 0, 0};
    std::fwrite(z, 1, pad, f);
  }
  std::fclose(f);
}
}  // namespace

int main(int argc, char** argv) {
  const std::string dir = argc > 1 ? argv[1] : ".";
  using namespace dkwheel;
  const int side = 512;
  std::vector<uint8_t> px;
  {
    Look l;
    l.title = "RIGHT HAND";
    const char* names[] = {"Pistol", "Darkness guns", "Empty hands"};
    for (int i = 0; i < 3; ++i) l.names[i] = names[i];
    l.count = 3; l.lit = 1; l.current = 0;
    Check(DrawWheel(l, side, &px), "right hand wheel: the names drawn");
    const uint8_t* mid = &px[(size_t(side / 2) * side + side / 2) * 4];
    Check(mid[3] > 60 && mid[3] < 200, "the middle is see-through dark");
    const uint8_t* corner = &px[0];
    Check(corner[3] == 0, "the corners are fully clear");
    WriteBmp(dir + "/wheel_right.bmp", px, side);
  }
  {
    Look l;
    l.title = "POWERS";
    const char* names[] = {"Creeping Dark", "Demon Arm", "Darkness Guns", "Black Hole"};
    for (int i = 0; i < 4; ++i) l.names[i] = names[i];
    l.count = 4; l.lit = -1; l.current = 2;
    l.any_usable_given = true; l.usable[0] = l.usable[1] = l.usable[2] = true;
    DrawWheel(l, side, &px);
    WriteBmp(dir + "/wheel_powers.bmp", px, side);
  }
  {
    Look l;
    l.title = "RIGHT HAND";
    const char* names[] = {"Pistol", "SMG", "Shotgun", "Assault rifle", "Auto shotgun", "Revolver", "Darkness guns", "Empty hands"};
    for (int i = 0; i < 8; ++i) l.names[i] = names[i];
    l.count = 8; l.lit = 5; l.current = 0;
    DrawWheel(l, side, &px);
    WriteBmp(dir + "/wheel_eight.bmp", px, side);
  }
  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
