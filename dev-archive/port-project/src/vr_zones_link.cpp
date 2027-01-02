// vr_zones_link.cpp -- The Darkness VR: the link to the Grip Zones window (2026-11-30, DRK-004; Tefa 2026-11-29: "we
// need to get the window view tools working in here now, as the left hand when docked sits wrong").
//
// The Grip Zones window (grip-zones-vr) was made for Visceral RE8: it writes zones.json and reads zones_state.json in
// the game's data folder. This file is the game's half of the same two files, for the one zone this port has: "grip",
// the spot on the right-hand gun where the left hand docks (vr_one_gun.cpp, vr_gun_dock.cpp).
//
// <folder of darknessrecomp.exe>\reframework\data\grip_zones\ (created here; the window takes a game folder that has it):
//   zones.json        written by the window: per gun ("124") over "default": "grip": { x, y, z, r }, metres, in the
//                     window's own meaning: +x = to the gun's LEFT, y = up, z = forward, r = how near the left
//                     controller must be to dock. Re-read here within kPollMs of any change. A gun's own x / y / z
//                     win over "default" (all three together, as RE8's plugin takes them); r likewise by itself. No
//                     entry at all = the port's built-in spot.
//   zones_state.json  written here every kPollMs: the gun in the right hand (the held-item record's model number,
//                     0 = none), "only": ["grip"] (the window shows no other zone's box), and the zone's size and the
//                     left controller's distance from it in centimetres.
// zones.json is written here once, with the built-in numbers, when it is not there: the window's sliders then start
// on what the game really uses. [compile-verified 2026-11-30]
// 2026-11-30 later (DRK-015): three zones, the window's own keys: "grip" (FRONT GRIP), "part" (START: SLIDE / PUMP /
// BOLT: the pistol's slide) and "well" (LAND: THE WELL: where a magazine goes in). A zones.json written before has
// only "grip": the other two then take the built-in spots until the window moves them.
// 2027-01-01 (DRK-039, Enhanced VR Presence step E): a row may carry "nodes" / "links" (its grip zone's shape) and "anim" /
// "anim_links" (its grip animation zone): read by vr_zone_shapes_logic.h, the shared half's rules, and handed to
// vr_one_gun.cpp (ZoneShapes). The row's OWN x y z r "on" are now looked for in the row with everything nested blanked
// (RowOwn): a node's "x" must never be taken for the row's. A row with nothing nested reads letter for letter as before.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

#include "vr_gun_model.h"
#include "vr_gun_parts.h"
#include "vr_gun_table.h"
#include "vr_one_gun.h"
#include "vr_gun_aim.h"
#include "vr_zone_shapes_logic.h"
#include "vr_cores.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kShapeRetries = 10;             // a zones.json caught half-written: its shapes are read again at the next polls, this often at most
uint32_t g_shape_reads = 0;                   // zones.shape_reads
constexpr int kPollMs = 50;                   // 2026-12-06: was 250; Enhanced VR Presence moves a zone at once (RE8's b213 pace)
constexpr size_t kFileMax = 1u << 20;         // a zones.json bigger than this is not ours
constexpr float kCmPerMetre = 100.0f;

int32_t g_on = 1;                             // zones.on
uint32_t g_reads = 0;                         // zones.reads
char g_text[160] = "not started";             // zones.text

std::wstring DataDir() {
  wchar_t exe[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring dir(exe, n);
  dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
  for (const wchar_t* part : {L"reframework\\", L"data\\", L"grip_zones\\"}) {
    dir += part;
    CreateDirectoryW(dir.c_str(), nullptr);   // already there is fine
  }
  return dir;
}

// Written to a side file and swapped in, so the window never reads half a file.
void WriteWhole(const std::wstring& file, const std::string& text) {
  const std::wstring tmp = file + L".game.tmp";
  if (FILE* f = _wfopen(tmp.c_str(), L"wb")) {
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
  }
}

bool ReadWhole(const std::wstring& file, std::string* out) {
  FILE* f = _wfopen(file.c_str(), L"rb");
  if (!f) return false;
  char buf[4096];
  size_t n;
  out->clear();
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0 && out->size() < kFileMax) out->append(buf, n);
  std::fclose(f);
  return true;
}

// The object that is the value of "key" inside s[from, to): its braces' span. Enough for zones.json's shape (objects
// of objects of numbers, keys without quotes or braces inside them).
bool FindObject(const std::string& s, size_t from, size_t to, const std::string& key, size_t* a, size_t* b) {
  const std::string want = "\"" + key + "\"";
  for (size_t at = s.find(want, from); at != std::string::npos && at < to; at = s.find(want, at + 1)) {
    size_t i = at + want.size();
    while (i < to && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
    if (i >= to || s[i] != ':') continue;
    ++i;
    while (i < to && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
    if (i >= to || s[i] != '{') continue;
    int depth = 0;
    for (size_t j = i; j < to; ++j) {
      if (s[j] == '{') ++depth;
      else if (s[j] == '}' && --depth == 0) {
        *a = i;
        *b = j + 1;
        return true;
      }
    }
    return false;
  }
  return false;
}

bool FindNumber(const std::string& s, size_t from, size_t to, const std::string& key, float* out) {
  const std::string want = "\"" + key + "\"";
  const size_t at = s.find(want, from);
  if (at == std::string::npos || at >= to) return false;
  size_t i = s.find(':', at + want.size());
  if (i == std::string::npos || i >= to) return false;
  char* end = nullptr;
  const double v = std::strtod(s.c_str() + i + 1, &end);
  if (end == s.c_str() + i + 1) return false;
  *out = static_cast<float>(v);
  return true;
}

// "key": true / false inside s[from, to) (2026-12-07, DRK-027: a zone's "on", RE8's zones.json switch)
bool FindBool(const std::string& s, size_t from, size_t to, const std::string& key, bool* out) {
  const std::string want = "\"" + key + "\"";
  const size_t at = s.find(want, from);
  if (at == std::string::npos || at >= to) return false;
  size_t i = s.find(':', at + want.size());
  if (i == std::string::npos || i >= to) return false;
  ++i;
  while (i < to && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
  if (s.compare(i, 4, "true") == 0) { *out = true; return true; }
  if (s.compare(i, 5, "false") == 0) { *out = false; return true; }
  return false;
}

// One group's ("default" or a gun's number) grip zone: which of its numbers are there.
struct Entry {
  bool offset = false, radius = false, has_on = false, on = true;
  float x = 0, y = 0, z = 0, r = 0;
};

Entry ReadEntry(const std::string& s, const std::string& group, const char* zone) {
  Entry e;
  size_t ga, gb, za, zb;
  if (!FindObject(s, 0, s.size(), group, &ga, &gb) || !FindObject(s, ga, gb, zone, &za, &zb)) return e;
  const std::string row = dkshape::RowOwn(s, za, zb);   // 2027-01-01: the row's own keys only, never its nodes'
  const size_t ra = 0, rb = row.size();
  const bool hx = FindNumber(row, ra, rb, "x", &e.x), hy = FindNumber(row, ra, rb, "y", &e.y), hz = FindNumber(row, ra, rb, "z", &e.z);
  e.offset = hx || hy || hz;   // taken together once any is set; a missing one is 0, as the window writes all three
  e.radius = FindNumber(row, ra, rb, "r", &e.r);
  e.has_on = FindBool(row, ra, rb, "on", &e.on);
  return e;
}

// zones.json -> the dock's zone. No entry = the built-in spot.
void Apply(const std::string& text, uint32_t gun, int zone) {
  const char* key = dkparts::ZoneKey(zone);
  dkgun::ZoneNow built;
  dkgun::ZoneBuiltIn(zone, &built);
  const Entry own = gun != 0u ? ReadEntry(text, std::to_string(gun), key) : Entry{};
  const Entry all = ReadEntry(text, "default", key);
  const Entry& off = own.offset ? own : all;
  const Entry& rad = own.radius ? own : all;
  const float x = off.offset ? off.x : built.x_m, y = off.offset ? off.y : built.y_m, z = off.offset ? off.z : built.z_m;
  const float r = rad.radius && rad.r > 0.0f ? rad.r : built.r_m;
  dkgun::ZoneSet(zone, x, y, z, r);
  // 2026-12-07 (DRK-027): a gun placed on its model takes only its OWN entry's numbers ("default" is the pistols'
  // spots); "on" the gun's own, else every gun's, else on
  dkgun::ZoneOwn(zone, own.offset, own.radius, own.has_on ? own.on : all.has_on ? all.on : true);
  ++g_reads;
  std::snprintf(g_text, sizeof(g_text), "%s, gun %u: x %.3f y %.3f z %.3f r %.3f m (%s offsets, %s size)", key, gun, x, y, z, r,
                own.offset ? "the gun's own" : all.offset ? "all guns'" : "built-in",
                own.radius ? "the gun's own" : all.radius ? "all guns'" : "built-in");
  REXGPU_INFO("[ZONES] a dock spot from the Grip Zones file: {}", g_text);
}

// 2026-12-11 (DRK-039, Enhanced VR Presence's Weapon tab): zones.json "aim" -> vr_gun_aim.h. The gun's own "aim" object
// when it has one, else every gun's ("default"), else all zeros: taken whole, as the app writes it (TabWeapon.cs).
void ApplyAim(const std::string& text, uint32_t gun) {
  static const char* const kKeys[dkaim::kNumbers] = {"pitch", "yaw", "roll", "x", "y", "z", "size"};
  float v[dkaim::kNumbers] = {};
  size_t ga, gb, aa, ab;
  const bool own = gun != 0u && FindObject(text, 0, text.size(), std::to_string(gun), &ga, &gb) && FindObject(text, ga, gb, "aim", &aa, &ab);
  if (own || (FindObject(text, 0, text.size(), "default", &ga, &gb) && FindObject(text, ga, gb, "aim", &aa, &ab)))
    for (int i = 0; i < dkaim::kNumbers; ++i) FindNumber(text, aa, ab, kKeys[i], &v[i]);
  dkaim::Set(v);
}

// 2027-01-01 (step E): every row's two shapes for the gun in hand. False = the text is not whole (caught half-written): the
// shapes stay as they were and the file is read again.
bool ApplyShapes(const std::string& text, uint32_t gun) {
  dkjson::Val file;
  if (!dkjson::Parse(text, &file)) return false;
  for (int z = 0; z < dkparts::kZones; ++z) {
    const dkshape::Row row = dkshape::ReadRow(file, gun, dkparts::ZoneKey(z));
    dkgun::ZoneShapes(z, &row);
    if (row.shaped || row.has_anim)
      REXGPU_INFO("[ZONES] {}, gun {}: its grip zone {} node(s), {} link(s); its animation zone {} node(s), {} link(s)", dkparts::ZoneKey(z), gun,
                  row.shaped ? row.grip.nodes.size() : size_t{0}, row.grip.links.size(), row.has_anim ? row.anim.nodes.size() : size_t{0}, row.anim.links.size());
  }
  ++g_shape_reads;
  return true;
}

void WriteState(const std::wstring& dir) {
  std::string only, zones;
  uint32_t gun = 0;
  bool docked = false;
  for (int z = 0; z < dkparts::kZones; ++z) {
    dkgun::ZoneNow now;
    dkgun::ZoneGet(z, &now);
    gun = now.gun;
    docked = docked || now.docked;
    if (!now.on) continue;   // 2026-12-07 (DRK-027): a zone this gun does not have is not listed
    char one[200];
    std::snprintf(one, sizeof(one), "%s{\"key\":\"%s\",\"label\":\"%s\",\"on\":%s,\"r_cm\":%.1f,\"hand_cm\":%.1f}",
                  zones.empty() ? "" : ",", dkparts::ZoneKey(z), now.label != nullptr ? now.label : "",
                  now.gun != 0u ? "true" : "false", now.r_m * kCmPerMetre, now.gun != 0u ? now.hand_m * kCmPerMetre : -1.0f);
    zones += one;
    only += std::string(only.empty() ? "" : ",") + "\"" + dkparts::ZoneKey(z) + "\"";
  }
  dkgt::Rel rel;
  const int gi = dkgunmodel::HeldGun(&rel);
  char head[200];
  std::snprintf(head, sizeof(head), "{\"game\":\"the-darkness\",\"gun\":%u,\"gun_name\":\"%s\",\"spot\":%d,", gun,
                gi >= 0 ? dkgt::At(gi).name : "", docked ? 1 : 0);
  WriteWhole(dir + L"zones_state.json", std::string(head) + "\"only\":[" + only + "],\"zones\":[" + zones + "]}");
}

void FileThread() {
  dkcores::ThisThreadIsAHelper();   // 2027-01-02 (DRK-115): one of our small threads
  const std::wstring dir = DataDir(), zones = dir + L"zones.json";
  if (GetFileAttributesW(zones.c_str()) == INVALID_FILE_ATTRIBUTES) {
    std::string j = "{\"default\":{";
    for (int z = 0; z < dkparts::kZones; ++z) {
      dkgun::ZoneNow b;
      dkgun::ZoneBuiltIn(z, &b);
      char one[160];
      std::snprintf(one, sizeof(one), "%s\"%s\":{\"x\":%.4f,\"y\":%.4f,\"z\":%.4f,\"r\":%.4f}", z ? "," : "",
                    dkparts::ZoneKey(z), b.x_m, b.y_m, b.z_m, b.r_m);
      j += one;
    }
    WriteWhole(zones, j + "}}");
  }
  REXGPU_INFO("[ZONES] link folder ready (reframework\\data\\grip_zones beside the exe)");
  FILETIME seen = {};
  uint32_t gun_seen = 0xFFFFFFFFu;
  std::string text;
  int shape_retry = 0;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
    if (g_on != 1) continue;
    dkgun::ZoneNow now;
    dkgun::ZoneGet(dkparts::kGrip, &now);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    const bool there = GetFileAttributesExW(zones.c_str(), GetFileExInfoStandard, &fa) != 0;
    const bool changed = there && (CompareFileTime(&fa.ftLastWriteTime, &seen) != 0 || now.gun != gun_seen);
    if (changed) {   // a gun's own zone: also when the gun changes
      if (ReadWhole(zones, &text)) {
        seen = fa.ftLastWriteTime;
        gun_seen = now.gun;
        for (int z = 0; z < dkparts::kZones; ++z) Apply(text, now.gun, z);
        ApplyAim(text, now.gun);
        shape_retry = ApplyShapes(text, now.gun) ? 0 : kShapeRetries;
      }
    } else if (there && shape_retry > 0) {
      if (ReadWhole(zones, &text) && ApplyShapes(text, now.gun)) shape_retry = 0;
      else --shape_retry;
    }
    WriteState(dir);
  }
}

}  // namespace

namespace dkzones {

void Start() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* v = std::getenv("DK_ZONES")) g_on = v[0] == '1' ? 1 : 0;
  bridge_var("zones.on", BRIDGE_I32, &g_on, 1, "1 = talk to the Grip Zones window (FRONT GRIP, SLIDE and THE WELL are its zones)");
  bridge_var("zones.reads", BRIDGE_U32, &g_reads, 0, "times zones.json was read and applied");
  bridge_var("zones.shape_reads", BRIDGE_U32, &g_shape_reads, 0, "times zones.json's nodes (each row's grip zone and animation zone) were read whole");
  bridge_var_str("zones.text", g_text, sizeof(g_text), 0, "the dock spot as last taken from the Grip Zones file");
  std::thread(FileThread).detach();
  REXGPU_INFO("[ZONES] link started, zones.on={}", g_on);
}

}  // namespace dkzones
