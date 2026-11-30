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
//   hudd.test  = 1    halve the draws of table row hudd.row about the middle; 2 = every row from hudd.row on whose
//                     depth test is off; 3 = the rows from hudd.row up to (not with) hudd.row_end; 0 = off.
// [compile-verified]

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdint>
#include <mutex>

#include "vr_wide_view.h"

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
};

int32_t g_probe = 0, g_test = 0, g_row = -1, g_row_end = -1;
uint32_t g_rows_n = 0, g_tested = 0;
std::mutex g_mu;
Row g_rows[kRows];

int FindOrAdd(uint64_t vs, uint64_t ps, uint32_t vte, uint32_t depth, uint32_t color) {   // with g_mu held
  for (uint32_t i = 0; i < g_rows_n; ++i) {
    const Row& r = g_rows[i];
    if (r.vs == vs && r.ps == ps && r.vte == vte && r.depth == depth && r.color == color) return static_cast<int>(i);
  }
  if (g_rows_n >= static_cast<uint32_t>(kRows)) return -1;
  g_rows[g_rows_n] = Row{vs, ps, vte, depth, color, 0, 0};
  return static_cast<int>(g_rows_n++);
}

void Dump(int, const char**, bridge_reply*, void*) {
  std::lock_guard<std::mutex> lock(g_mu);
  REXGPU_INFO("[HUDDRAW] {} distinct draw kinds in levels (vertex / pixel shader, VTE_CNTL, DEPTHCONTROL, COLOR_INFO)",
              g_rows_n);
  for (uint32_t i = 0; i < g_rows_n; ++i) {
    const Row& r = g_rows[i];
    REXGPU_INFO("[HUDDRAW] row {}: vs {:016X} ps {:016X} vte {:08X} depth {:08X} ({}) color {:08X} x{}", i, r.vs, r.ps,
                r.vte, r.depth, (r.depth & kDepthTestOn) ? "z test" : "no z test", r.color, r.count);
  }
}

}  // namespace

namespace dkhudd {
void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("hudd.probe", BRIDGE_I32, &g_probe, 1, "1 = count the distinct draw kinds in a level (hudd.dump logs them)");
  bridge_var("hudd.test", BRIDGE_I32, &g_test, 1, "test: 1 = halve the draws of row hudd.row; 2 = every row from hudd.row on without a z test; 0 = off");
  bridge_var("hudd.row", BRIDGE_I32, &g_row, 1, "test: the table row (from hudd.dump)");
  bridge_var("hudd.row_end", BRIDGE_I32, &g_row_end, 1, "test 3: the rows hudd.row .. hudd.row_end - 1 are halved");
  bridge_var("hudd.rows", BRIDGE_U32, &g_rows_n, 0, "distinct draw kinds met in levels");
  bridge_var("hudd.tested", BRIDGE_U32, &g_tested, 0, "draws the test halved");
  bridge_cmd("hudd.dump", Dump, nullptr, 0, "log every distinct draw kind met in levels ([HUDDRAW] lines)");
}
}  // namespace dkhudd

// SDK patch 18 asks this for every draw, on the GPU thread, before the draw's system constants are written.
extern "C" __declspec(dllexport) int dk_draw_ndc(uint64_t vs, uint64_t ps, uint32_t vte, uint32_t depth, uint32_t color,
                                                float* ndc_scale, float* ndc_offset) {
  dkhudd::RegisterVars();
  if ((g_probe != 1 && g_test == 0) || !dkview::InLevelNow()) return 0;
  int row = -1;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    row = FindOrAdd(vs, ps, vte, depth, color);
    if (row >= 0 && g_probe == 1) ++g_rows[row].count;
  }
  const bool test = row >= 0 && ((g_test == 1 && row == g_row) ||
                                 (g_test == 2 && g_row >= 0 && row >= g_row && (depth & kDepthTestOn) == 0u) ||
                                 (g_test == 3 && row >= g_row && row < g_row_end));
  if (!test) return 0;
  for (int i = 0; i < 2; ++i) {
    ndc_scale[i] *= kTestScale;
    ndc_offset[i] *= kTestScale;
  }
  ++g_tested;
  return 1;
}
