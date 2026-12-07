// The Darkness VR: the hand poser (2026-10-29).
//
// Tefa, first wear with the turning hands: "hands are fine, but need rotating the right way". The old line-up was
// taken by itself at the first moment the hands were used, whatever way the controllers were held then, and from
// whichever character's hand solved first (other characters' hands were fed too). This replaces it with a line-up
// Tefa does on purpose, in the headset, and keeps it in a file so it is there at every launch.
//
// The pose of a hand is a fixed 3x3 O per hand: the hand bone's axes written in the controller's own axes. The hand's
// rows are O * C (C = the controller's axes in the world), so turning the controller turns the hand by the same turn.
// Lining up takes O = H * C^T, H being the animation's rows at that moment: the controller as held then counts as
// the game's own hand pose.
//
// In the headset (the controllers only, no desk):
//   hold B and Y together for 1 s   pose mode on: both hands go back to the game's own angle, and the game gets no
//                                   controller buttons or sticks (the Xbox pad still works);
//   pull a trigger                  that hand is lined up: hold the controller the way the game's hand looks first;
//   that hand's stick               turns the lined-up hand a little: left/right turns it, up/down tilts it; with
//                                   that hand's grip held, left/right rolls it;
//   hold B and Y for 1 s again      pose mode off, and the pose is saved to dk_hand_pose.txt beside the game.
//   (2026-11-05) left alone           pose mode switches ITSELF off (and saves) after kIdleOffS with no trigger pull
//                                   and no stick turn: on 2026-10-30 it was left on by accident and ate every button
//                                   for 7 minutes, which looked like a broken build.
// From the desk (bridge): pose.on, pose.lineup, pose.hand + pose.yaw/pitch/roll (degrees, applied once), pose.save.
//
// Sets: one pose per set, pose.set picks which (0 = empty hands). The other sets are for the guns, once the game
// tells us which gun is in the hand; until then only set 0 is used.
// (2026-11-06, Tefa: "weapons sit wrong in Jackie's hands") the gun slots, picked by hand until the game tells us
// which gun is held: kSets slots, 0 = empty hands, 1.. = one per gun (which gun goes in which slot is Tefa's choice).
//   in pose mode, A                 the next slot (after the last, back to 0);
//   in pose mode, X                 the slot before;
// a slot with no pose of its own uses slot 0's (the empty hands) until it is lined up; the slot in use is saved in
// dk_hand_pose.txt ("active N") so it is the same at the next launch. There is no sign in the headset yet of which
// slot is on (the log and pose.text say it); a buzz per slot needs a haptic action in the SDK (a board row).
// [compile-verified] at most until it has run.

#include "generated/default/darknessrecomp_pch.h"

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <mutex>

#include <windows.h>

#include "vr_gun_lineup.h"
#include "vr_hand_pose.h"

namespace {

constexpr const char* kPoseFile = "dk_hand_pose.txt";   // beside the game (the launch scripts start it there)
constexpr int kSets = 9;                               // 0 = empty hands, 1-8 = the guns (2026-11-06: was 4)
constexpr uint32_t kRawA = 0x1000, kRawB = 0x2000, kRawX = 0x4000, kRawY = 0x8000;  // raw bits (SDK patch 11)
constexpr uint32_t kRawGrip[2] = {0x0100, 0x0200};     // left, right grip squeezed past half
constexpr int kComboHoldMs = 1000;                     // B + Y held this long switches pose mode
constexpr float kTriggerPulled = 0.8f, kTriggerLetGo = 0.3f;
constexpr float kStickDead = 0.2f;
constexpr float kNudgeDegPerS = 45.f;                  // a stick pushed all the way turns the hand this fast
constexpr float kDegToRad = 3.14159265f / 180.f;
constexpr float kMaxStepS = 0.1f;                      // a longer gap between solves turns no further than this
constexpr int kIdleOffS = 60;                          // pose mode left untouched this long switches itself off
constexpr int kStillOnLogS = 15;                       // while on, a log line this often says so (and how long is left)

std::mutex g_pm;
int32_t g_set = 0;                     // pose.set
// WHICH GUN IS HELD (2026-11-10): the player's ClientData + 0x1BE8 is 0 with empty hands and a number once guns are out
// (6 with the two pistols) [measured 2026-11-10, simulator, n=1: the right trigger drew them, the word went 0 -> 6 and
// the two clip counts beside it 0 -> 12 / 12]. With pose.auto = 1 the slot follows it by itself: 0 = slot 0 (empty
// hands); a number met for the first time takes the slot in use if that is a gun slot nobody owns yet, else the next
// free gun slot, and is remembered in the pose file ("gun <slot> <number>"). Whether every gun has its own number is
// NOT known yet (this save holds one weapon): if two guns share one, they share a slot, as before.
int32_t g_auto = 1;                    // pose.auto
uint32_t g_held = 0xFFFFFFFFu;         // pose.held: the number read last (all ones = none read yet)
int g_prefer = 0;                      // the gun slot that was in use when the file was saved: the first gun met takes it
uint32_t g_gun_of[9] = {};             // slot -> the held number it belongs to (0 = nobody's)
int32_t g_mode = 0;                    // pose.on
int32_t g_mode_seen = 0;               // the mode last acted on (pose.on can also be set from the desk)
int32_t g_lineup = 0;                  // pose.lineup: bit 0 left, bit 1 right, taken at the next solve
int32_t g_nudge_hand = 1;              // pose.hand (desk nudges): 0 left, 1 right
float g_nudge_deg[3] = {0, 0, 0};      // pose.yaw / pose.pitch / pose.roll: degrees, applied once, then back to 0
int32_t g_save = 0;                    // pose.save
bool g_have[kSets][2] = {};
float g_o[kSets][2][3][3];
bool g_lined[2] = {false, false};      // lined up in this pose-mode stretch
float g_rate[2][3] = {};               // from the sticks: degrees a second about the controller's X, Y, F
std::chrono::steady_clock::time_point g_last_solve[2];
char g_text[160] = "no pose yet";      // pose.text

const char* HandName(int hand) { return hand ? "right" : "left"; }

void UpdateText() {
  std::snprintf(g_text, sizeof(g_text), "mode=%d set=%d saved: left %s right %s; lined this stretch: left %d right %d",
                g_mode, g_set, g_have[g_set][0] ? "yes" : "no", g_have[g_set][1] ? "yes" : "no", g_lined[0] ? 1 : 0,
                g_lined[1] ? 1 : 0);
}

void Load() {
  std::FILE* f = std::fopen(kPoseFile, "r");
  if (!f) {
    REXGPU_INFO("[POSE] no {} yet: the hands keep the game's own angle until lined up (hold B+Y 1 s)", kPoseFile);
    return;
  }
  char line[512];
  int n = 0;
  while (std::fgets(line, sizeof(line), f)) {
    int set = -1;
    char hand = 0;
    float m[9];
    if (line[0] == '#') continue;
    int active = -1;
    if (std::sscanf(line, "active %d", &active) == 1) {
      if (active >= 0 && active < kSets) { g_set = active; g_prefer = active; }
      continue;
    }
    int gslot = -1;
    unsigned gval = 0;
    if (std::sscanf(line, "gun %d %u", &gslot, &gval) == 2) {
      if (gslot >= 1 && gslot < kSets) g_gun_of[gslot] = gval;
      continue;
    }
    if (std::sscanf(line, "%d %c %f %f %f %f %f %f %f %f %f", &set, &hand, &m[0], &m[1], &m[2], &m[3], &m[4], &m[5],
                    &m[6], &m[7], &m[8]) != 11)
      continue;
    if (set < 0 || set >= kSets || (hand != 'L' && hand != 'R')) continue;
    const int h = hand == 'R' ? 1 : 0;
    std::memcpy(g_o[set][h], m, sizeof(m));
    g_have[set][h] = true;
    ++n;
  }
  std::fclose(f);
  REXGPU_INFO("[POSE] {} hand pose(s) loaded from {}; slot {} in use", n, kPoseFile, g_set);
}

// Called with g_pm held.
void Save() {
  std::FILE* f = std::fopen(kPoseFile, "w");
  if (!f) {
    REXGPU_INFO("[POSE] could not write {}", kPoseFile);
    return;
  }
  std::fprintf(f, "# The Darkness VR hand pose, written by the hand poser. set hand(L/R) then the 3x3, row by row.\n");
  std::fprintf(f, "# slot 0 = empty hands, 1-%d = the guns; 'active' = the slot in use at the next launch.\n", kSets - 1);
  std::fprintf(f, "active %d\n", (g_set >= 0 && g_set < kSets) ? g_set : 0);
  for (int gs = 1; gs < kSets; ++gs)
    if (g_gun_of[gs] != 0u) std::fprintf(f, "gun %d %u\n", gs, g_gun_of[gs]);
  int n = 0;
  for (int s = 0; s < kSets; ++s)
    for (int h = 0; h < 2; ++h) {
      if (!g_have[s][h]) continue;
      const float(*m)[3] = g_o[s][h];
      std::fprintf(f, "%d %c %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n", s, h ? 'R' : 'L', m[0][0], m[0][1],
                   m[0][2], m[1][0], m[1][1], m[1][2], m[2][0], m[2][1], m[2][2]);
      ++n;
    }
  std::fclose(f);
  REXGPU_INFO("[POSE] {} hand pose(s) saved to {}", n, kPoseFile);
}

// Called with g_pm held.
void SetMode(int on) {
  g_mode = on;
  g_mode_seen = on;
  g_lined[0] = g_lined[1] = false;
  for (auto& r : g_rate)
    for (float& v : r) v = 0;
  REXGPU_INFO("[POSE] pose mode {}", on ? "ON: the hands show the game's angle; pull a trigger to line that hand up"
                                        : "off");
  if (!on) Save();
  UpdateText();
}

// Turns every row of o (vectors in the controller's axes) by `rad` about the controller's axis `axis`.
void Turn(float o[3][3], int axis, float rad) {
  const int a = (axis + 1) % 3, b = (axis + 2) % 3;
  const float c = std::cos(rad), s = std::sin(rad);
  for (int k = 0; k < 3; ++k) {
    const float va = o[k][a], vb = o[k][b];
    o[k][a] = c * va - s * vb;
    o[k][b] = s * va + c * vb;
  }
}

}  // namespace

namespace dkpose {

void Start() {
  static bool done = false;
  if (done) return;
  done = true;
  Load();
  dklineup::Start();   // 2026-12-07 late (DRK-027): each gun's own right-hand pose
  UpdateText();
  bridge_var("pose.on", BRIDGE_I32, &g_mode, 1, "1 = pose mode (the hands show the game's angle until lined up)");
    bridge_var("pose.auto", BRIDGE_I32, &g_auto, 1, "1 = the slot follows the held gun by itself (0 = empty hands)");
  bridge_var("pose.held", BRIDGE_U32, &g_held, 0, "the held-gun number read from the game (0 = empty hands)");
bridge_var("pose.set", BRIDGE_I32, &g_set, 1, "the pose slot in use: 0 = empty hands, 1-8 = the guns (A / X in pose mode)");
  bridge_var("pose.lineup", BRIDGE_I32, &g_lineup, 1, "line up at the next solve: 1 left, 2 right, 3 both");
  bridge_var("pose.hand", BRIDGE_I32, &g_nudge_hand, 1, "the hand pose.yaw/pitch/roll turn: 0 left, 1 right");
  bridge_var("pose.yaw", BRIDGE_F32, &g_nudge_deg[1], 1, "degrees to turn that hand about the controller's up, once");
  bridge_var("pose.pitch", BRIDGE_F32, &g_nudge_deg[0], 1, "degrees to tilt that hand about the controller's right, once");
  bridge_var("pose.roll", BRIDGE_F32, &g_nudge_deg[2], 1, "degrees to roll that hand about the controller's pointing axis, once");
  bridge_var("pose.save", BRIDGE_I32, &g_save, 1, "1 = save the pose file now");
  bridge_var_str("pose.text", g_text, sizeof(g_text), 0, "the poser's state");
}

bool FeedPad(uint32_t raw, const float ax[6]) {
  static std::chrono::steady_clock::time_point combo_since;
  static bool combo_was = false, combo_done = false;
  static bool trig_was[2] = {false, false};
  std::lock_guard<std::mutex> lock(g_pm);
  if (g_mode != g_mode_seen) SetMode(g_mode);
  const auto now = std::chrono::steady_clock::now();
  const bool combo = (raw & kRawB) && (raw & kRawY);
  if (combo && !combo_was) { combo_since = now; combo_done = false; }
  if (combo && !combo_done &&
      std::chrono::duration_cast<std::chrono::milliseconds>(now - combo_since).count() >= kComboHoldMs) {
    SetMode(g_mode ? 0 : 1);
    combo_done = true;
  }
  combo_was = combo;
  // pose mode left on by accident: off by itself after kIdleOffS with nothing done in it
  static std::chrono::steady_clock::time_point used_at, said_at;
  static int32_t mode_was = 0;
  if (g_mode && !mode_was) used_at = said_at = now;
  mode_was = g_mode;
  if (g_mode) {
    bool used = false;
    for (int h = 0; h < 2; ++h) {
      if (ax[h] > kTriggerPulled) used = true;
      if (std::fabs(ax[2 + 2 * h]) > kStickDead || std::fabs(ax[3 + 2 * h]) > kStickDead) used = true;
    }
    if (used || combo) used_at = now;
    const auto idle_s = std::chrono::duration_cast<std::chrono::seconds>(now - used_at).count();
    if (idle_s >= kIdleOffS) {
      REXGPU_INFO("[POSE] pose mode switched itself off: nothing done in it for {} s (the pose is saved)", idle_s);
      SetMode(0);
      mode_was = 0;
      return false;
    }
    if (std::chrono::duration_cast<std::chrono::seconds>(now - said_at).count() >= kStillOnLogS) {
      said_at = now;
      REXGPU_INFO("[POSE] pose mode is still ON (the game gets no controller buttons); it switches itself off in {} s",
                  kIdleOffS - idle_s);
    }
  }
  // pose mode: A = the next slot, X = the slot before (on the press, not while held)
  static bool a_was = false, x_was = false;
  const bool a_now = (raw & kRawA) != 0, x_now = (raw & kRawX) != 0;
  if (g_mode && ((a_now && !a_was) || (x_now && !x_was))) {
    const int step = (a_now && !a_was) ? 1 : kSets - 1;
    g_set = ((g_set < 0 || g_set >= kSets ? 0 : g_set) + step) % kSets;
    g_lined[0] = g_lined[1] = false;   // the new slot shows the game's angle until lined up, like a fresh pose mode
    used_at = now;
    REXGPU_INFO("[POSE] slot {} ({}): saved pose left {} right {}", g_set, g_set == 0 ? "empty hands" : "a gun",
                g_have[g_set][0] ? "yes" : "no", g_have[g_set][1] ? "yes" : "no");
    UpdateText();
  }
  a_was = a_now;
  x_was = x_now;
  if (g_mode) {
    for (int h = 0; h < 2; ++h) {
      const float t = ax[h];
      const bool pulled = trig_was[h] ? t > kTriggerLetGo : t > kTriggerPulled;
      if (pulled && !trig_was[h]) g_lineup |= 1 << h;
      trig_was[h] = pulled;
      const float x = ax[2 + 2 * h], y = ax[3 + 2 * h];
      const float sx = std::fabs(x) > kStickDead ? x : 0.f, sy = std::fabs(y) > kStickDead ? y : 0.f;
      const bool grip = (raw & kRawGrip[h]) != 0;
      g_rate[h][0] = grip ? 0.f : sy * kNudgeDegPerS;   // tilt about the controller's right
      g_rate[h][1] = grip ? 0.f : sx * kNudgeDegPerS;   // turn about the controller's up
      g_rate[h][2] = grip ? sx * kNudgeDegPerS : 0.f;   // roll about the pointing axis
    }
  } else {
    trig_was[0] = trig_was[1] = false;
  }
  return g_mode != 0 || combo;
}

namespace {
std::atomic<uint32_t> g_dark_word{0};
std::atomic<int64_t> g_dark_ms{0};   // when it was read (steady clock, ms); 0 = never
int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
}  // namespace

void NoteDarkness(uint32_t word) {
  g_dark_word.store(word, std::memory_order_relaxed);
  g_dark_ms.store(NowMs(), std::memory_order_release);
}

int DarknessOut() {
  const int64_t at = g_dark_ms.load(std::memory_order_acquire);
  if (at == 0 || NowMs() - at > 1000) return -1;
  return (g_dark_word.load(std::memory_order_relaxed) & 0x00300000u) ? 1 : 0;
}

void NoteHeld(uint32_t value) {
  // steady for half a second before it counts: while a level loads the word runs through other numbers (7, then 6,
  // 26 ms apart, seen 2026-11-10), and those took gun slots
  static uint32_t pending = 0xFFFFFFFFu;
  static ULONGLONG pending_since = 0;
  const ULONGLONG now = GetTickCount64();
  if (value != pending) { pending = value; pending_since = now; return; }
  if (value == g_held || now - pending_since < 500u) return;
  g_held = value;
  if (g_auto != 1 || g_mode != 0) return;   // not while posing: Tefa picks the slot there
  int want = 0;
  if (value != 0u) {
    for (int gs = 1; gs < kSets && want == 0; ++gs)
      if (g_gun_of[gs] == value) want = gs;
    if (want == 0) {
      if (g_prefer >= 1 && g_prefer < kSets && g_gun_of[g_prefer] == 0u) want = g_prefer;   // the slot posed by hand so far
      if (want == 0 && g_set >= 1 && g_set < kSets && g_gun_of[g_set] == 0u) want = g_set;
      for (int gs = 1; gs < kSets && want == 0; ++gs)
        if (g_gun_of[gs] == 0u) want = gs;
      if (want == 0) want = 1;
      g_gun_of[want] = value;
      REXGPU_INFO("[POSE] a held-gun number met for the first time: {} takes slot {}", value, want);
      Save();
    }
  }
  if (want != g_set) {
    REXGPU_INFO("[POSE] held {} -> slot {} ({})", value, want, want == 0 ? "empty hands" : "a gun");
    g_set = want;
    UpdateText();
  }
}

void RequestLineUp(uint32_t hands) {
  std::lock_guard<std::mutex> lock(g_pm);
  g_lineup |= static_cast<int32_t>(hands & 3u);
}

bool HandRows(int hand, const float h[3][3], const float c[3][3], float out[3][3]) {
  std::lock_guard<std::mutex> lock(g_pm);
  if (g_set < 0 || g_set >= kSets) g_set = 0;
  if (g_mode != g_mode_seen) SetMode(g_mode);
  if (g_save == 1) { g_save = 0; Save(); }
  const auto now = std::chrono::steady_clock::now();
  float dt = std::chrono::duration<float>(now - g_last_solve[hand]).count();
  g_last_solve[hand] = now;
  if (dt > kMaxStepS) dt = kMaxStepS;
  float(*o)[3] = g_o[g_set][hand];
  if (g_lineup & (1 << hand)) {
    g_lineup &= ~(1 << hand);
    for (int k = 0; k < 3; ++k)
      for (int j = 0; j < 3; ++j) o[k][j] = h[k][0] * c[j][0] + h[k][1] * c[j][1] + h[k][2] * c[j][2];
    g_have[g_set][hand] = true;
    g_lined[hand] = true;
    REXGPU_INFO("[POSE] {} hand lined up (set {}): animation rows ({:.2f} {:.2f} {:.2f}) ({:.2f} {:.2f} {:.2f}) "
                "({:.2f} {:.2f} {:.2f})",
                HandName(hand), g_set, h[0][0], h[0][1], h[0][2], h[1][0], h[1][1], h[1][2], h[2][0], h[2][1], h[2][2]);
    UpdateText();
  }
  if (g_mode && !g_lined[hand]) return false;   // pose mode: the game's own angle until this hand is lined up
  // 2026-12-07 late (DRK-027, port b080): the right hand holding a gun of the table (drawn in it in the last half
  // second, vr_gun_model.cpp) takes that gun's own pose, the barrel along the controller's line (vr_gun_lineup.cpp),
  // unless its slot was lined up by hand (Tefa's pose wins). Slot 0 counts as "no gun pose": the held-gun word that
  // picks the slot read 0 with the riot shotgun, the tactical rifle and the SMG in hand [verified-live 2026-12-07].
  if (hand == 1 && !g_mode && g_have[0][1] && (g_set == 0 || !g_have[g_set][1])) {
    float own[3][3];
    if (dklineup::RightPose(g_o[0][1], own)) {
      for (int k = 0; k < 3; ++k)
        for (int i = 0; i < 3; ++i) out[k][i] = own[k][0] * c[0][i] + own[k][1] * c[1][i] + own[k][2] * c[2][i];
      return true;
    }
  }
  if (!g_have[g_set][hand]) {
    // a gun slot not lined up yet: the empty hands' pose (slot 0), left as it is (no turns are applied to it here)
    if (g_set == 0 || !g_have[0][hand]) return false;
    const float(*z)[3] = g_o[0][hand];
    for (int k = 0; k < 3; ++k)
      for (int i = 0; i < 3; ++i) out[k][i] = z[k][0] * c[0][i] + z[k][1] * c[1][i] + z[k][2] * c[2][i];
    return true;
  }
  if (g_mode)
    for (int a = 0; a < 3; ++a)
      if (g_rate[hand][a] != 0.f) Turn(o, a, g_rate[hand][a] * kDegToRad * dt);
  if (g_nudge_hand == hand)
    for (int a = 0; a < 3; ++a)
      if (g_nudge_deg[a] != 0.f) {
        Turn(o, a, g_nudge_deg[a] * kDegToRad);
        REXGPU_INFO("[POSE] {} hand turned {:.1f} degrees about controller axis {}", HandName(hand), g_nudge_deg[a], a);
        g_nudge_deg[a] = 0.f;
      }
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) out[k][i] = o[k][0] * c[0][i] + o[k][1] * c[1][i] + o[k][2] * c[2][i];
  return true;
}

}  // namespace dkpose
