// vr_gun_lineup.cpp -- every gun its own right-hand pose (2026-12-07 late, DRK-027, port b080). See vr_gun_lineup.h.
//
// WHY [verified-live 2026-12-07, simulator, port b079, n=1 run, 8 guns]: every gun has been drawn with the hand
// poser's empty-hands pose (slot 0; the gun slots 1-8 hold no pose of their own), and the game holds a gun with the
// wrist turned: the pistol and the SMG come out with the barrel 28 degrees right of the controller's barrel line and
// rolled about 30 degrees, the shotguns and rifles 34-35 degrees right. Tefa's "hands and guns aim a little to the
// right" (2026-11-28) and the pistol's front grip worn "3 cm too much to left" (2026-11-30: at 6.5 cm ahead, 28 degrees
// is 3 cm) fit it. RE8 (Visceral Village) holds every gun along the controller; this does the same.
//
// HOW: the first time a gun of vr_gun_table.cpp is in the right hand, its learned place (vr_gun_model.cpp, gunmodel.rel)
// once it has kSamples samples and is sane gives the pose that lays it along the line (dkgt::LineUp). That pose is the
// game's own hold undone, the same on every PC and whatever slot 0 holds, so it is kept in dk_gun_lineup.txt beside the
// game (one line per gun: its model file and the 3x3) and used from the first frame at every later launch. A slot Tefa
// lined up by hand in the poser keeps his pose (vr_hand_pose.cpp asks here only for a slot with none).
//   guns.lineup       DK_VR_GUN_LINEUP, default 1: 1 = every gun in the table, 2 = all but the pistols (they keep
//                     the worn hand-space zones), 0 = off (the empty hands' pose, as before b080)
//   guns.lineup_redo  1 = forget the held gun's pose; it is taken again from the next settled samples
//   guns.lineup_text  what was last done
// [compile-verified] until the run.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "vr_gun_lineup.h"
#include "vr_gun_model.h"
#include "vr_gun_table.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr const char* kFile = "dk_gun_lineup.txt";   // beside the game, as dk_hand_pose.txt
constexpr int kSamples = 300;    // the learned place must have this many samples (about 2 s held) before it is used:
                                 // the draw animation's first half second holds the gun differently (21 against 34
                                 // degrees seen on the shotgun's first draw, 2026-12-07)
constexpr int kGuns = dkgt::kMaxNodes;   // room for the table's guns (11 now)

std::mutex g_mu;
int32_t g_on = [] { const char* e = std::getenv("DK_VR_GUN_LINEUP"); return e ? std::atoi(e) : 1; }();
int32_t g_redo = 0;
bool g_have[kGuns] = {};
int g_mark[kGuns] = {};          // the rel's sample count at a redo: only samples after it count
float g_o[kGuns][3][3];
char g_text[200] = "no gun lined up yet";

void Load() {
  std::FILE* f = std::fopen(kFile, "r");
  if (!f) return;
  char line[512], file[64];
  int n = 0;
  while (std::fgets(line, sizeof(line), f)) {
    if (line[0] == '#') continue;
    float m[9];
    if (std::sscanf(line, "%63s %f %f %f %f %f %f %f %f %f", file, &m[0], &m[1], &m[2], &m[3], &m[4], &m[5], &m[6],
                    &m[7], &m[8]) != 10)
      continue;
    for (int g = 0; g < dkgt::Count() && g < kGuns; ++g)
      if (std::strcmp(dkgt::At(g).file, file) == 0) {
        std::memcpy(g_o[g], m, sizeof(m));
        g_have[g] = true;
        ++n;
      }
  }
  std::fclose(f);
  REXGPU_INFO("[LINEUP] {} gun pose(s) loaded from {}", n, kFile);
}

// Called with g_mu held.
void Save() {
  std::FILE* f = std::fopen(kFile, "w");
  if (!f) return;
  std::fprintf(f, "# The Darkness VR: each gun's own right-hand pose (the hand in the controller's axes, rows), port b080.\n");
  std::fprintf(f, "# Taken by itself the first time a gun is held still; delete a line (or guns.lineup_redo) to take it again.\n");
  for (int g = 0; g < dkgt::Count() && g < kGuns; ++g) {
    if (!g_have[g]) continue;
    const float(*m)[3] = g_o[g];
    std::fprintf(f, "%s %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f %.6f\n", dkgt::At(g).file, m[0][0], m[0][1], m[0][2],
                 m[1][0], m[1][1], m[1][2], m[2][0], m[2][1], m[2][2]);
  }
  std::fclose(f);
}

}  // namespace

namespace dklineup {

void Start() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  {
    std::lock_guard<std::mutex> lock(g_mu);
    Load();
  }
  bridge_var("guns.lineup", BRIDGE_I32, &g_on, 1, "1 = every gun its own right-hand pose (barrel along the controller), 2 = not the pistols, 0 = off");
  bridge_var("guns.lineup_redo", BRIDGE_I32, &g_redo, 1, "1 = forget the held gun's own pose and take it again");
  bridge_var_str("guns.lineup_text", g_text, sizeof(g_text), 0, "the gun line-up's last event");
}

bool RightPose(const float o_used[3][3], float o_out[3][3]) {
  if (g_on == 0) return false;
  dkgt::Rel rel;
  const int g = dkgunmodel::HeldGun(&rel);
  if (g < 0 || g >= kGuns) return false;
  if (g_on == 2 && dkgt::At(g).hand_space) return false;
  std::lock_guard<std::mutex> lock(g_mu);
  if (g_redo == 1) {
    g_redo = 0;
    if (g_have[g]) {
      g_have[g] = false;
      g_mark[g] = rel.samples;
      Save();
      std::snprintf(g_text, sizeof(g_text), "%s: its pose forgotten, taken again once held still", dkgt::At(g).name);
      REXGPU_INFO("[LINEUP] {}", g_text);
      return false;   // this frame with o_used; the rel learned under it from now on is the one to use
    }
  }
  if (!g_have[g]) {
    // the rel must have been learned under o_used: true while this gun has no pose (it is reset on every gun change),
    // except just after a redo, which kSamples covers (the blend forgets the old samples within about 60)
    if (rel.samples < g_mark[g]) g_mark[g] = 0;   // the gun was put away and drawn again: a fresh rel
    if (rel.samples - g_mark[g] < kSamples || !dkgt::Sane(rel)) return false;
    dkgt::LineUp(rel, o_used, g_o[g]);
    g_have[g] = true;
    Save();
    std::snprintf(g_text, sizeof(g_text),
                  "%s lined up: its barrel was %.2f right %.2f back %.2f up of the controller's line, now along it",
                  dkgt::At(g).name, rel.rot[0][0], rel.rot[1][0], rel.rot[2][0]);
    REXGPU_INFO("[LINEUP] {}", g_text);
  }
  std::memcpy(o_out, g_o[g], sizeof(g_o[g]));
  return true;
}

}  // namespace dklineup
