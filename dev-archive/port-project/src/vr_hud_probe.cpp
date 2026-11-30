// vr_hud_probe.cpp -- where is the HUD drawn? A probe on the pre-draw commit, AFTER the game wrote c0-c7
// (2026-11-30, DRK-020; Tefa: "get hud to center and then not follow head without any lag ...").
//
// What is known: sub_82248A78, called only from the pre-draw commit sub_82249488, writes c0-c3 = transpose(M') x P for
// every draw (M' = the model-to-view matrix with its translation zeroed, P = the projection), and the vertex shader
// does dp4 with them, so c0 / c1 give the clip x / y and c3 the clip w (dossier 6e, [verified-numerically 2026-09-16]).
// A flat (2D) draw has c3 = (0, 0, 0, 1); a perspective one c3 = (0, 0, 1, 0)-like. The 2026-11-10 shrink looked at P
// BEFORE the commit and never met the HUD (note 2026-11-10); this looks at what the shader really gets.
//
// Bridge: hud.probe (1 = count the distinct c0-c3 sets in a level), hud.dump (a command: log the table),
// hud.test (1 = halve every FLAT draw's x and y about the middle, in a level; 2 = only the set hud.key),
// hud.key (a set's key from the dump). Off by default; nothing changes unless hud.test is set. [compile-verified]

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <mutex>

#include "vr_wide_view.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kRenderContext = 0x82A69B00u;   // RC (dossier 6)
constexpr uint32_t kShadowPtrOffset = 15748u;      // RC + this -> the vertex-constant shadow (vr_skin_probe.cpp)
constexpr uint32_t kConstantsOffset = 1920u;       // shadow + this + 16 * i = constant i
constexpr uint32_t kDirtyHighWord = 0u;            // shadow + this: the dirty mask's high word (bits 62-63 = c0-c7)
constexpr uint32_t kDirtyC0C7 = 0xC0000000u;
constexpr int kTable = 64;
constexpr float kFlatEps = 1e-4f;
constexpr float kTestScale = 0.5f;

int32_t g_probe = 0, g_test = 0;
uint32_t g_key = 0, g_sets = 0, g_flat_draws = 0, g_tested = 0;

struct Row { uint32_t key; uint64_t count; bool flat; float c[16]; };
std::mutex g_mu;
Row g_rows[kTable];
int g_n = 0;
uint32_t g_last_out[16];
bool g_have_out = false;

inline float F(uint8_t* base, uint32_t a) {
  const uint32_t b = REX_LOAD_U32(a);
  float v;
  std::memcpy(&v, &b, sizeof v);
  return v;
}
inline void SetF(uint8_t* base, uint32_t a, float v) {
  uint32_t b;
  std::memcpy(&b, &v, sizeof b);
  REX_STORE_U32(a, b);
}

uint32_t Hash(const uint32_t w[16]) {
  uint32_t h = 2166136261u;
  for (int i = 0; i < 16; ++i) { h ^= w[i]; h *= 16777619u; }
  return h;
}

void Dump(int, const char**, bridge_reply*, void*) {
  std::lock_guard<std::mutex> lock(g_mu);
  REXGPU_INFO("[HUDPROBE] {} distinct c0-c3 sets in levels; flat draws {}; tested {}", g_n, g_flat_draws, g_tested);
  for (int i = 0; i < g_n; ++i) {
    const Row& r = g_rows[i];
    REXGPU_INFO("[HUDPROBE] key {:08X} {} x{}: c0 ({:.5f} {:.5f} {:.5f} {:.4f}) c1 ({:.5f} {:.5f} {:.5f} {:.4f}) "
                "c2 ({:.4f} {:.4f} {:.4f} {:.4f}) c3 ({:.4f} {:.4f} {:.4f} {:.4f})",
                r.key, r.flat ? "FLAT" : "persp", r.count, r.c[0], r.c[1], r.c[2], r.c[3], r.c[4], r.c[5], r.c[6], r.c[7],
                r.c[8], r.c[9], r.c[10], r.c[11], r.c[12], r.c[13], r.c[14], r.c[15]);
  }
}

}  // namespace

namespace dkhud {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("hud.probe", BRIDGE_I32, &g_probe, 1, "1 = count the distinct c0-c3 sets the shader gets in a level (hud.dump logs them)");
  bridge_var("hud.test", BRIDGE_I32, &g_test, 1, "test: 1 = halve every FLAT draw about the middle in a level; 2 = only the set hud.key; 0 = off");
  bridge_var("hud.key", BRIDGE_U32, &g_key, 1, "test: the c0-c3 set (key from hud.dump) hud.test=2 halves");
  bridge_var("hud.sets", BRIDGE_U32, &g_sets, 0, "distinct c0-c3 sets met in levels");
  bridge_var("hud.flat_draws", BRIDGE_U32, &g_flat_draws, 0, "commits in levels whose c3 is (0 0 0 1): flat draws");
  bridge_var("hud.tested", BRIDGE_U32, &g_tested, 0, "commits the test halved");
  bridge_cmd("hud.dump", Dump, nullptr, 0, "log every distinct c0-c3 set met in levels ([HUDPROBE] lines)");
}

// After the original commit: c0-c3 are what the next draw's vertex shader gets.
void AfterCommit(uint8_t* base) {
  RegisterVars();
  if ((g_probe != 1 && g_test == 0) || !dkview::InLevelNow()) return;
  const uint32_t shadow = REX_LOAD_U32(kRenderContext + kShadowPtrOffset);
  if (shadow == 0u) return;
  const uint32_t c = shadow + kConstantsOffset;
  uint32_t w[16];
  for (int i = 0; i < 16; ++i) w[i] = REX_LOAD_U32(c + 4u * i);
  if (g_have_out && std::memcmp(w, g_last_out, sizeof w) == 0) return;   // still our own halved set: no new draw matrix
  float v[16];
  std::memcpy(v, w, sizeof v);
  const bool flat = std::fabs(v[12]) < kFlatEps && std::fabs(v[13]) < kFlatEps && std::fabs(v[14]) < kFlatEps &&
                    std::fabs(v[15] - 1.0f) < kFlatEps;
  const uint32_t key = Hash(w);
  {
    std::lock_guard<std::mutex> lock(g_mu);
    if (flat) ++g_flat_draws;
    if (g_probe == 1) {
      int i = 0;
      while (i < g_n && g_rows[i].key != key) ++i;
      if (i < g_n) {
        ++g_rows[i].count;
      } else if (g_n < kTable) {
        g_rows[g_n] = Row{key, 1, flat, {}};
        std::memcpy(g_rows[g_n].c, v, sizeof v);
        ++g_n;
        g_sets = static_cast<uint32_t>(g_n);
      }
    }
  }
  const bool test = (g_test == 1 && flat) || (g_test == 2 && key == g_key);
  if (!test) return;
  for (int i = 0; i < 8; ++i) SetF(base, c + 4u * i, v[i] * kTestScale);   // c0 and c1, their .w too: about the middle
  REX_STORE_U32(shadow + kDirtyHighWord, REX_LOAD_U32(shadow + kDirtyHighWord) | kDirtyC0C7);
  for (int i = 0; i < 16; ++i) g_last_out[i] = REX_LOAD_U32(c + 4u * i);
  g_have_out = true;
  ++g_tested;
}

}  // namespace dkhud
