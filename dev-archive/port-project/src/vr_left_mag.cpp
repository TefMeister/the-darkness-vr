// vr_left_mag.cpp -- the left hand is lent the held gun's own model, so a magazine (or drum) is seen in it on EVERY gun
// whose magazine comes out, not only while the game holds a second pistol there (2026-12-27, /pd, static; DRK-069; Tefa
// after wearing b108: "Mags need to appear in hand for all guns"). The rules and where they come from:
// vr_left_mag_logic.h. NOT RUN: [compile-verified] until a run on the pretend headset.
//
// Runs on the drawing thread inside vr_one_gun.cpp's sub_821D4BC8 hook (its lock held), so nothing here locks.
// What the first run has to show (leftmag.* beside gunmodel.left): leftmag.lends goes up when the hip gives a magazine to
// a rifle, gunmodel.left is 1, the picture shows a magazine in the left hand; leftmag.restores goes up when it is pushed
// home or dropped, and record B reads empty again.

#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>

#include "vr_gun_model.h"
#include "vr_gun_table.h"
#include "vr_left_mag.h"
#include "vr_left_mag_logic.h"

namespace {

// ---- the settings table ------------------------------------------------------------------------------------------
constexpr uint32_t kRecord[2] = {9760u, 9872u};   // ClientData + this: the held-item records A and B (vr_one_gun.cpp)
constexpr uint32_t kFlags[2] = {10064u, 10104u};  // ClientData + this: each hand's flags byte
constexpr uint32_t kF36 = 36u, kF38 = 38u, kF40 = 40u, kModel = 42u, kAttach = 50u, kF54 = 54u, kBone = 59u, kF64 = 64u;
constexpr int kLogMax = 40;

int32_t g_on = [] { const char* e = std::getenv("DK_VR_LEFT_MAG"); return e ? std::atoi(e) : 1; }();
dklend::State g_state;
uint32_t g_lends = 0, g_restores = 0, g_taken = 0, g_shows = 0;
bool g_showing = false;                       // a magazine is being shown through a lent record (over many draws)
int32_t g_lent_shown = 0, g_model_shown = 0;
char g_text[160] = "not started";
std::atomic<int> g_log{0};

dklend::Fields Read(uint8_t* base, uint32_t cd, int e) {
  const uint32_t r = cd + kRecord[e];
  dklend::Fields f;
  f.f36 = REX_LOAD_U16(r + kF36);
  f.f38 = REX_LOAD_U16(r + kF38);
  f.f40 = REX_LOAD_U16(r + kF40);
  f.model = REX_LOAD_U16(r + kModel);
  f.attach = REX_LOAD_U8(r + kAttach);
  f.f54 = REX_LOAD_U8(r + kF54);
  f.bone = REX_LOAD_U8(r + kBone);
  f.f64 = REX_LOAD_U32(r + kF64);
  f.flags = REX_LOAD_U8(cd + kFlags[e]);
  return f;
}

void WriteB(uint8_t* base, uint32_t cd, const dklend::Fields& f) {
  const uint32_t r = cd + kRecord[1];
  REX_STORE_U16(r + kF36, f.f36);
  REX_STORE_U16(r + kF38, f.f38);
  REX_STORE_U16(r + kF40, f.f40);
  REX_STORE_U16(r + kModel, f.model);
  REX_STORE_U8(r + kAttach, f.attach);
  REX_STORE_U8(r + kF54, f.f54);
  REX_STORE_U8(r + kBone, f.bone);
  REX_STORE_U32(r + kF64, f.f64);
  REX_STORE_U8(cd + kFlags[1], f.flags);
}

void Say(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[LEFTMAG] {}", what);
}

}  // namespace

namespace dklend {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  bridge_var("leftmag.on", BRIDGE_I32, &g_on, 1, "1 = the left hand is lent the held gun's model, so its magazine shows there on every magazine gun");
  bridge_var("leftmag.lent", BRIDGE_I32, &g_lent_shown, 0, "1 while the drawn body's left-hand record is lent");
  bridge_var("leftmag.model", BRIDGE_I32, &g_model_shown, 0, "the model number lent last");
  bridge_var("leftmag.lends", BRIDGE_U32, &g_lends, 0, "draws for which the left-hand record was lent (the draw copy is made anew every frame)");
  bridge_var("leftmag.shows", BRIDGE_U32, &g_shows, 0, "magazines shown through a lent record (one per trip from the hip)");
  bridge_var("leftmag.restores", BRIDGE_U32, &g_restores, 0, "times it was put back as it stood");
  bridge_var("leftmag.taken", BRIDGE_U32, &g_taken, 0, "times the game wrote the record itself while it was lent (left to the game)");
  bridge_var_str("leftmag.text", g_text, sizeof(g_text), 0, "the last thing that happened to the left-hand record");
}

void AtAsk(uint8_t* base, uint32_t cd, bool at_a, bool one_gun) {
  RegisterVars();
  if (cd == 0u) return;
  if (g_on != 1 && !g_state.lent) return;
  const int gun = dkgunmodel::HeldGun(nullptr);
  const bool want = g_on == 1 && one_gun && gun >= 0 &&
                    (dkgt::At(gun).parts.magazine >= 0 || dkgt::At(gun).parts.rounds > 0) && dkgunmodel::LeftDrawn();   // or its own rounds (2026-12-28)
  const Fields a = Read(base, cd, 0), b = Read(base, cd, 1);
  const Act act = Step(&g_state, at_a, cd, want, a, b);
  if (act.write) WriteB(base, cd, act.fields);
  if (act.taken) ++g_taken;
  if (act.restored) ++g_restores;
  if (act.lent_now) {
    ++g_lends;
    g_model_shown = act.fields.model;
  }
  g_lent_shown = g_state.lent ? 1 : 0;
  const bool showing = g_state.lent || (g_showing && !at_a && want);   // record B's question changes nothing while lent
  const bool turned = at_a && showing != g_showing;
  if (at_a) g_showing = showing;
  if (turned && showing) ++g_shows;
  if (turned || act.taken) {
    char what[150];
    std::snprintf(what, sizeof(what), "%s (%s; model %u, flags %02X; lends %u, put back %u, the game's own %u)",
                  act.taken ? "the game filled the left hand itself" : showing ? "the left hand lent the gun's model for its magazine" : "the magazine is gone: the left-hand record is its own again",
                  gun >= 0 ? dkgt::At(gun).name : "no gun of the table", static_cast<unsigned>(act.fields.model),
                  static_cast<unsigned>(act.fields.flags), g_lends, g_restores, g_taken);
    Say(what);
  }
}

}  // namespace dklend
