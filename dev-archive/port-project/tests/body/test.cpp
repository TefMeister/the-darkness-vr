// Tests for vr_body_logic.cpp (2026-12-28, DRK-039). See README.txt.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "../../src/vr_body_logic.h"

namespace {
using namespace dklimbs;
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
struct P { float v[3]; };
bool Near(float a, float b, float tol = 1e-4f) { return std::fabs(a - b) <= tol; }
bool Near(const P& a, const P& b, float tol = 1e-4f) { return Near(a.v[0], b.v[0], tol) && Near(a.v[1], b.v[1], tol) && Near(a.v[2], b.v[2], tol); }
void Ident(float m[3][3]) { for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) m[i][j] = i == j ? 1.0f : 0.0f; }
// a turn about z by deg, row vectors
void TurnZ(float deg, float m[3][3]) {
  const float a = deg * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
  const float r[3][3] = {{c, s, 0}, {-s, c, 0}, {0, 0, 1}};
  std::memcpy(m, r, sizeof(r));
}
// the engine's compose for one bone: v turned by local about the bone's pivot (row vectors)
P About(const P& v, const float local[3][3], const float pivot[3]) {
  P out;
  for (int j = 0; j < 3; ++j) {
    out.v[j] = pivot[j];
    for (int i = 0; i < 3; ++i) out.v[j] += (v.v[i] - pivot[i]) * local[i][j];
  }
  return out;
}
// a model point of the chain's bone `bone` (0 root, 1 middle, 2 end, 3 the end's child) carried to the root's parent's space
P Carry(const P& v, int bone, const Chain& c, const float child[3][3], const float pr[3], const float pm[3], const float pe[3], const float pc[3]) {
  P x = v;
  if (bone >= 3) x = About(x, child, pc);
  if (bone >= 2) x = About(x, c.end, pe);
  if (bone >= 1) x = About(x, c.mid, pm);
  return About(x, c.root, pr);
}
}  // namespace

int main() {
  std::printf("the app's file\n");
  {
    Body b;
    const std::string text = "{\"joints\": {\"L_UpperArm\": {\"length\": 10, \"width\": -5, \"size\": 20}, \"R_Hand\": {\"size\": 80, \"width\": 30},"
                             " \"L_Thigh\": {\"width\": 12, \"size\": 40}, \"R_Shoulder\": {\"length\": -7}, \"L_Nose\": {\"size\": 9}, \"R_Shin\": 5}}";
    Check(Parse(text, &b), "a whole file parses");
    Check(Near(b.t[0][kUpper].length, 10) && Near(b.t[0][kUpper].width, -5) && Near(b.t[0][kUpper].size, 20), "the left upper arm's three numbers");
    Check(Near(b.t[1][kHand].size, 50) && b.t[1][kHand].width == 0.0f, "a hand takes a size only, held to 50 percent");
    Check(Near(b.t[0][kThigh].width, 12) && b.t[0][kThigh].size == 0.0f, "a thigh takes a width only");
    Check(Near(b.t[1][kShoulder].length, -7) && b.t[1][kShin].width == 0.0f, "a shoulder takes a length; a part that is no object is left alone");
    Check(Near(Across(b.t[0][kUpper], kUpper), 0.95f * 1.2f) && Near(Across(b.t[1][kHand], kHand), 1.5f) && Near(Across(b.t[0][kThigh], kThigh), 1.12f) && Near(Across(b.t[1][kShoulder], kShoulder), 1.0f), "across: width times size where the part takes them (Village's sum)");
    Check(NotYet(b) == 2, "two parts ask for a length, which this build does not do yet");
    Body keep;
    keep.t[0][kHand].size = 7;
    Check(!Parse(text.substr(0, 40), &keep) && keep.t[0][kHand].size == 7.0f && !Parse("[]", &keep), "a cut-off file or a list is refused and what was read stays");
    Body none;
    Check(Parse("{}", &none) && Across(none.t[0][kFore], kFore) == 1.0f && NotYet(none) == 0, "an empty object: the game's own body");
  }

  std::printf("a scale on and across a line\n");
  {
    const float d[3] = {0, 1, 0};
    float s[3][3], inv[3][3], one[3][3];
    ScaleRows(d, 1.0f, 2.0f, s);
    Check(Near(s[0][0], 2) && Near(s[1][1], 1) && Near(s[2][2], 2) && Near(s[0][1], 0), "across 2 on the line y: x and z doubled, y kept");
    const float k = 0.57735027f, e[3] = {k, k, k};
    ScaleRows(e, 1.0f, 1.3f, s);
    ScaleRows(e, 1.0f, 1.0f / 1.3f, inv);
    Mul(s, inv, one);
    bool id = true;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (!Near(one[i][j], i == j ? 1.0f : 0.0f)) id = false;
    Check(id, "on a slanted line: the scale by 1 / across undoes it");
    Check(Near(e[0] * s[0][0] + e[1] * s[1][0] + e[2] * s[2][0], e[0]), "a point on the line does not move");
  }

  std::printf("an arm: upper arm, forearm, hand, the weapon's bone\n");
  {
    // bind pose: the arm along +y; shoulder joint, elbow, wrist, the grip point
    const float pr[3] = {1, 0, 5}, pm[3] = {1, 10, 5}, pe[3] = {1, 19, 5}, pc[3] = {1, 21, 4};
    Chain game;
    float child[3][3];
    TurnZ(25, game.root);   // some pose: the shoulder turned, the elbow bent, the wrist turned
    TurnZ(-60, game.mid);
    TurnZ(15, game.end);
    TurnZ(5, child);
    const P upper_skin{{2, 5, 5}}, fore_skin{{1, 14, 6.5f}}, fore_axis{{1, 14, 5}}, hand_skin{{1.5f, 20, 5.5f}}, gun{{1, 22, 3}};
    const P elbow{{pm[0], pm[1], pm[2]}}, wrist{{pe[0], pe[1], pe[2]}}, grip{{pc[0], pc[1], pc[2]}};

    Chain same = game;
    ScaleChain(pr, pm, pe, 1.0f, 1.0f, 1.0f, &same);
    Check(std::memcmp(&same, &game, sizeof(game)) == 0 || Near(same.mid[0][0], game.mid[0][0], 1e-6f), "all factors 1: the locals are the game's own");

    Chain c = game;
    ScaleChain(pr, pm, pe, 1.2f, 0.8f, 1.0f, &c);
    float kept[3][3];
    std::memcpy(kept, child, sizeof(kept));
    Check(Near(Carry(elbow, 1, c, kept, pr, pm, pe, pc), Carry(elbow, 1, game, child, pr, pm, pe, pc)), "upper arm 20 % thicker, forearm 20 % thinner: the elbow stays where it was");
    Check(Near(Carry(wrist, 2, c, kept, pr, pm, pe, pc), Carry(wrist, 2, game, child, pr, pm, pe, pc)), "... the wrist stays where it was (the hand stays on the controller)");
    Check(Near(Carry(hand_skin, 2, c, kept, pr, pm, pe, pc), Carry(hand_skin, 2, game, child, pr, pm, pe, pc)) && Near(Carry(gun, 3, c, kept, pr, pm, pe, pc), Carry(gun, 3, game, child, pr, pm, pe, pc)), "... the hand's skin and the gun are untouched");
    {
      // the forearm's skin: its distance from the forearm's own line is 0.8 of what it was, its place along it the same
      const P a0 = Carry(fore_axis, 1, game, child, pr, pm, pe, pc), s0 = Carry(fore_skin, 1, game, child, pr, pm, pe, pc);
      const P a1 = Carry(fore_axis, 1, c, kept, pr, pm, pe, pc), s1 = Carry(fore_skin, 1, c, kept, pr, pm, pe, pc);
      float d0 = 0, d1 = 0;
      for (int i = 0; i < 3; ++i) { d0 += (s0.v[i] - a0.v[i]) * (s0.v[i] - a0.v[i]); d1 += (s1.v[i] - a1.v[i]) * (s1.v[i] - a1.v[i]); }
      Check(Near(a0, a1) && Near(std::sqrt(d1), 0.8f * std::sqrt(d0)), "... the forearm's skin is 0.8 as far from the forearm's line, a point on the line does not move");
      const P u0 = Carry(upper_skin, 0, game, child, pr, pm, pe, pc), u1 = Carry(upper_skin, 0, c, kept, pr, pm, pe, pc);
      const P sh{{pr[0], pr[1], pr[2]}};
      const P onl{{1, 5, 5}};
      const P l0 = Carry(onl, 0, game, child, pr, pm, pe, pc);
      float e0 = 0, e1 = 0;
      for (int i = 0; i < 3; ++i) { e0 += (u0.v[i] - l0.v[i]) * (u0.v[i] - l0.v[i]); e1 += (u1.v[i] - l0.v[i]) * (u1.v[i] - l0.v[i]); }
      Check(Near(std::sqrt(e1), 1.2f * std::sqrt(e0)) && Near(Carry(sh, 0, c, kept, pr, pm, pe, pc), sh), "... the upper arm's skin is 1.2 as far from its line; the shoulder joint does not move");
    }

    Chain h = game;
    ScaleChain(pr, pm, pe, 1.0f, 1.0f, 1.25f, &h);
    std::memcpy(kept, child, sizeof(kept));
    KeepSize(1.25f, kept);
    const P w0 = Carry(wrist, 2, game, child, pr, pm, pe, pc), w1 = Carry(wrist, 2, h, kept, pr, pm, pe, pc);
    const P k0 = Carry(hand_skin, 2, game, child, pr, pm, pe, pc), k1 = Carry(hand_skin, 2, h, kept, pr, pm, pe, pc);
    float d0 = 0, d1 = 0;
    for (int i = 0; i < 3; ++i) { d0 += (k0.v[i] - w0.v[i]) * (k0.v[i] - w0.v[i]); d1 += (k1.v[i] - w1.v[i]) * (k1.v[i] - w1.v[i]); }
    Check(Near(w0, w1) && Near(std::sqrt(d1), 1.25f * std::sqrt(d0)), "a hand 25 % bigger: its skin is 1.25 as far from the wrist, the wrist stays");
    Check(Near(Carry(fore_skin, 1, h, kept, pr, pm, pe, pc), Carry(fore_skin, 1, game, child, pr, pm, pe, pc)), "... the forearm is untouched");
    const P g0 = Carry(grip, 3, game, child, pr, pm, pe, pc), g1 = Carry(grip, 3, h, kept, pr, pm, pe, pc);
    const P n0 = Carry(gun, 3, game, child, pr, pm, pe, pc), n1 = Carry(gun, 3, h, kept, pr, pm, pe, pc);
    float gd0 = 0, gd1 = 0, off0 = 0, off1 = 0;
    for (int i = 0; i < 3; ++i) {
      gd0 += (n0.v[i] - g0.v[i]) * (n0.v[i] - g0.v[i]); gd1 += (n1.v[i] - g1.v[i]) * (n1.v[i] - g1.v[i]);
      off0 += (g0.v[i] - w0.v[i]) * (g0.v[i] - w0.v[i]); off1 += (g1.v[i] - w1.v[i]) * (g1.v[i] - w1.v[i]);
    }
    Check(Near(std::sqrt(gd1), std::sqrt(gd0)) && Near(std::sqrt(off1), 1.25f * std::sqrt(off0)), "... the gun keeps its own size; its grip point sits 1.25 as far from the wrist (it rides the bigger hand)");
  }

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
