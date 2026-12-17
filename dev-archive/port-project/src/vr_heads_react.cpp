// The Darkness VR: a hit Darkness head hisses (2026-12-17, DRK-045). The rules (what is a hit) are
// vr_heads_react_logic.cpp, fed by vr_heads.cpp on the draw thread, which only counts the hisses owed
// (dkheads::TakeHisses). This file starts them where the game itself would: on the game thread, in the Darkness
// object's own per-tick refresh.
//
// ALL OF THIS IS READ FROM THE CODE, NOT YET RUN (engine-research/inbox/2026-12-17-reader-heads-colour-hiss-recipes.md):
// - sub_82716A58 (slot + 92 of the class table 0x820952B8), r3 = the Darkness object: its per-tick refresh.
//   cd = *(object + 396), world = *(object + 636). The heads are tentacle slots 1 (hugin, the 48-bone head) and 2
//   (munin): a state byte at cd + 3728 + 464 * slot (4 = idle), a graph token (signed byte) at cd + 1009 + 640 * slot.
// - WAY 1, the game's own flinch for that one head: sub_82728B20(holder = cd + 80, ctx, token, 1) picks one of the
//   head's three "hrt" animations (never the same twice running) and sets its end tick; the caller then sets the
//   state byte to 7 and ORs 2 into cd + 12, and the game ends it by itself. Only from state 4, as the game does.
//   Whether those animations carry a hiss is not known (the sound keys are in the animation file; which sequence
//   owns which was not worked out).
// - WAY 2, a sound by its name: sub_82343BA0(*(world + 432), name) gives the number, world vtable + 728 plays it at
//   the object (the call the game makes for the heads' whisper). That a name asked for this late is playable is not
//   known. The names are the game's own (heads.hiss_name; "r" is added for the 48-bone head, "l" for the other).
// heads.hiss: 0 = none, 1 = way 1, 2 = way 2, 3 = both.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/hook.h>
#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "vr_heads.h"

DECLARE_REX_FUNC(sub_82716A58);
DECLARE_REX_FUNC(sub_82728B20);
DECLARE_REX_FUNC(sub_82343BA0);

namespace {

constexpr uint32_t kClassTable = 0x820952B8u;
constexpr uint32_t kObjClientData = 396u, kObjWorld = 636u, kObjSoundId = 368u;
constexpr uint32_t kCdHolder = 80u, kCdDirty = 12u, kDirtyBit = 2u;
constexpr uint32_t kSlotState = 3728u, kSlotStateBytes = 464u, kSlotToken = 1009u, kSlotBytes = 640u;
constexpr uint8_t kStateIdle = 4u, kStateFlinch = 7u;
constexpr uint32_t kWorldTime = 400u, kWorldTick = 428u, kWorldStep = 412u, kWorldMap = 432u, kWorldPlay = 728u;
constexpr uint32_t kFrameBytes = 320u, kStackAlignMask = ~0xFu;
constexpr uint32_t kCtxAt = 96u, kVecA = 160u, kVecB = 176u, kNameAt = 192u, kNameRoom = 96u;   // inside our frame
constexpr uint32_t kStackVec = 84u, kStackZero = 92u;                                            // the play call's two stack words
constexpr int kLogMax = 40;

int32_t g_mode = 2;   // way 1 never fired in the first run: every slot's state byte read 0, not 4 (heads.hiss_slots)
char g_name[64] = "gam_drk_dhead_hiss_01";
uint32_t g_ticks = 0, g_other = 0, g_asked = 0, g_flinched = 0, g_busy = 0, g_played = 0, g_no_number = 0;
int32_t g_number = -1, g_state_seen = -1, g_token_seen = -99;
char g_text[200] = "no hiss yet";
char g_slots[200] = "not read yet";
int32_t g_idle_state = 4;   // heads.hiss_idle: the state byte a head must have for way 1 (the reader: 4)
std::atomic<int> g_log{0};

void Say(const char* what) {
  std::snprintf(g_text, sizeof(g_text), "%s", what);
  if (g_log.fetch_add(1) < kLogMax) REXGPU_INFO("[HISS] {}", what);
}

void RegisterVars() {
  static bool done = false;
  if (done) return;
  done = true;
  if (const char* e = std::getenv("DK_VR_HISS")) g_mode = std::atoi(e);
  bridge_var("heads.hiss", BRIDGE_I32, &g_mode, 1, "how a hit head hisses: 0 not, 1 the game's own flinch of that head, 2 a hiss sound by name, 3 both");
  bridge_var_str("heads.hiss_name", g_name, sizeof(g_name), 1, "the game's sound for way 2, without the side letter (r / l is added)");
  bridge_var("heads.hiss_ticks", BRIDGE_U32, &g_ticks, 0, "runs of the Darkness object's refresh (sub_82716A58)");
  bridge_var("heads.hiss_other", BRIDGE_U32, &g_other, 0, "... for an object of another class (left alone)");
  bridge_var("heads.hiss_asked", BRIDGE_U32, &g_asked, 0, "hisses asked for by a hit");
  bridge_var("heads.hiss_flinched", BRIDGE_U32, &g_flinched, 0, "way 1: the game took the flinch");
  bridge_var("heads.hiss_busy", BRIDGE_U32, &g_busy, 0, "way 1: the head was not idle, or the game refused");
  bridge_var("heads.hiss_played", BRIDGE_U32, &g_played, 0, "way 2: the play call was made");
  bridge_var("heads.hiss_no_number", BRIDGE_U32, &g_no_number, 0, "way 2: the name gave no sound number");
  bridge_var("heads.hiss_number", BRIDGE_I32, &g_number, 0, "way 2: the last sound number the name gave");
  bridge_var("heads.hiss_state", BRIDGE_I32, &g_state_seen, 0, "the hit head's state byte when asked (4 = idle)");
  bridge_var("heads.hiss_token", BRIDGE_I32, &g_token_seen, 0, "the hit head's graph token when asked");
  bridge_var("heads.hiss_idle", BRIDGE_I32, &g_idle_state, 1, "way 1 is only tried when the head's state byte is this (4 by the code read)");
  bridge_var_str("heads.hiss_slots", g_slots, sizeof(g_slots), 0, "the five tentacle slots at the last hiss asked");
  bridge_var_str("heads.hiss_text", g_text, sizeof(g_text), 0, "the last hiss event");
}

// head 0 = the 48-bone head (hugin) = tentacle slot 1, head 1 = slot 2. Game thread, inside the refresh hook; every
// register is put back by the caller.
void Hiss(PPCContext& ctx, uint8_t* base, uint32_t object, int head) {
  const uint32_t cd = REX_LOAD_U32(object + kObjClientData), world = REX_LOAD_U32(object + kObjWorld);
  if (cd == 0u || world == 0u) return;
  const uint32_t slot = static_cast<uint32_t>(head) + 1u;
  const uint32_t state_at = cd + kSlotState + kSlotStateBytes * slot;
  const int8_t token = static_cast<int8_t>(REX_LOAD_U8(cd + kSlotToken + kSlotBytes * slot));
  const uint8_t state = REX_LOAD_U8(state_at);
  g_state_seen = state;
  g_token_seen = token;
  std::snprintf(g_slots, sizeof(g_slots), "state / token of the five slots: %u/%d %u/%d %u/%d %u/%d %u/%d",
                REX_LOAD_U8(cd + kSlotState), static_cast<int8_t>(REX_LOAD_U8(cd + kSlotToken)),
                REX_LOAD_U8(cd + kSlotState + kSlotStateBytes), static_cast<int8_t>(REX_LOAD_U8(cd + kSlotToken + kSlotBytes)),
                REX_LOAD_U8(cd + kSlotState + 2u * kSlotStateBytes), static_cast<int8_t>(REX_LOAD_U8(cd + kSlotToken + 2u * kSlotBytes)),
                REX_LOAD_U8(cd + kSlotState + 3u * kSlotStateBytes), static_cast<int8_t>(REX_LOAD_U8(cd + kSlotToken + 3u * kSlotBytes)),
                REX_LOAD_U8(cd + kSlotState + 4u * kSlotStateBytes), static_cast<int8_t>(REX_LOAD_U8(cd + kSlotToken + 4u * kSlotBytes)));
  ++g_asked;
  const uint32_t frame = (ctx.r1.u32 - kFrameBytes) & kStackAlignMask;
  REX_STORE_U32(frame, ctx.r1.u32);   // back chain
  char what[180];

  if ((g_mode & 1) != 0) {
    if (state == static_cast<uint8_t>(g_idle_state) && token >= 0) {
      const uint32_t c = frame + kCtxAt;
      REX_STORE_U64(c, REX_LOAD_U64(world + kWorldTime));
      REX_STORE_U32(c + 8u, object);
      REX_STORE_U32(c + 12u, world);
      REX_STORE_U32(c + 16u, REX_LOAD_U32(world + kWorldTick));
      REX_STORE_U32(c + 20u, REX_LOAD_U32(world + kWorldStep));
      ctx.r1.u64 = frame;
      ctx.r3.u64 = cd + kCdHolder;
      ctx.r4.u64 = c;
      ctx.r5.s64 = token;
      ctx.r6.u64 = 1u;
      sub_82728B20(ctx, base);
      const uint32_t took = ctx.r3.u32;
      if (took != 0u) {
        REX_STORE_U8(state_at, kStateFlinch);
        REX_STORE_U32(cd + kCdDirty, REX_LOAD_U32(cd + kCdDirty) | kDirtyBit);
        ++g_flinched;
      } else {
        ++g_busy;
      }
      std::snprintf(what, sizeof(what), "head %d: the game's own flinch asked, it answered %u", head, took);
    } else {
      ++g_busy;
      std::snprintf(what, sizeof(what), "head %d: no flinch, the head is busy (state %u, token %d)", head, state, token);
    }
    Say(what);
  }

  if ((g_mode & 2) != 0) {
    char name[kNameRoom];
    std::snprintf(name, sizeof(name), "%s%s", g_name, head == 0 ? "r" : "l");
    const uint32_t at = frame + kNameAt;
    for (uint32_t i = 0; i < kNameRoom; ++i) {
      REX_STORE_U8(at + i, static_cast<uint8_t>(name[i]));
      if (name[i] == 0) break;
    }
    ctx.r1.u64 = frame;
    ctx.r3.u64 = REX_LOAD_U32(world + kWorldMap);
    ctx.r4.u64 = at;
    if (ctx.r3.u32 != 0u) {
      sub_82343BA0(ctx, base);
      const int32_t number = ctx.r3.s32;
      g_number = number;
      if (number > 0 && number < 0xFFFF) {
        for (uint32_t i = 0; i < 12u; i += 4u) { REX_STORE_U32(frame + kVecA + i, 0u); REX_STORE_U32(frame + kVecB + i, 0u); }
        REX_STORE_U32(frame + kStackVec, frame + kVecA);
        REX_STORE_U32(frame + kStackZero, 0u);
        ctx.r1.u64 = frame;
        ctx.r3.u64 = world;
        ctx.r4.u64 = REX_LOAD_U16(object + kObjSoundId);
        ctx.r5.u64 = static_cast<uint32_t>(number);
        ctx.r6.u64 = 0u;
        ctx.r7.u64 = 0u;
        ctx.r8.u64 = frame + kVecA;
        ctx.r9.s64 = -1;
        ctx.r10.u64 = frame + kVecB;
        ctx.f1.f64 = 1.0;
        ctx.ctr.u64 = REX_LOAD_U32(REX_LOAD_U32(world) + kWorldPlay);
        REX_CALL_INDIRECT_FUNC(ctx.ctr.u32);
        ++g_played;
        std::snprintf(what, sizeof(what), "head %d: sound '%s' = number %d, played", head, name, number);
      } else {
        ++g_no_number;
        std::snprintf(what, sizeof(what), "head %d: sound '%s' gave no number (%d)", head, name, number);
      }
      Say(what);
    }
  }
}

}  // namespace

REX_HOOK_RAW(sub_82716A58) {
  RegisterVars();
  const uint32_t object = ctx.r3.u32;
  __imp__sub_82716A58(ctx, base);
  if (object == 0u) return;
  if (REX_LOAD_U32(object) != kClassTable) { ++g_other; return; }
  ++g_ticks;
  for (int head = 0; head < 2; ++head) {
    if (dkheads::TakeHisses(head) <= 0 || g_mode == 0) continue;
    const PPCContext saved = ctx;
    Hiss(ctx, base, object, head);
    ctx = saved;
  }
}
