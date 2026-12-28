// The Darkness VR: loose ammunition seen in the left hand (2026-12-28, DRK-069 part 1; Tefa: "Mags need to appear in hand
// for all guns"). Pure logic, no SDK; vr_left_rounds.cpp does the drawing, tests/left_rounds/ covers this.
//
// The reading: engine-research/2026-12-28-reader-shells-and-clips-in-the-hand.md. The guns loaded with loose ammunition
// have no magazine to show (vr_left_mag.cpp), but the game keeps the models of the cases its guns throw out on every level's
// list: they stand in here until our own small models are made (Tefa 2026-12-27: "small model of our own").
// The revolver has six whole rounds in its own model (bones 6 to 11), but the game does not draw that piece: moved into the
// hand as b109 moves a magazine they were nowhere to be seen, in six directions, while the cylinder and the rod beside them
// were [verified-live 2026-12-28, simulator, b140 to b142]. Why is not read out (the held records' "leave out" masks are 0),
// so it gets a case of a rifle, sized down to its own round's 1.13.
//
// WHERE: the palm in the left hand's own frame, which is that of a pistol held there (+x its barrel, +z up its handle,
// world units): kPalm, the middle of the 1911's magazine. All the game's cases lie along +x, their heads at -x, as the
// rounds of the guns do, so nothing is turned.
#pragma once

#include <cstdint>
#include <cstring>

namespace dkrounds {

constexpr int kMost = 10;                              // the most pieces ever shown
constexpr float kPalm[3] = {-0.20f, 0.0f, -0.90f};

struct Loose {
  const char* file;       // the gun (vr_gun_table.cpp's file)
  const char* model;      // the game's name for the piece, exactly as its own template writes it
  int most;               // no more than this many are shown
  bool a_clip;            // always all of them (a clip), whatever the gun still takes
  int row;                // this many side by side, then the next row
  float apart_y, apart_z; // from piece to piece, side by side and down the handle
  float size;             // times the model's own size
};

inline const Loose* LooseOf(const char* gun_file) {
  static const Loose kLoose[] = {
      {"gun_revolver_01.xmd", "multitrimesh:models\\weapons\\Ass_Tactical_Shell", 6, false, 2, 0.36f, 0.36f, 0.7f},
      {"shg_combat.xmd", "multitrimesh:models\\weapons\\Shg_Combat_Shell", 4, false, 2, 0.82f, 0.82f, 1.0f},
      {"ww1_rifle_01.xmd", "multitrimesh:models\\weapons\\Ass_Tactical_Shell", 5, true, 1, 0.0f, 0.38f, 1.0f},
      {"gun_mauser_01.xmd", "multitrimesh:models\\weapons\\Ass_Automatic_Shell", 10, true, 1, 0.0f, 0.30f, 0.8f},
  };
  if (gun_file == nullptr) return nullptr;
  for (const Loose& l : kLoose)
    if (std::strcmp(l.file, gun_file) == 0) return &l;
  return nullptr;
}

// How many pieces are seen: what still goes into the gun, never more than `most`, never none while something is held.
inline int Shown(int most, bool a_clip, int goes_in) {
  if (a_clip || goes_in > most) return most;
  return goes_in < 1 ? 1 : goes_in;
}

// Where piece i of n has its middle, in the left hand's frame: the whole bundle about the palm.
inline void SpotOf(const Loose& l, int i, int n, float out[3]) {
  const int rows = (n + l.row - 1) / l.row, r = i / l.row, c = i % l.row, in_row = r + 1 < rows ? l.row : n - r * l.row;
  out[0] = kPalm[0];
  out[1] = kPalm[1] + (static_cast<float>(c) - 0.5f * static_cast<float>(in_row - 1)) * l.apart_y;
  out[2] = kPalm[2] + (0.5f * static_cast<float>(rows - 1) - static_cast<float>(r)) * l.apart_z;
}

// The piece's own matrix (rows = its axes in the world, row 3 = its place): the hand's item matrix, moved and sized.
inline void MatrixOf(const float item[16], const float at[3], float size, float m[16]) {
  for (int k = 0; k < 12; ++k) m[k] = item[k] * size;
  m[3] = m[7] = m[11] = 0.0f;
  for (int c = 0; c < 3; ++c) m[12 + c] = item[12 + c] + at[0] * item[c] + at[1] * item[4 + c] + at[2] * item[8 + c];
  m[15] = 1.0f;
}

}  // namespace dkrounds
