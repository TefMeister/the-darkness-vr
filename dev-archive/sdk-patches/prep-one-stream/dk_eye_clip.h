// One draw, both eyes: the matrix that moves a finished clip-space position from the camera the game
// drew with to one eye of the headset (The Darkness VR, DRK-073 stage 2; prepared 2026-12-26).
//
// No graphics API, no game, no SDK: plain numbers, so it can serve any renderer that hands over
// finished positions (any game on this SDK, or a layer over another Direct3D 12 game).
//
//   clip_game = P_game * V_game * world          what the game's vertex shader puts out
//   clip_eye  = P_eye  * V_eye  * world          what the headset needs
//   clip_eye  = M * clip_game,   M = P_eye * V_eye * inverse(V_game) * inverse(P_game)
//
// M does not depend on the object or the vertex: one matrix per eye per frame. It is exact for where
// things are, for any two cameras (eyes apart, eyes turned outward, lopsided fields of view), as long as
// the game's projection can be undone (every perspective projection with a near and a far plane can).
// What it does not touch: lighting worked out from the camera's place (it stays that of the game's
// camera: a 3 cm error in highlights, the same trade every stereo driver makes).
//
// Column vectors; a matrix is m[row][col]; clip = M * v.
#ifndef DK_EYE_CLIP_H_
#define DK_EYE_CLIP_H_

#include <cmath>

namespace dkeye {

struct Mat4 {
  double m[4][4];
};

inline Mat4 Identity() {
  Mat4 r = {};
  for (int i = 0; i < 4; ++i) r.m[i][i] = 1.0;
  return r;
}

inline Mat4 Mul(const Mat4& a, const Mat4& b) {
  Mat4 r = {};
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j)
      for (int k = 0; k < 4; ++k) r.m[i][j] += a.m[i][k] * b.m[k][j];
  return r;
}

// False when the matrix cannot be undone (then `out` is not written).
inline bool Inverse(const Mat4& in, Mat4* out) {
  double a[4][8];
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) {
      a[i][j] = in.m[i][j];
      a[i][j + 4] = i == j ? 1.0 : 0.0;
    }
  for (int col = 0; col < 4; ++col) {
    int best = col;
    for (int row = col + 1; row < 4; ++row)
      if (std::fabs(a[row][col]) > std::fabs(a[best][col])) best = row;
    if (std::fabs(a[best][col]) < 1e-300) return false;
    if (best != col)
      for (int j = 0; j < 8; ++j) {
        double t = a[col][j];
        a[col][j] = a[best][j];
        a[best][j] = t;
      }
    double pivot = a[col][col];
    for (int j = 0; j < 8; ++j) a[col][j] /= pivot;
    for (int row = 0; row < 4; ++row) {
      if (row == col) continue;
      double f = a[row][col];
      if (f == 0.0) continue;
      for (int j = 0; j < 8; ++j) a[row][j] -= f * a[col][j];
    }
  }
  for (int i = 0; i < 4; ++i)
    for (int j = 0; j < 4; ++j) out->m[i][j] = a[i][j + 4];
  return true;
}

// The matrix of the head comment. `view_*` are world-to-camera matrices. False when the game's
// projection or view cannot be undone.
inline bool EyeFromGame(const Mat4& proj_game, const Mat4& view_game, const Mat4& proj_eye,
                        const Mat4& view_eye, Mat4* out) {
  Mat4 proj_inverse, view_inverse;
  if (!Inverse(proj_game, &proj_inverse) || !Inverse(view_game, &view_inverse)) return false;
  *out = Mul(Mul(Mul(proj_eye, view_eye), view_inverse), proj_inverse);
  return true;
}

// The same when all that is known of the eye is its place and turn RELATIVE to the game's camera
// (`eye_from_game_camera`: camera space of the game -> camera space of the eye), which is what a
// headset runtime gives when the game's camera stands for the head.
inline bool EyeFromGameRelative(const Mat4& proj_game, const Mat4& proj_eye,
                                const Mat4& eye_from_game_camera, Mat4* out) {
  Mat4 proj_inverse;
  if (!Inverse(proj_game, &proj_inverse)) return false;
  *out = Mul(Mul(proj_eye, eye_from_game_camera), proj_inverse);
  return true;
}

// A perspective projection from the four half-angle tangents a headset reports (left and down are
// negative), looking down +z with w = z (the 360's and Direct3D's left-handed habit), depth 0..1.
inline Mat4 PerspectiveTangents(double tan_left, double tan_right, double tan_down, double tan_up,
                                double z_near, double z_far) {
  Mat4 r = {};
  r.m[0][0] = 2.0 / (tan_right - tan_left);
  r.m[0][2] = -(tan_right + tan_left) / (tan_right - tan_left);
  r.m[1][1] = 2.0 / (tan_up - tan_down);
  r.m[1][2] = -(tan_up + tan_down) / (tan_up - tan_down);
  r.m[2][2] = z_far / (z_far - z_near);
  r.m[2][3] = -z_near * z_far / (z_far - z_near);
  r.m[3][2] = 1.0;
  return r;
}

}  // namespace dkeye

#endif  // DK_EYE_CLIP_H_
