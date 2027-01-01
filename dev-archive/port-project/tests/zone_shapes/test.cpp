// Tests for vr_zone_shapes_logic.h and the shaped-zone question in vr_gun_parts.cpp (2027-01-01, DRK-039, step E). See README.txt.
#include <cmath>
#include <cstdio>
#include <string>

#include "../../src/vr_gun_parts.h"
#include "../../src/vr_zone_shapes_logic.h"

namespace {
int g_fail = 0, g_pass = 0;
void Check(bool ok, const char* what) {
  std::printf("  %s %s\n", ok ? "PASS" : "FAIL", what);
  ok ? ++g_pass : ++g_fail;
}
bool Close(double a, double b, double tol = 1e-4) { return std::fabs(a - b) <= tol; }

const float kU = 39.37f;   // world units a metre (the hand hook's ik.scale)

dkshape::Row Read(const char* text, unsigned gun, const char* key = "part") {
  dkjson::Val file;
  if (!dkjson::Parse(text, &file)) return dkshape::Row{};
  return dkshape::ReadRow(file, gun, key);
}

// a small repeatable spread of numbers in -1 .. 1
struct Rng {
  unsigned s = 12345u;
  float next() { s = s * 1664525u + 1013904223u; return static_cast<float>(s >> 8) / 8388608.0f - 1.0f; }
};

// the right controller turned and placed anywhere: rows {right, back, up}
void Axes(float a, float b, float ax[3][3]) {
  const float ca = std::cos(a), sa = std::sin(a), cb = std::cos(b), sb = std::sin(b);
  const float m[3][3] = {{ca, sa, 0}, {-sa * cb, ca * cb, sb}, {sa * sb, -ca * sb, cb}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) ax[i][j] = m[i][j];
}

struct Ctx { const evph::Shape* shape[dkparts::kZones]; int asks; };
bool HoldsCb(int zone, const float local[3], const void* ctx) {
  Ctx* c = const_cast<Ctx*>(static_cast<const Ctx*>(ctx));
  ++c->asks;
  return dkshape::Holds(*c->shape[zone], local, kU);
}

dkparts::In Base(const float right_pt[3], const float ax[3][3], const float left_pt[3]) {
  dkparts::In in{};
  in.grip = true;
  in.gun = true;
  for (int i = 0; i < 3; ++i) {
    in.right_pt[i] = right_pt[i];
    in.left_pt[i] = left_pt[i];
    for (int j = 0; j < 3; ++j) { in.right_ax[i][j] = ax[i][j]; in.left_ax[i][j] = i == j ? 1.0f : 0.0f; }
  }
  return in;
}

// a point from the right controller along the gun's rows -> the world
void World(const float right_pt[3], const float ax[3][3], const float rows[3], float out[3]) {
  for (int i = 0; i < 3; ++i) out[i] = right_pt[i] + rows[0] * ax[0][i] + rows[1] * ax[1][i] + rows[2] * ax[2][i];
}

void TestReader() {
  std::printf("the reader (the shared half's ReadShape, rule for rule)\n");
  dkshape::Row r = Read("{\"default\":{\"part\":{\"x\":0,\"y\":0.07,\"z\":-0.02,\"r\":0.09}}}", 124);
  Check(!r.shaped && !r.has_anim, "a row with no nodes and no anim reads as nothing (the old sums stay)");
  r = Read("{\"default\":{\"part\":{\"r\":0.05,\"nodes\":[],\"anim\":[]}}}", 124);
  Check(!r.shaped && !r.has_anim, "empty lists are nothing too");
  r = Read("{\"default\":{\"part\":{\"nodes\":[{\"x\":0,\"y\":0,\"z\":-0.06,\"r\":0.02},{\"x\":0.01,\"y\":0.02,\"z\":0.06,\"r\":0.03}],\"links\":[[0,1]],"
           "\"anim\":[{\"x\":0,\"y\":0,\"z\":0,\"r\":0.1}],\"anim_links\":[]}}}", 124);
  Check(r.shaped && r.grip.nodes.size() == 2 && r.grip.links.size() == 1 && Close(r.grip.nodes[0].at.z, -0.06) && Close(r.grip.nodes[1].at.x, 0.01) &&
            Close(r.grip.nodes[1].at.y, 0.02) && Close(r.grip.nodes[1].r, 0.03),
        "two nodes and a link: the numbers as written");
  Check(r.has_anim && r.anim.nodes.size() == 1 && r.anim.links.empty() && Close(r.anim.nodes[0].r, 0.1), "the animation zone beside it, its own lists");
  r = Read("{\"default\":{\"part\":{\"nodes\":[{\"x\":0.01},{\"r\":0.0001},{\"r\":-3},7,\"a\",[1,2]]}}}", 0);
  Check(r.shaped && r.grip.nodes.size() == 3, "only objects are nodes (a number, a text and a list are stepped over)");
  Check(Close(r.grip.nodes[0].r, 0.03) && Close(r.grip.nodes[0].at.y, 0) && Close(r.grip.nodes[0].at.x, 0.01), "a node with no r is 3 cm thick, a missing place is 0");
  Check(Close(r.grip.nodes[1].r, 0.002) && Close(r.grip.nodes[2].r, 0.002), "a node thinner than 2 mm (or minus) is 2 mm");
  {
    std::string many = "{\"default\":{\"part\":{\"nodes\":[";
    for (int i = 0; i < 40; ++i) many += std::string(i ? "," : "") + "{\"x\":" + std::to_string(i * 0.01) + ",\"r\":0.01}";
    many += "],\"links\":[[0,31],[0,32],[31,39]]}}}";
    r = Read(many.c_str(), 0);
    Check(r.grip.nodes.size() == 32 && Close(r.grip.nodes[31].at.x, 0.31), "32 nodes at most, the first 32");
    Check(r.grip.links.size() == 1 && r.grip.links[0].a == 0 && r.grip.links[0].b == 31, "a link to a node past the 32 is dropped");
  }
  r = Read("{\"default\":{\"part\":{\"nodes\":[{\"r\":0.02},{\"z\":0.05,\"r\":0.02}],\"links\":[[0,1],[1,1],[0,2],[-1,0],[0],\"x\",[1,0]]}}}", 0);
  Check(r.grip.links.size() == 2 && r.grip.links[0].a == 0 && r.grip.links[0].b == 1 && r.grip.links[1].a == 1 && r.grip.links[1].b == 0,
        "a link to itself, to a node that is not there, a minus one, a short one and a text are dropped");
  const char* layered = "{\"default\":{\"part\":{\"nodes\":[{\"r\":0.02},{\"z\":0.05,\"r\":0.02},{\"z\":0.1,\"r\":0.02}],\"links\":[[0,1],[1,2]],\"anim\":[{\"r\":0.2}]}},"
                        "\"124\":{\"part\":{\"nodes\":[{\"x\":0.03,\"r\":0.04}]}},\"130\":{\"part\":{\"x\":0.01}}}";
  r = Read(layered, 124);
  Check(r.shaped && r.grip.nodes.size() == 1 && r.grip.links.empty() && Close(r.grip.nodes[0].at.x, 0.03),
        "the gun's own nodes replace every gun's WHOLE (its links go with them)");
  Check(r.has_anim && Close(r.anim.nodes[0].r, 0.2), "... and every gun's animation zone stays where the gun names none");
  r = Read(layered, 130);
  Check(r.shaped && r.grip.nodes.size() == 3 && r.grip.links.size() == 2, "a gun whose own row has no nodes keeps every gun's");
  r = Read(layered, 0);
  Check(r.shaped && r.grip.nodes.size() == 3, "no gun out: every gun's");
  r = Read(layered, 124, "grip");
  Check(!r.shaped && !r.has_anim, "another row of the same file has none of it");
  r = Read("{\"default\":{\"part\":{\"nodes\":[{\"r\":0.02}", 124);
  Check(!r.shaped, "a file caught half-written reads as nothing (the link then keeps what it had and reads again)");
}

void TestRowOwn() {
  std::printf("the row's own numbers never come from its nodes\n");
  const std::string plain = "{\"x\":0.01,\"y\":-0.02,\"z\":0.03,\"r\":0.05,\"on\":true}";
  Check(dkshape::RowOwn(plain, 0, plain.size()) == plain, "a row with nothing nested comes back letter for letter");
  const std::string nodes = "{\"r\":0.05,\"nodes\":[{\"x\":9,\"y\":9,\"z\":9,\"r\":9},{\"x\":8}],\"links\":[[0,1]],\"anim\":[{\"on\":false,\"t\":\"a]\\\"}\"}],\"z\":0.03}";
  const std::string own = dkshape::RowOwn(nodes, 0, nodes.size());
  Check(own.size() == nodes.size(), "the same length (the finders' places stay)");
  Check(own.find("\"x\"") == std::string::npos && own.find("\"y\"") == std::string::npos && own.find("\"on\"") == std::string::npos && own.find('9') == std::string::npos,
        "a node's x, y, on and numbers are gone");
  Check(own.find("\"r\":0.05") == 1 && own.find("\"z\":0.03") != std::string::npos && own.find("\"nodes\":") != std::string::npos,
        "the row's own r and z (even after the lists) are there");
  const std::string two = "xx" + nodes + "yy";
  Check(dkshape::RowOwn(two, 2, 2 + nodes.size()) == own, "a span inside a longer text");
}

void TestPlace() {
  std::printf("the place: the port's rows against the file's axes\n");
  const float rows[3] = {-0.5f * kU, -0.2f * kU, 0.3f * kU};   // half a metre LEFT, 0.2 FORWARD, 0.3 UP
  const evph::Vec3 f = dkshape::ToFile(rows, kU);
  Check(Close(f.x, 0.5) && Close(f.y, 0.3) && Close(f.z, 0.2), "rows {right, back, up} in units = the file's {left, up, forward} in metres");
  float back[3];
  dkshape::ToRows(f, kU, back);
  Check(Close(back[0], rows[0], 1e-3) && Close(back[1], rows[1], 1e-3) && Close(back[2], rows[2], 1e-3), "and back again");
  // vr_one_gun.cpp ZoneSet's own sum for a zone's x y z: right = -x u, up = y u, back = -z u
  float zs[3];
  dkshape::ToRows({0.01, 0.02, 0.03}, kU, zs);
  Check(Close(zs[dkparts::kRight], -0.01f * kU, 1e-4) && Close(zs[dkparts::kUp], 0.02f * kU, 1e-4) && Close(zs[dkparts::kBack], -0.03f * kU, 1e-4),
        "the same sum the link uses for a row's x y z");
}

// TODAY'S SUM WRITTEN OUT AGAIN: the left controller is inside a zone when its distance from the zone's middle is at most the reach
bool OldInside(const float left[3], const float spot[3], float reach) {
  const float dx = left[0] - spot[0], dy = left[1] - spot[1], dz = left[2] - spot[2];
  return std::sqrt(dx * dx + dy * dy + dz * dz) <= reach;
}

void TestOldSums() {
  std::printf("a zone with no nodes: today's sum, and the lifted maths against it\n");
  const dkparts::Settings s{};
  Rng rng;
  int points = 0, same_old = 0, same_ball = 0, same_zone = 0, edge = 0, inside_n = 0, asks = 0;
  for (int z = 0; z < dkparts::kZones; ++z) {
    const evph::Shape ball = evph::Ball(s.reach[z] / kU);
    for (int n = 0; n < 5000; ++n) {
      float ax[3][3];
      Axes(rng.next() * 3.0f, rng.next() * 3.0f, ax);
      const float right_pt[3] = {rng.next() * 400.0f, rng.next() * 400.0f, rng.next() * 100.0f};
      // a point up to 1.1 reaches from the zone's middle along each line, any side
      const float off[3] = {rng.next() * 1.1f * s.reach[z], rng.next() * 1.1f * s.reach[z], rng.next() * 1.1f * s.reach[z]};
      const float rows[3] = {s.spot[z][0] + off[0], s.spot[z][1] + off[1], s.spot[z][2] + off[2]};
      float left[3], spot[3];
      World(right_pt, ax, rows, left);
      World(right_pt, ax, s.spot[z], spot);
      const float dist = std::sqrt(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]);
      if (std::fabs(dist - s.reach[z]) < 0.01f) { ++edge; continue; }   // within a quarter millimetre of the surface: rounding decides
      ++points;
      const bool old = OldInside(left, spot, s.reach[z]);
      if (old) ++inside_n;
      // 1. the port's dock with no nodes anywhere: the sum it always ran
      dkparts::In in = Base(right_pt, ax, left);
      in.off = ~(1u << z);   // only this zone may catch, so the verdict is this zone's alone
      dkparts::Parts plain;
      const dkparts::Out o = plain.Step(in, s);
      if (o.inside[z] == old && (o.zone == z) == old) ++same_old;
      // 2. the lifted maths asked directly: one ball of the reach
      if (dkshape::Holds(ball, off, kU) == old) ++same_ball;
      // 3. the port's dock with that ball handed over as the row's nodes: the same zone caught
      Ctx ctx{{&ball, &ball, &ball}, 0};
      dkparts::In in2 = in;
      in2.shaped = 1u << z;
      in2.holds = &HoldsCb;
      in2.ctx = &ctx;
      dkparts::Parts shaped;
      const dkparts::Out o2 = shaped.Step(in2, s);
      if (o2.zone == o.zone && o2.inside[z] == o.inside[z]) ++same_zone;
      asks += ctx.asks;
    }
  }
  std::printf("    %d points (%d inside, %d left out at the surface)\n", points, inside_n, edge);
  Check(points > 13000 && inside_n > 2000 && inside_n < points - 2000, "thousands of points, inside and outside, on three zones");
  Check(same_old == points, "the dock with no nodes gives today's verdict at every point");
  Check(same_ball == points, "the lifted maths (one ball of the reach) gives today's verdict at every point");
  Check(same_zone == points, "the dock with that ball as the row's nodes catches the same zone at every point");
  Check(asks == points, "a row with nodes asks its shape once a step; the other rows are never asked");
  {
    // no shape is asked when no row has nodes, even with the asker handed over
    const float right_pt[3] = {0, 0, 0};
    float ax[3][3];
    Axes(0, 0, ax);
    float left[3];
    World(right_pt, ax, s.spot[dkparts::kSlide], left);
    Ctx ctx{{nullptr, nullptr, nullptr}, 0};
    dkparts::In in = Base(right_pt, ax, left);
    in.holds = &HoldsCb;
    in.ctx = &ctx;
    dkparts::Parts p;
    const dkparts::Out o = p.Step(in, s);
    Check(ctx.asks == 0 && o.zone == dkparts::kSlide, "no row with nodes: nothing is asked, the hand docks as before");
  }
}

void TestStretched() {
  std::printf("a stretched zone: a hand along it is on the row where a ball of the same thickness would not reach\n");
  dkparts::Settings s{};
  s.reach[dkparts::kSlide] = 0.02f * kU;   // the row's own r: 2 cm
  const evph::Shape tube = evph::Sausage({0, 0, -0.08}, {0, 0, 0.08}, 0.02);   // 16 cm along the barrel, 2 cm thick
  const evph::Shape ball = evph::Ball(0.02);
  const float right_pt[3] = {10, 20, 30};
  float ax[3][3];
  Axes(0.7f, -0.4f, ax);
  auto dock = [&](const float off_file[3], const evph::Shape* shape) {
    float off[3], rows[3], left[3];
    dkshape::ToRows({off_file[0], off_file[1], off_file[2]}, kU, off);
    for (int k = 0; k < 3; ++k) rows[k] = s.spot[dkparts::kSlide][k] + off[k];
    World(right_pt, ax, rows, left);
    dkparts::In in = Base(right_pt, ax, left);
    in.off = ~(1u << dkparts::kSlide);
    Ctx ctx{{shape, shape, shape}, 0};
    if (shape != nullptr) { in.shaped = 1u << dkparts::kSlide; in.holds = &HoldsCb; in.ctx = &ctx; }
    dkparts::Parts p;
    return p.Step(in, s);
  };
  const float along[3] = {0, 0, 0.07f}, beside[3] = {0.07f, 0, 0}, above[3] = {0, 0.07f, 0}, past[3] = {0, 0, 0.11f}, mid[3] = {0, 0, 0};
  Check(dock(along, &tube).zone == dkparts::kSlide, "7 cm forward along the tube: docked on the row");
  Check(dock(along, nullptr).zone == dkparts::kNone, "the same hand against the plain 2 cm reach: not docked");
  Check(dock(along, &ball).zone == dkparts::kNone, "... nor against one ball of that thickness as nodes");
  Check(dock(beside, &tube).zone == dkparts::kNone && dock(above, &tube).zone == dkparts::kNone, "7 cm to the gun's left, or above: outside the tube");
  Check(dock(past, &tube).zone == dkparts::kNone, "11 cm forward: past the tube's end cap");
  const dkparts::Out o = dock(along, &tube);
  float spot[3];
  World(right_pt, ax, s.spot[dkparts::kSlide], spot);
  Check(Close(o.left_pt[0], spot[0], 1e-3) && Close(o.left_pt[1], spot[1], 1e-3) && Close(o.left_pt[2], spot[2], 1e-3),
        "a hand docked from along the tube goes to the row's middle (the dock's own rule, unchanged)");
  Check(dock(mid, &tube).zone == dkparts::kSlide && Close(dock(along, &tube).dist[dkparts::kSlide], 0.07f * kU, 1e-2),
        "the distance said is still to the row's middle");
  // a star: a middle and six tips; between two arms is outside, on an arm is inside
  evph::Shape star;
  star.nodes.push_back({{0, 0, 0}, 0.015});
  const double tips[6][3] = {{0.08, 0, 0}, {-0.08, 0, 0}, {0, 0.08, 0}, {0, -0.08, 0}, {0, 0, 0.08}, {0, 0, -0.08}};
  for (int i = 0; i < 6; ++i) { star.nodes.push_back({{tips[i][0], tips[i][1], tips[i][2]}, 0.01}); star.links.push_back({0, i + 1}); }
  const float on_arm[3] = {0, 0.06f, 0}, between[3] = {0.04f, 0.04f, 0.04f};
  Check(dock(on_arm, &star).zone == dkparts::kSlide && dock(between, &star).zone == dkparts::kNone, "a 3D star: on an arm inside, between the arms outside");
}

void TestComing() {
  std::printf("coming onto a row: which one, and how deep\n");
  const evph::Shape anim = evph::Ball(0.10), grip = evph::Sausage({0, 0, -0.06}, {0, 0, 0.06}, 0.02), well = evph::Ball(0.05);
  dkshape::Near rows[3];
  rows[0].on = false;
  rows[1].on = true; rows[1].shape = &anim; rows[1].mid[0] = 0; rows[1].mid[1] = 1.0f; rows[1].mid[2] = 3.0f;   // the slide's part
  rows[2].on = true; rows[2].shape = &well; rows[2].mid[0] = 0; rows[2].mid[1] = 1.0f; rows[2].mid[2] = -4.5f;  // the well
  float depth = -1;
  auto at = [&](double left_m, double up_m, double fwd_m, int row) {
    float off[3];
    dkshape::ToRows({left_m, up_m, fwd_m}, kU, off);
    const float hand[3] = {rows[row].mid[0] + off[0], rows[row].mid[1] + off[1], rows[row].mid[2] + off[2]};
    return dkshape::Coming(rows, 3, hand, kU, &depth);
  };
  Check(at(0.07, 0, 0, 1) == 1 && Close(depth, 0.3, 2e-3), "7 cm beside the slide, a 10 cm animation zone: on the slide's row, 0.3 deep");
  Check(at(0.05, 0, 0, 1) == 1 && Close(depth, 0.5, 2e-3), "5 cm: half way in");
  Check(at(0, 0, 0, 1) == 1 && Close(depth, 1.0, 1e-6), "in the middle: 1");
  Check(at(0, 0.0999, 0, 1) == 1 && depth < 0.01f, "at the edge: 0");
  Check(at(0.12, 0, 0, 1) == -1 && depth == 0.0f, "12 cm out: coming onto no row");
  {
    // between two rows that both hold the hand, the nearer middle wins
    rows[2].mid[2] = 3.0f - 0.12f * kU;   // the well's middle 12 cm under the slide's
    float off[3];
    dkshape::ToRows({0, -0.08, 0}, kU, off);   // 8 cm under the slide's middle = 4 cm over the well's
    const float hand[3] = {rows[1].mid[0] + off[0], rows[1].mid[1] + off[1], rows[1].mid[2] + off[2]};
    Check(dkshape::Coming(rows, 3, hand, kU, &depth) == 2 && Close(depth, 0.2, 5e-3), "inside two shapes: the nearer middle's row (the well, 4 cm from it)");
    rows[2].on = false;
    Check(dkshape::Coming(rows, 3, hand, kU, &depth) == 1 && Close(depth, 0.2, 5e-3), "a row that cannot take a hand now is not counted");
  }
  {
    // the depth in a stretched shape only falls walking out along it
    dkshape::Near one[1];
    one[0].on = true; one[0].shape = &grip;
    float last = 2.0f;
    bool falls = true;
    for (int i = 0; i <= 15; ++i) {
      float off[3];
      dkshape::ToRows({0, 0, 0.005 * i}, kU, off);
      float d = 0;
      if (dkshape::Coming(one, 1, off, kU, &d) != 0) { falls = false; break; }
      if (d > last + 1e-4f) falls = false;
      last = d;
    }
    Check(falls && last < 0.07f && last > 0.05f, "walking out along a stretched zone the depth only falls: 7.5 cm of its 8 out, 0.06 deep");
  }
  std::printf("the app's HAND APPROACH: the hand on the line from the edge to the middle\n");
  float out[3];
  const float left[3] = {1, 0, 0}, fwd[3] = {0, 0, 2}, none[3] = {0, 0, 0};
  dkshape::Walk(anim, left, 0.0f, kU, out);
  Check(Close(out[dkparts::kRight], -0.10f * kU, 2e-3) && Close(out[dkparts::kBack], 0, 1e-4) && Close(out[dkparts::kUp], 0, 1e-4), "frame 0 from the gun's left: on the edge, 10 cm to the left");
  dkshape::Walk(anim, left, 0.5f, kU, out);
  Check(Close(out[dkparts::kRight], -0.05f * kU, 2e-3), "half way: 5 cm");
  dkshape::Walk(anim, left, 1.0f, kU, out);
  Check(Close(out[0], 0, 1e-4) && Close(out[1], 0, 1e-4) && Close(out[2], 0, 1e-4), "the last frame: the middle");
  dkshape::Walk(grip, fwd, 0.0f, kU, out);
  Check(Close(out[dkparts::kBack], -0.08f * kU, 2e-3) && Close(out[dkparts::kRight], 0, 1e-4), "along a stretched zone (a side not of unit length): its end cap, 8 cm forward");
  dkshape::Walk(anim, none, 0.0f, kU, out);
  Check(Close(out[dkparts::kRight], -0.10f * kU, 2e-3), "no side said: from the gun's left");
  dkshape::Walk(anim, left, 7.0f, kU, out);
  Check(Close(out[0], 0, 1e-4), "a depth past 1 is 1");
}

void TestState() {
  std::printf("the state file's piece\n");
  const float at[3] = {0.01f, -0.02f, 0.03f};
  Check(dkshape::RowJson(2, true, at, true, "slide", "l") == ",\"nodes\":2,\"anim\":true,\"at\":[0.0100,-0.0200,0.0300],\"onpart\":true,\"spot\":\"slide\",\"side\":\"l\"",
        "the six keys in the shared half's spelling");
  const float zero[3] = {0, 0, 0};
  Check(dkshape::RowJson(1, false, zero, false, "magazine \"well\"", "l") == ",\"nodes\":1,\"anim\":false,\"at\":[0.0000,0.0000,0.0000],\"onpart\":false,\"spot\":\"magazine \\\"well\\\"\",\"side\":\"l\"",
        "a plain row says one node and no animation zone; a quote in a spot word is kept safe");
  dkjson::Val v;
  Check(dkjson::Parse("{\"id\":\"part\"" + dkshape::RowJson(3, true, at, true, "pump", "l") + "}", &v) && v.get("nodes") != nullptr && v.get("nodes")->n == 3 &&
            v.get("at") != nullptr && v.get("at")->arr.size() == 3 && v.get("spot")->s == "pump",
        "it reads back as JSON beside a row's other keys");
}
}  // namespace

int main() {
  TestReader();
  TestRowOwn();
  TestPlace();
  TestOldSums();
  TestStretched();
  TestComing();
  TestState();
  std::printf("PASSES=%d FAILS=%d\n", g_pass, g_fail);
  return g_fail == 0 ? 0 : 1;
}
