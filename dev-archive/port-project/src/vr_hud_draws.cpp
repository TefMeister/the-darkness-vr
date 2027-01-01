// vr_hud_draws.cpp -- the game's half of SDK patch 18: every draw asks dk_draw_ndc whether to move or size it on the
// screen (2026-11-30, DRK-020; Tefa: "get hud to center and then not follow head without any lag ...").
//
// Why here: the HUD and the captions never reach the vertex constants as a flat projection (note 2026-11-30c); the
// GUI builds its rectangles in pixels. Whatever made a draw's positions, the SDK maps them to the screen with one NDC
// scale and offset per draw, so that is where a HUD draw can be shrunk into a panel and shifted.
//
// This first version only finds the HUD's draws (no change unless a test is set), on the GPU thread:
//   hudd.probe = 1    count the distinct shader pairs (vertex, pixel ucode hashes) drawn in a level, with the
//                     guest's PA_CL_VTE_CNTL, RB_DEPTHCONTROL and RB_COLOR_INFO; hudd.dump logs them [HUDDRAW].
//   2026-11-30 later: the 2D layer (captions, HUD) is drawn LAST in a frame, so each swap (dk_sbs_swap_eye, on the
//   same GPU thread) closes a frame: the last kTail draws' kinds are counted per row (hudd.dump: "tail").
//   hudd.test  = 4    halve the rows listed in hudd.set ("12,40,41").
//   hudd.test  = 1    halve the draws of table row hudd.row about the middle; 2 = every row from hudd.row on whose
//                     depth test is off; 3 = the rows from hudd.row up to (not with) hudd.row_end; 0 = off.
// [compile-verified]
//
// THE PANEL (2026-11-30 late, after the fifth run): the 2D layer was found [verified-live 2026-11-30, simulator]: the
// kinds drawn after the frame's last post-processing draw (vs 4FA94866.. ps C57519CE.., the last draw of every frame
// without a HUD); halving them (rows 120-122 then) drew the caption at half size toward the middle, the world
// untouched. So every draw after that one, up to the swap (not the SDK's own screen-space copies), is the HUD.
// Each HUD draw is shrunk to a centred panel (hud.w, half-width as a tangent, 16:9) and moved by the angle between
// the panel's heading in the room (vr_hud_anchor.cpp: put up / down, easing after the head all the time since 2026-12-01; the old hop by hud.hop > 0) and
// the head sample of the pair this frame was drawn with (vr_xr_head.cpp's pair slot, through the swap's slot in
// vr_viewport_probe.cpp): the same sample the headset shows the frame with, so the panel holds still in the room.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdint>
#include <cstdlib>
#include <mutex>

#include <chrono>
#include <cmath>

#include "vr_hud_anchor.h"
#include "vr_layer.h"
#include "vr_wide_view.h"

namespace dkvp { bool PairOfSwap(uint64_t swap_index, uint32_t* pair); }   // vr_viewport_probe.cpp

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr int kRows = 2048;   // 2026-11-30: 160 filled up before the HUD showed (note 2026-11-30c)
constexpr float kTestScale = 0.5f;
constexpr uint32_t kDepthTestOn = 0x2u;   // RB_DEPTHCONTROL bit 1: z_enable

struct Row {
  uint64_t vs, ps;
  uint32_t vte, depth, color;
  uint64_t count;
  uint32_t first_frame_seen;
  uint64_t tail;          // frames in which this kind was among the last kTail draws
  uint64_t last;          // frames in which it was THE last draw
};
constexpr int kTail = 16;
constexpr uint32_t kScreenSpaceVte = 0x300u;   // the SDK's own copies and clears end every frame: not counted in the tail
int g_ring[kTail] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
int g_ring_n = 0;
uint64_t g_frames = 0;
char g_set[256] = "";

int32_t g_probe = 0, g_test = 0, g_row = -1, g_row_end = -1;
// ---- the panel's settings ----
constexpr uint64_t kPostVs = 0x4FA9486610B42A92ull, kPostPs = 0xC57519CE18756580ull;   // the frame's last post draw
constexpr float kDegToRad = 0.01745329252f, kRadToDeg = 57.2957795f;
constexpr float kHudAspect = 16.0f / 9.0f;
constexpr float kMaxPitchOffDeg = 75.0f;   // looking further up or down than this from the panel: it stays this far off screen
constexpr int kPairRing = 64;
int32_t g_panel = [] { const char* e = std::getenv("DK_VR_HUD_PANEL"); return e ? std::atoi(e) : 1; }();
float g_half_w = 0.55f;            // hud.w: the panel's half-width as a tangent (0.55 = about 29 degrees each way)
float g_pitch_deg = 0.0f;          // hud.pitch: where the panel sits up / down (0 = eye level, - = below)
dkhud::AnchorSettings g_aset;      // hud.hop, hud.tau
dkhud::Anchor g_anchor;
struct PairHud { uint32_t pair; float head_yaw, head_pitch, panel_yaw; };
PairHud g_ring_hud[kPairRing] = {};
PairHud g_latest{0xFFFFFFFFu, 0, 0, 0};
int64_t g_last_step_us = 0;
constexpr int kHopLogMax = 200;
int g_hop_log = 0;
uint64_t g_swaps = 0;              // swaps passed on the GPU thread = the index of the coming swap
bool g_after_post = false;         // this frame's last post draw has been met: what follows is the HUD
uint32_t g_hud_draws = 0, g_hud_by_slot = 0, g_hud_by_latest = 0;
float g_shown_off_yaw = 0.0f;

uint32_t g_rows_n = 0, g_tested = 0;
std::mutex g_mu;
Row g_rows[kRows];

int FindOrAdd(uint64_t vs, uint64_t ps, uint32_t vte, uint32_t depth, uint32_t color) {   // with g_mu held
  for (uint32_t i = 0; i < g_rows_n; ++i) {
    const Row& r = g_rows[i];
    if (r.vs == vs && r.ps == ps && r.vte == vte && r.depth == depth && r.color == color) return static_cast<int>(i);
  }
  if (g_rows_n >= static_cast<uint32_t>(kRows)) return -1;
  g_rows[g_rows_n] = Row{vs, ps, vte, depth, color, 0, 0, 0, 0};
  return static_cast<int>(g_rows_n++);
}

void Dump(int, const char**, bridge_reply*, void*) {
  std::lock_guard<std::mutex> lock(g_mu);
  REXGPU_INFO("[HUDDRAW] {} distinct draw kinds in levels (vertex / pixel shader, VTE_CNTL, DEPTHCONTROL, COLOR_INFO)",
              g_rows_n);
  for (uint32_t i = 0; i < g_rows_n; ++i) {
    const Row& r = g_rows[i];
    REXGPU_INFO("[HUDDRAW] row {}: vs {:016X} ps {:016X} vte {:08X} depth {:08X} ({}) color {:08X} x{} tail {} last {} of {} frames",
                i, r.vs, r.ps, r.vte, r.depth, (r.depth & kDepthTestOn) ? "z test" : "no z test", r.color, r.count, r.tail,
                r.last, g_frames);
  }
}

bool InSet(int row) {   // hudd.set: "12,40,41"
  const char* p = g_set;
  while (*p) {
    char* e = nullptr;
    const long v = std::strtol(p, &e, 10);
    if (e == p) { ++p; continue; }
    if (v == row) return true;
    p = e;
  }
  return false;
}

int64_t NowUs() {
  return std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

}  // namespace

namespace dkhudd {
// The game thread, once per new head pair (vr_xr_head.cpp): fx fy fz = where the head looks (OpenXR: +x right, +y up,
// -z forward).
void NotePairHead(uint32_t pair, float fx, float fy, float fz) {
  const float flat = std::sqrt(fx * fx + fz * fz);
  const float pitch = std::atan2(fy, flat) * kRadToDeg;
  std::lock_guard<std::mutex> lock(g_mu);
  const float yaw = flat > 0.15f ? std::atan2(fx, -fz) * kRadToDeg : g_latest.head_yaw;   // looking straight down: keep the turn
  const int64_t now = NowUs();
  if (!dkview::InLevelNow()) g_anchor.Reset();   // a level (re)starts with the panel straight ahead
  const float dt = g_last_step_us != 0 ? static_cast<float>(now - g_last_step_us) * 1e-6f : 0.0f;
  g_last_step_us = now;
  const bool was = g_anchor.hopping();
  const float panel = g_anchor.Step(yaw, dt, g_aset);
  if (g_anchor.hopping() != was && g_hop_log < kHopLogMax) {
    ++g_hop_log;
    REXGPU_INFO("[HUD] the panel {} (head {:.1f}, panel {:.1f} degrees)", was ? "locked" : "hops", yaw, panel);
  }
  g_latest = PairHud{pair, yaw, pitch, panel};
  g_ring_hud[pair % kPairRing] = g_latest;
}
// The swap closes a frame (vr_viewport_probe.cpp's dk_sbs_swap_eye, the same GPU thread as the draws).
void OnSwap() {
  std::lock_guard<std::mutex> lock(g_mu);
  ++g_swaps;
  g_after_post = false;
  if (g_probe != 1) return;
  if (g_ring_n == 0) return;
  ++g_frames;
  bool seen[kRows] = {};
  const int n = g_ring_n < kTail ? g_ring_n : kTail;
  for (int k = 0; k < n; ++k) {
    const int r = g_ring[(g_ring_n - 1 - k) % kTail];
    if (r < 0 || seen[r]) continue;
    seen[r] = true;
    ++g_rows[r].tail;
    if (k == 0) ++g_rows[r].last;
  }
  g_ring_n = 0;
}

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("hudd.probe", BRIDGE_I32, &g_probe, 1, "1 = count the distinct draw kinds in a level (hudd.dump logs them)");
  bridge_var("hudd.test", BRIDGE_I32, &g_test, 1, "test: 1 = halve the draws of row hudd.row; 2 = every row from hudd.row on without a z test; 0 = off");
  bridge_var("hudd.row", BRIDGE_I32, &g_row, 1, "test: the table row (from hudd.dump)");
  bridge_var("hudd.row_end", BRIDGE_I32, &g_row_end, 1, "test 3: the rows hudd.row .. hudd.row_end - 1 are halved");
  bridge_var("hudd.rows", BRIDGE_U32, &g_rows_n, 0, "distinct draw kinds met in levels");
  bridge_var_str("hudd.set", g_set, sizeof(g_set), 1, "test 4: the rows to halve, comma separated");
  bridge_var("hudd.tested", BRIDGE_U32, &g_tested, 0, "draws the test halved");
  bridge_var("hud.on", BRIDGE_I32, &g_panel, 1, "1 = the HUD is a centred panel held in the room (DK_VR_HUD_PANEL)");
  bridge_var("hud.w", BRIDGE_F32, &g_half_w, 1, "the panel's half-width as a tangent (0.55 = about 29 degrees each way)");
  bridge_var("hud.pitch", BRIDGE_F32, &g_pitch_deg, 1, "where the panel sits up / down, degrees (0 = eye level, - = below)");
  bridge_var("hud.hop", BRIDGE_F32, &g_aset.hop_deg, 1, "0 = the panel eases after the head all the time (default); above 0: degrees off before it hops");
  bridge_var("hud.tau", BRIDGE_F32, &g_aset.tau_s, 1, "the easing's time constant, seconds (about 4x this to settle)");
  bridge_var("hud.draws", BRIDGE_U32, &g_hud_draws, 0, "HUD draws moved into the panel");
  bridge_var("hud.by_slot", BRIDGE_U32, &g_hud_by_slot, 0, "... with the head of the swap's own pair");
  bridge_var("hud.by_latest", BRIDGE_U32, &g_hud_by_latest, 0, "... with the newest pair (the swap's slot not written yet)");
  bridge_var("hud.off_yaw", BRIDGE_F32, &g_shown_off_yaw, 0, "the panel's heading minus the head's, degrees, at the last HUD draw");
  bridge_cmd("hudd.dump", Dump, nullptr, 0, "log every distinct draw kind met in levels ([HUDDRAW] lines)");
}
}  // namespace dkhudd

// SDK patch 18 asks this for every draw, on the GPU thread, before the draw's system constants are written.
extern "C" __declspec(dllexport) int dk_draw_ndc(uint64_t vs, uint64_t ps, uint32_t vte, uint32_t depth, uint32_t color,
                                                float* ndc_scale, float* ndc_offset) {
  dkhudd::RegisterVars();
  // SDK patch 27 (DRK-103): a draw of the scene, up to and with the frame's last post draw, may be shaded more
  // coarsely toward the picture's edge; the HUD after it, menus and films never. g_after_post is only written on
  // this thread.
  int moved = dklayer::Foveate() && !g_after_post && dkview::InLevelNow() ? dklayer::kSceneDraw : 0;
  const bool is_post = vs == kPostVs && ps == kPostPs;
  if (g_panel == 1 && !is_post && vte != kScreenSpaceVte && dkview::InLevelNow()) {
    PairHud h{};
    bool hud = false;
    {
      std::lock_guard<std::mutex> lock(g_mu);
      hud = g_after_post;
      if (hud) {
        uint32_t pair = 0;
        if (dkvp::PairOfSwap(g_swaps, &pair) && g_ring_hud[pair % kPairRing].pair == pair) {
          h = g_ring_hud[pair % kPairRing];
          ++g_hud_by_slot;
        } else {
          h = g_latest;
          ++g_hud_by_latest;
        }
      }
    }
    float tx = 0.0f, ty = 0.0f;
    if (hud && h.pair != 0xFFFFFFFFu && dkview::Tangents(&tx, &ty) && g_half_w > 0.0f) {
      const float dyaw = dkhud::WrapDeg(h.panel_yaw - h.head_yaw);
      float dpitch = g_pitch_deg - h.head_pitch;
      if (dpitch > kMaxPitchOffDeg) dpitch = kMaxPitchOffDeg;
      if (dpitch < -kMaxPitchOffDeg) dpitch = -kMaxPitchOffDeg;
      const float s[2] = {g_half_w / tx, g_half_w / kHudAspect / ty};
      const float o[2] = {std::tan(dyaw * kDegToRad) / tx, std::tan(dpitch * kDegToRad) / ty};
      for (int i = 0; i < 2; ++i) {
        ndc_scale[i] *= s[i];
        ndc_offset[i] = ndc_offset[i] * s[i] + o[i];
      }
      ++g_hud_draws;
      g_shown_off_yaw = dyaw;
      moved |= 1;
    }
  }
  if (is_post) {   // after the panel's check, so the post draw itself is never taken for the HUD
    std::lock_guard<std::mutex> lock(g_mu);
    g_after_post = true;
  }
  if ((g_probe != 1 && g_test == 0) || !dkview::InLevelNow()) return moved;
  int row = -1;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    row = FindOrAdd(vs, ps, vte, depth, color);
    if (row >= 0 && g_probe == 1) {
      ++g_rows[row].count;
      if (vte != kScreenSpaceVte) {
        g_ring[g_ring_n % kTail] = row;
        ++g_ring_n;
      }
    }
  }
  const bool test = row >= 0 && ((g_test == 1 && row == g_row) ||
                                 (g_test == 2 && g_row >= 0 && row >= g_row && (depth & kDepthTestOn) == 0u) ||
                                 (g_test == 3 && row >= g_row && row < g_row_end) || (g_test == 4 && InSet(row)));
  if (!test) return moved;
  for (int i = 0; i < 2; ++i) {
    ndc_scale[i] *= kTestScale;
    ndc_offset[i] *= kTestScale;
  }
  ++g_tested;
  return moved | 1;
}
