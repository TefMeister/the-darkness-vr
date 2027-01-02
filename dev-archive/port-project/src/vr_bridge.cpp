// MCP Game Bridge³ in The Darkness (2026-10-23).
//
// Lets an assistant on the PC see and drive the running game through the bridge's named pipe
// (\\.\pipe\mcp-game-bridge-<pid>), with the game window behind other windows or not:
//   shot     the guest's finished frame, read back by the SDK's own D3D12Presenter::CaptureGuestOutput
//   log      the game's log, mirrored line by line through an extra spdlog sink
//   in       a virtual Xbox pad added to the SDK's input system as one more driver (see BridgePad)
//   get      switches (every DK_* variable this run started with), pad (the virtual pad right now)
//   quit     closes the game the way its own window close does
//
// Why a driver and not 0ut-0f-f0cus: the guest never hears about Windows focus at all. The SDK keeps
// running behind other windows, and only its real-pad drivers care whether the window is in front
// (SDL drops background pad events unless input_background_events is on). A driver of our own is read
// by XamInputGetState like any pad, whatever window is in front, so no focus trick is needed.
//
// The pad is synthetic, so it feeds guest user 0 without taking an ordinal: a real pad plugged in
// stays player one, and both are merged (buttons OR'd, larger stick wins).
//
// On by default; DK_BRIDGE=0 switches it off. It changes nothing the game sees until a command
// arrives: the idle pad reads neutral, and neutral input never takes the "active device" slot.
//
// bridge_frame_mark is called once per shown frame from the swap hook (vr_probe_frame.inc, 2026-11-05),
// so `frames` / `fps` count real frames.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>

#include "vr_heads.h"
#include "vr_body_touch.h"
#include "vr_bridge.h"
#include "vr_body_turn.h"
#include "vr_ctl.h"
#include "vr_wide_view.h"
#include "vr_xr_head.h"
#include "vr_hand_pose.h"
#include "vr_quest_controls.h"
#include "vr_snake_view.h"
#include "vr_one_gun.h"
#include "vr_pointers.h"
#include "vr_pair.h"
#include "vr_layer.h"
#include "vr_voice_fx.h"
#include "vr_rest.h"
#include "vr_cores.h"
#include "vr_mono.h"
#include "vr_wheels.h"
#include "vr_holsters.h"
#include "vr_hand_reload.h"
#include "vr_gun_sounds.h"

#include <windows.h>

#include <rex/input/input_driver.h>
#include <rex/input/input_system.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>
#include <rex/runtime.h>
#include <rex/system/interfaces/graphics.h>
#include <rex/ui/presenter.h>
#include <rex/ui/virtual_key.h>

#include <spdlog/sinks/base_sink.h>

#include <atomic>
#include <cmath>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

extern "C" {
#include "bridge/bridge.h"
}

namespace {

using rex::X_RESULT;
using rex::X_STATUS;

// ---- settings ------------------------------------------------------------------------------------
constexpr const char* kHostName = "the-darkness-vr";
constexpr const char* kHostVersion = "2026-10-23";
constexpr int kShotPollMs = 5;          // how often the picture thread looks for a waiting `shot`
constexpr int kTapMs = 150;             // a tap holds the button this long: several guest frames even at 15 fps
constexpr int kMaxHoldMs = 60000;       // longest hold one command may ask for
constexpr float kStickMax = 32767.0f;   // full stick deflection in X_INPUT_GAMEPAD units
constexpr size_t kMaxKeystrokes = 64;   // queued button events the guest has not read yet
// One device, so one handle; never reused, and distinct from the SDK's own (NOP is 0x4E4F5000).
constexpr rex::input::DeviceId kBridgePadId = static_cast<rex::input::DeviceId>(0xB21D6E000001ull);
constexpr uint8_t kDevTypeGamepad = 0x01;      // XINPUT_DEVTYPE_GAMEPAD
constexpr uint8_t kDevSubTypeGamepad = 0x01;   // XINPUT_DEVSUBTYPE_GAMEPAD
constexpr uint8_t kTriggerFull = 0xFF;
constexpr uint16_t kAllButtons = 0xFFFF;
constexpr int kButtonBits = 16;         // X_INPUT_GAMEPAD.buttons is 16 bits
constexpr uint8_t kAlphaOpaque = 0xFF;
constexpr size_t kInLineMax = 256;      // longest `in` line read
constexpr int kInMaxWords = 9;          // `pad` plus its seven numbers, and one spare
constexpr size_t kDescribeMax = 160;

using Clock = std::chrono::steady_clock;

bool Enabled() {
  static const bool on = [] {
    const char* e = std::getenv("DK_BRIDGE");
    return !(e && e[0] == '0');
  }();
  return on;
}

// ---- the virtual pad -----------------------------------------------------------------------------
struct PadState {
  uint16_t buttons = 0;
  uint8_t lt = 0, rt = 0;
  int16_t lx = 0, ly = 0, rx = 0, ry = 0;
};

// One timed part of the pad: when `until` passes, that part goes back to rest.
struct Timed {
  bool active = false;
  Clock::time_point until;
};

struct ButtonName {
  const char* name;
  uint16_t bit;
  rex::ui::VirtualKey vk;
  bool alias;  // a second name for a button listed before it: no second key event
};

using VK = rex::ui::VirtualKey;
// Keyboard-style aliases (enter, esc, arrows) let the bridge's generic `key` tool work here too.
constexpr ButtonName kButtons[] = {
    {"a", 0x1000, VK::kXInputPadA, false},          {"enter", 0x1000, VK::kXInputPadA, true},
    {"b", 0x2000, VK::kXInputPadB, false},          {"esc", 0x2000, VK::kXInputPadB, true},
    {"x", 0x4000, VK::kXInputPadX, false},          {"y", 0x8000, VK::kXInputPadY, false},
    {"start", 0x0010, VK::kXInputPadStart, false},  {"back", 0x0020, VK::kXInputPadBack, false},
    {"lb", 0x0100, VK::kXInputPadLShoulder, false}, {"rb", 0x0200, VK::kXInputPadRShoulder, false},
    {"ls", 0x0040, VK::kXInputPadLThumbPress, false}, {"rs", 0x0080, VK::kXInputPadRThumbPress, false},
    {"up", 0x0001, VK::kXInputPadDpadUp, false},    {"down", 0x0002, VK::kXInputPadDpadDown, false},
    {"left", 0x0004, VK::kXInputPadDpadLeft, false}, {"right", 0x0008, VK::kXInputPadDpadRight, false},
};
constexpr const char* kButtonHelp = "a b x y start back lb rb ls rs up down left right (enter = a, esc = b)";

class Pad {
 public:
  // Everything is read and written under one lock: the guest polls from its own thread, the
  // pipe thread writes, and the timers are checked on every read.
  PadState Read() {
    std::lock_guard lock(mutex_);
    Expire();
    ++reads_;
    return state_;
  }

  bool PopKeystroke(rex::input::X_INPUT_KEYSTROKE* out) {
    std::lock_guard lock(mutex_);
    Expire();
    if (keys_.empty()) return false;
    *out = keys_.front();
    keys_.pop_front();
    return true;
  }

  void SetButton(uint16_t bit, bool down, int hold_ms) {
    std::lock_guard lock(mutex_);
    Expire();
    SetButtonsLocked(down ? (state_.buttons | bit) : (state_.buttons & ~bit));
    for (int i = 0; i < kButtonBits; ++i) {
      if (bit & (1u << i)) {
        button_timer_[i].active = down && hold_ms > 0;
        button_timer_[i].until = Clock::now() + std::chrono::milliseconds(hold_ms);
      }
    }
  }

  void SetStick(bool right, int16_t x, int16_t y, int hold_ms) {
    std::lock_guard lock(mutex_);
    (right ? state_.rx : state_.lx) = x;
    (right ? state_.ry : state_.ly) = y;
    Timed& t = stick_timer_[right ? 1 : 0];
    t.active = hold_ms > 0;
    t.until = Clock::now() + std::chrono::milliseconds(hold_ms);
  }

  void SetTrigger(bool right, uint8_t v, int hold_ms) {
    std::lock_guard lock(mutex_);
    (right ? state_.rt : state_.lt) = v;
    Timed& t = trigger_timer_[right ? 1 : 0];
    t.active = hold_ms > 0;
    t.until = Clock::now() + std::chrono::milliseconds(hold_ms);
  }

  void SetAll(const PadState& s) {
    std::lock_guard lock(mutex_);
    ClearTimersLocked();
    SetButtonsLocked(s.buttons);
    const uint16_t buttons = state_.buttons;
    state_ = s;
    state_.buttons = buttons;
  }

  void Release() { SetAll(PadState{}); }

  std::string Describe() {
    std::lock_guard lock(mutex_);
    char buf[kDescribeMax];
    std::snprintf(buf, sizeof buf, "buttons=0x%04x lt=%u rt=%u lx=%d ly=%d rx=%d ry=%d reads=%llu keys_queued=%zu",
                  state_.buttons, state_.lt, state_.rt, state_.lx, state_.ly, state_.rx, state_.ry,
                  static_cast<unsigned long long>(reads_), keys_.size());
    return buf;
  }

  uint32_t NextPacket() { return ++packet_; }

 private:
  void Expire() {
    const auto now = Clock::now();
    uint16_t buttons = state_.buttons;
    for (int i = 0; i < kButtonBits; ++i) {
      if (button_timer_[i].active && now >= button_timer_[i].until) {
        button_timer_[i].active = false;
        buttons &= ~(1u << i);
      }
    }
    SetButtonsLocked(buttons);
    for (int s = 0; s < 2; ++s) {
      if (stick_timer_[s].active && now >= stick_timer_[s].until) {
        stick_timer_[s].active = false;
        (s ? state_.rx : state_.lx) = 0;
        (s ? state_.ry : state_.ly) = 0;
      }
      if (trigger_timer_[s].active && now >= trigger_timer_[s].until) {
        trigger_timer_[s].active = false;
        (s ? state_.rt : state_.lt) = 0;
      }
    }
  }

  // A change of buttons also queues key-down / key-up events, for menus that read
  // XInputGetKeystroke instead of the pad state.
  void SetButtonsLocked(uint16_t buttons) {
    const uint16_t changed = buttons ^ state_.buttons;
    if (!changed) return;
    for (const ButtonName& b : kButtons) {
      if (!(changed & b.bit) || b.alias) continue;
      if (keys_.size() >= kMaxKeystrokes) keys_.pop_front();
      rex::input::X_INPUT_KEYSTROKE k = {};
      k.virtual_key = static_cast<uint16_t>(b.vk);
      k.flags = (buttons & b.bit) ? rex::input::X_INPUT_KEYSTROKE_KEYDOWN : rex::input::X_INPUT_KEYSTROKE_KEYUP;
      k.user_index = 0;
      keys_.push_back(k);
    }
    state_.buttons = buttons;
  }

  void ClearTimersLocked() {
    for (Timed& t : button_timer_) t.active = false;
    for (Timed& t : stick_timer_) t.active = false;
    for (Timed& t : trigger_timer_) t.active = false;
  }

  std::mutex mutex_;
  PadState state_;
  Timed button_timer_[kButtonBits];
  Timed stick_timer_[2];
  Timed trigger_timer_[2];
  std::deque<rex::input::X_INPUT_KEYSTROKE> keys_;
  uint64_t reads_ = 0;
  uint32_t packet_ = 0;
};

Pad g_pad;

// 2026-10-29 (Tefa: "map quest 3 buttons to the darkness, at least the main ones"): the motion controllers as a pad,
// read from the SDK's OpenXR session (rex_xr_sample_buttons, SDK patch 11) and laid over the bridge's virtual pad; the
// input system then merges this device with the real Xbox pad, so both work at once. A/B/X/Y as they are, the left
// menu button = START, the stick clicks = the stick clicks, triggers = triggers, the grips = LB / RB, sticks = sticks.
// On with DK_XR=1 unless DK_XR_PAD=0.
using XrButtonsFn = int (*)(uint32_t*, float*);
XrButtonsFn XrButtons() {
  static const XrButtonsFn fn = [] {
    const char* xr = std::getenv("DK_XR");
    const char* pad = std::getenv("DK_XR_PAD");
    const bool on = (pad ? pad[0] == '1' : (xr && xr[0] == '1'));
    if (!on) return XrButtonsFn(nullptr);
    HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
    XrButtonsFn f = gpu ? reinterpret_cast<XrButtonsFn>(reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_sample_buttons"))) : nullptr;
    REXGPU_INFO("[DKXR] controller pad {}", f ? "on: the motion controllers also work the pad (rex_xr_sample_buttons)" : "NOT in this SDK build");
    return f;
  }();
  return fn;
}
// THE HEADSET'S CONTROL RULES (2026-11-10, b020). Tefa 2026-11-07: "the darkness needs HMD direction movement" and
// "game also needs the decoupled pitch, right now i can look up and down with RS". Both are done on the sticks, in a
// level only (menus keep the sticks as they are):
//   ctl.no_pitch  = 1: the right stick's up / down is not handed to the game (the head looks up and down; the stick
//                      still turns left / right).
//   ctl.head_walk = 1: the left stick is turned by the head's own yaw before the game gets it, so "forward" on the
//                      stick walks where the head looks. The game moves relative to ITS camera yaw, which the head's
//                      turn is not part of (DK_XR_HEAD turns the drawn camera only), so the stick is given the
//                      difference: x' = x cos(yaw) + y sin(yaw), y' = -x sin(yaw) + y cos(yaw), yaw = the head's
//                      turn to the right in the headset's own space.
int32_t g_no_pitch = [] { const char* e = std::getenv("DK_VR_NO_PITCH"); return e ? std::atoi(e) : 1; }();
int32_t g_head_walk = [] { const char* e = std::getenv("DK_VR_HEAD_WALK"); return e ? std::atoi(e) : 1; }();
float g_head_yaw_deg = 0.0f;   // ctl.head_yaw: the head's turn the left stick was last given
// aiming by the gun (see the stick step's hook further down): used by the walking code above it
float g_aim_right_sign = [] { const char* e = std::getenv("DK_VR_AIM_RIGHT_SIGN"); return e ? float(std::atof(e)) : 1.0f; }();
std::atomic<float> g_aim_off_yaw{0.0f};        // turns added to the body's yaw at the last step
// THE GAME'S OWN UP / DOWN IS KEPT LEVEL (2026-11-28, port b038). Tefa 2026-11-28: "the beginning still needs the right
// stick up" and "camera must only take control of left and right, never up or down camera movement, as up and down
// cause the worst nausea". Two halves, both only in a level with ctl.no_pitch on:
//   ctl.level = 1:     the right stick's up / down, which the player's stick no longer reaches, is given a push of our
//                      own that steers the game camera's pitch back to level (the opening's looking-down pose ends by
//                      itself, and shots, which go where the GAME's camera looks, stay at eye level).
//   ctl.flat_view = 1: the drawn view never takes the game's pitch or roll (the camera hook rebuilds the rows level
//                      before the head turns them), so a scripted camera that ignores the stick cannot tilt the view.
int32_t g_level = [] { const char* e = std::getenv("DK_VR_LEVEL"); return e ? std::atoi(e) : 1; }();
int32_t g_flat_view = [] { const char* e = std::getenv("DK_VR_FLAT_VIEW"); return e ? std::atoi(e) : 1; }();
float g_level_sign = [] { const char* e = std::getenv("DK_VR_LEVEL_SIGN"); return e ? float(std::atof(e)) : 1.0f; }();
float g_level_full_deg = 20.0f;   // a pitch this far off level gives the strongest push
float g_level_dead_deg = 1.0f;    // closer to level than this: no push
float g_level_max = 0.8f, g_level_min = 0.3f;   // the push's size on the stick (the game's dead zone is below min)
std::atomic<int64_t> g_aim_active_fwd{0};   // when the gun last set the game's angles (written by the stick step's hook)
std::atomic<float> g_game_pitch_deg{0.0f};
std::atomic<int64_t> g_game_pitch_ms{0};
float g_game_pitch_shown = 0.0f, g_level_stick = 0.0f;
int64_t NowMs() {
  return std::chrono::duration_cast<std::chrono::milliseconds>(
             std::chrono::steady_clock::now().time_since_epoch()).count();
}
// The right stick's up / down that steers the game's pitch to level; 0 when level or when the pitch is not fresh.
float LevelStick() {
  const float pitch = g_game_pitch_deg.load(std::memory_order_relaxed);
  g_game_pitch_shown = pitch;
  float v = 0.0f;
  if (NowMs() - g_aim_active_fwd.load(std::memory_order_relaxed) < 300) {
    g_level_stick = 0.0f;   // the gun sets the game's pitch now
    return 0.0f;
  }
  if (dksnake::LevelOn() && dksnake::ViewNow()) {
    g_level_stick = 0.0f;   // riding the Creeping Dark: the view's "pitch" is the wall's, not Jackie's
    return 0.0f;
  }
  if (NowMs() - g_game_pitch_ms.load(std::memory_order_relaxed) < 250 && std::fabs(pitch) > g_level_dead_deg) {
    float size = std::fabs(pitch) / g_level_full_deg;
    size = size > 1.0f ? g_level_max : g_level_min + (g_level_max - g_level_min) * size;
    v = (pitch < 0.0f ? size : -size) * g_level_sign;   // looking down: push up
  }
  g_level_stick = v;
  return v;
}
void CtlVars() {
  static bool done = false;
  if (done) return;
  done = true;
  bridge_var("ctl.no_pitch", BRIDGE_I32, &g_no_pitch, 1, "1 = in a level the right stick's up / down is not given to the game");
  bridge_var("ctl.head_walk", BRIDGE_I32, &g_head_walk, 1, "1 = in a level the left stick walks where the head looks");
  bridge_var("ctl.head_yaw", BRIDGE_F32, &g_head_yaw_deg, 0, "the head's turn (degrees to the right) the left stick was last turned by");
  bridge_var("ctl.level", BRIDGE_I32, &g_level, 1, "1 = in a level the game's own up / down is steered back to level");
  bridge_var("ctl.flat_view", BRIDGE_I32, &g_flat_view, 1, "1 = in a level the drawn view never takes the game's pitch or roll");
  bridge_var("ctl.level_sign", BRIDGE_F32, &g_level_sign, 1, "+1 or -1: which way the level push goes on the stick");
  bridge_var("ctl.game_pitch", BRIDGE_F32, &g_game_pitch_shown, 0, "the game camera's own pitch, degrees up, at the last pad read");
  bridge_var("ctl.level_stick", BRIDGE_F32, &g_level_stick, 0, "the level push last given on the right stick's up / down");
}
bool HeadYaw(float* yaw) {
  dkxr::HandSample h;
  if (!dkxr::LastHands(&h)) return false;
  const float x = h.head_q[0], y = h.head_q[1], z = h.head_q[2], w = h.head_q[3];
  // the head's forward = q * (0, 0, -1)
  const float fx = -(2.0f * (x * z + w * y)), fz = -(1.0f - 2.0f * (x * x + y * y));
  if (fx == 0.0f && fz == 0.0f) return false;
  *yaw = std::atan2(fx, -fz);
  return true;
}
constexpr float kXrStickDead = 0.15f;   // a stick this far from the middle takes over from the virtual pad's
// 2026-10-29, first wear (Tefa): "quest A - A, Quest B - X, Quest X - B and Quest Y - Y on a gamepad"; "long press of the
// menu button should be the start button, click the select button". The SDK hands the Quest buttons over as they are
// (A 0x1000 B 0x2000 X 0x4000 Y 0x8000, menu as 0x0010); the swap and the menu timing happen here.
constexpr uint32_t kXrA = 0x1000, kXrB = 0x2000, kXrX = 0x4000, kXrY = 0x8000, kXrMenu = 0x0010;
constexpr uint32_t kPadStart = 0x0010, kPadBack = 0x0020;
constexpr int kMenuHoldMs = 600;    // held this long = START; let go sooner = one tap of BACK (select)
constexpr int kMenuTapFrames = 6;   // how many pad reads the BACK tap is held for
uint32_t RemapXr(uint32_t b) {
  static std::chrono::steady_clock::time_point menu_since;
  static bool menu_was = false, start_sent = false;
  static int back_frames = 0;
  uint32_t out = b & ~(kXrA | kXrB | kXrX | kXrY | kXrMenu);
  if (b & kXrA) out |= kXrA;
  if (b & kXrB) out |= kXrX;   // Quest B = pad X
  if (b & kXrX) out |= kXrB;   // Quest X = pad B
  if (b & kXrY) out |= kXrY;
  const bool menu = (b & kXrMenu) != 0;
  const auto now = std::chrono::steady_clock::now();
  if (menu && !menu_was) { menu_since = now; start_sent = false; }
  if (menu) {
    const auto held = std::chrono::duration_cast<std::chrono::milliseconds>(now - menu_since).count();
    if (held >= kMenuHoldMs) { out |= kPadStart; start_sent = true; }
  } else if (menu_was && !start_sent) {
    back_frames = kMenuTapFrames;   // a short click: one tap of BACK
  }
  if (back_frames > 0) { out |= kPadBack; --back_frames; }
  menu_was = menu;
  return out;
}

// 2026-11-14: Tefa's Quest layout (vr_quest_controls.cpp, job 1 of the 2026-11-14 controls design) replaces the b009
// map above. DK_VR_QUEST_CTL=0 in the start scripts gives the b009 map back.
bool QuestLayoutOn() {
  static const bool on = [] {
    const char* e = std::getenv("DK_VR_QUEST_CTL");
    const bool v = !(e && e[0] == '0');
    REXGPU_INFO("[DKXR] Quest layout 2026-11-14 {}", v ? "on" : "OFF (DK_VR_QUEST_CTL=0: the b009 map)");
    return v;
  }();
  return on;
}
dkqc::QuestControls g_quest;

class BridgePadDriver final : public rex::input::InputDriver {
 public:
  BridgePadDriver() : InputDriver(nullptr, 0) {}

  X_STATUS Setup() override { return X_STATUS_SUCCESS; }

  void EnumerateDevices(std::vector<rex::input::DeviceInfo>& out) override {
    rex::input::DeviceInfo info;
    info.id = kBridgePadId;
    info.name = "MCP Game Bridge pad";
    info.synthetic = true;
    out.push_back(info);
  }

  X_RESULT GetDeviceState(rex::input::DeviceId id, rex::input::X_INPUT_STATE* out) override {
    if (id != kBridgePadId) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (out) {
      const PadState s = g_pad.Read();
      std::memset(out, 0, sizeof(*out));
      out->packet_number = g_pad.NextPacket();
      out->gamepad.buttons = s.buttons;
      out->gamepad.left_trigger = s.lt;
      out->gamepad.right_trigger = s.rt;
      out->gamepad.thumb_lx = s.lx;
      out->gamepad.thumb_ly = s.ly;
      out->gamepad.thumb_rx = s.rx;
      out->gamepad.thumb_ry = s.ry;
      if (const XrButtonsFn xr = XrButtons()) {   // 2026-10-29: the motion controllers laid over
        uint32_t b = 0; float ax[6];
        const bool xr_ok = xr(&b, ax);
        dkgun::NotePad(xr_ok ? b : 0u);   // 2026-11-29 (DRK-004): the left grip docks the left hand on the gun
        dkgun::NoteLeftTrigger(xr_ok ? ax[0] : 0.0f);   // 2026-11-30 (DRK-015): closes the docked hand on slide / well
        dkgun::NoteRightTrigger(xr_ok ? ax[1] : 0.0f);  // 2026-12-11 (DRK-039): the right hand's "trigger pulled" finger pose
        dkhol::NotePad(xr_ok ? b : 0u, xr_ok ? ax[1] : 0.0f);   // 2026-11-30 (DRK-015): the right grip at a body spot takes its weapon out
        // 2026-12-01 (DRK-021): the weapon and power wheels (stick clicks held, Y held; point with the right hand)
        const int wheel_open = dkwheel::NotePad(xr_ok ? b : 0u, xr_ok, dkview::InLevelNow());
        if (xr_ok && !dkpose::FeedPad(b, ax)) {   // the hand poser keeps the controllers while it is on
          const auto trig = [](float v) { return static_cast<uint8_t>(v <= 0 ? 0 : v >= 1 ? 255 : v * 255.0f + 0.5f); };
          const auto axis = [](float v) { return static_cast<int16_t>(v <= -1 ? -32768 : v >= 1 ? 32767 : v * 32767.0f); };
          CtlVars();
          const bool in_level = dkview::InLevelNow();
          if (QuestLayoutOn()) {   // 2026-11-14: Tefa's layout; sticks and triggers come out of the mapping
            dkqc::QuestIn qi{};
            qi.buttons = b;
            std::memcpy(qi.ax, ax, sizeof(qi.ax));
            qi.in_level = in_level;
            qi.darkness = dkpose::DarknessOut();
            qi.one_gun = dkgun::OneGunOn();
            qi.wheels = dkwheel::On();
            qi.wheel_open = wheel_open;
            qi.y_hold_ms = dkwheel::YHoldMs();
            qi.b_ejects = in_level && dkreload::EjectOwnsB();   // 2026-12-03 (DRK-025): B ejects the pistol's magazine
            qi.now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                            std::chrono::steady_clock::now().time_since_epoch()).count();
            dkqc::PadOut p = g_quest.Step(qi);
            dkreload::NoteB(p.eject);   // 2026-12-25 (DRK-046): a quick B let go, not the B that opened the wheel or closed a menu (DC-001)
            const bool hold_fire = in_level && dkreload::HoldFire();
            dksound::Trigger(p.rt > 0.5f, hold_fire);   // 2026-12-28 (DRK-079): the dry click
            if (hold_fire) p.rt = 0.0f;   // 2026-11-30 (DRK-015): the last round held, or a rack due
            if (in_level) p.buttons = static_cast<uint16_t>(p.buttons | dkwheel::PadBits());   // the powers wheel's D-pad steps
            static uint16_t last_logged = 0;   // one line per change, so a run shows what the game was sent
            if (p.buttons != last_logged) {
              REXGPU_INFO("[DKXR] quest pad 0x{:04X} (raw 0x{:04X}, {})", p.buttons, b, in_level ? "level" : "menu");
              last_logged = p.buttons;
            }
            out->gamepad.buttons = static_cast<uint16_t>(out->gamepad.buttons | p.buttons);
            if (trig(p.lt) > out->gamepad.left_trigger) out->gamepad.left_trigger = trig(p.lt);
            if (trig(p.rt) > out->gamepad.right_trigger) out->gamepad.right_trigger = trig(p.rt);
            if (std::fabs(p.lx) > kXrStickDead || std::fabs(p.ly) > kXrStickDead) {
              float lx = p.lx, ly = p.ly, yaw = 0.0f;
              if (in_level && g_head_walk == 1 && HeadYaw(&yaw)) {
                yaw -= g_aim_right_sign * g_aim_off_yaw.load(std::memory_order_relaxed) * 6.2831853f;   // the gun's turn is not the body's
                const float c = std::cos(yaw), sn = std::sin(yaw);
                const float nx = lx * c + ly * sn, ny = -lx * sn + ly * c;
                lx = nx; ly = ny;
                g_head_yaw_deg = yaw * 57.29578f;
              }
              out->gamepad.thumb_lx = axis(lx); out->gamepad.thumb_ly = axis(ly);
            }
            if (std::fabs(p.rx) > kXrStickDead || std::fabs(p.ry) > kXrStickDead) {
              out->gamepad.thumb_rx = axis(p.rx);
              out->gamepad.thumb_ry = axis(p.ry);
            }
            // 2026-12-07 (DRK-028, vr_body_turn.cpp): the body turns after the head and steps after the headset, through
            // the game's own sticks; the player's own stick always wins
            if (in_level) {
              float brx = 0.0f, blx = 0.0f, bly = 0.0f;
              if (dkbody::Pad(p.rx, p.lx, p.ly, &brx, &blx, &bly)) {
                if (std::fabs(p.rx) <= kXrStickDead && brx != 0.0f) out->gamepad.thumb_rx = axis(brx);
                if (std::fabs(p.lx) <= kXrStickDead && std::fabs(p.ly) <= kXrStickDead && (blx != 0.0f || bly != 0.0f)) {
                  out->gamepad.thumb_lx = axis(blx);
                  out->gamepad.thumb_ly = axis(bly);
                }
              }
            }
            if (in_level && g_no_pitch == 1 && g_level == 1) out->gamepad.thumb_ry = axis(LevelStick());
            return X_ERROR_SUCCESS;
          }
          out->gamepad.buttons = static_cast<uint16_t>(out->gamepad.buttons | RemapXr(b));
          if (trig(ax[0]) > out->gamepad.left_trigger) out->gamepad.left_trigger = trig(ax[0]);
          if (trig(ax[1]) > out->gamepad.right_trigger) out->gamepad.right_trigger = trig(ax[1]);
          if (std::fabs(ax[2]) > kXrStickDead || std::fabs(ax[3]) > kXrStickDead) {
            float lx = ax[2], ly = ax[3], yaw = 0.0f;
            if (in_level && g_head_walk == 1 && HeadYaw(&yaw)) {
                yaw -= g_aim_right_sign * g_aim_off_yaw.load(std::memory_order_relaxed) * 6.2831853f;   // the gun's turn is not the body's
              const float c = std::cos(yaw), sn = std::sin(yaw);
              const float nx = lx * c + ly * sn, ny = -lx * sn + ly * c;
              lx = nx; ly = ny;
              g_head_yaw_deg = yaw * 57.29578f;
            }
            out->gamepad.thumb_lx = axis(lx); out->gamepad.thumb_ly = axis(ly);
          }
          if (std::fabs(ax[4]) > kXrStickDead || std::fabs(ax[5]) > kXrStickDead) {
            out->gamepad.thumb_rx = axis(ax[4]);
            out->gamepad.thumb_ry = (in_level && g_no_pitch == 1) ? int16_t(0) : axis(ax[5]);
          }
          if (in_level && g_no_pitch == 1 && g_level == 1) out->gamepad.thumb_ry = axis(LevelStick());
          // 2026-12-07 (DRK-028, vr_body_turn.cpp): the body turns after the head and steps after the headset, through
          // the game's own sticks; the player's own stick always wins
          if (in_level) {
            float brx = 0.0f, blx = 0.0f, bly = 0.0f;
            if (dkbody::Pad(ax[4], ax[2], ax[3], &brx, &blx, &bly)) {
              if (std::fabs(ax[4]) <= kXrStickDead && brx != 0.0f) out->gamepad.thumb_rx = axis(brx);
              if (std::fabs(ax[2]) <= kXrStickDead && std::fabs(ax[3]) <= kXrStickDead && (blx != 0.0f || bly != 0.0f)) {
                out->gamepad.thumb_lx = axis(blx);
                out->gamepad.thumb_ly = axis(bly);
              }
            }
          }
        }
      }
    }
    return X_ERROR_SUCCESS;
  }

  X_RESULT GetDeviceCapabilities(rex::input::DeviceId id, uint32_t flags,
                                 rex::input::X_INPUT_CAPABILITIES* out) override {
    (void)flags;
    if (id != kBridgePadId) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (out) {
      std::memset(out, 0, sizeof(*out));
      out->type = kDevTypeGamepad;
      out->sub_type = kDevSubTypeGamepad;
      out->gamepad.buttons = kAllButtons;
      out->gamepad.left_trigger = kTriggerFull;
      out->gamepad.right_trigger = kTriggerFull;
      out->gamepad.thumb_lx = static_cast<int16_t>(kStickMax);
      out->gamepad.thumb_ly = static_cast<int16_t>(kStickMax);
      out->gamepad.thumb_rx = static_cast<int16_t>(kStickMax);
      out->gamepad.thumb_ry = static_cast<int16_t>(kStickMax);
    }
    return X_ERROR_SUCCESS;
  }

  X_RESULT SetDeviceVibration(rex::input::DeviceId id, rex::input::X_INPUT_VIBRATION* v) override {
    (void)v;
    return id == kBridgePadId ? X_ERROR_SUCCESS : X_ERROR_DEVICE_NOT_CONNECTED;
  }

  X_RESULT GetDeviceKeystroke(rex::input::DeviceId id, uint32_t flags,
                              rex::input::X_INPUT_KEYSTROKE* out) override {
    (void)flags;
    if (id != kBridgePadId) return X_ERROR_DEVICE_NOT_CONNECTED;
    if (!out) return X_ERROR_BAD_ARGUMENTS;
    return g_pad.PopKeystroke(out) ? X_ERROR_SUCCESS : X_ERROR_EMPTY;
  }
};

// ---- input commands (the bridge's `in`) --------------------------------------------------------------
const ButtonName* FindButton(const char* name) {
  for (const ButtonName& b : kButtons) {
    if (_stricmp(b.name, name) == 0) return &b;
  }
  return nullptr;
}

int ClampHold(const char* text, int fallback) {
  if (!text) return fallback;
  const int ms = std::atoi(text);
  return ms < 0 ? 0 : (ms > kMaxHoldMs ? kMaxHoldMs : ms);
}

int16_t StickValue(const char* text) {
  float v = static_cast<float>(std::atof(text));
  v = v < -1.0f ? -1.0f : (v > 1.0f ? 1.0f : v);
  return static_cast<int16_t>(v * kStickMax);
}

int Fail(char* reply, size_t room, const char* why) {
  std::snprintf(reply, room, "%s", why);
  return -1;
}

constexpr const char* kInHelp =
    "The Darkness reads only the game pad: tap <button> [ms] | key <button> 0|1 | stick l|r <x> <y> [ms] "
    "(x, y from -1 to 1; up is +y) | trigger l|r <0-255> [ms] | pad <hex> <lt> <rt> <lx> <ly> <rx> <ry> | "
    "pad off | release | state | infront";

int InputCommand(const char* line, char* reply, size_t room) {
  char buf[256];
  std::snprintf(buf, sizeof buf, "%s", line ? line : "");
  const char* w[9] = {};
  int n = 0;
  for (char* tok = std::strtok(buf, " \t"); tok && n < 9; tok = std::strtok(nullptr, " \t")) w[n++] = tok;
  reply[0] = 0;
  if (n == 0) return Fail(reply, room, kInHelp);
  const std::string cmd = w[0];

  if (cmd == "tap" || cmd == "key") {
    if (n < 2) return Fail(reply, room, kInHelp);
    const ButtonName* b = FindButton(w[1]);
    if (!b) {
      std::snprintf(reply, room, "no pad button called %s; buttons: %s", w[1], kButtonHelp);
      return -1;
    }
    if (cmd == "tap") {
      g_pad.SetButton(b->bit, true, ClampHold(n > 2 ? w[2] : nullptr, kTapMs));
    } else {
      g_pad.SetButton(b->bit, n > 2 && w[2][0] == '1', 0);
    }
    return 0;
  }
  if (cmd == "stick" && n >= 4) {
    g_pad.SetStick(w[1][0] == 'r', StickValue(w[2]), StickValue(w[3]), ClampHold(n > 4 ? w[4] : nullptr, 0));
    return 0;
  }
  if (cmd == "trigger" && n >= 3) {
    const int v = std::atoi(w[2]);
    g_pad.SetTrigger(w[1][0] == 'r', static_cast<uint8_t>(v < 0 ? 0 : (v > kTriggerFull ? kTriggerFull : v)),
                     ClampHold(n > 3 ? w[3] : nullptr, 0));
    return 0;
  }
  if (cmd == "pad") {
    if (n >= 2 && std::strcmp(w[1], "off") == 0) {
      g_pad.Release();
      return 0;
    }
    if (n < 8) return Fail(reply, room, kInHelp);
    PadState s;
    s.buttons = static_cast<uint16_t>(std::strtoul(w[1], nullptr, 16));
    s.lt = static_cast<uint8_t>(std::atoi(w[2]));
    s.rt = static_cast<uint8_t>(std::atoi(w[3]));
    s.lx = static_cast<int16_t>(std::atoi(w[4]));
    s.ly = static_cast<int16_t>(std::atoi(w[5]));
    s.rx = static_cast<int16_t>(std::atoi(w[6]));
    s.ry = static_cast<int16_t>(std::atoi(w[7]));
    g_pad.SetAll(s);
    return 0;
  }
  if (cmd == "release") {
    g_pad.Release();
    return 0;
  }
  if (cmd == "state" || cmd == "stats") {
    std::snprintf(reply, room, "%s", g_pad.Describe().c_str());
    return 0;
  }
  if (cmd == "infront") {
    DWORD pid = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &pid);
    std::snprintf(reply, room, "%d", pid == GetCurrentProcessId() ? 1 : 0);
    return 0;
  }
  if (cmd == "version") {
    std::snprintf(reply, room, "the-darkness bridge pad %s", kHostVersion);
    return 0;
  }
  return Fail(reply, room, kInHelp);
}

// ---- the game window ----------------------------------------------------------------------------------
struct FindCtx {
  HWND best = nullptr;
  LONG best_area = 0;
};

BOOL CALLBACK FindWindowProc(HWND hwnd, LPARAM lp) {
  auto* c = reinterpret_cast<FindCtx*>(lp);
  DWORD pid = 0;
  GetWindowThreadProcessId(hwnd, &pid);
  if (pid != GetCurrentProcessId() || !IsWindowVisible(hwnd) || GetWindow(hwnd, GW_OWNER)) return TRUE;
  RECT r;
  GetWindowRect(hwnd, &r);
  const LONG area = (r.right - r.left) * (r.bottom - r.top);
  if (area > c->best_area) {
    c->best_area = area;
    c->best = hwnd;
  }
  return TRUE;
}

HWND GameWindow() {
  FindCtx c;
  EnumWindows(FindWindowProc, reinterpret_cast<LPARAM>(&c));
  return c.best;
}

// ---- pictures -------------------------------------------------------------------------------------------
rex::Runtime* g_runtime = nullptr;
std::atomic<bool> g_stop{false};
std::thread g_shot_thread;
HWND g_window = nullptr;

bool SideBySide() {
  const char* e = std::getenv("DK_SBS");
  return e && e[0] == '1';
}

void ShotLoop() {
  dkcores::ThisThreadIsAHelper();   // 2027-01-02 (DRK-115): one of our small threads
  rex::ui::RawImage img;
  std::vector<uint8_t> bgra;
  while (!g_stop.load()) {
    if (!g_window) {
      g_window = GameWindow();
      if (g_window) bridge_set_window(g_window);
    }
    if (!bridge_shot_wanted()) {
      std::this_thread::sleep_for(std::chrono::milliseconds(kShotPollMs));
      continue;
    }
    auto* gs = g_runtime ? g_runtime->graphics_system() : nullptr;
    auto* presenter = gs ? gs->presenter() : nullptr;
    // No frame yet (still loading): leave the request waiting; the bridge times it out itself.
    if (!presenter || !presenter->CaptureGuestOutput(img) || !img.width || !img.height) {
      std::this_thread::sleep_for(std::chrono::milliseconds(kShotPollMs));
      continue;
    }
    // The presenter gives R8 G8 B8 X8; the bridge wants B G R A, rows packed.
    const size_t row = static_cast<size_t>(img.width) * 4;
    bgra.resize(row * img.height);
    for (uint32_t y = 0; y < img.height; ++y) {
      const uint8_t* src = img.data.data() + y * img.stride;
      uint8_t* dst = bgra.data() + y * row;
      for (uint32_t x = 0; x < img.width; ++x) {
        dst[x * 4 + 0] = src[x * 4 + 2];
        dst[x * 4 + 1] = src[x * 4 + 1];
        dst[x * 4 + 2] = src[x * 4 + 0];
        dst[x * 4 + 3] = kAlphaOpaque;
      }
    }
    bridge_shot_submit(img.width, img.height, static_cast<unsigned>(row), bgra.data(),
                       SideBySide() ? BRIDGE_SHOT_SBS : 0);
  }
}

// ---- the game's log into the bridge's ring ---------------------------------------------------------------
class BridgeLogSink final : public spdlog::sinks::base_sink<std::mutex> {
 protected:
  void sink_it_(const spdlog::details::log_msg& msg) override {
    std::string line(msg.payload.data(), msg.payload.size());
    bridge_log_line(line.c_str());
  }
  void flush_() override {}
};

// ---- vars and commands ------------------------------------------------------------------------------------
void GetSwitches(char* out, size_t room, void* ctx) {
  (void)ctx;
  std::string all;
  if (char* block = GetEnvironmentStringsA()) {
    for (const char* e = block; *e; e += std::strlen(e) + 1) {
      if (std::strncmp(e, "DK_", 3) == 0) {
        if (!all.empty()) all += ' ';
        all += e;
      }
    }
    FreeEnvironmentStringsA(block);
  }
  std::snprintf(out, room, "%s", all.empty() ? "(none: every DK_ switch at its default)" : all.c_str());
}

void GetPad(char* out, size_t room, void* ctx) {
  (void)ctx;
  std::snprintf(out, room, "%s", g_pad.Describe().c_str());
}

// ---- test only (DK_BRIDGE_POKE=1, 2026-11-28): read, write and hold 32-bit floats in the GUEST's memory ----------
// For finding which copy of a value the game reads back (the player's view angles). Never on in a worn build.
std::atomic<unsigned char*> g_guest{nullptr};
struct Hold { std::atomic<uint32_t> addr{0}; std::atomic<float> value{0.0f}; };
Hold g_holds[8];
bool PokeOn() {
  static const bool v = [] { const char* e = std::getenv("DK_BRIDGE_POKE"); return e != nullptr && e[0] == '1'; }();
  return v;
}
float GuestF(unsigned char* b, uint32_t a) {
  const uint32_t w = (uint32_t(b[a]) << 24) | (uint32_t(b[a + 1]) << 16) | (uint32_t(b[a + 2]) << 8) | uint32_t(b[a + 3]);
  float f; std::memcpy(&f, &w, 4); return f;
}
void GuestSetF(unsigned char* b, uint32_t a, float f) {
  uint32_t w; std::memcpy(&w, &f, 4);
  b[a] = uint8_t(w >> 24); b[a + 1] = uint8_t(w >> 16); b[a + 2] = uint8_t(w >> 8); b[a + 3] = uint8_t(w);
}
// peekf <hex addr> [n]   pokef <hex addr> <float>   holdf <slot 0-7> <hex addr> <float> (addr 0 = let go)
void CmdMem(int argc, const char** argv, bridge_reply* r, void* ctx) {
  const intptr_t what = reinterpret_cast<intptr_t>(ctx);
  unsigned char* b = g_guest.load();
  if (!PokeOn() || b == nullptr) { bridge_reply_err(r, "off (DK_BRIDGE_POKE=1 and a level running)"); return; }
  if (what == 0 && argc >= 2) {
    const uint32_t a = uint32_t(std::strtoul(argv[1], nullptr, 16));
    const int n = argc >= 3 ? std::atoi(argv[2]) : 1;
    for (int i = 0; i < n && i < 64; ++i) bridge_reply_line(r, "%08X %g", a + 4u * i, GuestF(b, a + 4u * i));
  } else if (what == 1 && argc >= 3) {
    const uint32_t a = uint32_t(std::strtoul(argv[1], nullptr, 16));
    GuestSetF(b, a, float(std::atof(argv[2])));
    bridge_reply_line(r, "%08X %g", a, GuestF(b, a));
  } else if (what == 2 && argc >= 4) {
    const int slot = std::atoi(argv[1]) & 7;
    g_holds[slot].value.store(float(std::atof(argv[3])));
    g_holds[slot].addr.store(uint32_t(std::strtoul(argv[2], nullptr, 16)));
    bridge_reply_line(r, "slot %d holds %s at %s", slot, argv[3], argv[2]);
  } else {
    bridge_reply_err(r, "peekf <hex> [n] | pokef <hex> <float> | holdf <slot> <hex> <float>");
  }
}

void CmdQuit(int argc, const char** argv, bridge_reply* r, void* ctx) {
  (void)argc;
  (void)argv;
  (void)ctx;
  HWND hwnd = g_window ? g_window : GameWindow();
  if (!hwnd) {
    bridge_reply_err(r, "no game window yet");
    return;
  }
  // The same path as clicking the window's close button: the SDK shuts the runtime down itself.
  PostMessageW(hwnd, WM_CLOSE, 0, 0);
  bridge_reply_line(r, "close requested");
}

}  // namespace

std::unique_ptr<rex::system::IInputSystem> DkCreateInputSystem(bool tool_mode) {
  auto input = rex::input::CreateDefaultInputSystem(tool_mode);
  if (input && !tool_mode && Enabled()) {
    input->AddDriver(std::make_unique<BridgePadDriver>());
  }
  return input;
}

void DkBridgeLogging() {
  if (Enabled()) rex::AddSink(std::make_shared<BridgeLogSink>());
}

void DkBridgeStart(rex::Runtime* runtime) {
  if (!Enabled() || bridge_running()) return;
  g_runtime = runtime;
  bridge_set_api("d3d12 (ReXGlue xenos, Xbox 360 recompilation)");
  bridge_set_input(InputCommand);
  bridge_var_fn("switches", GetSwitches, nullptr, nullptr, "every DK_ switch this run started with");
  bridge_var_fn("pad", GetPad, nullptr, nullptr, "the bridge's virtual pad right now");
  bridge_cmd("quit", CmdQuit, nullptr, 0, "close the game the way its window's close button does");
  if (PokeOn()) {
    bridge_cmd("peekf", CmdMem, reinterpret_cast<void*>(intptr_t(0)), 0, "test: read floats at a guest address: peekf <hex> [n]");
    bridge_cmd("pokef", CmdMem, reinterpret_cast<void*>(intptr_t(1)), 0, "test: write a float at a guest address: pokef <hex> <float>");
    bridge_cmd("holdf", CmdMem, reinterpret_cast<void*>(intptr_t(2)), 0, "test: write a float there at every camera build: holdf <slot> <hex> <float>");
  }
  // 2026-11-06 (Tefa: "light is too bright"): the headset picture's brightness dial (SDK patch 13), turned live.
  using DialFn = float* (*)();
  HMODULE gpu = GetModuleHandleW(L"rexgpu-xenos.dll");
  DialFn dial = gpu ? reinterpret_cast<DialFn>(reinterpret_cast<void*>(GetProcAddress(gpu, "rex_xr_brightness_dial"))) : nullptr;
  if (float* d = dial ? dial() : nullptr) {
    bridge_var("xr.gamma", BRIDGE_F32, d, 1, "headset brightness dial: 1.0 = as the game draws it, 1.1-1.3 = deeper shadows");
  }
  dkgun::RegisterVars();     // 2026-11-29 (DRK-004): gun.one, dock.*
  dkpoint::RegisterVars();   // 2026-12-28 (DRK-076): dot.*, point.*
  dkreload::RegisterVars();  // 2026-11-30 (DRK-015): reload.*
  dkwheel::RegisterVars();   // 2026-12-01 (DRK-021): wheel.*
  dkheads::RegisterVars();   // 2026-12-02 (DRK-022): heads.*
  dktouch::RegisterVars();   // 2026-12-02 (idea 1): touch.*, the hands bump into the body and the gun
  dksnake::RegisterVars();   // 2026-11-29 (DRK-019): ctl.snake_level / ctl.snake_watch settable before the first ride
  dkpairhook::RegisterVars();   // 2026-12-26 (DRK-066): pair.*
  dkrest::RegisterVars();       // 2026-12-31 (DRK-099): rest.*
  dkcores::RegisterVars();      // 2027-01-02 (DRK-099, DRK-115 to DRK-118): cores.*
  dklayer::RegisterVars();      // 2026-12-28 (DRK-073): layer.*
  dkmono::RegisterVars();       // 2026-12-27 (DRK-073 stage 1): mono.*
  dkvoice::RegisterVars();      // 2027-01-01 (DRK-105): fx.voice_*, veil.*
  if (bridge_start(kHostName, kHostVersion)) {
    g_shot_thread = std::thread(ShotLoop);
  }
}

void DkBridgeStop() {
  g_stop.store(true);
  if (g_shot_thread.joinable()) g_shot_thread.join();
  bridge_stop();
}

// ---- the player's view angles (2026-11-28) -----------------------------------------------------------------------
// sub_82125EA8(r3, r4 = the player's client record, r5; f1) turns the sticks into the view angles. In the record
// (angles in TURNS, pitch up positive): +1032 / +1036 the pitch / yaw the view is drawn with, +1044 / +1048 the pitch /
// yaw it works on, +2108 +2112 / +2096 +2100 the pitch / yaw of the last two steps (it blends between them at its
// start and stores both at its end). The aim-assist (sub_82126568) writes +1048 and +1036 together the same way.
// This hook only watches and, for tests, overrides: aim.on=1 writes aim.yaw / aim.pitch into all of them after the
// game's own work, each step.
DECLARE_REX_FUNC(sub_82125EA8);

namespace {
// AIMING BY THE GUN (aim.gun = 1, DK_VR_AIM_GUN; 2026-11-28). Shots go where the GAME's view angles point. So after
// the game's own stick step the angles are set to where the right controller points in the world, and the difference
// to the body's own yaw is remembered: the next step's result minus that difference is the body again (the right
// stick still turns the body), the camera hook turns the drawn view back by it (the picture stays body + head), and
// the left stick is turned by it too (walking stays where the head looks). Pitch the same way; the drawn view is
// level anyway (ctl.flat_view).
int32_t g_aim_gun = [] { const char* e = std::getenv("DK_VR_AIM_GUN"); return e ? std::atoi(e) : 0; }();
float g_aim_trim_yaw = [] { const char* e = std::getenv("DK_VR_AIM_TRIM_YAW"); return e ? float(std::atof(e)) : 0.0f; }();
float g_aim_trim_pitch = [] { const char* e = std::getenv("DK_VR_AIM_TRIM_PITCH"); return e ? float(std::atof(e)) : 0.0f; }();
std::atomic<float> g_gun_dir[3];
std::atomic<int64_t> g_gun_ms{0};
float g_aim_off_yaw_shown = 0.0f, g_aim_off_pitch_shown = 0.0f, g_aim_body_yaw = 0.0f;
struct AimRec { uint32_t rec = 0; float off_yaw = 0.0f, off_pitch = 0.0f; };
// The stick step is called for many records in turn (first try, 2026-11-28: a table of 4 lost its entries, each loss
// folded the gun's offset into the body, and the view spun). The records are copies of one another handed on from
// step to step, so the offset last written is ONE value for all of them; the table only counts how many there are.
AimRec g_aim_last;
int32_t g_aim_inherit = 1;
int32_t g_aim_trace = 0, g_aim_who = 0;
uint32_t g_aim_only = 0;
uint32_t g_aim_tab[32];
uint32_t g_aim_distinct = 0;
AimRec* AimRecFor(uint32_t rec) {
  bool known = false;
  for (uint32_t i = 0; i < g_aim_distinct && i < 32u; ++i) known = known || g_aim_tab[i] == rec;
  if (!known && g_aim_distinct < 32u) g_aim_tab[g_aim_distinct++] = rec;
  return &g_aim_last;
}
float Wrap01(float t) { t -= std::floor(t); return t; }
float WrapHalf(float t) { t -= std::floor(t + 0.5f); return t; }   // into -0.5 .. 0.5
int32_t g_aim_on = 0;
float g_aim_yaw = 0.0f, g_aim_pitch = 0.0f, g_aim_seen_yaw = 0.0f, g_aim_seen_pitch = 0.0f;
uint32_t g_aim_rec = 0, g_aim_calls = 0, g_aim_recs = 0;
void AimVars() {
  static bool done = false;
  if (done) return;
  done = true;
  bridge_var("aim.gun", BRIDGE_I32, &g_aim_gun, 1, "1 = in a level shots go where the right-hand gun points (the game's view angles follow the controller)");
  bridge_var("aim.trim_yaw", BRIDGE_F32, &g_aim_trim_yaw, 1, "degrees added to the gun's direction, to the right");
  bridge_var("aim.trim_pitch", BRIDGE_F32, &g_aim_trim_pitch, 1, "degrees added to the gun's direction, upward");
  bridge_var("aim.right_sign", BRIDGE_F32, &g_aim_right_sign, 1, "+1 if a growing game yaw is a turn to the right, -1 if to the left");
  bridge_var("aim.off_yaw", BRIDGE_F32, &g_aim_off_yaw_shown, 0, "turns the game's yaw is held away from the body's for the gun");
  bridge_var("aim.off_pitch", BRIDGE_F32, &g_aim_off_pitch_shown, 0, "turns the game's pitch is held away from the body's for the gun");
  bridge_var("aim.who", BRIDGE_I32, &g_aim_who, 1, "test: this many [AIM] who lines (every stick step, with its caller and record)");
  bridge_var("aim.only", BRIDGE_U32, &g_aim_only, 1, "test: only this record is watched and written (0 = all)");
  bridge_var("aim.trace", BRIDGE_I32, &g_aim_trace, 1, "test: this many [AIM] lines go into the log (every 7th stick step)");
  bridge_var("aim.inherit", BRIDGE_I32, &g_aim_inherit, 1, "test: 1 = the step's result is taken to carry the offset written the step before");
  bridge_var("aim.distinct", BRIDGE_U32, &g_aim_distinct, 0, "how many different records the stick step has worked on (32 = or more)");
  bridge_var("aim.body_yaw", BRIDGE_F32, &g_aim_body_yaw, 0, "the body's own yaw, turns");
  bridge_var("aim.on", BRIDGE_I32, &g_aim_on, 1, "test: 1 = aim.yaw / aim.pitch are written into the player's view angles every step");
  bridge_var("aim.yaw", BRIDGE_F32, &g_aim_yaw, 1, "test: the yaw to write, in turns");
  bridge_var("aim.pitch", BRIDGE_F32, &g_aim_pitch, 1, "test: the pitch to write, in turns (up positive)");
  bridge_var("aim.seen_yaw", BRIDGE_F32, &g_aim_seen_yaw, 0, "the yaw the game's own stick step left (turns)");
  bridge_var("aim.seen_pitch", BRIDGE_F32, &g_aim_seen_pitch, 0, "the pitch the game's own stick step left (turns)");
  bridge_var("aim.rec", BRIDGE_U32, &g_aim_rec, 0, "the client record the stick step last worked on");
  bridge_var("aim.recs", BRIDGE_U32, &g_aim_recs, 0, "how often that record changed");
  bridge_var("aim.calls", BRIDGE_U32, &g_aim_calls, 0, "stick steps seen");
}
float LoadF(uint8_t* base, uint32_t a) { const uint32_t w = REX_LOAD_U32(a); float f; std::memcpy(&f, &w, 4); return f; }
void StoreF(uint8_t* base, uint32_t a, float f) { uint32_t w; std::memcpy(&w, &f, 4); REX_STORE_U32(a, w); }
}  // namespace

namespace {
// FOURTH DESIGN (2026-11-28 night). What the three tries taught: the step runs for every character; of the player's
// kind (record vtable 0x82061FE0) there are about five records at once; writing ALL of them turns the view; some of
// them carry what was written into the next step and some are made afresh from another. So:
//  - the BODY's yaw is kept here (g_body): it starts as what the game has, and from then on moves by exactly what
//    ONE record's step adds on top of what was written into it (the stick's turn, a scripted turn). That record is
//    found by a probe: body + 0.05 turns is written into all of them for a moment, and the first one whose next step
//    starts from that value is the one (aim.desig). It is looked for again when it has not been stepped for a second.
//  - while the gun aims (aim.gun, a fresh direction from the hand hook, in a level) every record of the player's
//    kind gets the gun's yaw and pitch after its step; when aiming stops each gets the body's yaw back once.
//  - the camera hook does not trust any of this: it turns the drawn view to the body's yaw whatever yaw the game
//    drew with (dkctl::BodyYawTurns), and the left stick is turned by gun minus body.
constexpr uint32_t kPlayerKind = 0x82061FE0u;
constexpr float kProbe = 0.05f;
struct AimSlot { uint32_t rec = 0; float written = 0.0f; bool has = false; int64_t ms = 0; };
AimSlot g_slots[16];
float g_hist[16] = {};       // the yaws written lately, newest at g_hist_at
uint32_t g_hist_at = 0;
int32_t g_aim_mode = [] { const char* e = std::getenv("DK_VR_AIM_MODE"); return e ? std::atoi(e) : 0; }();
float g_cam_off_shown = 0.0f;
float g_body = 0.0f;
bool g_have_body = false;
uint32_t g_desig = 0, g_desig_changes = 0;
int64_t g_desig_ms = 0;
std::atomic<float> g_body_pub{0.0f}, g_rel_pub{0.0f};
std::atomic<int64_t> g_active_ms{0};
float g_rel_shown = 0.0f, g_gun_yaw_shown = 0.0f, g_gun_pitch_shown = 0.0f;
AimSlot* SlotFor(uint32_t rec, int64_t now) {
  AimSlot* oldest = &g_slots[0];
  for (AimSlot& sl : g_slots) {
    if (sl.rec == rec) return &sl;
    if (sl.ms < oldest->ms) oldest = &sl;
  }
  *oldest = AimSlot{};
  oldest->rec = rec;
  oldest->ms = now;
  return oldest;
}
void AimVars2() {
  static bool done = false;
  if (done) return;
  done = true;
  bridge_var("aim.mode", BRIDGE_I32, &g_aim_mode, 1, "0 = only the step's output angles are replaced (fifth design); 1 = the fourth design (kept angles written, body kept by the mod)");
  bridge_var("aim.cam_off", BRIDGE_F32, &g_cam_off_shown, 0, "turns the drawn view was last turned back by (drawn yaw minus body)");
  bridge_var("aim.body", BRIDGE_F32, &g_body, 0, "the body's own yaw as kept by the mod, turns");
  bridge_var("aim.rel", BRIDGE_F32, &g_rel_shown, 0, "gun yaw minus body yaw, turns (to the right positive)");
  bridge_var("aim.gun_yaw", BRIDGE_F32, &g_gun_yaw_shown, 0, "the yaw written for the gun, turns");
  bridge_var("aim.gun_pitch", BRIDGE_F32, &g_gun_pitch_shown, 0, "the pitch written for the gun, turns");
  bridge_var("aim.desig", BRIDGE_U32, &g_desig, 0, "the record whose step carries what was written (0 = being looked for)");
  bridge_var("aim.desig_changes", BRIDGE_U32, &g_desig_changes, 0, "how often that record was found anew");
}
}  // namespace

REX_HOOK_RAW(sub_82125EA8) {
  const uint32_t rec = ctx.r4.u32, who = ctx.r3.u32, third = ctx.r5.u32;
  const float step_f1 = float(ctx.f1.f64);
  const float pre_yaw = rec ? LoadF(base, rec + 1048u) : 0.0f, pre_cur = rec ? LoadF(base, rec + 2100u) : 0.0f;
  __imp__sub_82125EA8(ctx, base);
  AimVars();
  AimVars2();
  ++g_aim_calls;
  if (rec == 0u) return;
  if (g_aim_who > 0) {
    --g_aim_who;
    REXGPU_INFO("[AIM] who r3={:08X} rec={:08X} r5={:08X} f1={:.4f} rec.vt={:08X} r3.vt={:08X} r3+420={:08X} yaw={:.4f} "
                "stick1020={:.4f} flags388={:08X} pre1048={:.5f} pre2100={:.5f}", who, rec, third, step_f1, REX_LOAD_U32(rec), who ? REX_LOAD_U32(who) : 0u,
                who ? REX_LOAD_U32(who + 420u) : 0u, LoadF(base, rec + 1048u), LoadF(base, rec + 1020u), REX_LOAD_U32(rec + 388u), pre_yaw, pre_cur);
  }
  if (REX_LOAD_U32(rec) != kPlayerKind) return;   // somebody else's record: never touched
  if (g_aim_only != 0u && rec != g_aim_only) return;
  g_aim_rec = rec;
  const float seen = LoadF(base, rec + 1048u);
  g_aim_seen_yaw = seen;
  g_aim_seen_pitch = LoadF(base, rec + 1044u);
  if (g_aim_on == 1) {   // the plain test override
    for (uint32_t off : {1036u, 1048u, 2096u, 2100u}) StoreF(base, rec + off, g_aim_yaw);
    for (uint32_t off : {1032u, 1044u, 2108u, 2112u}) StoreF(base, rec + off, g_aim_pitch);
    return;
  }
  const int64_t now = NowMs();
  if (g_aim_mode == 0) {
    // FIFTH DESIGN (2026-11-28, after port b041 was worn and spun): this step does not add the stick's turn at all
    // (after minus before was 0.0000 over 400 calls of a stick turn: the turn is already in +1048 when the step is
    // called), and the same record is stepped again and again from older states (the game re-plays its last inputs).
    // So nothing that the game carries on is written any more. Only the step's OUTPUT, the pitch / yaw the view is
    // made with (+1032 / +1036, which the step itself writes afresh at every call), is replaced by the gun's; the
    // body's yaw is simply what the step left in +1048. No bookkeeping, nothing to run away.
    const bool fresh0 = now - g_gun_ms.load(std::memory_order_relaxed) < 200;
    float rel = 0.0f;
    if (g_aim_gun == 1 && fresh0 && dkview::InLevelNow()) {
      const float fx = g_gun_dir[0].load(std::memory_order_relaxed), fy = g_gun_dir[1].load(std::memory_order_relaxed);
      float fz = g_gun_dir[2].load(std::memory_order_relaxed);
      fz = fz > 1.0f ? 1.0f : (fz < -1.0f ? -1.0f : fz);
      if (fx * fx + fy * fy > 0.01f) {
        const float yaw_t = Wrap01((270.0f + std::atan2(fx, fy) * 57.29578f + g_aim_trim_yaw * g_aim_right_sign) / 360.0f);
        float pitch_t = (std::asin(fz) * 57.29578f + g_aim_trim_pitch) / 360.0f;
        pitch_t = pitch_t > 0.2f ? 0.2f : (pitch_t < -0.24f ? -0.24f : pitch_t);
        StoreF(base, rec + 1036u, yaw_t);
        StoreF(base, rec + 1032u, pitch_t);
        rel = WrapHalf(yaw_t - seen);
        g_gun_yaw_shown = yaw_t;
        g_gun_pitch_shown = pitch_t;
        g_active_ms.store(now, std::memory_order_relaxed);
        g_aim_active_fwd.store(now, std::memory_order_relaxed);
      }
    }
    g_body = seen;
    g_body_pub.store(seen, std::memory_order_relaxed);
    g_rel_pub.store(rel, std::memory_order_relaxed);
    g_aim_off_yaw.store(rel, std::memory_order_relaxed);
    g_rel_shown = rel;
    return;
  }
  AimSlot* sl = SlotFor(rec, now);
  sl->ms = now;
  if (g_desig != 0u && now - g_desig_ms > 1000) g_desig = 0u;   // gone (a new level): look again

  // 1. the body's yaw
  if (!g_have_body) { g_body = seen; g_have_body = true; }
  if (rec == g_desig) {
    g_desig_ms = now;
    if (!sl->has) {
      g_body = seen;
    } else {
      // What its step started from is NOT always what was written into IT last: the game copies the angles in from
      // another of the records, which may still hold an earlier value (measured: after the gun's yaw jumped by 0.083
      // the record came back twice with the old value, and the body was moved by -0.083 each time). So the step's
      // own addition is taken against the NEAREST of the values written lately.
      float best = WrapHalf(seen - sl->written);
      for (float h : g_hist) {
        const float d = WrapHalf(seen - h);
        if (std::fabs(d) < std::fabs(best)) best = d;
      }
      g_body = Wrap01(g_body + best);
    }
  } else if (g_desig == 0u) {
    if (!sl->has) {
      g_body = seen;   // nothing of ours in it: the game's own yaw is the body
    } else if (std::fabs(WrapHalf(seen - sl->written)) < 0.004f && std::fabs(WrapHalf(sl->written - g_body)) > 0.03f) {
      g_desig = rec;   // its step started from what was written, and that was not the body's yaw: this one carries
      g_desig_ms = now;
      ++g_desig_changes;
      g_body = Wrap01(g_body + WrapHalf(seen - sl->written));
      REXGPU_INFO("[AIM] the record that carries what is written: {:08X} (called by {:08X}, its vtable {:08X})", rec, who,
                  who ? REX_LOAD_U32(who) : 0u);
    }
  }

  // 2. what to write
  const bool fresh = now - g_gun_ms.load(std::memory_order_relaxed) < 200;
  bool active = false;
  float yaw_t = g_body, pitch_t = 0.0f;
  if (g_aim_gun == 1 && fresh && dkview::InLevelNow()) {
    const float fx = g_gun_dir[0].load(std::memory_order_relaxed), fy = g_gun_dir[1].load(std::memory_order_relaxed);
    float fz = g_gun_dir[2].load(std::memory_order_relaxed);
    fz = fz > 1.0f ? 1.0f : (fz < -1.0f ? -1.0f : fz);
    if (fx * fx + fy * fy > 0.01f) {
      active = true;
      yaw_t = Wrap01((270.0f + std::atan2(fx, fy) * 57.29578f + g_aim_trim_yaw * g_aim_right_sign) / 360.0f);
      pitch_t = (std::asin(fz) * 57.29578f + g_aim_trim_pitch) / 360.0f;
      pitch_t = pitch_t > 0.2f ? 0.2f : (pitch_t < -0.24f ? -0.24f : pitch_t);   // the game's own limits
    }
  }
  if (active) {
    const float yaw = g_desig != 0u ? yaw_t : Wrap01(g_body + kProbe);   // the probe until the carrying record is known
    for (uint32_t off : {1036u, 1048u, 2096u, 2100u}) StoreF(base, rec + off, yaw);
    for (uint32_t off : {1032u, 1044u, 2108u, 2112u}) StoreF(base, rec + off, pitch_t);
    sl->written = yaw;
    sl->has = true;
    if (std::fabs(WrapHalf(yaw - g_hist[g_hist_at & 15u])) > 0.00001f) g_hist[++g_hist_at & 15u] = yaw;
    g_active_ms.store(now, std::memory_order_relaxed);
    g_aim_active_fwd.store(now, std::memory_order_relaxed);
    g_aim_off_yaw.store(WrapHalf(yaw - g_body), std::memory_order_relaxed);
    g_rel_pub.store(WrapHalf(yaw - g_body), std::memory_order_relaxed);
    g_rel_shown = WrapHalf(yaw - g_body);
    g_gun_yaw_shown = yaw;
    g_gun_pitch_shown = pitch_t;
  } else if (sl->has) {
    // aiming stopped: this record gets the body's yaw back, once
    for (uint32_t off : {1036u, 1048u, 2096u, 2100u}) StoreF(base, rec + off, g_body);
    for (uint32_t off : {1032u, 1044u, 2108u, 2112u}) StoreF(base, rec + off, 0.0f);
    sl->has = false;
    g_rel_pub.store(0.0f, std::memory_order_relaxed);
    g_aim_off_yaw.store(0.0f, std::memory_order_relaxed);
    g_rel_shown = 0.0f;
    g_active_ms.store(now, std::memory_order_relaxed);   // the view is held on the body until the copies have followed
  }
  g_body_pub.store(g_body, std::memory_order_relaxed);
  if (g_aim_gun == 1 && g_aim_trace > 0 && (g_aim_calls % 5u) == 0u) {
    --g_aim_trace;
    REXGPU_INFO("[AIM] rec={:08X} seen={:.4f} body={:.4f} gun=({:.4f} {:.4f}) active={} desig={:08X} wrote={:.4f}", rec, seen,
                g_body, yaw_t, pitch_t, active ? 1 : 0, g_desig, sl->has ? sl->written : -1.0f);
  }
}

namespace dkctl {

void NoteGunDir(const float fwd[3]) {
  for (int i = 0; i < 3; ++i) g_gun_dir[i].store(fwd[i], std::memory_order_relaxed);
  g_gun_ms.store(NowMs(), std::memory_order_relaxed);
}

float AimYawOffsetTurns() { return g_rel_pub.load(std::memory_order_relaxed); }

bool AimActiveNow() { return NowMs() - g_active_ms.load(std::memory_order_relaxed) < 300; }
float BodyYawTurns() { return g_body_pub.load(std::memory_order_relaxed); }
void NoteCamOff(float turns) { g_cam_off_shown = turns; }

void NoteGamePitch(float degrees) {
  g_game_pitch_deg.store(degrees, std::memory_order_relaxed);
  g_game_pitch_ms.store(NowMs(), std::memory_order_relaxed);
}

bool LevelViewNow() { return g_no_pitch == 1 && g_flat_view == 1 && dkview::InLevelNow(); }

void GuestTick(unsigned char* base) {
  if (!PokeOn()) return;
  g_guest.store(base);
  for (Hold& h : g_holds) {
    const uint32_t a = h.addr.load();
    if (a != 0u) GuestSetF(base, a, h.value.load());
  }
}

}  // namespace dkctl
