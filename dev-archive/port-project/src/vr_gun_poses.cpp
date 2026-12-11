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

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kPollMs = 200;              // the gun, the spot and the files looked at this often (Village: 0.2 s)
constexpr size_t kFileMax = 64u * 1024u;
constexpr const char* kAnyGun = "any gun";
constexpr const char* kTriggerSpot = "trigger pulled";   // the right hand's one spot (Village's name for it)
constexpr float kTriggerPulled = 0.5f;
constexpr int kLogMax = 40;               // "took / let go" lines in the log

std::mutex g_mu;
std::string g_gun_name, g_spot[2], g_pose[2];   // [0] the left hand, [1] the right (the app's order)
uint32_t g_reads = 0;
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
  const std::wstring dir = GunsDir();
  REXGPU_INFO("[POSES] the pose files' folder is ready (reframework\\data\\hand_poser\\guns beside the exe)");
  Taken taken[2];
  std::string said[2];
  int lines = 0;
  for (;;) {
    std::this_thread::sleep_for(std::chrono::milliseconds(kPollMs));
    // the gun: its plain name from the table (drawn in the hand in the last half second), else "gun <model number>"
    uint32_t model = 0;
    std::string left_spot;
    for (int z = 0; z < dkparts::kZones; ++z) {
      dkgun::ZoneNow now;
      dkgun::ZoneGet(z, &now);
      model = now.gun;
      if (now.docked) left_spot = now.label != nullptr && now.label[0] != 0 ? now.label : dkparts::ZoneKey(z);
    }
    dkgt::Rel rel;
    const int gi = dkgunmodel::HeldGun(&rel);
    const std::string gun = model == 0u ? std::string() : gi >= 0 ? std::string(dkgt::At(gi).name) : "gun " + std::to_string(model);
    const std::string right_spot = dkgun::RightTrigger() > kTriggerPulled ? kTriggerSpot : "";
    std::vector<std::string> names[2];
    if (!gun.empty()) {
      if (!left_spot.empty()) names[0] = {gun + " @ " + left_spot, std::string(kAnyGun) + " @ " + left_spot};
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
    dkposer::SetFilePoses(all);
    std::lock_guard<std::mutex> lock(g_mu);
    g_gun_name = gun;
    g_spot[0] = left_spot;
    g_spot[1] = gun.empty() ? std::string() : right_spot;
    g_pose[0] = taken[0].pose;
    g_pose[1] = taken[1].pose;
  }
}

}  // namespace

namespace dkgposes {

void Start() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("poses.reads", BRIDGE_U32, &g_reads, 0, "times a finger pose file was read");
  bridge_var_str("poses.text", g_text, sizeof(g_text), 0, "the pose file a hand last took or let go");
  std::thread(Thread).detach();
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
