// Tests for vr_body_logic.cpp (2026-12-28, DRK-039; build 2, the arm's lengths, the same day). See README.txt.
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

// ---- the engine, small (build 2) ------------------------------------------------------------------------------------
// The composer and a two-bone solve written after the reading of the game's own (engine-research/2026-12-28-reader-
// body-lengths-where-from.md): a local's row 3 is minus the bone's movement; the solve MEASURES the arm, every joint
// through its parent's composed matrix, and never looks at a row 3 while measuring; it turns the bones and composes them
// from the locals again. The game's own code itself is run by tests/body_game.
struct World { float r[3][3], t[3]; };
struct Bone { float turn[3][3], move[3]; };
struct Rig { float c[3], u[3], f[3], h[3], g[3]; };           // bind pivots: collar, upper arm, forearm, hand, grip
struct Pose { World wc, wu, wf, wh; Bone lu, lf, lh; };
constexpr Rig kLeft = {{0.0480f, 0.5943f, 46.2304f}, {-0.9499f, 5.7907f, 46.0197f}, {-1.1885f, 12.3800f, 40.1918f},
                       {-0.9186f, 18.6708f, 34.6319f}, {-0.7869f, 20.1868f, 32.4577f}};   // Jackie's left arm, units [measured]
P To(const float p[3], const World& w) {
  P o;
  Through(p, w.r, o.v);
  for (int i = 0; i < 3; ++i) o.v[i] += w.t[i];
  return o;
}
float Dist(const P& a, const P& b) { return std::sqrt((a.v[0] - b.v[0]) * (a.v[0] - b.v[0]) + (a.v[1] - b.v[1]) * (a.v[1] - b.v[1]) + (a.v[2] - b.v[2]) * (a.v[2] - b.v[2])); }
World Composed(const Bone& l, const float p[3], const World& parent) {
  World w;
  float at[3], turned[3];
  Mul(l.turn, parent.r, w.r);
  Through(p, l.turn, turned);
  for (int i = 0; i < 3; ++i) at[i] = p[i] - turned[i] - l.move[i];
  const P o = To(at, parent);
  std::memcpy(w.t, o.v, sizeof(w.t));
  return w;
}
void ComposeArm(const Rig& k, Pose* s) {
  s->wu = Composed(s->lu, k.u, s->wc);
  s->wf = Composed(s->lf, k.f, s->wu);
  s->wh = Composed(s->lh, k.h, s->wf);
}
void Transposed(const float m[3][3], float o[3][3]) { for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) o[i][j] = m[j][i]; }
void Unit(float v[3]) { const float l = std::sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]); for (int i = 0; i < 3; ++i) v[i] /= l; }
void Cross(const float a[3], const float b[3], float o[3]) { o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0]; }
// the turn that carries the unit line `from` to `to`, any roll (two frames with a common helper axis)
void TurnTo(const float from[3], const float to[3], float m[3][3]) {
  float a[3][3], b[3][3], at[3][3];
  const float side[3] = {0.36f, 0.48f, 0.8f};
  for (int k = 0; k < 2; ++k) {
    float (*q)[3] = k == 0 ? a : b;
    std::memcpy(q[0], k == 0 ? from : to, sizeof(q[0]));
    Cross(q[0], side, q[1]);
    Unit(q[1]);
    Cross(q[0], q[1], q[2]);
  }
  Transposed(a, at);
  Mul(at, b, m);
}
// the solve: the grip point to `place` with the hand's rows `rows`; bends the elbow toward `pole`
void Solve(const Rig& k, const float rows[3][3], const float place[3], const float pole[3], Pose* s) {
  const P shoulder = To(k.u, s->wc), elbow = To(k.f, s->wu), wrist = To(k.h, s->wf);
  const float l1 = Dist(elbow, shoulder), l2 = Dist(wrist, elbow);
  float arm[3], d[3], n[3], m[3], e1[3], e2[3], b1[3], b2[3], ru[3][3], rf[3][3], inv[3][3];
  for (int i = 0; i < 3; ++i) arm[i] = k.g[i] - k.h[i];
  Through(arm, rows, d);
  P want;
  for (int i = 0; i < 3; ++i) want.v[i] = place[i] - d[i];
  const float far = Dist(want, shoulder), a = (l1 * l1 + far * far - l2 * l2) / (2.0f * far), up = std::sqrt(std::fmax(0.0f, l1 * l1 - a * a));
  for (int i = 0; i < 3; ++i) d[i] = (want.v[i] - shoulder.v[i]) / far;
  Cross(d, pole, n);
  Unit(n);
  Cross(n, d, m);
  for (int i = 0; i < 3; ++i) { e1[i] = a * d[i] + up * m[i]; e2[i] = want.v[i] - shoulder.v[i] - e1[i]; b1[i] = k.f[i] - k.u[i]; b2[i] = k.h[i] - k.f[i]; }
  Unit(e1); Unit(e2); Unit(b1); Unit(b2);
  TurnTo(b1, e1, ru);
  TurnTo(b2, e2, rf);
  Transposed(s->wc.r, inv); Mul(ru, inv, s->lu.turn);
  Transposed(ru, inv); Mul(rf, inv, s->lf.turn);
  Transposed(rf, inv); Mul(rows, inv, s->lh.turn);
  for (float& v : s->lh.move) v = 0.0f;                       // the game writes the hand's movement as none
  ComposeArm(k, s);
}
struct Seen { float grip_off, shoulder, upper, fore; P grip; World wh; Pose s; };
// one frame as vr_body.cpp does it: BeforeSolve, the solve, AfterSolve, Apply, compose. told = limbs.solve.
Seen FrameOf(const Rig& k, const Factors& f, const World& collar, const float rows[3][3], const float place[3], const float pole[3], bool told) {
  Pose s{};
  s.wc = collar;
  Ident(s.lu.turn); Ident(s.lf.turn); Ident(s.lh.turn);
  Moves mv;
  MovesOf(k.c, k.u, k.f, k.h, k.g, f, &mv);
  float back[3], drawn[3], d[3];
  Through(mv.keep, rows, back);
  for (int i = 0; i < 3; ++i) drawn[i] = place[i] - back[i];
  if (told) {
    Through(mv.root, collar.r, d);
    for (int i = 0; i < 3; ++i) { s.wc.t[i] += d[i]; s.lf.move[i] = -mv.mid[i]; }
  }
  ComposeArm(k, &s);
  if (told) {
    Through(mv.mid, s.wu.r, d);
    for (int i = 0; i < 3; ++i) s.wu.t[i] += d[i];
    Through(mv.end, s.wf.r, d);
    for (int i = 0; i < 3; ++i) s.wf.t[i] += d[i];
  }
  Solve(k, rows, drawn, pole, &s);
  s.wc = collar;
  for (int i = 0; i < 3; ++i) { s.lu.move[i] = -mv.root[i]; s.lf.move[i] = 0.0f; }
  Chain ch;
  std::memcpy(ch.root, s.lu.turn, sizeof(ch.root)); std::memcpy(ch.mid, s.lf.turn, sizeof(ch.mid)); std::memcpy(ch.end, s.lh.turn, sizeof(ch.end));
  ScaleChain(k.u, k.f, k.h, f, &ch);
  std::memcpy(s.lu.turn, ch.root, sizeof(ch.root)); std::memcpy(s.lf.turn, ch.mid, sizeof(ch.mid)); std::memcpy(s.lh.turn, ch.end, sizeof(ch.end));
  ComposeArm(k, &s);
  Seen o;
  o.grip = To(k.g, s.wh);
  P want;
  std::memcpy(want.v, place, sizeof(want.v));
  o.grip_off = Dist(o.grip, want);
  o.shoulder = Dist(To(k.u, s.wu), To(k.c, s.wc));
  o.upper = Dist(To(k.f, s.wf), To(k.u, s.wu));
  o.fore = Dist(To(k.h, s.wh), To(k.f, s.wf));
  o.wh = s.wh;
  o.s = s;
  return o;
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
    Check(NotYet(b) == 1, "one number is not done: a leg's size (the arm's lengths are, since build 2)");
    Check(Near(Along(b.t[0][kUpper], kUpper), 1.1f * 1.2f) && Near(Along(b.t[1][kShoulder], kShoulder), 0.93f) && Along(b.t[1][kHand], kHand) == 1.0f && Along(b.t[0][kThigh], kThigh) == 1.0f,
          "along: length times size on an arm bone, the length on a shoulder, nothing on a hand or a leg (Village's sum)");
    const Factors l = ArmOf(b.t[0]), r = ArmOf(b.t[1]), leg = LegOf(b.t[0]);
    Check(Near(l.along_root, 1.32f) && Near(l.across_root, 1.14f) && l.along_mid == 1.0f && l.before == 1.0f && l.end_size == 1.0f && l.Lengths(), "the left arm's factors out of the file: the upper arm 1.32 long, 1.14 thick, the rest its own");
    Check(Near(r.before, 0.93f) && Near(r.end_size, 1.5f) && r.along_root == 1.0f && r.Lengths() && Near(leg.across_root, 1.12f) && !leg.Lengths() && leg.Any(), "the right arm's shoulder counts as a length; a leg's width does not");
    Body keep;
    keep.t[0][kHand].size = 7;
    Check(!Parse(text.substr(0, 40), &keep) && keep.t[0][kHand].size == 7.0f && !Parse("[]", &keep), "a cut-off file or a list is refused and what was read stays");
    Body none;
    Check(Parse("{}", &none) && Across(none.t[0][kFore], kFore) == 1.0f && NotYet(none) == 0 && !ArmOf(none.t[0]).Any() && !LegOf(none.t[1]).Any(), "an empty object: the game's own body, nothing asked of any limb");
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
    ScaleChain(pr, pm, pe, Factors{}, &same);
    Check(std::memcmp(&same, &game, sizeof(game)) == 0 || Near(same.mid[0][0], game.mid[0][0], 1e-6f), "all factors 1: the locals are the game's own");

    Chain c = game;
    Factors wide;
    wide.across_root = 1.2f;
    wide.across_mid = 0.8f;
    ScaleChain(pr, pm, pe, wide, &c);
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
    Factors big;
    big.end_size = 1.25f;
    ScaleChain(pr, pm, pe, big, &h);
    std::memcpy(kept, child, sizeof(kept));
    float no_move[3] = {0, 0, 0};
    KeepSize(1.25f, kept, no_move);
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

  std::printf("the arm's lengths: told before the solve, stretched after it (Jackie's own left arm)\n");
  {
    World collar{};
    TurnZ(35, collar.r);
    collar.t[0] = 500.0f; collar.t[1] = -300.0f; collar.t[2] = 64.0f;
    const P shoulder0 = To(kLeft.u, collar);
    float worst_plain = 0, worst = 0, worst_len = 0, worst_rows = 0, best_control = 1e9f, worst_hand_only = 0, unfixed = 0, worst_skin = 0;
    Factors all;
    all.before = 1.2f; all.along_root = 1.25f; all.across_root = 1.3f; all.along_mid = 0.8f; all.across_mid = 0.9f; all.end_size = 1.25f;
    Factors longer;
    longer.along_root = longer.along_mid = 1.25f;
    Factors hand;
    hand.end_size = 1.25f;
    for (int n = 0; n < 24; ++n) {
      float rows[3][3], turn_x[3][3] = {{1, 0, 0}, {0, 0.6f, 0.8f}, {0, -0.8f, 0.6f}}, z[3][3];
      TurnZ(17.0f * n, z);
      Mul(turn_x, z, rows);
      const float q = 0.7f * n, pole[3] = {0.1f, 0.2f, -1.0f};
      const float place[3] = {shoulder0.v[0] + 11.0f * std::cos(q), shoulder0.v[1] + 11.0f * std::sin(q), shoulder0.v[2] - 2.0f + 0.2f * n};
      worst_plain = std::fmax(worst_plain, FrameOf(kLeft, Factors{}, collar, rows, place, pole, true).grip_off);
      const Seen o = FrameOf(kLeft, all, collar, rows, place, pole, true);
      worst = std::fmax(worst, std::fmax(o.grip_off, FrameOf(kLeft, longer, collar, rows, place, pole, true).grip_off));
      worst_len = std::fmax(worst_len, std::fabs(o.shoulder - 1.2f * 5.2957f) + std::fabs(o.upper - 1.25f * 8.7999f) + std::fabs(o.fore - 0.8f * 8.4000f));
      for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) worst_rows = std::fmax(worst_rows, std::fabs(o.wh.r[i][j] - 1.25f * rows[i][j]));
      best_control = std::fmin(best_control, FrameOf(kLeft, longer, collar, rows, place, pole, false).grip_off);
      worst_hand_only = std::fmax(worst_hand_only, FrameOf(kLeft, hand, collar, rows, place, pole, true).grip_off);
      Moves mv;
      MovesOf(kLeft.c, kLeft.u, kLeft.f, kLeft.h, kLeft.g, hand, &mv);
      unfixed = std::sqrt(mv.keep[0] * mv.keep[0] + mv.keep[1] * mv.keep[1] + mv.keep[2] * mv.keep[2]);
      float third[3], line[3];                                // a point of the upper arm's skin, a third of the way down
      for (int i = 0; i < 3; ++i) { third[i] = kLeft.u[i] + (kLeft.f[i] - kLeft.u[i]) / 3.0f; line[i] = 0; }
      const P a = To(third, o.s.wu), s = To(kLeft.u, o.s.wu), e = To(kLeft.f, o.s.wf);
      for (int i = 0; i < 3; ++i) line[i] = s.v[i] + (e.v[i] - s.v[i]) / 3.0f;
      P l;
      std::memcpy(l.v, line, sizeof(line));
      worst_skin = std::fmax(worst_skin, Dist(a, l));
    }
    std::printf("  grip off: nothing asked %.4f, every length told %.4f, the control (not told) at least %.2f; a hand 25 %% bigger %.4f (its grip point is %.2f further out)\n", worst_plain, worst, best_control, worst_hand_only, unfixed);
    Check(worst_plain < 0.002f, "nothing asked: the grip point is on the controller");
    Check(worst < 0.002f, "shoulder +20 %, upper arm +25 %, forearm -20 % with widths and a bigger hand, and both bones +25 %: the grip point is still on the controller");
    Check(worst_len < 0.005f, "... and the drawn lengths are the ones asked");
    Check(worst_rows < 0.001f, "... the hand is turned as wanted, 1.25 of its size");
    Check(worst_skin < 0.002f, "... the skin is stretched evenly: a third of the way down the bone is a third of the way to the elbow");
    Check(best_control > 0.5f, "THE CONTROL: the same lengths not told to the solve send the grip point off in every pose");
    Check(worst_hand_only < 0.002f && Near(unfixed, 0.25f * 2.6540f, 1e-3f), "a bigger hand alone: the target drawn back keeps the grip point on the controller (0.66 units off without it)");
    float turn[3][3], move[3] = {1.0f, -2.0f, 0.5f};
    TurnZ(5, turn);
    KeepSize(1.25f, turn, move);
    Check(Near(1.25f * move[0], 1.0f) && Near(1.25f * move[1], -2.0f) && Near(1.25f * move[2], 0.5f), "the weapon's own movement on a bigger hand: made smaller by the hand's size, so it comes out as it was");
  }

  std::printf("PASS=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
