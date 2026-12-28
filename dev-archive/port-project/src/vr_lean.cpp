// The Darkness VR: leaning and ducking (2026-12-28, DRK-095). The reading it is built on, with every place that uses the
// camera: engine-research/2026-12-28-reader-leaning.md.
//
// ONE ADDITION: the lean goes onto the camera's place in the camera hook, before dkxr::NoteView keeps it. Everything of ours
// that turns the room into the world does it as "the kept camera + (thing - head)", so hands, spheres, shapes and touch stay
// right by themselves. Three users need the camera where the GAME has it and ask dkxr::LastGameView: whose shot it is, which body
// is the player's, and the body's turn and step.
// WHILE IT IS ON THE ROOM STEP IS OFF (vr_body_turn.cpp): both would answer the same head movement. The game does not know of the
// lean: use, pick-up and the eyes of others stay where Jackie stands. His drawn body follows: vr_lean_body.cpp.
// OFF BY DEFAULT (lean.on / DK_VR_LEAN) until Tefa has worn it.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "vr_body_turn.h"
#include "vr_lean.h"
#include "vr_lean_logic.h"
#include "vr_snake_view.h"

namespace dkview { bool InLevelNow(); }

namespace {

constexpr uint32_t kViewPos = 48u, kClientView = 2032u;   // the view's place; the client's kept copy of the view
constexpr float kCmPerM = 100.0f;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_LEAN"); return e ? std::atoi(e) : 0; }();
int32_t g_reset = 0;
float g_scale = 39.37f;                    // world units a metre (ik.scale's)
dklean::Settings g_set;
dklean::Head g_head;
float g_shown[3] = {0, 0, 0};              // cm
uint32_t g_moved = 0, g_kept_moved = 0;
float g_by[3] = {0, 0, 0};                 // the lean on the newest view, world units: the body takes the same

float Load(uint8_t* base, uint32_t at) {
  const uint32_t bits = REX_LOAD_U32(at);
  float f;
  std::memcpy(&f, &bits, sizeof(f));
  return f;
}
void Store(uint8_t* base, uint32_t at, float f) {
  uint32_t bits;
  std::memcpy(&bits, &f, sizeof(bits));
  REX_STORE_U32(at, bits);
}

}  // namespace

namespace dklean {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("lean.on", BRIDGE_I32, &g_on, 1, "1 = the head's own movement in the room moves the view: leaning and ducking (the room step is off meanwhile)");
  bridge_var("lean.reset", BRIDGE_I32, &g_reset, 1, "1 = where the head is now is standing upright");
  bridge_var("lean.max_side", BRIDGE_F32, &g_set.max_flat, 1, "the furthest lean to any side, metres");
  bridge_var("lean.max_up", BRIDGE_F32, &g_set.max_up, 1, "the furthest up, metres");
  bridge_var("lean.max_down", BRIDGE_F32, &g_set.max_down, 1, "the furthest down, metres");
  bridge_var("lean.x", BRIDGE_F32, &g_shown[0], 0, "the lean now, cm to the body's right");
  bridge_var("lean.y", BRIDGE_F32, &g_shown[1], 0, "... up");
  bridge_var("lean.z", BRIDGE_F32, &g_shown[2], 0, "... forward");
  bridge_var("lean.moved", BRIDGE_U32, &g_moved, 0, "camera builds with a lean laid on");
  bridge_var("lean.kept", BRIDGE_U32, &g_kept_moved, 0, "... whose kept copy in the game was moved along (or a sound would hear a speed)");
}

bool On() { return g_on == 1 && dkview::InLevelNow() && !dksnake::ViewNow(); }

void Take(const float q[4], const float p[3], float lean[3]) {
  RegisterVars();
  lean[0] = lean[1] = lean[2] = 0.0f;
  if (!On()) {
    g_head.Reset();
  } else {
    if (g_reset == 1 || !g_head.Have()) {
      g_reset = 0;
      g_head.Reset();
      REXGPU_INFO("[LEAN] upright = the head at ({:.2f} {:.2f} {:.2f}) m", p[0], p[1], p[2]);
    }
    const Lean l = g_head.Step(q, p, dkbody::TurnedDeg(), g_set);
    lean[0] = l.right;
    lean[1] = l.up;
    lean[2] = l.fwd;
  }
  for (int i = 0; i < 3; ++i) g_shown[i] = lean[i] * kCmPerM;
}

void LastWorldLean(float by[3]) {
  for (int i = 0; i < 3; ++i) by[i] = g_by[i];
}

void MoveCamera(uint8_t* base, uint32_t out, uint32_t client, const float right[3], const float up[3], const float fwd[3], const float lean[3]) {
  if (lean[0] == 0.0f && lean[1] == 0.0f && lean[2] == 0.0f) { g_by[0] = g_by[1] = g_by[2] = 0.0f; return; }
  float by[3], plain = 0.0f, moved = 0.0f;
  for (uint32_t i = 0; i < 3u; ++i) {
    by[i] = g_scale * (right[i] * lean[0] + up[i] * lean[1] + fwd[i] * lean[2]);
    const float at = Load(base, out + kViewPos + 4u * i);
    const float kept = client != 0u ? Load(base, client + kClientView + kViewPos + 4u * i) : 0.0f;
    plain += (kept - at) * (kept - at);
    moved += (kept - at - by[i]) * (kept - at - by[i]);
    Store(base, out + kViewPos + 4u * i, at + by[i]);
  }
  for (int i = 0; i < 3; ++i) g_by[i] = by[i];
  ++g_moved;
  if (client == 0u || plain >= moved) return;   // the kept copy is the last leaned one already: the difference is right as it is
  for (uint32_t i = 0; i < 3u; ++i) {
    const uint32_t at = client + kClientView + kViewPos + 4u * i;
    Store(base, at, Load(base, at) + by[i]);
  }
  ++g_kept_moved;
}

}  // namespace dklean
