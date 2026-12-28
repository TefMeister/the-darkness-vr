// vr_wheels.cpp -- the weapon and power wheels (2026-12-01, DRK-021). Not run yet.
//
// Tefa 2026-12-01 (the board row DRK-021 has the words): the right stick clicked in and held = the right hand's gun
// wheel, the left stick the left hand's, Y held = the Darkness powers; point with the RIGHT controller and let go; the
// one pointed at lights up. The holsters stay for the main weapon kinds; the wheel holds everything.
//
// 1. OPENING (pad thread): vr_wheel_logic.cpp's Opener on the raw buttons. On opening the wheel is placed in the room
//    in front of the head (the newest head sample, vr_xr_head.cpp) and stays there until it closes.
// 2. THE PICTURE: vr_wheel_draw.cpp draws it (512 x 512) and SDK patch 19's rex_xr_overlay hangs it in the room as a
//    quad layer over the eye pictures. Redrawn only when the lit slice changes.
// 3. PICKING BY THE HAND (2026-12-28, DRK-086): the wheel opens round the hand whose button it was; moved out of the middle
//    it lights the slice on that side (SliceByHand). wheel.at_hand 0 = the way before:
//    POINTING: the right controller's pointing pose (rex_xr_hands_aim, read with every head sample) crossed with the
//    wheel: vr_wheel_logic.cpp SliceAt. The middle lights nothing (letting go there keeps what is in hand).
// 4. PICKING, on letting go:
//    - right gun wheel: the game's own equip, through the holsters' game-thread hook (dkhol::WantKind).
//      The slices are the KINDS of gun carried in inventory 0 (vr_carried_logic.h: the pistols share one item number
//      and are told apart by their magazine size; 2026-12-25, DRK-054), the empty hands last.
//    - left gun wheel: shown, greyed: the left hand holds no gun of its own yet (Tefa's order: one-handed shooting
//      first, then the left hand alone, then dual wielding).
//    - powers wheel: the game's own D-pad steps (up = the next power, down = the one before; seen working
//      2026-11-14 with the Darkness out), as many as the shorter way round needs. WHICH power is selected is NOT read
//      from the game yet: it is counted here (wheel.power_now, from 0 at the start of the run). A live run must find
//      the game's own number for it (a gsnap / gdiff across one D-pad step) and the powers' order and names.
// Bridge: wheel.*.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <vector>

#include "vr_holsters.h"
#include "vr_wheel_draw.h"
#include "vr_wheel_logic.h"
#include "vr_wheels.h"
#include "vr_xr_head.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kSide = 512;                 // the picture, pixels each way
constexpr int kPulseReads = 6;             // a D-pad step is held for this many pad reads, then let go as long
constexpr uint16_t pUp = 0x1, pDown = 0x2;
constexpr int kLogMax = 200;
constexpr int kMaxGuns = dkwheel::kMaxSlices;
// The Darkness powers in the order the D-pad steps through them: TO BE CONFIRMED live (2026-11-14 saw three glow
// colours in a row: yellow, red, green). wheel.power_n says how many are in the cycle.
const char* const kPowerNames[] = {"Creeping Dark", "Demon Arm", "Darkness Guns", "Black Hole"};
constexpr int kPowerNamesN = 4;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_WHEELS"); return e ? std::atoi(e) : 1; }();
dkwheel::Settings g_set;
int32_t g_power_n = kPowerNamesN;          // wheel.power_n
int32_t g_power_now = 0;                   // wheel.power_now: counted, not read (see 4. above)
int32_t g_open_shown = -1, g_lit_shown = -1;
uint32_t g_opens = 0, g_picks = 0, g_cancels = 0, g_draws = 0, g_overlay_refused = 0;
int32_t g_force_lit = -2;                  // wheel.force_lit: test, -2 = off, else the slice to light (-1 = none)
char g_text[200] = "not used yet";

dkwheel::Opener g_opener;
dkwheel::Place g_place;
dkwheel::Look g_look;
bool g_by_hand = false;                    // the open wheel was placed round a hand
int g_hand = 1;                            // which: 0 left, 1 right
float g_xy[2] = {0, 0};
char g_at[220] = "none opened yet";
char g_names[kMaxGuns][32];
dkcar::Kind g_kinds[kMaxGuns];             // the gun wheel's kinds of gun, slice by slice
std::vector<uint8_t> g_px;
int g_log = 0;

// the D-pad steps waiting (+ = up, - = down) and the pulse in progress
int g_steps = 0, g_pulse_reads = 0;
uint16_t g_pulse_bit = 0;
std::mutex g_mu;

using OverlayFn = int (*)(const uint8_t*, uint32_t, uint32_t, const float*, float, float, int);
OverlayFn Overlay() {
  static const OverlayFn fn = [] {
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    OverlayFn f = gpu ? reinterpret_cast<OverlayFn>(reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_overlay"))) : nullptr;
    REXGPU_INFO("[WHEEL] the picture in the room {}", f ? "on (rex_xr_overlay, SDK patch 19)" : "NOT in this SDK build: the wheels work unseen");
    return f;
  }();
  return fn;
}

void Text(const char* fmt, int a, int b) { std::snprintf(g_text, sizeof(g_text), fmt, a, b); }

void Log(const char* what) {
  if (g_log >= kLogMax) return;
  ++g_log;
  REXGPU_INFO("[WHEEL] {}", what);
}

void Show(bool visible) {
  const OverlayFn f = Overlay();
  if (!f) return;
  if (!visible) { f(nullptr, 0, 0, nullptr, 0.0f, 0.0f, 0); return; }
  dkwheel::DrawWheel(g_look, kSide, &g_px);
  ++g_draws;
  float pose[7] = {g_place.c[0], g_place.c[1], g_place.c[2], g_place.q[0], g_place.q[1], g_place.q[2], g_place.q[3]};
  if (!f(g_px.data(), kSide, kSide, pose, g_set.size_m, g_set.size_m, 1)) ++g_overlay_refused;
}

// Fills g_look for the wheel just opened.
void BuildLook(int kind) {
  g_look = dkwheel::Look{};
  if (kind == dkwheel::kPowers) {
    g_look.title = "POWERS";
    const int n = g_power_n < 1 ? 1 : g_power_n > kPowerNamesN ? kPowerNamesN : g_power_n;
    for (int i = 0; i < n; ++i) g_look.names[i] = kPowerNames[i];
    g_look.count = n;
    g_look.current = g_power_now >= 0 && g_power_now < n ? g_power_now : -1;
    return;
  }
  dkcar::Kind carried[dkcar::kMaxKinds];
  const int got = dkhol::CarriedKinds(carried, dkcar::kMaxKinds);
  int n = 0;
  for (int pass = 0; pass < 2; ++pass) {   // the weapons first, the empty hands (#0) last
    for (int i = 0; i < got && n < kMaxGuns; ++i) {
      if ((carried[i].number == 0) != (pass == 1)) continue;
      g_kinds[n] = carried[i];
      const char* name = dkcar::Name(carried[i].number, carried[i].mag, g_names[n], sizeof(g_names[n]));
      if (name != g_names[n]) std::snprintf(g_names[n], sizeof(g_names[n]), "%s", name);
      g_look.names[n] = g_names[n];
      ++n;
    }
  }
  g_look.count = n;
  if (kind == dkwheel::kRightGuns) {
    g_look.title = got < 0 ? "NO WEAPONS READ YET" : "RIGHT HAND";
    for (int i = 0; i < n; ++i) if (g_kinds[i].held) g_look.current = i;
  } else {
    g_look.title = "LEFT HAND: NOT YET";   // greyed until the left hand holds a gun of its own
    g_look.any_usable_given = true;
  }
}

bool Usable(int k) { return k >= 0 && k < g_look.count && (!g_look.any_usable_given || g_look.usable[k]); }

void Pick(int kind, int k) {
  char line[160];
  if (!Usable(k)) {
    ++g_cancels;
    Text("wheel %d let go with nothing lit (slice %d): nothing changes", kind, k);
    std::snprintf(line, sizeof(line), "wheel %d let go with nothing (usable) lit: nothing changes", kind);
    Log(line);
    return;
  }
  ++g_picks;
  if (kind == dkwheel::kRightGuns) {
    const int32_t number = g_kinds[k].number;
    if (dkhol::PickedOnWheel(g_kinds[k])) Text("right wheel: asked the game for weapon number %d (slice %d)", number, k);
    else Text("right wheel: number %d is already in hand (slice %d)", number, k);
    std::snprintf(line, sizeof(line), "right wheel: slice %d = %s (item number %d, magazine %d)", k, g_look.names[k], number,
                  g_kinds[k].mag);
    Log(line);
    return;
  }
  if (kind == dkwheel::kPowers) {
    const int n = g_look.count;
    const int now = g_power_now >= 0 && g_power_now < n ? g_power_now : 0;
    const int up = (k - now + n) % n, down = (now - k + n) % n;
    g_steps = up <= down ? up : -down;
    g_power_now = k;
    Text("powers wheel: slice %d, %d D-pad steps (+ up, - down)", k, g_steps);
    std::snprintf(line, sizeof(line), "powers wheel: slice %d = %s, from %d: %d D-pad step(s) %s", k, g_look.names[k], now,
                  g_steps < 0 ? -g_steps : g_steps, g_steps < 0 ? "down" : "up");
    Log(line);
  }
}

}  // namespace

namespace dkwheel {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("wheel.on", BRIDGE_I32, &g_on, 1, "1 = the weapon and power wheels (stick clicks held, Y held); 0 = the thumb rest picker as before");
  bridge_var("wheel.open", BRIDGE_I32, &g_open_shown, 0, "the wheel open: -1 none, 0 right guns, 1 left guns, 2 powers");
  bridge_var("wheel.lit", BRIDGE_I32, &g_lit_shown, 0, "the slice pointed at (-1 none)");
  bridge_var("wheel.dist", BRIDGE_F32, &g_set.dist_m, 1, "at_hand 0: the wheel's distance in front of the eyes (m)");
  bridge_var("wheel.size", BRIDGE_F32, &g_set.size_m, 1, "the wheel's width in the room (m)");
  bridge_var("wheel.dead", BRIDGE_F32, &g_set.dead_frac, 1, "the middle that lights nothing, share of the radius");
  bridge_var("wheel.at_hand", BRIDGE_I32, &g_set.at_hand, 1, "1 = the wheel round the hand that opened it, picked by moving the hand; 0 = in front of the head, picked by pointing");
  bridge_var("wheel.near", BRIDGE_F32, &g_set.near_m, 1, "round the hand: never nearer to the eyes than this (m)");
  bridge_var_str("wheel.at", g_at, sizeof(g_at), 0, "the open wheel in the headset's own room, and the hand in it (shares of the radius)");
  bridge_var("wheel.sticks", BRIDGE_I32, &g_set.stick_click, 1, "1 = the sticks clicked in open the gun wheels too (off since DRK-085)");
  bridge_var("wheel.b_hold", BRIDGE_I32, &g_set.b_hold_ms, 1, "B held this many ms opens the right gun wheel (0 = never)");
  bridge_var("wheel.y_hold", BRIDGE_I32, &g_set.y_hold_ms, 1, "Y held this many ms opens the powers wheel");
  bridge_var("wheel.power_n", BRIDGE_I32, &g_power_n, 1, "how many powers the D-pad steps through");
  bridge_var("wheel.power_now", BRIDGE_I32, &g_power_now, 1, "the power selected, as COUNTED by the wheel (not read from the game)");
  bridge_var("wheel.force_lit", BRIDGE_I32, &g_force_lit, 1, "test: -2 off; else light this slice whatever the pointer says (-1 = none)");
  bridge_var("wheel.opens", BRIDGE_U32, &g_opens, 0, "wheels opened");
  bridge_var("wheel.picks", BRIDGE_U32, &g_picks, 0, "wheels let go with a slice lit");
  bridge_var("wheel.cancels", BRIDGE_U32, &g_cancels, 0, "wheels let go with nothing lit, or closed by the level ending");
  bridge_var("wheel.draws", BRIDGE_U32, &g_draws, 0, "pictures drawn");
  bridge_var("wheel.refused", BRIDGE_U32, &g_overlay_refused, 0, "pictures the SDK refused (no headset, or its overlay off)");
  bridge_var_str("wheel.text", g_text, sizeof(g_text), 0, "the last wheel event");
}

bool On() { return g_on == 1; }
int64_t YHoldMs() { return g_set.y_hold_ms; }

int NotePad(uint32_t b, bool xr_ok, bool in_level) {
  RegisterVars();
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_on != 1) {
    if (g_opener.open() != kClosed) { g_opener = Opener{}; Show(false); }
    g_open_shown = -1;
    return kClosed;
  }
  OpenIn oi;
  oi.buttons = xr_ok ? b : 0u;
  oi.in_level = in_level;
  oi.now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
  const OpenOut r = g_opener.Step(oi, g_set);
  dkxr::HandSample h;
  const bool have = dkxr::LastHandsInRoom(&h);   // the picture hangs in the headset's own room (DRK-071, DRK-074)
  if (r.opened != kClosed) {
    ++g_opens;
    g_hand = r.opened == kRightGuns ? 1 : 0;       // the hand whose button it was: B right, Y and the left stick left
    g_by_hand = g_set.at_hand == 1 && have && (h.flags & (g_hand == 0 ? 0x02u : 0x20u)) != 0u;
    if (g_by_hand) g_place = PlaceAtHand(h.head_p, h.head_q, h.grip[g_hand], g_set);
    else if (have) g_place = PlaceWheel(h.head_p, h.head_q, g_set);
    BuildLook(r.opened);
    g_look.lit = -1;
    Show(true);
    char line[120];
    std::snprintf(line, sizeof(line), "wheel %d opened: %d slices%s", static_cast<int>(r.opened), g_look.count,
                  have ? "" : " (no head sample: placed straight ahead of the room)");
    Log(line);
    Text("wheel %d opened, %d slices", static_cast<int>(r.opened), g_look.count);
  }
  if (r.open != kClosed) {
    int lit = g_look.lit;
    if (g_force_lit != -2) lit = g_force_lit;
    else {
      // 2026-12-26 (DRK-072, Tefa in the headset on b106: "darkness powers wheel things need to be chosen with Y held and
      // chosen with left controller"): Y is on the left controller, so the powers wheel is pointed at with the LEFT one
      // (aim[0], flag 0x100); the gun wheels stay with the right (aim[1], flag 0x200).
      const int hand = r.open == kPowers ? 0 : 1;
      if (g_by_hand) { if (have && (h.flags & (g_hand == 0 ? 0x02u : 0x20u)) != 0u) lit = SliceByHand(g_place, h.grip[g_hand], g_look.count, g_set, g_xy); }
      else if (have && (h.flags & (hand == 0 ? 0x100u : 0x200u)) != 0u) lit = SliceAt(g_place, h.aim[hand], g_look.count, g_set, g_xy);
    }
    if (!Usable(lit)) lit = -1;
    if (lit != g_look.lit) { g_look.lit = lit; Show(true); }
  }
  if (r.closed != kClosed) {
    Show(false);
    Pick(r.closed, g_look.lit);
  }
  if (r.cancelled) {
    Show(false);
    ++g_cancels;
    Log("the level ended with a wheel open: closed, nothing picked");
  }
  g_open_shown = r.open;
  g_lit_shown = r.open != kClosed ? g_look.lit : -1;
  if (r.open != kClosed)
    std::snprintf(g_at, sizeof(g_at), "centre %.3f %.3f %.3f faces %.3f %.3f %.3f up %.3f %.3f %.3f half %.3f; hand %d at %.2f %.2f; turned %.1f",
                  g_place.c[0], g_place.c[1], g_place.c[2], g_place.n[0], g_place.n[1], g_place.n[2], g_place.u[0], g_place.u[1], g_place.u[2],
                  g_place.half_m, g_by_hand ? g_hand : -1, g_xy[0], g_xy[1], h.turned);
  return r.open;
}

uint16_t PadBits() {
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_pulse_reads == 0 && g_steps != 0) {   // the next step: pressed kPulseReads, then released as long
    g_pulse_bit = g_steps > 0 ? pUp : pDown;
    g_steps += g_steps > 0 ? -1 : 1;
    g_pulse_reads = 2 * kPulseReads;
  }
  if (g_pulse_reads == 0) return 0;
  --g_pulse_reads;
  return g_pulse_reads >= kPulseReads ? g_pulse_bit : 0;
}

}  // namespace dkwheel
