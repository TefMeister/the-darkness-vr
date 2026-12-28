// The Darkness VR: every finger bone its own shape; a finger that would be inside the other arm, the gun or a Darkness
// head bends out of the way (2026-12-17, DRK-043). The rules are vr_fingers_logic.cpp + fingermath.h (Village's sums,
// unchanged); this file reads the joints from the running game and writes the bend.
//
// Tefa, 2026-12-17: "getting the darkness collision working like you did with re8 yesterday".
//
// WHICH STEP RUNS LAST. The game places the hands in sub_821BF988 (our controller targets, the body touch's push and
// the dock are all inside it). The Hand Poser link's AfterIk runs right after it, writes the finger joints it holds
// and re-composes them: it is the last thing that touches a finger joint in the frame, and the only writer. So:
//   Apply    (inside AfterIk, before its re-compose) turns LAST frame's bend into the finger locals;
//   Measure  (after the re-compose) reads every joint's place as drawn and works out the bend for the NEXT frame.
// One frame late, as in Village (11 mm at 1 m/s and 90 pictures a second), and never a second writer.
//
// THE BEND is a turn about the finger's bending line, written as local' = local * E (row vectors: v * local * E *
// parent's world), E a turn about a fixed line of the MODEL's bind axes: X (forward) for the four fingers [the Hand
// Poser run of 2026-11-15: "the curl is about X"], and for the thumb a line of its own (fingers.thumb_x/y/z, a first
// guess). Shared 1 / 0.8 / 0.6 over the three joints, as in Village. Which WAY more bend carries a finger is not
// guessed: fingermath works it out each frame from the line in the world (the parent's world rows) and the touched
// point, so a wrong sign cannot happen; a wrong LINE shows as a finger that bends sideways (fingers.test_bend shows
// the line on the picture with nothing touched).
//
// A FRAME DRAWN TWICE: if the game did not write a finger's local again since our last write, the local still holds
// our turn; it is recognised (bit for bit) and the turn is put on the matrix it was made from, never added twice.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include <windows.h>

#include "vr_body_touch.h"
#include "vr_fingers.h"
#include "vr_fingers_logic.h"
#include "vr_heads.h"
#include "vr_heads_logic.h"
#include "vr_spheres.h"

namespace {

namespace fm = vr8::fingermath;

constexpr uint32_t kBoneBytes = 64u, kPlace = 48u;
constexpr uint32_t kSkelNodes = 12u, kNodesHeader = 16u, kNodeBytes = 48u;   // *(skel+12): +16 the 48-byte records, +0 the pivot
constexpr int kHandBone[2] = {16, 21};          // the link's order: 0 = the RIGHT hand, 1 = the LEFT
constexpr int kForearm[2] = {14, 19};
constexpr int kFingerRoot[2][5] = {{38, 41, 44, 47, 50}, {53, 56, 59, 62, 65}};   // thumb, index, middle, ring, little
constexpr int kLinkFinger[fm::FINGERS] = {1, 2, 3, 4, 0};   // fingermath's order (index .. little, thumb) -> the link's
constexpr float kUnitsPerMetre = 39.37f;        // the hands' world units (vr_body_touch.cpp)
constexpr float kShare[fm::BONES] = {1.0f, 0.8f, 0.6f};
constexpr float kRad = 3.14159265f / 180.0f;
constexpr int kLogMax = 60;
constexpr int kTraceMax = 120000, kTraceFlush = 180;
constexpr float kTraceNearMm = 60.0f;           // a finger with nothing this near is not written to the trace
constexpr float kSayAgainS = 1.0f;
const char* const kFingerWord[fm::FINGERS] = {"index finger", "middle finger", "ring finger", "little finger", "thumb"};
const char* const kShapeWord[fm::SHAPES] = {"index base", "index middle", "index tip", "middle base", "middle middle",
                                            "middle tip", "ring base", "ring middle", "ring tip", "little base",
                                            "little middle", "little tip", "thumb base", "thumb middle", "thumb tip",
                                            "palm", "forearm"};

std::mutex g_mu;
dkfingers::Settings g_set;
dkfingers::State g_state;
float g_bend[2][fm::FINGERS] = {};              // [app hand 0 left / 1 right][fingermath's finger]: asked for the next frame
float g_thumb_line[3] = {0.0f, 0.0f, 1.0f};     // FIRST GUESS: the thumb's bending line in the model's bind axes
float g_neck_r = 0.030f, g_head_r = 0.050f;     // FIRST GUESSES: a Darkness head's neck and head as the FINGERS meet them (metres)
float g_test_bend = 0.0f;                       // fingers.test_bend: every finger turned by this, nothing touched
int32_t g_trace = 0;
uint32_t g_frames = 0, g_inside = 0, g_written = 0, g_twice = 0;
char g_text[200] = "not started";
char g_side[2][200] = {"no joints yet", "no joints yet"};
bool g_was_inside[2][fm::FINGERS] = {};
std::chrono::steady_clock::time_point g_said[2][fm::FINGERS];
std::atomic<int> g_log{0};
FILE* g_trace_file = nullptr;
int g_trace_lines = 0;
const std::chrono::steady_clock::time_point g_t0 = std::chrono::steady_clock::now();

struct Wrote {                                  // per finger joint: what we wrote last, and what it was made from
  bool valid = false;
  float base[3][3], wrote[3][3];
};
Wrote g_wrote[2][5][3];                         // the link's order

inline float GuestFloat(uint8_t* base, uint32_t a) {
  const uint32_t bits = REX_LOAD_U32(a);
  float v;
  std::memcpy(&v, &bits, sizeof(v));
  return v;
}
inline void StoreGuestFloat(uint8_t* base, uint32_t a, float v) {
  uint32_t bits;
  std::memcpy(&bits, &v, sizeof(bits));
  REX_STORE_U32(a, bits);
}
void ReadRows(uint8_t* base, uint32_t a, float m[3][3]) {
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) m[k][i] = GuestFloat(base, a + 16u * k + 4u * i);
}
void WriteRows(uint8_t* base, uint32_t a, const float m[3][3]) {
  for (int k = 0; k < 3; ++k)
    for (int i = 0; i < 3; ++i) StoreGuestFloat(base, a + 16u * k + 4u * i, m[k][i]);
}
// the row-vector matrix of a right-handed turn by `deg` about the unit line `u` (v' = v * E)
void TurnRows(const float u[3], float deg, float e[3][3]) {
  const float a = deg * kRad, c = std::cos(a), s = std::sin(a), t = 1.0f - c;
  const float r[3][3] = {{c + u[0] * u[0] * t, u[0] * u[1] * t - u[2] * s, u[0] * u[2] * t + u[1] * s},
                         {u[1] * u[0] * t + u[2] * s, c + u[1] * u[1] * t, u[1] * u[2] * t - u[0] * s},
                         {u[2] * u[0] * t - u[1] * s, u[2] * u[1] * t + u[0] * s, c + u[2] * u[2] * t}};
  for (int i = 0; i < 3; ++i)
    for (int j = 0; j < 3; ++j) e[i][j] = r[j][i];
}
void LineOf(int fm_finger, float u[3]) {
  if (fm_finger != fm::FINGERS - 1) { u[0] = 1.0f; u[1] = 0.0f; u[2] = 0.0f; return; }
  const float l = std::sqrt(g_thumb_line[0] * g_thumb_line[0] + g_thumb_line[1] * g_thumb_line[1] + g_thumb_line[2] * g_thumb_line[2]);
  if (l < 1e-4f) { u[0] = 0.0f; u[1] = 0.0f; u[2] = 1.0f; return; }
  for (int i = 0; i < 3; ++i) u[i] = g_thumb_line[i] / l;
}
// a bone's joint in the world, metres: its bind pivot through its bone-to-world matrix (rows = axes, row 3 = the place)
fm::V JointOf(uint8_t* base, uint32_t nodes, uint32_t worlds, int bone) {
  const uint32_t p = nodes + kNodesHeader + kNodeBytes * static_cast<uint32_t>(bone);
  const uint32_t m = worlds + kBoneBytes * static_cast<uint32_t>(bone);
  const float piv[3] = {GuestFloat(base, p), GuestFloat(base, p + 4u), GuestFloat(base, p + 8u)};
  float out[3];
  for (uint32_t c = 0; c < 3u; ++c)
    out[c] = (piv[0] * GuestFloat(base, m + 4u * c) + piv[1] * GuestFloat(base, m + 16u + 4u * c) +
              piv[2] * GuestFloat(base, m + 32u + 4u * c) + GuestFloat(base, m + kPlace + 4u * c)) / kUnitsPerMetre;
  return {out[0], out[1], out[2]};
}
fm::V Metres(const float units[3]) { return {units[0] / kUnitsPerMetre, units[1] / kUnitsPerMetre, units[2] / kUnitsPerMetre}; }

const char* WithWord(int with, char* room, size_t n) {
  if (with < 0) return "nothing";
  if (with < fm::SHAPES) { std::snprintf(room, n, "the other arm's %s", kShapeWord[with]); return room; }
  if (with == dkfingers::kWithGun) return "the gun";
  if (with >= dkfingers::kWithGunShape) { std::snprintf(room, n, "the gun's shape %d", with - dkfingers::kWithGunShape); return room; }
  if (with >= dkfingers::kWithSphere) { std::snprintf(room, n, "the other arm's added zone sphere %d", with - dkfingers::kWithSphere); return room; }
  const int head = (with - dkfingers::kWithHead) / 100, seg = (with - dkfingers::kWithHead) % 100;
  std::snprintf(room, n, "Darkness head %d (%s)", head, seg >= dkheads::kChain - 1 ? "its head" : "its neck");
  return room;
}

void Trace(int hand, int f, const dkfingers::Out& o) {
  if (g_trace != 1) {
    if (g_trace_file != nullptr) { std::fclose(g_trace_file); g_trace_file = nullptr; g_trace_lines = 0; }
    return;
  }
  if (g_trace_lines >= kTraceMax || o.gap_mm[hand][f] > kTraceNearMm) return;
  if (g_trace_file == nullptr) {
    wchar_t exe[MAX_PATH];
    const DWORD n = GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::wstring path(exe, n);
    path = path.substr(0, path.find_last_of(L"\\/") + 1) + L"dk_fingertrace.csv";
    g_trace_file = _wfopen(path.c_str(), L"wb");
    if (g_trace_file == nullptr) return;
    std::fputs("ms,frame,hand,finger,gap_mm,with,along,lever_mm,bend_deg\n", g_trace_file);
  }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - g_t0).count();
  std::fprintf(g_trace_file, "%.1f,%u,%c,%d,%.2f,%d,%.3f,%.1f,%.2f\n", ms, g_frames, hand == 0 ? 'L' : 'R', f,
               o.gap_mm[hand][f], o.with[hand][f], o.along[hand][f], o.lever_m[hand][f] * 1000.0f, o.bend[hand][f]);
  if (++g_trace_lines % kTraceFlush == 0) std::fflush(g_trace_file);
}

}  // namespace

namespace dkfingers {

void RegisterVars() {
  static bool done = false;
  if (done) return;
  done = true;
  if (const char* e = std::getenv("DK_VR_FINGERS")) g_set.on = std::atoi(e);
  bridge_var("fingers.on", BRIDGE_I32, &g_set.on, 1, "1 = a finger that would be inside something bends out of the way");
  bridge_var("fingers.arm", BRIDGE_I32, &g_set.arm, 1, "1 = against the other hand and forearm");
  bridge_var("fingers.gun", BRIDGE_I32, &g_set.gun, 1, "1 = the free left hand's fingers against the gun");
  bridge_var("fingers.snakes", BRIDGE_I32, &g_set.snakes, 1, "1 = against the two Darkness heads");
  bridge_var("fingers.max", BRIDGE_F32, &g_set.max_deg, 1, "a finger gives way at most this many degrees");
  bridge_var("fingers.thumb_max", BRIDGE_F32, &g_set.thumb_max_deg, 1, "... the thumb");
  bridge_var("fingers.take", BRIDGE_F32, &g_set.rule.take, 1, "the share of an overlap a finger clears a frame (two fingers answer the same one)");
  bridge_var("fingers.step_max", BRIDGE_F32, &g_set.rule.step_max, 1, "degrees a frame at most, giving way");
  bridge_var("fingers.back_max", BRIDGE_F32, &g_set.rule.back_max, 1, "degrees a frame at most, coming back");
  bridge_var("fingers.air_mm", BRIDGE_F32, &g_set.rule.air_mm, 1, "the air a finger keeps before it comes back");
  bridge_var("fingers.thumb_x", BRIDGE_F32, &g_thumb_line[0], 1, "the thumb's bending line in the body's own axes: forward");
  bridge_var("fingers.thumb_y", BRIDGE_F32, &g_thumb_line[1], 1, "... across the body");
  bridge_var("fingers.thumb_z", BRIDGE_F32, &g_thumb_line[2], 1, "... up");
  bridge_var("fingers.test_bend", BRIDGE_F32, &g_test_bend, 1, "test: every finger of both hands turned by this many degrees, nothing touched");
  bridge_var("fingers.trace", BRIDGE_I32, &g_trace, 1, "1 = every frame's gaps and bends into dk_fingertrace.csv beside the game");
  bridge_var("fingers.frames", BRIDGE_U32, &g_frames, 0, "frames measured");
  bridge_var("fingers.inside", BRIDGE_U32, &g_inside, 0, "times a finger came to be inside something");
  bridge_var("fingers.written", BRIDGE_U32, &g_written, 0, "finger joints turned so far");
  bridge_var("fingers.twice", BRIDGE_U32, &g_twice, 0, "joints the game had not written again since our last turn (a frame drawn twice)");
  bridge_var_str("fingers.left", g_side[0], sizeof(g_side[0]), 0, "the left hand: index, middle, ring, little, thumb as gap mm / bend degrees");
  bridge_var_str("fingers.right", g_side[1], sizeof(g_side[1]), 0, "... the right hand");
  bridge_var_str("fingers.text", g_text, sizeof(g_text), 0, "the fingers' last event");
  // Enhanced VR Presence's Collision tab (PORTING.md step 10): the name is the sentence up to the colon
  bridge_var("collide.fingers", BRIDGE_I32, &g_set.on, 1, "fingers give way: 1 = a finger bends out of the other arm, the gun and the Darkness heads [switch]");
  bridge_var("collide.finger", BRIDGE_F32, &g_set.sizes.knuckle_r, 1, "a finger's thickness: the radius of its first bone [m 0.004..0.020]");
  bridge_var("collide.finger_mid", BRIDGE_F32, &g_set.sizes.middle_r, 1, "its middle bone: the radius [m 0.004..0.020]");
  bridge_var("collide.finger_tip", BRIDGE_F32, &g_set.sizes.tip_r, 1, "its tip: the radius [m 0.004..0.020]");
  bridge_var("collide.thumb", BRIDGE_F32, &g_set.sizes.thumb_r, 1, "the thumb: the radius of its bones [m 0.004..0.020]");
  bridge_var("collide.palm", BRIDGE_F32, &g_set.sizes.palm_r, 1, "the palm as fingers meet it: its radius [m 0.010..0.060]");
  bridge_var("collide.forearm", BRIDGE_F32, &g_set.sizes.arm_r, 1, "the forearm as fingers meet it: its radius [m 0.020..0.080]");
  bridge_var("collide.snake_neck", BRIDGE_F32, &g_neck_r, 1, "a Darkness head's neck as fingers meet it: its radius [m 0.010..0.100]");
  bridge_var("collide.snake_head", BRIDGE_F32, &g_head_r, 1, "a Darkness head as fingers meet it: its radius [m 0.020..0.150]");
}

void Apply(uint8_t* base, uint32_t locals, bool recompose[2][5]) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  for (int hand = 0; hand < 2; ++hand) {          // the app's order: 0 left, 1 right
    const int t = 1 - hand;                       // the link's
    for (int f = 0; f < fm::FINGERS; ++f) {
      const int tf = kLinkFinger[f];
      const float bend = g_bend[hand][f] + g_test_bend;
      float line[3];
      LineOf(f, line);
      for (int j = 0; j < fm::BONES; ++j) {
        Wrote& w = g_wrote[t][tf][j];
        if (bend == 0.0f && !w.valid) continue;
        const uint32_t a = locals + kBoneBytes * static_cast<uint32_t>(kFingerRoot[t][tf] + j);
        float now[3][3];
        ReadRows(base, a, now);
        if (w.valid && std::memcmp(now, w.wrote, sizeof(now)) == 0) {   // the game did not write it again: take what it was made from
          std::memcpy(now, w.base, sizeof(now));
          ++g_twice;
        }
        std::memcpy(w.base, now, sizeof(now));
        float e[3][3], out[3][3];
        TurnRows(line, bend * kShare[j], e);
        for (int r = 0; r < 3; ++r)
          for (int c = 0; c < 3; ++c) out[r][c] = now[r][0] * e[0][c] + now[r][1] * e[1][c] + now[r][2] * e[2][c];
        WriteRows(base, a, out);
        // what the guest now holds, read back, so the comparison next frame is bit for bit
        ReadRows(base, a, w.wrote);
        w.valid = bend != 0.0f;
        recompose[t][tf] = true;
        ++g_written;
      }
    }
  }
}

void Measure(uint8_t* base, uint32_t skel, uint32_t worlds) {
  const uint32_t nodes = REX_LOAD_U32(skel + kSkelNodes);
  if (nodes == 0u || worlds == 0u) return;
  In in{};
  for (int hand = 0; hand < 2; ++hand) {
    const int t = 1 - hand;
    Hand& h = in.hand[hand];
    h.there = true;
    h.wrist = JointOf(base, nodes, worlds, kHandBone[t]);
    h.elbow = JointOf(base, nodes, worlds, kForearm[t]);
    float hand_rows[3][3];
    ReadRows(base, worlds + kBoneBytes * static_cast<uint32_t>(kHandBone[t]), hand_rows);
    for (int f = 0; f < fm::FINGERS; ++f) {
      const int tf = kLinkFinger[f];
      for (int j = 0; j < fm::BONES; ++j) h.finger[f][j] = JointOf(base, nodes, worlds, kFingerRoot[t][tf] + j);
      float line[3];
      {
        std::lock_guard<std::mutex> lock(g_mu);
        LineOf(f, line);
      }
      fm::V w{};   // the line in the world: the model's axis through the hand bone's rows (the knuckle's parent)
      w.x = line[0] * hand_rows[0][0] + line[1] * hand_rows[1][0] + line[2] * hand_rows[2][0];
      w.y = line[0] * hand_rows[0][1] + line[1] * hand_rows[1][1] + line[2] * hand_rows[2][1];
      w.z = line[0] * hand_rows[0][2] + line[1] * hand_rows[1][2] + line[2] * hand_rows[2][2];
      const float l = fm::len(w);
      h.axis[f] = l > 1e-5f ? w * (1.0f / l) : fm::V{1, 0, 0};
    }
  }
  // the gun in the right hand: only the free left hand's fingers meet it; a docked left hand is meant to be on it
  float ga[3], gb[3], gr = 0.0f;
  bool docked = false;
  const bool gun = dktouch::GunShape(ga, gb, &gr, &docked);
  float neck_r, head_r;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    neck_r = g_neck_r;
    head_r = g_head_r;
  }
  if (docked) in.hand[0].skip_arm = in.hand[1].skip_arm = true;
  if (gun && !docked) {
    Hand& l = in.hand[0];
    l.thing[l.things] = {Metres(ga), Metres(gb), gr / kUnitsPerMetre};
    l.thing_id[l.things++] = kWithGun;
  }
  for (int head = 0; head < 2; ++head) {
    float joint[dkheads::kChain + 1][3];
    if (!dkheads::Shape(head, joint)) continue;
    for (int hand = 0; hand < 2; ++hand) {
      Hand& h = in.hand[hand];
      for (int j = 0; j < dkheads::kChain && h.things < kThings; ++j) {   // ten neck pieces, then the head to its snout
        const bool is_head = j == dkheads::kChain - 1;
        h.thing[h.things] = {Metres(joint[j]), Metres(joint[j + 1]), is_head ? head_r : neck_r};
        h.thing_id[h.things++] = kWithHead + 100 * head + j;
      }
    }
  }

  std::lock_guard<std::mutex> lock(g_mu);
  ++g_frames;
  dkspheres::AddHandSpheres(&in, g_set.sizes);   // 2026-12-28 (DRK-039): the app's hand spheres, on the joints just read
  dkspheres::AddGunShapes(&in, g_set.sizes);     // ... and the gun's own shapes, in place of its one tube when it has any
  const Out o = Step(in, g_set, &g_state);
  const auto now = std::chrono::steady_clock::now();
  for (int hand = 0; hand < 2; ++hand) {
    int at = 0;
    for (int f = 0; f < fm::FINGERS; ++f) {
      g_bend[hand][f] = o.bend[hand][f];
      const float shown = o.gap_mm[hand][f] > 999.0f ? 999.0f : o.gap_mm[hand][f];
      at += std::snprintf(g_side[hand] + at, sizeof(g_side[hand]) - static_cast<size_t>(at), "%s%.1f/%.1f", f ? " " : "", shown, o.bend[hand][f]);
      if (at >= static_cast<int>(sizeof(g_side[hand])) - 1) break;
      const bool in_now = o.gap_mm[hand][f] < 0.0f;
      if (in_now && !g_was_inside[hand][f]) {
        ++g_inside;
        if (std::chrono::duration<float>(now - g_said[hand][f]).count() > kSayAgainS) {
          g_said[hand][f] = now;
          char room[80];
          std::snprintf(g_text, sizeof(g_text), "the %s %s is %.1f mm inside %s", hand == 0 ? "left" : "right", kFingerWord[f],
                        -o.gap_mm[hand][f], WithWord(o.with[hand][f], room, sizeof(room)));
          if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[FINGERS] {}", g_text);
        }
      }
      g_was_inside[hand][f] = in_now;
      Trace(hand, f, o);
    }
  }
  if (g_trace != 1 && g_trace_file != nullptr) { std::fclose(g_trace_file); g_trace_file = nullptr; g_trace_lines = 0; }
}

}  // namespace dkfingers
