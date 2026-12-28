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
// THE SLIDE (2026-12-28, b124; the reader's timings-game-half reading): the game's own fire animation moves it on every shot,
// so an ordinary shot is left to the game (until b123 the port added a stroke of its own: two humps on the 1911 and the
// .50). While a frame is HELD the slide is put on that frame of the gun's own curve (dkgt::FireBack).
// THE FLASH: drawn by sub_821D4E18 at the "now" handed in through r9 (a double on the caller's stack). The bright burst and its
// smoke run on the effect's own start (dkflash::Start), which the fire animation sets; the shot's time at record+24 is another
// clock, about a frame later (until b127 the hold used that one, and the burst was already over at its age 0). While a frame is
// held the hook lends "the start + the frame's age" for that one call: nothing else reads it, and it is put back.
// The three do not start together [verified-live 2026-12-28, pretend headset, dk_slide_trace.py, six guns]: against the
// frame the port hears the shot on, the game's slide is 1 to 4 frames ahead (each gun's curve carries its own, vr_gun_table)
// and the flash 2 to 4 behind (kick.flash_lead, read off every ordinary shot in this hook). A held frame shows them as that
// frame of play does.
// PLAY SLOW slows the WHOLE GAME, as in Village, by the game's one time scale (server world+424, which the game itself sets
// to 0.75 on some kills): set the way sub_821A0468 sets it, from the player's own tick. Real time stays for the head, the
// hands and the headset. This clock runs in game time (GameNowS), so kick, slide, flash and smoke stay together.
// It goes back to 1 when the shot is over, FIRE is let go, the app goes, or the hands stop being placed (kStale).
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

#include "vr_gun_table.h"
#include "vr_muzzle_flash.h"
#include "vr_one_gun.h"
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
int32_t g_flash_on = 1;              // kick.flash
int32_t g_time_on = 1;               // kick.time
constexpr float kLeadMost = 8.0f;    // frames: an age further from ours than this is another shot's
constexpr float kLeadShare = 0.25f;  // a new shot's say in the average
constexpr float kScaleMin = 0.05f;   // the app's slowest; the game must never get 0
constexpr double kStale = 1.0;       // seconds without a hand sample: the time scale is not ours to hold any more
// the game's time scale [inferred-static 2026-12-28, the reader; sub_821A0468 is the pattern]
constexpr uint32_t kCharWorld = 636u, kWorldTick = 408u, kWorldScale = 424u;
constexpr uint32_t kVtConfig = 504u, kVtApplyScale = 144u;   // bytes into the server world's table: its settings / take them over
constexpr uint32_t kTimescaleName = 0x82064908u;             // "TIMESCALE"
constexpr uint32_t kRecFlashAt = 24u;                        // a held item's record: the game second its last shot left at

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

int g_table_gun = -1;                // the drawn gun's row in vr_gun_table.cpp
std::atomic<float> g_scale{1.0f};    // the game's time scale as last read
float g_scale_shown = 1.0f, g_scale_ours = 1.0f, g_slow_want = 1.0f;
uint32_t g_scale_world = 0, g_scale_sets = 0, g_tick = 0, g_flash_held = 0;
double g_sample_at = 0.0;
bool g_age_due = false;              // a shot was heard, the flash's age of it not read yet
float g_flash_lead = -1.2f;          // frames, from ours; worked out 2026-12-28, then kept by every shot
float g_flash_gap = 0.0f;            // the burst's start against the shot's own time, frames

int32_t g_state = 0, g_in_shot = 0;
float g_frame = 0.0f, g_frames = 0.0f, g_back = 0.0f, g_up = 0.0f, g_pitch = 0.0f, g_slide = 0.0f, g_game_slide = 0.0f, g_game_slide_max = 0.0f;
float g_undo_deg = 0.0f, g_undo_cm = 0.0f, g_units_per_cm = 0.3937f;
uint32_t g_shots = 0, g_reads = 0, g_bad = 0, g_laid_n = 0, g_undone = 0;
char g_text[160] = "no kick.json: the built-in kick";
std::atomic<int> g_log{0};

double NowS() {
  return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// the game's own time, g_mu held: real seconds times its time scale
double GameNowS() {
  static double real = NowS(), t = real;
  const double now = NowS();
  t += (now - real) * static_cast<double>(g_scale.load());
  real = now;
  return t;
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
// a frame stands still (or crawls while the game does not): the game's own part of the shot has to be put on it
bool FrameIsOurs() { return Kicks() && (g_now.state == dkkick::kHeld || (g_now.state == dkkick::kSlow && g_time_on != 1)); }

}  // namespace

DECLARE_REX_FUNC(sub_8275D4F8);

namespace dkkick {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_KICK")) g_on = std::atoi(e);
  bridge_var("kick.on", BRIDGE_I32, &g_on, 1, "1 = the gun kicks back in the hand on a shot (kick.json, the Timings tab); 0 = it stands still");
  bridge_var("kick.slide", BRIDGE_I32, &g_slide_on, 1, "1 = the slide stands on the held frame of the gun's own fire animation");
  bridge_var("kick.flash", BRIDGE_I32, &g_flash_on, 1, "1 = the muzzle flash stands on the held frame too");
  bridge_var("kick.time", BRIDGE_I32, &g_time_on, 1, "1 = PLAY SLOW slows the whole game; 0 = only the kick and the slide");
  bridge_var("kick.flash_lead", BRIDGE_F32, &g_flash_lead, 0, "how many frames the flash is ahead of the kick's frame, averaged over the last shots (under 0 = behind)");
  bridge_var("kick.flash_gap", BRIDGE_F32, &g_flash_gap, 0, "how many frames after the shot's own time the flash began, at the last shot (under 0 = before it)");
  bridge_var("kick.scale", BRIDGE_F32, &g_scale_shown, 0, "the game's own time scale now (1 = as in play; the game sets 0.75 itself on some kills)");
  bridge_var("kick.scale_sets", BRIDGE_U32, &g_scale_sets, 0, "times the port set it");
  bridge_var("kick.tick", BRIDGE_U32, &g_tick, 0, "the game world's tick count (30 a second at scale 1)");
  bridge_var("kick.flash_held", BRIDGE_U32, &g_flash_held, 0, "times the flash was drawn on the held frame");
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
  s.whole = g_time_on == 1;
  g_clock.Say(s, GameNowS());
  g_slow_want = slow > 0.0f && slow < 100.0f ? std::max(kScaleMin, slow * 0.01f) : 1.0f;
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
  g_clock.Shot(GameNowS(), g_gun);
  g_age_due = true;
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
  g_sample_at = NowS();
  g_now = g_clock.Step(GameNowS(), gun, KeysFor(g_guns, gun), dkgt::FireFrames(g_table_gun));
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

float SlideBack(int gun, float game_back) {
  std::lock_guard<std::mutex> lock(g_mu);
  g_table_gun = gun;
  g_game_slide = game_back;
  g_game_slide_max = std::max(g_game_slide_max, game_back);
  g_slide = 0.0f;
  if (g_slide_on != 1 || !Kicks() || dkgt::FireFrames(gun) <= 0.0f) return 0.0f;
  const float want = g_slide = dkgt::FireBack(gun, g_now.frame);
  if (FrameIsOurs()) return want - game_back;
  return dkgt::FireIsOurs(gun) ? std::max(0.0f, want - std::max(0.0f, game_back)) : 0.0f;
}

// g_mu held. The flash's age of the last shot, in frames, read at the first draw that has it.
static void NoteAge(float age) {
  const Now is = g_clock.Step(GameNowS(), g_gun, KeysFor(g_guns, g_gun), dkgt::FireFrames(g_table_gun));
  if (!is.in_shot || is.state != kIdle || is.frame > kLeadMost) { g_age_due = false; return; }   // no draw had it in time
  const float lead = age - is.frame;
  if (!(age >= 0.0f) || lead < -kLeadMost || lead > kLeadMost) return;                           // still the shot before this one
  g_age_due = false;
  g_flash_lead += (lead - g_flash_lead) * kLeadShare;
}

void GameTick(PPCContext& ctx, uint8_t* base, uint32_t character) {
  RegisterVars();
  const uint32_t world = character != 0u ? REX_LOAD_U32(character + kCharWorld) : 0u;
  const uint32_t table = world != 0u ? REX_LOAD_U32(world) : 0u;
  if (table == 0u) return;
  float now;
  const uint32_t bits = REX_LOAD_U32(world + kWorldScale);
  std::memcpy(&now, &bits, sizeof(now));
  if (now > 0.0f && now <= 10.0f) g_scale.store(now);
  g_tick = REX_LOAD_U32(world + kWorldTick);
  float want;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    g_scale_shown = now;
    if (world != g_scale_world) {             // another level: it starts at its own scale
      g_scale_world = world;
      g_scale_ours = 1.0f;
    }
    const bool slow = g_time_on == 1 && g_on == 1 && g_now.state == kSlow && NowS() - g_sample_at < kStale;
    want = slow ? g_slow_want : 1.0f;
    if (want == g_scale_ours) return;         // the game's own 0.75 is left alone while ours is 1
    g_scale_ours = want;
    ++g_scale_sets;
    char what[120];
    std::snprintf(what, sizeof(what), "PLAY SLOW: the game's time set to %.2f (it was %.2f)", want, now);
    Say(what);
  }
  const uint64_t r3 = ctx.r3.u64, r4 = ctx.r4.u64, r6 = ctx.r6.u64, lr = ctx.lr;
  const double f1 = ctx.f1.f64;
  ctx.r3.u64 = world;
  ctx.ctr.u64 = REX_LOAD_U32(table + kVtConfig);
  REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
  if (ctx.r3.u32 != 0u) {
    ctx.r4.u64 = kTimescaleName;
    ctx.r6.u64 = 6u;
    ctx.f1.f64 = static_cast<double>(want);
    sub_8275D4F8(ctx, base);
    ctx.r3.u64 = world;
    ctx.ctr.u64 = REX_LOAD_U32(table + kVtApplyScale);
    REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
  }
  ctx.r3.u64 = r3;
  ctx.r4.u64 = r4;
  ctx.r6.u64 = r6;
  ctx.f1.f64 = f1;
  ctx.lr = lr;
}

void AimLine(float muzzle[3], float barrel[3]) {
  std::lock_guard<std::mutex> lock(g_mu);
  if (!g_laid) return;
  UndoPoint(g_aimed, g_kicked, muzzle);
  UndoDir(g_aimed, g_kicked, barrel);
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

// The flash of a held item (r3 = its record, r9 = the address of the game second it is drawn at).
DECLARE_REX_FUNC(sub_821D4E18);

REX_HOOK_RAW(sub_821D4E18) {
  const uint32_t record = ctx.r3.u32, at = ctx.r9.u32;
  bool held = false, due = false;
  if (record != 0u && dkgun::IsPlayersRecord(base, record)) dkflash::NoteRecord(base, record);
  if (record != 0u && at != 0u) {
    std::lock_guard<std::mutex> lock(g_mu);
    held = g_flash_on == 1 && FrameIsOurs();
    due = g_age_due;
  }
  if ((!held && !due) || !dkgun::IsRightRecord(base, record)) {
    __imp__sub_821D4E18(ctx, base);
    return;
  }
  const uint64_t now_bits = REX_LOAD_U64(at), shot_bits = REX_LOAD_U64(record + kRecFlashAt);
  double now, shot;
  std::memcpy(&now, &now_bits, sizeof(now));
  std::memcpy(&shot, &shot_bits, sizeof(shot));
  double began = 0.0;
  const bool burst = dkflash::Start(base, record, &began);
  if (burst && due) g_flash_gap = static_cast<float>((began - shot) * dkkick::kFps);
  if (burst) shot = began;      // else a gun without a flash: its shot's own time
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (due && g_age_due) dkkick::NoteAge(static_cast<float>((now - shot) * dkkick::kFps));
    held = held && FrameIsOurs();
    // the flash's own first frame is its frame 0 here: on the assault rifle it is over before the port hears the shot, and a
    // frame that shows what play shows would never show it
    shot += static_cast<double>(std::max(0.0f, burst ? g_now.frame : g_now.frame + g_flash_lead) / dkkick::kFps);
  }
  if (held) {
    uint64_t bits;
    std::memcpy(&bits, &shot, sizeof(bits));
    REX_STORE_U64(at, bits);
    ++g_flash_held;
  }
  __imp__sub_821D4E18(ctx, base);
  if (held) REX_STORE_U64(at, now_bits);
}
