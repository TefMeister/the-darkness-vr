// The Darkness VR: Enhanced VR Presence's Timings tab on the port (2026-12-28, DRK-039): FIRE held on a frame and the RECOIL
// KICK. The rules and the files' words: vr_shot_clock_logic.h.
//
// WHICH STEP RUNS LAST. The gun in the right hand is drawn where the hand is, and the hand goes where vr_hand_ik.cpp puts
// the right controller. Feed() there makes the controller's place and axes (the Weapon tab's aim laid on), turns a long gun
// toward the left hand, and THEN lays the kick on (LayOn), before the body touch and the dock: so the drawn gun, its hand
// and a docked left hand ride the kick together. The rotation hook does the same to the axes (TurnOn), after it has handed
// the shot and the two-hand aim the axes without the kick.
// THE SHOT leaves along the drawn gun's barrel (shot.aim 2), which carries the kick when a second round leaves during the
// first one's: ShotLine takes it out again (kick.undo_deg / kick.undo_cm say how much at the last shot).
// THE SLIDE: a gun that loads itself has it sent back and home on the shot's frames, on top of what the game's own
// animation moved it (kick.game_slide shows that), never added to it.
// PLAY SLOW slows this clock only: the kick and the slide. The game's own part of a shot (the flash) runs at full speed.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include <windows.h>

#include "vr_shot_clock.h"
#include "vr_shot_clock_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr size_t kFileMax = 1u << 18;
constexpr float kCmPerM = 100.0f;
constexpr float kRadToDeg = 57.29577951f;
constexpr int kLogMax = 40;
int32_t g_on = 1;                    // kick.on / DK_VR_KICK
int32_t g_slide_on = 1;              // kick.slide
float g_travel = 1.6f;               // kick.travel: a slide's whole way back, world units (vr_gun_parts.h's travel)

std::mutex g_mu;
dkkick::Guns g_guns;                 // kick.json as last read
dkkick::Clock g_clock;
dkkick::Now g_now;                   // of the last hand sample
bool g_sampled = false;
uint32_t g_serial = 0, g_gun = 0;
dkkick::Pose g_aimed, g_kicked;      // the right hand as last laid on
bool g_laid = false;
bool g_have = false;
FILETIME g_file_time = {};

int32_t g_state = 0, g_in_shot = 0;
float g_frame = 0.0f, g_frames = 0.0f, g_back = 0.0f, g_up = 0.0f, g_pitch = 0.0f, g_slide = 0.0f, g_game_slide = 0.0f, g_game_slide_max = 0.0f;
float g_undo_deg = 0.0f, g_undo_cm = 0.0f, g_units_per_cm = 0.3937f;
uint32_t g_shots = 0, g_reads = 0, g_bad = 0, g_laid_n = 0, g_undone = 0;
char g_text[160] = "no kick.json: the built-in kick";
std::atomic<int> g_log{0};

double NowS() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

void Say(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[KICK] {}", what);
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

bool Kicks() { return g_on == 1 && g_sampled && g_now.in_shot; }

}  // namespace

namespace dkkick {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_KICK")) g_on = std::atoi(e);
  bridge_var("kick.on", BRIDGE_I32, &g_on, 1, "1 = the gun kicks back in the hand on a shot (kick.json, the Timings tab); 0 = it stands still");
  bridge_var("kick.slide", BRIDGE_I32, &g_slide_on, 1, "1 = a gun that loads itself has its slide sent back and home on a shot");
  bridge_var("kick.travel", BRIDGE_F32, &g_travel, 1, "how far a slide goes back on a shot, world units (about inches)");
  bridge_var("kick.state", BRIDGE_I32, &g_state, 0, "FIRE: 0 idle, 1 armed for the next shot, 2 holding it on a frame, 3 playing it slowed");
  bridge_var("kick.in_shot", BRIDGE_I32, &g_in_shot, 0, "1 while a shot's frames run or are held");
  bridge_var("kick.frame", BRIDGE_F32, &g_frame, 0, "the shot's frame now (60 a second)");
  bridge_var("kick.frames", BRIDGE_F32, &g_frames, 0, "how many frames a shot of this gun has");
  bridge_var("kick.back", BRIDGE_F32, &g_back, 0, "the gun pushed back now, cm");
  bridge_var("kick.up", BRIDGE_F32, &g_up, 0, "... lifted, cm");
  bridge_var("kick.pitch", BRIDGE_F32, &g_pitch, 0, "... its muzzle tipped up, degrees");
  bridge_var("kick.slide_back", BRIDGE_F32, &g_slide, 0, "how far back the shot has the slide now, world units");
  bridge_var("kick.game_slide", BRIDGE_F32, &g_game_slide, 0, "how far back the game's own animation has it now, world units");
  bridge_var("kick.game_slide_max", BRIDGE_F32, &g_game_slide_max, 1, "... the furthest since this was last set to 0");
  bridge_var("kick.undo_deg", BRIDGE_F32, &g_undo_deg, 0, "the kick taken out of the last shot's direction, degrees (0 = the gun stood still)");
  bridge_var("kick.undo_cm", BRIDGE_F32, &g_undo_cm, 0, "... out of the place it started at, cm");
  bridge_var("kick.undone", BRIDGE_U32, &g_undone, 0, "shots whose line had a kick taken out");
  bridge_var("kick.shots", BRIDGE_U32, &g_shots, 0, "shots of the player's that started the clock");
  bridge_var("kick.laid", BRIDGE_U32, &g_laid_n, 0, "hand solves with a kick laid on");
  bridge_var("kick.reads", BRIDGE_U32, &g_reads, 0, "times kick.json was read");
  bridge_var("kick.bad", BRIDGE_U32, &g_bad, 0, "times it was not a whole file (caught half-written)");
  bridge_var_str("kick.text", g_text, sizeof(g_text), 0, "the kick's last event");
}

void Poll(const std::wstring& dir) {
  RegisterVars();
  const std::wstring file = dir + L"kick.json";
  WIN32_FILE_ATTRIBUTE_DATA fa;
  std::lock_guard<std::mutex> lock(g_mu);
  if (!GetFileAttributesExW(file.c_str(), GetFileExInfoStandard, &fa)) {
    if (g_have) {
      g_have = false;
      g_guns.clear();
      Say("kick.json is gone: the built-in kick");
    }
    return;
  }
  if (g_have && CompareFileTime(&fa.ftLastWriteTime, &g_file_time) == 0) return;
  std::string text;
  Guns fresh;
  if (!ReadWhole(file, &text) || !Parse(text, &fresh)) {   // the next poll gets it
    ++g_bad;
    return;
  }
  g_guns = std::move(fresh);
  g_have = true;
  g_file_time = fa.ftLastWriteTime;
  ++g_reads;
  char what[120];
  std::snprintf(what, sizeof(what), "kick.json read: keys for %d gun(s)", static_cast<int>(g_guns.size()));
  Say(what);
}

void SayFire(bool fire, double seq, float frame, float slow) {
  std::lock_guard<std::mutex> lock(g_mu);
  Said s;
  s.fire = fire;
  s.seq = seq;
  s.frame = frame;
  s.slow = slow;
  g_clock.Say(s, NowS());
}

std::string StateJson() {
  std::lock_guard<std::mutex> lock(g_mu);
  char s[200];
  std::snprintf(s, sizeof(s), "\"fire\":{\"state\":\"%s\",\"clip\":0,\"frames\":%.1f,\"frame\":%.2f,\"body\":\"none\"},", StateName(g_now.state),
                g_now.frames > 0.0f ? g_now.frames : kFramesMin, g_now.frame);
  return s;
}

void Shot() {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_gun == 0u) return;
  g_clock.Shot(NowS(), g_gun);
  ++g_shots;
}

void Sample(uint32_t serial, uint32_t gun) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_sampled && serial == g_serial && gun == g_gun) return;
  g_sampled = true;
  g_serial = serial;
  g_gun = gun;
  const int was = g_now.state;
  g_now = g_clock.Step(NowS(), gun, KeysFor(g_guns, gun));
  g_state = g_now.state;
  g_in_shot = g_now.in_shot ? 1 : 0;
  g_frame = g_now.frame;
  g_frames = g_now.frames;
  const Kick k = Kicks() ? g_now.kick : Kick{};
  g_back = k.back;
  g_up = k.up;
  g_pitch = k.pitch;
  if (was != g_now.state) {
    char what[120];
    std::snprintf(what, sizeof(what), "FIRE: %s (gun %u, frame %.1f of %.0f)", StateName(g_now.state), gun, g_now.frame, g_now.frames);
    Say(what);
  }
}

void LayOn(float units_per_m, float pt[3], float ax[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_units_per_cm = units_per_m / kCmPerM;
  std::memcpy(g_aimed.pt, pt, sizeof(g_aimed.pt));
  std::memcpy(g_aimed.ax, ax, sizeof(g_aimed.ax));
  g_kicked = g_aimed;
  g_laid = Kicks();
  if (!g_laid) return;
  Lay(g_now.kick, g_units_per_cm, &g_kicked);
  std::memcpy(pt, g_kicked.pt, sizeof(g_kicked.pt));
  std::memcpy(ax, g_kicked.ax, sizeof(g_kicked.ax));
  ++g_laid_n;
}

void TurnOn(float ax[3][3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (Kicks()) Turn(g_now.kick, ax);
}

float SlideBack(bool loads_itself, float game_back) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_game_slide = game_back;
  g_game_slide_max = std::max(g_game_slide_max, game_back);
  const float want = loads_itself && g_slide_on == 1 && Kicks() ? g_now.slide * g_travel : 0.0f;
  g_slide = want;
  return std::max(0.0f, want - std::max(0.0f, game_back));
}

void ShotLine(float muzzle[3], float barrel[3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_undo_deg = g_undo_cm = 0.0f;
  if (!g_laid) return;
  const float m0[3] = {muzzle[0], muzzle[1], muzzle[2]}, b0[3] = {barrel[0], barrel[1], barrel[2]};
  UndoPoint(g_aimed, g_kicked, muzzle);
  UndoDir(g_aimed, g_kicked, barrel);
  float dot = 0.0f, d2 = 0.0f;
  for (int i = 0; i < 3; ++i) {
    dot += b0[i] * barrel[i];
    d2 += (muzzle[i] - m0[i]) * (muzzle[i] - m0[i]);
  }
  g_undo_deg = std::acos(std::clamp(dot, -1.0f, 1.0f)) * kRadToDeg;
  g_undo_cm = g_units_per_cm > 0.0f ? std::sqrt(d2) / g_units_per_cm : 0.0f;
  ++g_undone;
}

}  // namespace dkkick
