// Tests for vr_part_move_logic.cpp (2026-12-22, DRK-039 Moves). See README.txt.
#include <cmath>
#include <cstdio>
#include <string>

#include "../../src/vr_part_move_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }
bool Near3(const float a[3], float x, float y, float z, float tol = 1e-4f) { return Near(a[0], x, tol) && Near(a[1], y, tol) && Near(a[2], z, tol); }

// the file as the app writes it (Tracks.cs WriteKeys / EnsureMove), two guns, three moves, text with braces in a string
const char* kFile = R"({
  "note": "a } brace and a \" quote inside a string",
  "3046": { "mag-insert": { "steps": 60, "start": [-0.001, -0.115, -0.023], "end": [0, 0, 0] } },
  "124": {
    "rack": { "steps": 60, "keys": [
        {"at": 60, "pos": [0.01, 0.0, -0.02], "rot": [0, 90, 0]},
        {"at": 0, "pos": [0, 0, 0]},
        {"at": 30, "pos": [0.02, 0.04, 0.0], "rot": [0, 0, 0]},
        {"at": 99, "pos": [9, 9, 9]},
        {"at": 10, "pos": [1, 2]} ] },
    "mag-pull": { "steps": 30, "keys": [ {"at": 0, "pos": [0, 0, 0]}, {"at": 30, "pos": [0, -0.1, 0]} ] },
    "one-key": { "steps": 60, "keys": [ {"at": 0, "pos": [0, 0, 0]} ] }
  }
})";
}  // namespace

int main() {
  const std::string text = kFile;
  dkmove::Track t;
  float p[3], q[4];

  std::printf("reading tracks.json\n");
  Check(dkmove::Read(text, "124", "rack", &t) && t.ok && t.n == 3 && t.steps == 60, "gun 124's rack: three usable keys of 60 steps (one past the end and one with two numbers left out)");
  Check(Near(t.keys[0].at, 0) && Near(t.keys[1].at, 30) && Near(t.keys[2].at, 60), "the keys are sorted by their frame");
  Check(dkmove::Read(text, "124", "mag-pull", &t) && t.steps == 30 && t.n == 2, "a move with its own step count");
  Check(dkmove::Read(text, "3046", "mag-insert", &t) && t.n == 2 && Near(t.keys[0].pos[1], -0.115f) && Near(t.keys[1].at, 60), "the first form (start / end) reads as keys at 0 and at the last step");
  Check(!dkmove::Read(text, "124", "one-key", &t) && !t.ok && t.n == 0, "one key is no track");
  Check(!dkmove::Read(text, "124", "no-such", &t) && !dkmove::Read(text, "999", "rack", &t), "a move or a gun the file lacks: none");
  Check(!dkmove::Read("", "124", "rack", &t) && !dkmove::Read("{\"124\": {\"rack\": {\"keys\": [", "124", "rack", &t) && !dkmove::Read("not json", "124", "rack", &t), "an empty, a cut-off and a wrong file: none, no crash");
  Check(!dkmove::Read(text, "note", "rack", &t), "a string where a gun should be: none");

  std::printf("the hand's place and turn at a frame\n");
  dkmove::Read(text, "124", "rack", &t);
  dkmove::At(t, 0.0f, p, q);
  Check(Near3(p, 0, 0, 0) && Near(q[3], 1.0f), "frame 0: the first key, no turn");
  dkmove::At(t, 15.0f, p, q);
  Check(Near3(p, 0.01f, 0.02f, 0.0f), "frame 15: half way to the key at 30");
  dkmove::At(t, 30.0f, p, q);
  Check(Near3(p, 0.02f, 0.04f, 0.0f) && Near(q[3], 1.0f), "frame 30: on the key");
  dkmove::At(t, 45.0f, p, q);
  Check(Near3(p, 0.015f, 0.02f, -0.01f) && Near(q[1], std::sin(3.14159265f / 8.0f), 2e-3f) && Near(q[3], std::cos(3.14159265f / 8.0f), 2e-3f),
        "frame 45: half way to the last key, turned 45 degrees about the gun's up line");
  dkmove::At(t, 60.0f, p, q);
  Check(Near3(p, 0.01f, 0.0f, -0.02f) && Near(q[1], std::sin(3.14159265f / 4.0f)) && Near(q[3], std::cos(3.14159265f / 4.0f)), "frame 60: the last key, 90 degrees");
  dkmove::At(t, 200.0f, p, q);
  Check(Near3(p, 0.01f, 0.0f, -0.02f), "past the end: the last key");
  dkmove::At(t, -5.0f, p, q);
  Check(Near3(p, 0, 0, 0), "before the start: the first key");
  dkmove::Track none;
  p[0] = p[1] = p[2] = 7.0f;
  dkmove::At(none, 20.0f, p, q);
  Check(Near3(p, 0, 0, 0) && Near(q[3], 1.0f) && Near(q[0], 0) && Near(q[1], 0) && Near(q[2], 0), "no track: nothing added, no turn");

  std::printf("the angle order (Village's: q = qy * qx * qz)\n");
  dkmove::EulerDeg(90, 0, 0, q);
  Check(Near(q[0], 0.70711f) && Near(q[3], 0.70711f), "90 about x alone");
  dkmove::EulerDeg(90, 90, 0, q);
  Check(Near(q[0], 0.5f) && Near(q[1], 0.5f) && Near(q[2], -0.5f) && Near(q[3], 0.5f), "x then y: the turn about y is the outer one");

  std::printf("into the port's rows\n");
  const float pos[3] = {0.01f, 0.02f, 0.03f};
  float rows[3];
  dkmove::ToRows(pos, 39.37f, rows);
  Check(Near3(rows, -0.3937f, -1.1811f, 0.7874f), "1 cm left, 2 cm up, 3 cm forward = right -, back -, up + (world units)");

  // the right controller's rows {right, back, up} as a plain set: right = +X, back = +Y, up = -Z... any set with
  // right x back = minus up (the grip pose's, vr_gun_parts.h); here right (1,0,0), back (0,0,1), up (0,1,0)
  const float gun[3][3] = {{1, 0, 0}, {0, 0, 1}, {0, 1, 0}};
  const float hand[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
  float out[3][3];
  const float no_turn[4] = {0, 0, 0, 1};
  dkmove::TurnRows(no_turn, gun, hand, out);
  bool same = true;
  for (int r = 0; r < 3; ++r) same = same && Near3(out[r], hand[r][0], hand[r][1], hand[r][2]);
  Check(same, "no turn leaves the hand's rows as they are");
  // 90 degrees about the gun's UP line (y): forward (0,0,-1) goes to the gun's left (-1,0,0) [z -> x in a right-handed set]
  dkmove::EulerDeg(0, 90, 0, q);
  const float fwd[3][3] = {{0, 0, -1}, {0, 1, 0}, {-1, 0, 0}};
  dkmove::TurnRows(q, gun, fwd, out);
  Check(Near3(out[0], -1, 0, 0) && Near3(out[1], 0, 1, 0), "a turn about the gun's up line takes forward to the gun's left and leaves up alone");
  // lengths and right angles survive on a tilted gun
  const float c = std::cos(0.4f), s = std::sin(0.4f);
  const float tilted[3][3] = {{c, s, 0}, {0, 0, 1}, {-s, c, 0}};
  dkmove::EulerDeg(20, -35, 50, q);
  dkmove::TurnRows(q, tilted, hand, out);
  bool rigid = true;
  for (int a = 0; a < 3; ++a)
    for (int b = 0; b < 3; ++b)
      rigid = rigid && Near(out[a][0] * out[b][0] + out[a][1] * out[b][1] + out[a][2] * out[b][2], a == b ? 1.0f : 0.0f, 1e-4f);
  Check(rigid, "a turned hand keeps its three rows one long and square to each other");

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
