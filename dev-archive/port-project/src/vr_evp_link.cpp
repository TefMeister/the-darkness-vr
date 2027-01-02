// vr_evp_link.cpp -- The Darkness VR: the game's half of Enhanced VR Presence (2026-12-06; Tefa: "can you try to get the
// very basic functions to work with The Darkness with EVP app, we will need to do a whole lot of tuning there too").
//
// Enhanced VR Presence (repo enhanced-vr-presence) was made for Visceral RE8 (puppet.h there). It talks through small
// files in the game's data folder; for The Darkness that is the Grip Zones folder this port already shares with the
// Grip Zones window (vr_zones_link.cpp), <folder of darknessrecomp.exe>\reframework\data\grip_zones\:
//   evp.json        WRITTEN BY THE APP, twice a second and at every change. Read here every kPollMs. Only "fly" is
//                   taken in this first step: the fly camera (vr_xr_head.h SetFly). A file older than kStaleMs (the
//                   app closed or hung) = fly off, so a closed app never leaves the picture flying.
//   evp_state.json  WRITTEN HERE every kStateMs: the gun in the right hand (its model number), fly, and the three
//                   zones of vr_one_gun.cpp (grip, part, well) with their sizes, which the app's Grip zones tab lists,
//                   and the head, the gun and the left hand in the ROOM (see WriteState) for the app's fly helpers.
//                   "w" (a zone's middle in the world) is not measured here yet: always 0 0 0, which the app uses only
//                   for the picking it no longer has switched on.
// The zones themselves are moved through zones.json, read by vr_zones_link.cpp as before.
// NOT in this step (RE8's EVP has them): puppet mode (a hand placed by the app), the moves on the slider, key frames,
// the hand onto a zone, the zone spheres. [compile-verified 2026-12-06]
// 2026-12-22 (DRK-039 "Moves"): the moves on the slider and their key frames, in Visceral RE8's own words, so the app
// needs no change (vr_part_move_logic.h, vr_one_gun.h):
//   evp_state.json  "partmoves": which Grip zones rows of the gun in hand have a move ("part" / "grip" -> "rack",
//                   "well" -> "mag-pull"); "part": who pulls it and how far; "move" / "step" / "steps" echoed
//   evp.json        "move" + "step" taken with the hand's "zone"
//   tracks.json     WRITTEN BY THE APP: the keys per gun number, per move. Read here when it changes.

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
#include <string>
#include <thread>

#include "vr_gun_parts.h"
#include "vr_one_gun.h"
#include "vr_part_move_logic.h"
#include "vr_xr_head.h"
#include "vr_gun_poses.h"
#include "vr_gun_aim.h"
#include "vr_holsters.h"
#include "vr_solids.h"
#include "vr_spheres.h"
#include "vr_body.h"
#include "vr_shot_clock.h"
#include "vr_zone_shapes_logic.h"
#include "vr_cores.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kPollMs = 50;          // evp.json read this often (RE8's b213 pace: the app's changes show at once)
constexpr int kStateEvery = 5;       // evp_state.json written every 5th poll (a quarter second)
constexpr uint64_t kStaleMs = 2000;  // evp.json older than this = the app is gone: fly off
constexpr size_t kFileMax = 64u * 1024u;

int32_t g_on = 1;                    // evp.on
int32_t g_fly_said = 0;              // evp.fly: what the app last said
char g_text[120] = "not started";    // evp.text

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

void WriteWhole(const std::wstring& file, const std::string& text) {
  const std::wstring tmp = file + L".game.tmp";
  if (FILE* f = _wfopen(tmp.c_str(), L"wb")) {
    std::fwrite(text.data(), 1, text.size(), f);
    std::fclose(f);
    MoveFileExW(tmp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING);
  }
}

// evp.json: its age in milliseconds (or ~0 when missing) and its text
uint64_t ReadSaid(const std::wstring& file, std::string* out) {
  WIN32_FILE_ATTRIBUTE_DATA fa;
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) return ~0ull;
  FILETIME now_ft;
  GetSystemTimeAsFileTime(&now_ft);
  const uint64_t now = (uint64_t(now_ft.dwHighDateTime) << 32) | now_ft.dwLowDateTime;
  const uint64_t wrote = (uint64_t(fa.ftLastWriteTime.dwHighDateTime) << 32) | fa.ftLastWriteTime.dwLowDateTime;
  const uint64_t age_ms = now > wrote ? (now - wrote) / 10000ull : 0ull;
  out->clear();
  if (FILE* f = _wfopen(file.c_str(), L"rb")) {   // the app writes it in place and shares it for reading
    char buf[4096];
    size_t n;
    while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0 && out->size() < kFileMax) out->append(buf, n);
    std::fclose(f);
  }
  return age_ms;
}

// "key": true / false in a flat JSON object (evp.json's shape: no nesting before its plain keys)
bool FindBool(const std::string& s, const char* key, bool* out) {
  const std::string want = std::string("\"") + key + "\"";
  const size_t at = s.find(want);
  if (at == std::string::npos) return false;
  size_t i = s.find(':', at + want.size());
  if (i == std::string::npos) return false;
  ++i;
  while (i < s.size() && (s[i] == ' ' || s[i] == '\t' || s[i] == '\r' || s[i] == '\n')) ++i;
  if (s.compare(i, 4, "true") == 0) { *out = true; return true; }
  if (s.compare(i, 5, "false") == 0) { *out = false; return true; }
  return false;
}

// "key": "text" in the same flat object (evp.json's "zone")
bool FindText(const std::string& s, const char* key, std::string* out) {
  const std::string want = std::string("\"") + key + "\"";
  const size_t at = s.find(want);
  if (at == std::string::npos) return false;
  const size_t a = s.find('"', s.find(':', at + want.size()));
  if (a == std::string::npos) return false;
  const size_t b = s.find('"', a + 1);
  if (b == std::string::npos) return false;
  *out = s.substr(a + 1, b - a - 1);
  return true;
}

// "key": number in the same flat object (evp.json's "step")
bool FindNumber(const std::string& s, const char* key, float* out) {
  const std::string want = std::string("\"") + key + "\"";
  const size_t at = s.find(want);
  if (at == std::string::npos) return false;
  const size_t i = s.find(':', at + want.size());
  if (i == std::string::npos) return false;
  const char* a = s.c_str() + i + 1;
  char* end = nullptr;
  const double v = std::strtod(a, &end);
  if (end == a) return false;
  *out = static_cast<float>(v);
  return true;
}

// "key": [a, b, c] in the same flat object (evp.json's "near_dir")
bool FindThree(const std::string& s, const char* key, float out[3]) {
  const std::string want = std::string("\"") + key + "\"";
  const size_t at = s.find(want);
  if (at == std::string::npos) return false;
  size_t i = s.find(':', at + want.size());
  if (i == std::string::npos) return false;
  i = s.find_first_not_of(" \t\r\n", i + 1);
  if (i == std::string::npos || s[i] != '[') return false;
  float v[3];
  const char* a = s.c_str() + i + 1;
  for (int k = 0; k < 3; ++k) {
    char* end = nullptr;
    v[k] = static_cast<float>(std::strtod(a, &end));
    if (end == a) return false;
    a = end;
    while (*a == ' ' || *a == ',' || *a == '\t' || *a == '\r' || *a == '\n') ++a;
  }
  for (int k = 0; k < 3; ++k) out[k] = v[k];
  return true;
}

// 2026-12-11 (DRK-039): the app's hold of the left hand on a zone: evp.json "puppet": true with "zone": "grip" / "part" /
// "well" (the Grip zones rows) and "lg" -> vr_one_gun.h AppHold. Anything else, or the app gone, lets the hand go.
// 2026-12-22 (Moves): and the move it names for that zone with its step -> AppMove. "rack" belongs to the slide's row
// (or a pump's front grip), "mag-pull" to the well; any other name is the app's hold key for a part that does not move.
bool g_hold_lg = false;
std::string g_move_said;            // the app's move while its hand is on a zone ("" = none); the file thread's own
float g_step_said = 0.0f;
void TakeHold(const std::string& text, bool fresh) {
  bool puppet = false, lg = false;
  std::string zone, move;
  int z = dkparts::kNone;
  if (fresh && FindBool(text, "puppet", &puppet) && puppet && FindText(text, "zone", &zone))
    for (int k = 0; k < dkparts::kZones; ++k)
      if (zone == dkparts::ZoneKey(k)) z = k;
  FindBool(text, "lg", &lg);
  g_hold_lg = z != dkparts::kNone && lg;
  dkgun::AppHold(z, g_hold_lg);
  int which = -1;
  float step = 0.0f;
  bool coming = false;   // 2027-01-01 (step E): the app's HAND APPROACH on its zone: "move": "near-<row>", "near_dir": the side it comes from
  float dir[3] = {1.0f, 0.0f, 0.0f};   // nothing said: the gun's left (the app's own rule)
  if (z != dkparts::kNone && FindText(text, "move", &move) && !move.empty()) {
    FindNumber(text, "step", &step);
    coming = move == std::string(dkgun::kMoveNearPrefix) + dkparts::ZoneKey(z);
    which = coming ? -1 : move == dkgun::kMoveRackName ? dkgun::kMoveRack : move == dkgun::kMoveMagName ? dkgun::kMoveMag : dkgun::kMoveSaid;
    if (coming) FindThree(text, "near_dir", dir);
  }
  g_move_said = which >= 0 || coming ? move : "";
  g_step_said = which >= 0 || coming ? step : 0.0f;
  dkgun::AppNear(coming, dir);
  dkgun::AppMove(which, step);   // the approach: no part's move, its step is the frame
}

// 2026-12-22 (Moves): tracks.json, the app's key frames. Read again when the file, the gun in hand or the app's own
// move changes; the three tracks of the gun in hand go to the hand code (an unreadable or missing file: three empty
// tracks, which add nothing).
uint64_t g_tracks_stamp = 0;
uint32_t g_tracks_gun = ~0u;
std::string g_tracks_said;
uint32_t g_tracks_reads = 0;        // evp.tracks_reads
int32_t g_tracks_keys[dkgun::kMoveTracks] = {};
void TakeTracks(const std::wstring& file, uint32_t gun) {
  WIN32_FILE_ATTRIBUTE_DATA fa;
  uint64_t stamp = 0;
  if (GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa))
    stamp = (uint64_t(fa.ftLastWriteTime.dwHighDateTime) << 32) | fa.ftLastWriteTime.dwLowDateTime;
  if (stamp == g_tracks_stamp && gun == g_tracks_gun && g_move_said == g_tracks_said) return;
  std::string text;
  if (stamp != 0u) {
    if (FILE* f = _wfopen(file.c_str(), L"rb")) {
      char buf[4096];
      size_t n;
      while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0 && text.size() < 16u * kFileMax) text.append(buf, n);
      std::fclose(f);
    } else {
      return;   // held by the app's swap this instant: looked at again at the next poll
    }
  }
  g_tracks_stamp = stamp;
  g_tracks_gun = gun;
  g_tracks_said = g_move_said;
  const std::string key = std::to_string(gun);
  const bool said_near = g_move_said.rfind(dkgun::kMoveNearPrefix, 0) == 0;
  const std::string names[dkgun::kMoveTracks] = {dkgun::kMoveRackName, dkgun::kMoveMagName,
                                                 g_move_said != dkgun::kMoveRackName && g_move_said != dkgun::kMoveMagName && !said_near ? g_move_said : std::string()};
  // 2027-01-01 (step E): every row's approach, "near-<row>" (the hand coming onto it: Village's HAND APPROACH)
  int near_keys[dkparts::kZones] = {};
  for (int z = 0; z < dkparts::kZones; ++z) {
    dkmove::Track t;
    if (gun != 0u) dkmove::Read(text, key, std::string(dkgun::kMoveNearPrefix) + dkparts::ZoneKey(z), &t);
    near_keys[z] = t.n;
    dkgun::SetNearTrack(z, &t);
  }
  if (near_keys[0] + near_keys[1] + near_keys[2] > 0)
    REXGPU_INFO("[EVP] tracks.json, gun {}: the approach onto grip {} keys, part {} keys, well {} keys", gun, near_keys[0], near_keys[1], near_keys[2]);
  for (int k = 0; k < dkgun::kMoveTracks; ++k) {
    dkmove::Track t;
    if (gun != 0u && !names[k].empty()) dkmove::Read(text, key, names[k], &t);
    g_tracks_keys[k] = t.n;
    dkgun::SetTrack(k, &t);
  }
  ++g_tracks_reads;
  REXGPU_INFO("[EVP] tracks.json read for gun {}: rack {} keys, mag-pull {} keys, '{}' {} keys", gun, g_tracks_keys[0], g_tracks_keys[1],
              names[2], g_tracks_keys[2]);
}

// 2026-12-22 (Moves): what the app's Grip zones tab needs to offer a part's move and show its pull (Visceral RE8's
// partmove.cpp state_json): "step" / "steps" / "move" echoed, "part", "partmoves".
std::string MovesJson() {
  dkgun::PartNow pn;
  dkgun::PartGet(&pn);
  std::string rows;
  // "spot" (2026-12-22, the fingers per key): the hand's spot word on that row, exactly as "lspot" says it; the app
  // names the key pose files of the row's move by it ("<gun> @ <spot> @ <frame>")
  auto row = [&rows](const char* r, const char* move, const char* title, int zone) {
    char one[240];
    std::snprintf(one, sizeof(one), "%s{\"row\":\"%s\",\"move\":\"%s\",\"title\":\"%s\",\"spot\":\"%s\"}", rows.empty() ? "" : ",", r, move, title,
                  dkgposes::SpotOf(zone).c_str());
    rows += one;
  };
  if (pn.rack_row_part) row("part", dkgun::kMoveRackName, pn.rack_title, dkparts::kSlide);
  if (pn.rack_row_grip) row("grip", dkgun::kMoveRackName, pn.rack_title, dkparts::kGrip);
  if (pn.mag_row_well) row("well", dkgun::kMoveMagName, "Magazine pull", dkparts::kWell);
  char head[260];
  std::snprintf(head, sizeof(head), "\"step\":%.2f,\"steps\":%d,\"move\":\"%s\",\"part\":{\"joint\":\"%s\",\"ok\":%s,\"p\":%.4f,\"by\":\"%s\"},",
                pn.step, pn.steps, pn.by == 1 ? g_move_said.c_str() : "", pn.joint, pn.ok ? "true" : "false", pn.p,
                pn.by == 1 ? "app" : pn.by == 2 ? "hand" : "none");
  return std::string(head) + "\"partmoves\":[" + rows + "],";
}

// q * v (OpenXR quaternion x y z w)
void Rotate(const float q[4], const float v[3], float out[3]) {
  const float x = q[0], y = q[1], z = q[2], w = q[3];
  const float tx = 2.0f * (y * v[2] - z * v[1]), ty = 2.0f * (z * v[0] - x * v[2]), tz = 2.0f * (x * v[1] - y * v[0]);
  out[0] = v[0] + w * tx + (y * tz - z * ty);
  out[1] = v[1] + w * ty + (z * tx - x * tz);
  out[2] = v[2] + w * tz + (x * ty - y * tx);
}

// 2026-12-11 (DRK-039, for the spheres): a zone's middle in the ROOM (the same space as "gun_w"): the right grip's pose,
// its axes as the port uses them on the gun (rows right, back, up = the pose's X, Y, minus Z), the Weapon tab's aim laid
// on, then the zone's spot along them. False = no right controller, or the gun has no such zone.
bool ZoneRoom(const dkxr::HandSample& h, int z, float out[3]) {
  float spot[3], reach = 0.0f, units = 0.0f;
  if (!(h.flags & 0x20u) || !(h.flags & 0x10u) || !dkgun::ZoneSpot(z, spot, &reach, &units) || units <= 1.0f) return false;
  const float unit[3][3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, -1}};
  float ax[3][3];
  for (int k = 0; k < 3; ++k) Rotate(h.grip[1] + 3, unit[k], ax[k]);
  for (int i = 0; i < 3; ++i) out[i] = h.grip[1][i];
  dkaim::MovePoint(ax, 1.0f, out);
  dkaim::TurnAxes(ax);
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) out[i] += spot[k] / units * ax[k][i];
  return true;
}

void WriteState(const std::wstring& file) {
  dkxr::HandSample hs;
  const bool have_hands = dkxr::LastHands(&hs);
  std::string zones;
  uint32_t gun = 0;
  bool docked = false;
  for (int z = 0; z < dkparts::kZones; ++z) {
    dkgun::ZoneNow now;
    dkgun::ZoneGet(z, &now);
    gun = now.gun;
    docked = docked || now.docked;
    if (now.gun == 0u || !now.on) continue;   // no gun out: no zones to list; 2026-12-07 (DRK-027): nor one this gun lacks
    char one[200];
    float w[3] = {0, 0, 0};
    if (have_hands) ZoneRoom(hs, z, w);
    std::snprintf(one, sizeof(one), "%s{\"id\":\"%s\",\"w\":[%.4f,%.4f,%.4f],\"r\":%.4f,\"fitted\":true,\"hand_m\":%.4f",
                  zones.empty() ? "" : ",", dkparts::ZoneKey(z), w[0], w[1], w[2], now.r_m, now.hand_m);
    // 2027-01-01 (step E): the row's shape as the port took it, the shared half's six keys ("at" = this port takes nodes)
    dkgun::ShapeNow sn;
    dkgun::ShapeGet(z, &sn);
    zones += one + dkshape::RowJson(sn.nodes, sn.anim, sn.at_m, sn.onpart, dkgposes::SpotOf(z), "l") + "}";
  }
  const bool held = gun != 0u && dkgun::AppHoldZone() != dkparts::kNone;   // the app's hand is on a zone of the gun in hand
  char head[460];   // 2026-12-11 (DRK-039): "tabs" = the app's tabs this port answers (the app shows the others as not yet)
  std::snprintf(head, sizeof(head),
                "{\"game\":\"the-darkness\",\"tabs\":[\"zones\",\"poses\",\"weapon\",\"holsters\",\"timings\",\"collision\",\"spheres\",\"body\",\"freeze\",\"game\"],\"gun\":%u,\"puppet\":%s,\"fly\":%s,\"hands\":true,\"lg\":%s,"
                "\"mag\":0,\"dock\":%d,\"zone\":\"%s\",",
                gun, held ? "true" : "false", dkxr::FlyNow() ? "true" : "false", held && g_hold_lg ? "true" : "false", docked ? 1 : 0,
                held ? dkparts::ZoneKey(dkgun::AppHoldZone()) : "");
  // THE PLACES, for the app's "Look at the gun", "Look at left hand" and "round" (they fly round a place). Given in the
  // ROOM (the simulator's metres, +Y up), not in the game's world: the app maps its world to the room from "cam_w" against
  // "hmd_room", so with both the same head the map is the room itself. The drawn hands sit where the controllers are
  // (vr_hand_ik.cpp lays each controller's place against the head along the camera's rows), so the right controller is
  // the gun's place and the left one the left hand's. While flying, the head is the one the game keeps (LastHands).
  std::string places;
  dkxr::HandSample h;
  if (dkxr::LastHands(&h)) {
    auto seven = [](const char* key, const float p[3], const float q[4]) {
      char s[200];
      std::snprintf(s, sizeof(s), "\"%s\":[%.4f,%.4f,%.4f,%.5f,%.5f,%.5f,%.5f],", key, p[0], p[1], p[2], q[0], q[1], q[2], q[3]);
      return std::string(s);
    };
    places += seven("cam_w", h.head_p, h.head_q) + seven("hmd_room", h.head_p, h.head_q);
    if (h.flags & 0x20u) places += seven("gun_w", h.grip[1], h.grip[1] + 3) + seven("rhand_w", h.grip[1], h.grip[1] + 3);
    if (h.flags & 0x02u) places += seven("lhand_w", h.grip[0], h.grip[0] + 3);
  }
  // the body spots in the room, for the same head (the Holsters tab's spheres, when something draws them)
  std::string spots;
  if (have_hands) {
    float at[dkhol::kSpots][3], reach = 0.0f;
    const char* keys[dkhol::kSpots];
    const int n = dkhol::SpotsRoom(hs.head_p, hs.head_q, at, keys, &reach);
    for (int k = 0; k < n; ++k) {
      char one[120];
      std::snprintf(one, sizeof(one), "%s{\"id\":\"%s\",\"w\":[%.4f,%.4f,%.4f],\"r\":%.4f}", k ? "," : "", keys[k], at[k][0], at[k][1], at[k][2], reach);
      spots += one;
    }
  }
  WriteWhole(file, std::string(head) + MovesJson() + places + dkgposes::StateJson() + dkspheres::StateJson() + dksolids::StateJson() + dkkick::StateJson() + "\"spots\":[" + spots + "],\"zones\":[" + zones + "]}\n");
}

void FileThread() {
  dkcores::ThisThreadIsAHelper();   // 2027-01-02 (DRK-115): one of our small threads
  const std::wstring dir = DataDir(), said = dir + L"evp.json", state = dir + L"evp_state.json", tracks = dir + L"tracks.json";
  REXGPU_INFO("[EVP] link folder ready (reframework\\data\\grip_zones beside the exe): evp.json in, evp_state.json out");
  std::string text;
  bool fly_was = false;
  for (uint64_t tick = 0;; ++tick) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
    bool fly = false;
    if (g_on == 1) {
      const uint64_t age = ReadSaid(said, &text);
      bool f = false;
      fly = age <= kStaleMs && FindBool(text, "fly", &f) && f;
      // the app rewrites evp.json in place: a read that meets the rewrite sees an empty or cut-off file. That is "not
      // yet" (Village's rule), not "the app let go": the hold and the move stay as they were for this poll.
      const bool whole = age > kStaleMs || text.find('}') != std::string::npos;
      if (whole) TakeHold(text, age <= kStaleMs);
      if (whole) {   // 2026-12-28 (DRK-039): the Timings tab's FIRE; the app gone = let go
        bool fire = false;
        float seq = 0.0f, frame = 0.0f, slow = 0.0f;
        if (age <= kStaleMs) {
          FindBool(text, "fire", &fire);
          FindNumber(text, "fire_seq", &seq);
          FindNumber(text, "fire_frame", &frame);
          FindNumber(text, "fire_slow", &slow);
        }
        dkkick::SayFire(fire, seq, frame, slow);
      }
      {
        dkgun::ZoneNow zn;
        dkgun::ZoneGet(0, &zn);
        TakeTracks(tracks, zn.gun);
      }
      dkkick::Poll(dir);      // 2026-12-28 (DRK-039): the Timings tab's kick.json
      dklimbs::Poll(dir);     // 2026-12-28 (DRK-039): the Body tab's body.json
      dksolids::Poll(dir);    // 2026-12-28 (DRK-039): the same tab's solids.json, the body and the world
      dkspheres::Poll(dir);   // 2026-12-28 (DRK-039): the Spheres tab's handzones.json
      if (tick % kStateEvery == 0) WriteState(state);
      std::snprintf(g_text, sizeof(g_text), "evp.json %s, fly %s",
                    age == ~0ull ? "not there" : age <= kStaleMs ? "fresh" : "old (the app is gone)", fly ? "on" : "off");
    }
    if (g_on != 1) {
      dkgun::AppHold(dkparts::kNone, false);
      dkgun::AppMove(-1, 0.0f);
    }
    g_fly_said = fly ? 1 : 0;
    dkxr::SetFly(fly);
    if (fly != fly_was) {
      fly_was = fly;
      REXGPU_INFO("[EVP] the app says fly {}", fly ? "ON" : "off");
    }
  }
}

}  // namespace

namespace dkevp {

void Start() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* v = std::getenv("DK_EVP")) g_on = v[0] == '1' ? 1 : 0;
  bridge_var("evp.on", BRIDGE_I32, &g_on, 1, "1 = talk to Enhanced VR Presence (evp.json in, evp_state.json out)");
  bridge_var("evp.fly", BRIDGE_I32, &g_fly_said, 0, "1 = the app says the camera flies");
  bridge_var_str("evp.text", g_text, sizeof(g_text), 0, "the link as last seen");
  bridge_var("evp.tracks_reads", BRIDGE_U32, &g_tracks_reads, 0, "times tracks.json (the app's key frames) was read for the gun in hand");
  bridge_var("evp.rack_keys", BRIDGE_I32, &g_tracks_keys[0], 0, "keys of the gun in hand's rack move in tracks.json (0 = none: the hand as before)");
  bridge_var("evp.mag_keys", BRIDGE_I32, &g_tracks_keys[1], 0, "keys of its magazine pull");
  bridge_var("evp.hold_keys", BRIDGE_I32, &g_tracks_keys[2], 0, "keys of the app's own move for the zone its hand is on (a hold key)");
  dkxr::RegisterFlyVars();
  dkkick::RegisterVars();      // 2026-12-28 (DRK-039): the Timings tab
  dklimbs::RegisterVars();     // 2026-12-28 (DRK-039): the Body tab
  dksolids::RegisterVars();
  dkspheres::RegisterVars();   // 2026-12-28 (DRK-039): the Spheres tab's hand spheres
  dkgposes::Start();   // 2026-12-11 (DRK-039): the Hand poses tab's per-gun finger files
  std::thread(FileThread).detach();
  REXGPU_INFO("[EVP] link started, evp.on={}", g_on);
}

}  // namespace dkevp
