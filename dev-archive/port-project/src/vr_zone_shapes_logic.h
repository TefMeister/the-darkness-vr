// vr_zone_shapes_logic.h -- The Darkness VR (2027-01-01, DRK-039, Enhanced VR Presence step E): A ZONE SHAPED WITH NODES, and
// THE GRIP ANIMATION ZONE, out of zones.json. Pure logic, header only, no SDK; tests/zone_shapes/ covers it.
//
// Tefa, 2027-01-01: "shape it how i want to, make a 3d star if i wanted to shape it with nodes that can be added or removed. same
// shaping tech would be great for all zones we use in all games"; and "a zone i can shape on the moving part as well and that zone to
// be different from the grip zone - it's centre would always be in the middle of the moving part ... once it reaches the outer edge of -
// lets call it grip animation zone for now - it gracefully and naturally gets placed on the slide".
//
// THE MATHS IS NOT OURS TO WRITE AGAIN: evp_half_shapes.h is Enhanced VR Presence's shared game half's file, lifted whole (Shape:
// Holds, Distance, Edge, Depth). The port stays on its OWN link (vr_zones_link.cpp, vr_evp_link.cpp); this file is only what a game
// part that is not on the shared half has to write itself (enhanced-vr-presence docs/PORTING.md items 77 to 80):
//   THE READER   a row's two shapes, by the shared half's own rules (its ReadShape in evp_half_read.h, rule for rule), so one
//                zones.json means the same thing in every game:
//                  "nodes": [ {"x","y","z","r"} ... ], "links": [ [0,1], ... ]   the GRIP ZONE, about the row's middle
//                  "anim":  [ ... ],                   "anim_links": [ ... ]     the GRIP ANIMATION ZONE, about the middle of the row's PART
//                Metres, the gun's own axes as the file has them (+x LEFT, y up, z forward), beside the row's own x y z r. At most
//                32 nodes; a node thinner than 2 mm is 2 mm, one with no "r" is 3 cm; a link to a node that is not there, or from
//                a node to itself, is dropped; the gun's own list replaces "default"'s WHOLE (nodes with their links).
//   THE PLACE    the port's rows on the gun are {right, back, up} in world units (vr_gun_parts.h); the file's are {left, up,
//                forward} in metres. ToFile / ToRows are that one sum.
//   COMING       which row a free hand is coming onto and how DEEP it is there (0 at the edge, 1 at the middle): the shape a hand
//                comes INTO is the row's animation zone where it has one, else its grip zone. Of several, the nearest middle.
// A ROW WITH NEITHER KEY IS NOT TOUCHED BY ANY OF THIS: ReadRow hands back "not shaped" and vr_gun_parts.cpp runs the sum it
// always ran (the reach). The test proves both halves: the lifted maths gives today's verdict for a plain zone at every point
// tried, and a file with no nodes reads as "nothing".
// WHERE THE PORT KEEPS ITS OWN RULE (the shared half's beside it, PORTING.md item 80):
//   - the point measured is the LEFT CONTROLLER's, for the dock and for the depth alike (the half measures the hand as the game
//     gives it; this port's drawn hand IS its controller until the dock or a move shifts it);
//   - a hand coming onto a row reads "ready at <spot>" only when that row HAS a "near-<row>" move in tracks.json (Village's
//     rule; the half says it for every row), so a row without one still reads "free" and keeps the free hand's pose;
//   - the well's own rules (a magazine leaves by a pull down, B catches within 2.5 reaches) stay on the row's r.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

#include "evp_half_shapes.h"
#include "vr_json_mini.h"

namespace dkshape {

constexpr double kNodeRMinM = 0.002, kNodeRUnsaidM = 0.03;   // the shared half's own two numbers (ReadShape)

struct Row {
  bool shaped = false;     // the row has nodes: its grip zone is `grip`
  evph::Shape grip;        // about the row's middle
  bool has_anim = false;   // the row has a grip animation zone
  evph::Shape anim;        // about the middle of the row's part (a row with no part: about its own middle)
};

// ---- the reader ---------------------------------------------------------------------------------------------------
// one list of nodes and its links; false = the row has none (out is then left as it was)
inline bool ReadShape(const dkjson::Val* row, const char* nodes_key, const char* links_key, evph::Shape* out) {
  const dkjson::Val* nodes = row != nullptr ? row->get(nodes_key) : nullptr;
  if (nodes == nullptr || nodes->kind != dkjson::Val::ARR || nodes->arr.empty()) return false;
  evph::Shape s;
  for (const dkjson::Val& n : nodes->arr) {
    if (n.kind != dkjson::Val::OBJ || static_cast<int>(s.nodes.size()) >= evph::kNodesMax) continue;
    auto num = [&n](const char* k, double unsaid) {
      const dkjson::Val* v = n.get(k);
      return v != nullptr && v->kind == dkjson::Val::NUM && std::isfinite(v->n) ? v->n : unsaid;
    };
    s.nodes.push_back({{num("x", 0), num("y", 0), num("z", 0)}, (std::max)(kNodeRMinM, num("r", kNodeRUnsaidM))});
  }
  const dkjson::Val* links = row->get(links_key);
  if (links != nullptr && links->kind == dkjson::Val::ARR)
    for (const dkjson::Val& l : links->arr) {
      if (l.kind != dkjson::Val::ARR || l.arr.size() < 2 || l.arr[0].kind != dkjson::Val::NUM || l.arr[1].kind != dkjson::Val::NUM) continue;
      const int a = static_cast<int>(l.arr[0].n), b = static_cast<int>(l.arr[1].n);
      if (a >= 0 && b >= 0 && a != b && a < static_cast<int>(s.nodes.size()) && b < static_cast<int>(s.nodes.size())) s.links.push_back({a, b});
    }
  if (s.nodes.empty()) return false;
  *out = s;
  return true;
}

// a row's shapes for the gun in hand: "default"'s, then the gun's own over it (a whole list at a time). `key` is the row's own
// name in the file ("grip", "part", "well": The Darkness keeps it, the app's Zones.FileKey).
inline Row ReadRow(const dkjson::Val& file, unsigned gun, const char* key) {
  Row row;
  const std::string own = std::to_string(gun);
  const char* const layers[2] = {"default", gun != 0u ? own.c_str() : nullptr};
  for (const char* layer : layers) {
    const dkjson::Val* group = layer != nullptr ? file.get(layer) : nullptr;
    const dkjson::Val* zv = group != nullptr ? group->get(key) : nullptr;
    if (zv == nullptr || zv->kind != dkjson::Val::OBJ) continue;
    evph::Shape s;
    if (ReadShape(zv, "nodes", "links", &s)) { row.grip = s; row.shaped = true; }
    if (ReadShape(zv, "anim", "anim_links", &s)) { row.anim = s; row.has_anim = true; }
  }
  return row;
}

// The row's object s[a, b) with everything NESTED inside it blanked out (its nodes' own "x" "y" "z" "r" must never be taken for
// the row's). A row with nothing nested comes back letter for letter, so the old finders read what they always read.
inline std::string RowOwn(const std::string& s, size_t a, size_t b) {
  std::string o = s.substr(a, b - a);
  int depth = 0;
  bool text = false;
  for (size_t i = 0; i < o.size(); ++i) {
    const char c = o[i];
    const bool nested = depth > 1;
    if (text) {
      if (c == '\\' && i + 1 < o.size()) {
        if (nested) o[i] = o[i + 1] = ' ';
        ++i;
        continue;
      }
      if (c == '"') text = false;
      if (nested) o[i] = ' ';
      continue;
    }
    if (c == '"') text = true;
    else if (c == '{' || c == '[') { ++depth; if (depth > 1) o[i] = ' '; continue; }
    else if (c == '}' || c == ']') { if (nested) o[i] = ' '; --depth; continue; }
    if (nested) o[i] = ' ';
  }
  return o;
}

// ---- the place ----------------------------------------------------------------------------------------------------
// the port's rows {right, back, up} in world units <-> the file's {left, up, forward} in metres (vr_one_gun.cpp ZoneSet)
inline evph::Vec3 ToFile(const float rows[3], float units_per_metre) {
  return {-rows[0] / units_per_metre, rows[2] / units_per_metre, -rows[1] / units_per_metre};
}
inline void ToRows(const evph::Vec3& f, float units_per_metre, float rows[3]) {
  rows[0] = static_cast<float>(-f.x * units_per_metre);
  rows[1] = static_cast<float>(-f.z * units_per_metre);
  rows[2] = static_cast<float>(f.y * units_per_metre);
}
// is a point (from the shape's middle, along the gun's rows, world units) inside the shape
inline bool Holds(const evph::Shape& shape, const float local_rows[3], float units_per_metre) {
  return shape.Holds(ToFile(local_rows, units_per_metre));
}

// ---- coming onto a row --------------------------------------------------------------------------------------------
struct Near {
  bool on = false;                 // the row can take a hand now
  const evph::Shape* shape = nullptr;   // the shape a hand comes INTO
  float mid[3] = {0, 0, 0};        // its middle from the right controller, along the gun's rows (world units)
};
// The row whose shape holds the hand (its point from the right controller, along the gun's rows, world units); of several the
// one whose middle is nearest. -1 = none. *depth: 0 at the shape's edge .. 1 at its middle.
inline int Coming(const Near* rows, int n, const float hand[3], float units_per_metre, float* depth) {
  int best = -1;
  double best_d = 1e18;
  evph::Vec3 best_p;
  for (int i = 0; i < n; ++i) {
    if (!rows[i].on || rows[i].shape == nullptr) continue;
    const float local[3] = {hand[0] - rows[i].mid[0], hand[1] - rows[i].mid[1], hand[2] - rows[i].mid[2]};
    const evph::Vec3 p = ToFile(local, units_per_metre);
    if (!rows[i].shape->Holds(p)) continue;
    const double d = evph::Length(p);
    if (d < best_d) { best = i; best_d = d; best_p = p; }
  }
  *depth = best >= 0 ? static_cast<float>(rows[best].shape->Depth(best_p)) : 0.0f;
  return best;
}
// The app's HAND APPROACH: the hand on the line from the shape's edge to its middle, from the side `dir` (the file's axes; not
// a unit, or nothing: the gun's left), `depth` of the way in. Out: its place from the shape's middle, the gun's rows, world units.
inline void Walk(const evph::Shape& shape, const float dir_file[3], float depth, float units_per_metre, float out_rows[3]) {
  evph::Vec3 d{dir_file[0], dir_file[1], dir_file[2]};
  const double len = evph::Length(d);
  d = len > 1e-6 && std::isfinite(len) ? d * (1 / len) : evph::Vec3{1, 0, 0};
  const double k = depth < 0.0f ? 0.0 : depth > 1.0f ? 1.0 : depth;
  ToRows(d * (shape.Edge(d) * (1 - k)), units_per_metre, out_rows);
}

// ---- the state file's piece ---------------------------------------------------------------------------------------
// a row's extra keys for evp_state.json, as the shared game half says them (docs/SHARED-HALF.md in enhanced-vr-presence):
//   ,"nodes":2,"anim":true,"at":[x,y,z],"onpart":true,"spot":"slide","side":"l"
// "at" is what the window goes by: a port that says it takes the shapes (an older build says none of the six).
inline std::string RowJson(int nodes, bool anim, const float at_m[3], bool onpart, const std::string& spot, const char* side) {
  std::string safe;
  for (char c : spot) { if (c == '"' || c == '\\') safe += '\\'; safe += c; }
  char s[200];
  std::snprintf(s, sizeof(s), ",\"nodes\":%d,\"anim\":%s,\"at\":[%.4f,%.4f,%.4f],\"onpart\":%s,\"spot\":\"", nodes, anim ? "true" : "false",
                at_m[0], at_m[1], at_m[2], onpart ? "true" : "false");
  return std::string(s) + safe + "\",\"side\":\"" + side + "\"";
}

}  // namespace dkshape
