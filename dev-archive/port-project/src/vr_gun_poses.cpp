// vr_gun_poses.cpp -- see vr_gun_poses.h: picks the finger pose file for each hand on the gun (the Hand poses tab).

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <windows.h>

#include "vr_gun_model.h"
#include "vr_gun_parts.h"
#include "vr_gun_poses.h"
#include "vr_gun_table.h"
#include "vr_hand_poser_link.h"
#include "vr_one_gun.h"
#include "vr_part_move_logic.h"
#include "vr_pose_keys_logic.h"
#include "vr_cores.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kPollMs = 200;              // the gun, the spot and the files looked at this often (Village: 0.2 s)
constexpr size_t kFileMax = 64u * 1024u;
constexpr const char* kAnyGun = "any gun";
constexpr const char* kFreeSpot = "free";            // 2027-01-01: a left hand in no zone, a zone of its own (the shared half's word)
constexpr const char* kReadyAt = "ready at ";        // ... and one coming onto a row: "ready at <spot>"
constexpr const char* kTriggerSpot = "trigger pulled";   // the right hand's one spot (Village's name for it)
constexpr float kTriggerPulled = 0.5f;
constexpr int kLogMax = 40;               // "took / let go" lines in the log

std::mutex g_mu;
std::string g_gun_name, g_spot[2], g_pose[2];   // [0] the left hand, [1] the right (the app's order)
uint32_t g_reads = 0;
int32_t g_keys_shown = 0;                 // poses.keys
char g_text[160] = "no pose file in use";

std::wstring GunsDir() {
  wchar_t exe[MAX_PATH];
  const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
  std::wstring dir(exe, n);
  dir = dir.substr(0, dir.find_last_of(L"\\/") + 1);
  for (const wchar_t* part : {L"reframework\\", L"data\\", L"hand_poser\\", L"guns\\"}) {
    dir += part;
    CreateDirectoryW(dir.c_str(), nullptr);   // already there is fine
  }
  return dir;
}

// the app's own rule for a pose's file name (TabPoses.cs PoseSafe)
std::wstring FileOf(const std::string& pose) {
  std::wstring w;
  for (char c : pose) w += (c == '<' || c == '>' || c == ':' || c == '"' || c == '/' || c == '\\' || c == '|' || c == '?' || c == '*') ? L'_' : static_cast<wchar_t>(static_cast<unsigned char>(c));
  return w + L".json";
}

bool ReadWhole(const std::wstring& file, std::string* out) {
  FILE* f = _wfopen(file.c_str(), L"rb");
  if (!f) return false;
  out->clear();
  char buf[4096];
  size_t n;
  while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0 && out->size() < kFileMax) out->append(buf, n);
  std::fclose(f);
  return true;
}

std::string JsonStr(const std::string& s) {
  std::string o = "\"";
  for (char c : s) { if (c == '"' || c == '\\') o += '\\'; o += c; }
  return o + "\"";
}

struct Taken {                 // one hand's pose file as last read
  std::string pose;            // "" = none
  FILETIME wrote = {};
  std::map<int, std::array<float, 3>> joints;
};

// The first of `names` that is a file with joints of that hand; re-read only when its write time changed. A file that
// cannot be parsed this moment (the app is half way through writing it) keeps what was read before.
void Pick(const std::wstring& dir, const std::vector<std::string>& names, bool left, Taken* t) {
  for (const std::string& name : names) {
    const std::wstring file = dir + FileOf(name);
    WIN32_FILE_ATTRIBUTE_DATA fa;
    if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) continue;
    if (t->pose == name && CompareFileTime(&fa.ftLastWriteTime, &t->wrote) == 0) return;   // as it was
    std::string text;
    std::map<int, std::array<float, 3>> joints;
    if (!ReadWhole(file, &text) || !dkposer::ParsePose(text, left, &joints)) { if (t->pose == name) return; continue; }
    if (joints.empty()) continue;   // a file with none of this hand's joints is no pose for it
    t->pose = name;
    t->wrote = fa.ftLastWriteTime;
    t->joints = std::move(joints);
    ++g_reads;
    return;
  }
  *t = Taken{};
}

void Thread() {
  dkcores::ThisThreadIsAHelper();   // 2027-01-02 (DRK-115): one of our small threads
  const std::wstring dir = GunsDir();
  REXGPU_INFO("[POSES] the pose files' folder is ready (reframework\\data\\hand_poser\\guns beside the exe)");
  Taken taken[2];
  std::map<int, Taken> key_taken;   // the left hand's key files of its zone's move, by frame (2026-12-22, the fingers per key)
  std::string said[2];
  int lines = 0;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
    // the gun: its plain name from the table (drawn in the hand in the last half second), else "gun <model number>"
    uint32_t model = 0;
    std::string left_spot;
    int left_zone = dkparts::kNone;
    for (int z = 0; z < dkparts::kZones; ++z) {
      dkgun::ZoneNow now;
      dkgun::ZoneGet(z, &now);
      model = now.gun;
      if (now.docked) { left_spot = dkgposes::SpotOf(z); left_zone = z; }
    }
    // 2027-01-01 (DRK-039, step E; RE8-368): a left hand in no zone is the spot "free", a zone of its own; one coming onto a
    // row that has an approach (or walked there by the app) is "ready at <spot>", and falls back on the free hand's files
    bool coming = false;
    if (model != 0u && left_spot.empty()) {
      dkgun::NearNow nn;
      dkgun::NearGet(&nn);
      coming = nn.zone >= 0 && (nn.keyed || nn.by == 1);
      if (coming) { left_spot = std::string(kReadyAt) + dkgposes::SpotOf(nn.zone); left_zone = nn.zone; }
      else left_spot = kFreeSpot;
    }
    dkgt::Rel rel;
    const int gi = dkgunmodel::HeldGun(&rel);
    const std::string gun = model == 0u ? std::string() : gi >= 0 ? std::string(dkgt::At(gi).name) : "gun " + std::to_string(model);
    const std::string right_spot = dkgun::RightTrigger() > kTriggerPulled ? kTriggerSpot : "";
    std::vector<std::string> names[2];
    if (!gun.empty()) {
      if (!left_spot.empty()) names[0] = {gun + " @ " + left_spot, std::string(kAnyGun) + " @ " + left_spot};
      if (coming) { names[0].push_back(gun + " @ " + kFreeSpot); names[0].push_back(std::string(kAnyGun) + " @ " + kFreeSpot); }
      // the right hand holds the gun: its own file; with the trigger pulled, that spot's file first (Village's rule)
      if (!right_spot.empty()) names[1] = {gun + " @ " + right_spot, std::string(kAnyGun) + " @ " + right_spot};
      names[1].push_back(gun);
    }
    std::map<int, std::array<float, 3>> all;
    for (int hand = 0; hand < 2; ++hand) {
      Pick(dir, names[hand], hand == 0, &taken[hand]);
      for (const auto& kv : taken[hand].joints) all[kv.first] = kv.second;
      if (taken[hand].pose != said[hand]) {
        said[hand] = taken[hand].pose;
        std::snprintf(g_text, sizeof(g_text), "the %s hand: %s", hand == 0 ? "left" : "right",
                      said[hand].empty() ? "no pose file, the game's own fingers" : said[hand].c_str());
        if (lines++ < kLogMax) REXGPU_INFO("[POSES] {} ({} joints)", g_text, taken[hand].joints.size());
      }
    }
    // 2026-12-22 (DRK-039, the fingers per key of a move): the move the docked ZONE has (not the move being played: the
    // files are then in memory before a pull starts; a quick rack is over inside one poll), its track's key frames, and
    // for each frame N > 0 the one file "<gun> @ <spot> @ N" (no "any gun" form, as Village). Frame 0 = the spot's own.
    dkpk::Set keys;
    dkgun::PartNow part;
    dkgun::PartGet(&part);
    int move = -1;
    if (!gun.empty() && !left_spot.empty() && coming) move = dkgun::kMoveNear;   // the approach's keys: "<gun> @ ready at <spot> @ N"
    else if (!gun.empty() && !left_spot.empty() && left_zone != dkparts::kNone) {
      if ((left_zone == dkparts::kSlide && part.rack_row_part) || (left_zone == dkparts::kGrip && part.rack_row_grip)) move = dkgun::kMoveRack;
      else if (left_zone == dkparts::kWell && part.mag_row_well) move = dkgun::kMoveMag;
    }
    int at[dkmove::kMaxKeys];
    const int n_at = move == dkgun::kMoveNear ? dkgun::NearKeys(left_zone, at, dkmove::kMaxKeys) : move >= 0 ? dkgun::TrackKeys(move, at, dkmove::kMaxKeys) : 0;
    std::map<int, Taken> next;
    for (int i = 0; i < n_at; ++i) {
      if (at[i] <= 0 || next.count(at[i])) continue;
      Taken t;
      const auto had = key_taken.find(at[i]);
      if (had != key_taken.end()) t = std::move(had->second);
      Pick(dir, {gun + " @ " + left_spot + " @ " + std::to_string(at[i])}, true, &t);
      if (!t.pose.empty()) next[at[i]] = std::move(t);
    }
    key_taken.swap(next);
    std::string lower = taken[0].pose;   // the file the left hand is on: inside a move, the lower key's
    if (!key_taken.empty()) {
      keys.move = move;
      keys.zone = left_zone;
      if (!taken[0].joints.empty()) keys.keys.push_back({0, taken[0].joints});
      for (const auto& kv : key_taken) keys.keys.push_back({kv.first, kv.second.joints});
      dkpk::Joints unused;
      int lo = 0, hi = 0;
      float k = 0.0f;
      if (part.which == move && part.zone == left_zone && dkpk::Blend(keys.keys, part.step, &unused, &lo, &hi, &k) && lo > 0) lower = key_taken[lo].pose;
    }
    if (static_cast<int32_t>(key_taken.size()) != g_keys_shown) {
      g_keys_shown = static_cast<int32_t>(key_taken.size());
      if (lines++ < kLogMax)
        REXGPU_INFO("[POSES] the left hand on '{}': {} key pose file(s) along its move ({} keys in the track)", left_spot, g_keys_shown, n_at);
    }
    dkposer::SetFilePoses(all, keys);
    std::lock_guard<std::mutex> lock(g_mu);
    g_gun_name = gun;
    g_spot[0] = left_spot;
    g_spot[1] = gun.empty() ? std::string() : right_spot;
    g_pose[0] = lower;
    g_pose[1] = taken[1].pose;
  }
}

}  // namespace

namespace dkgposes {

void Start() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("poses.keys", BRIDGE_I32, &g_keys_shown, 0, "key pose files in memory for the move of the zone the left hand is on");
  bridge_var("poses.reads", BRIDGE_U32, &g_reads, 0, "times a finger pose file was read");
  bridge_var_str("poses.text", g_text, sizeof(g_text), 0, "the pose file a hand last took or let go");
  std::thread(Thread).detach();
}

std::string SpotOf(int zone) {
  dkgun::ZoneNow now;
  dkgun::ZoneGet(zone, &now);
  return now.label != nullptr && now.label[0] != 0 ? now.label : dkparts::ZoneKey(zone);
}

std::string StateJson() {
  std::string s;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    s = "\"gunname\":" + JsonStr(g_gun_name) + ",\"lspot\":" + JsonStr(g_spot[0]) + ",\"rspot\":" + JsonStr(g_spot[1]) +
        ",\"lpose\":" + JsonStr(g_pose[0]) + ",\"rpose\":" + JsonStr(g_pose[1]) + ",";
  }
  for (int hand = 0; hand < 2; ++hand) {
    float f[dkposer::kFingerNumbers];
    if (!dkposer::Fingers(hand, f)) continue;
    s += hand == 0 ? "\"lj\":[" : "\"rj\":[";
    for (int i = 0; i < dkposer::kFingerNumbers; ++i) {
      char one[24];
      std::snprintf(one, sizeof(one), "%s%.2f", i ? "," : "", f[i]);
      s += one;
    }
    s += "],";
  }
  return s;
}

}  // namespace dkgposes
