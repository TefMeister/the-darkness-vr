// The Darkness VR: the player's own muzzle flash, smaller (2026-12-28, DRK-080). Tefa 2026-12-27: "muzzle flash has to be much
// smaller, it's obstructing view too much". The reading: engine-research/2026-12-28-reader-muzzle-flash-size.md [inferred-static].
//
// A gun's flash is an effect of layers. The bright burst is its CONES in their first 0.02 s (10 units across on the .50), then
// a fading second picture; long guns add BEAMS, shotguns flat SQUARES. Each layer has a draw of its own that reads its sizes from
// small tables (a count, then floats). For the length of that one draw the sizes are multiplied by flash.size and then put back.
//
// ONLY THE PLAYER'S: the same effect model serves everybody who fires that kind of gun, and the drawing comes later, from a queue.
// The queue carries the effect's instance pointer along; NoteRecord keeps the pointers of the player's records as they are drawn.
// ONLY THE FLASH: the smoke is made of the same kinds of layer. In all 14 muzzle effects the flash's layers live 0.08 to 0.36 s
// and the smoke's 0.8 s or more, so a layer that lives kFlashLife or longer is left alone. The light is not touched.
// THE SPARKS (b130) are a layer with a whole model of its own, drawn by another function; three yellow prongs on a held frame.
// Their length is their SPEED, so speed and size are both multiplied. Two threads may draw the same spark model at once (one an
// eye, or somebody with the same gun), so a model once touched is only drawn under a lock: nobody reads a number halfway.
#include "generated/default/darknessrecomp_pch.h"

#include <rex/logging/api.h>
#include <rex/logging/macros.h>

extern "C" {
#include "bridge/bridge.h"
}

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <mutex>

#include "vr_muzzle_flash.h"

namespace {

constexpr float kFlashLife = 0.5f;          // seconds: a layer living this long is smoke
constexpr uint32_t kLayerLife = 16u;
constexpr uint32_t kWorkState = 352u, kStateInstance = 84u;   // work block -> the drawing state -> the effect's instance
constexpr uint32_t kRecCount = 80u, kRecStarts = 84u, kRecInstances = 92u, kRecModels = 96u;
constexpr uint32_t kMaxEffects = 8u, kMaxSizes = 8u, kMaxTables = 3u, kKept = 16u;
constexpr uint32_t kInstanceBlock = 12u, kBlockChildren = 24u, kMaxChildren = 8u;   // an instance -> its layers' own instances
constexpr uint32_t kSparkFloats[] = {92u, 96u, 300u, 304u, 308u, 312u};            // speed, its spread, sizes at the start and the end
constexpr uint32_t kSparkCount = 6u, kSparkModels = 8u;

float g_size = 0.4f;                        // flash.size / DK_VR_FLASH; a first value, for Tefa to tune worn
std::atomic<uint32_t> g_mine[kKept];        // instances of the player's records, the newest ones
std::atomic<uint32_t> g_mine_next{0};
std::atomic<uint32_t> g_child[kKept][kMaxChildren];   // the layers' instances of g_mine, read while the record is drawn
std::atomic<uint32_t> g_spark_model[kSparkModels];    // spark models ever resized: drawn under g_spark_mu from then on
std::recursive_mutex g_spark_mu;
float g_sparks = -1.0f;                     // flash.sparks
uint32_t g_sparks_sized = 0, g_sparks_out = 0, g_sparks_others = 0;
uint32_t g_sized = 0, g_others = 0, g_nobody = 0, g_noted = 0;
float g_life = 0.0f;

float Float(uint8_t* base, uint32_t at) {
  const uint32_t bits = REX_LOAD_U32(at);
  float f;
  std::memcpy(&f, &bits, sizeof(f));
  return f;
}

bool Mine(uint32_t instance) {
  for (const auto& m : g_mine)
    if (m.load(std::memory_order_relaxed) == instance) return true;
  return false;
}

bool MineChild(uint32_t instance) {
  for (const auto& kept : g_child)
    for (const auto& c : kept)
      if (c.load(std::memory_order_relaxed) == instance) return true;
  return false;
}

bool Touched(uint32_t model) {
  for (const auto& m : g_spark_model)
    if (m.load(std::memory_order_acquire) == model) return true;
  return false;
}

// Under g_spark_mu. False when the list is full: that model is then left as it is.
bool Touch(uint32_t model) {
  if (Touched(model)) return true;
  for (auto& m : g_spark_model)
    if (m.load(std::memory_order_relaxed) == 0u) { m.store(model, std::memory_order_release); return true; }
  return false;
}

void NoteChildren(uint8_t* base, uint32_t slot, uint32_t instance) {
  const uint32_t block = REX_LOAD_U32(instance + kInstanceBlock);
  const uint32_t children = block != 0u ? REX_LOAD_U32(block + kBlockChildren) : 0u;
  for (uint32_t i = 0; i < kMaxChildren; ++i)
    g_child[slot][i].store(children != 0u ? REX_LOAD_U32(children + 4u * i) : 0u, std::memory_order_relaxed);
}

// A layer's size tables multiplied while this lives.
class Sized {
 public:
  Sized(PPCContext& ctx, uint8_t* base, const uint32_t (&tables)[kMaxTables], uint32_t n) : base_(base) {
    dkflash::RegisterVars();
    const uint32_t layer = ctx.r3.u32, work = ctx.r4.u32;
    const float size = g_size;
    if (size == 1.0f || !(size >= 0.0f) || layer == 0u || work == 0u) return;
    const float life = Float(base, layer + kLayerLife);
    if (!(life < kFlashLife)) return;
    const uint32_t state = REX_LOAD_U32(work + kWorkState);
    const uint32_t instance = state != 0u ? REX_LOAD_U32(state + kStateInstance) : 0u;
    if (instance == 0u) { ++g_nobody; return; }
    if (!Mine(instance)) { ++g_others; return; }
    uint32_t done[kMaxTables] = {};
    for (uint32_t t = 0; t < n; ++t) {
      const uint32_t at = REX_LOAD_U32(layer + tables[t]);
      if (at == 0u || std::find(done, done + t, at) != done + t) continue;
      done[t] = at;
      const uint32_t count = REX_LOAD_U32(at);
      if (count > kMaxSizes) continue;
      for (uint32_t i = 0; i < count; ++i) {
        const uint32_t where = at + 4u + 4u * i, bits = REX_LOAD_U32(where);
        float f;
        std::memcpy(&f, &bits, sizeof(f));
        f *= size;
        uint32_t scaled;
        std::memcpy(&scaled, &f, sizeof(scaled));
        at_[n_] = where;
        was_[n_++] = bits;
        REX_STORE_U32(where, scaled);
      }
    }
    if (n_ > 0u) { ++g_sized; g_life = life; }
  }
  ~Sized() {
    uint8_t* base = base_;
    while (n_ > 0u) { --n_; REX_STORE_U32(at_[n_], was_[n_]); }
  }

 private:
  uint8_t* base_;
  uint32_t n_ = 0u, at_[kMaxTables * kMaxSizes], was_[kMaxTables * kMaxSizes];
};

}  // namespace

namespace dkflash {

void RegisterVars() {
  static std::atomic<bool> done{false};
  if (done.exchange(true)) return;
  if (const char* e = std::getenv("DK_VR_FLASH")) g_size = static_cast<float>(std::atof(e));
  bridge_var("flash.size", BRIDGE_F32, &g_size, 1, "the player's own muzzle flash: 1 = the game's size, 0.4 = two fifths of it, 0 = none (smoke, light and other people's stay)");
  bridge_var("flash.sized", BRIDGE_U32, &g_sized, 0, "flash layers of the player's drawn at that size");
  bridge_var("flash.others", BRIDGE_U32, &g_others, 0, "flash layers of somebody else's, left as they are");
  bridge_var("flash.nobody", BRIDGE_U32, &g_nobody, 0, "flash layers with no instance to tell whose they are, left as they are");
  bridge_var("flash.noted", BRIDGE_U32, &g_noted, 0, "effect instances of the player's guns seen");
  bridge_var("flash.sparks", BRIDGE_F32, &g_sparks, 1, "the sparks in it: -1 = as flash.size, 1 = the game's own, 0 = none, or a size of their own");
  bridge_var("flash.sparks_sized", BRIDGE_U32, &g_sparks_sized, 0, "spark layers of the player's drawn at that size");
  bridge_var("flash.sparks_out", BRIDGE_U32, &g_sparks_out, 0, "... left out");
  bridge_var("flash.sparks_others", BRIDGE_U32, &g_sparks_others, 0, "spark layers of anybody else's or of other effects");
  bridge_var("flash.life", BRIDGE_F32, &g_life, 0, "the last sized layer's life, seconds");
}

bool Start(uint8_t* base, uint32_t record, double* start) {
  const uint32_t list = REX_LOAD_U32(record + kRecCount), starts = REX_LOAD_U32(record + kRecStarts), models = REX_LOAD_U32(record + kRecModels);
  if (list == 0u || starts == 0u || models == 0u) return false;
  const uint32_t n = std::min(REX_LOAD_U32(list), kMaxEffects);
  bool any = false;
  for (uint32_t i = 0; i < n; ++i) {
    if (REX_LOAD_U16(models + 4u + 2u * i) == 0u) continue;      // never started
    const uint64_t bits = REX_LOAD_U64(starts + 8u + 8u * i);
    double s;
    std::memcpy(&s, &bits, sizeof(s));
    if (!any || s > *start) *start = s;
    any = true;
  }
  return any;
}

void NoteRecord(uint8_t* base, uint32_t record) {
  const uint32_t list = REX_LOAD_U32(record + kRecCount), instances = REX_LOAD_U32(record + kRecInstances);
  if (list == 0u || instances == 0u) return;
  const uint32_t n = std::min(REX_LOAD_U32(list), kMaxEffects);
  for (uint32_t i = 0; i < n; ++i) {
    const uint32_t instance = REX_LOAD_U32(instances + 4u + 4u * i);
    if (instance == 0u) continue;
    uint32_t slot = 0;
    while (slot < kKept && g_mine[slot].load(std::memory_order_relaxed) != instance) ++slot;
    if (slot == kKept) {
      slot = g_mine_next.fetch_add(1) % kKept;
      g_mine[slot].store(instance, std::memory_order_relaxed);
      ++g_noted;
    }
    NoteChildren(base, slot, instance);   // each time: they are made after the instance is
  }
}

}  // namespace dkflash

DECLARE_REX_FUNC(sub_824D53C8);   // CONE: outer radius, inner radius, height
DECLARE_REX_FUNC(sub_824D0490);   // BEAM: width, length
DECLARE_REX_FUNC(sub_824D3EA8);   // QUAD: width, second width, height

REX_HOOK_RAW(sub_824D53C8) {
  const Sized sized(ctx, base, {72u, 76u, 92u}, 3u);
  __imp__sub_824D53C8(ctx, base);
}

REX_HOOK_RAW(sub_824D0490) {
  const Sized sized(ctx, base, {80u, 84u, 0u}, 2u);
  __imp__sub_824D0490(ctx, base);
}

REX_HOOK_RAW(sub_824D3EA8) {
  const Sized sized(ctx, base, {72u, 76u, 100u}, 3u);
  __imp__sub_824D3EA8(ctx, base);
}

DECLARE_REX_FUNC(sub_824EFA78);   // PARTICLESOPT: r3 = the layer's own model, r5 = the drawing state

REX_HOOK_RAW(sub_824EFA78) {
  const uint32_t model = ctx.r3.u32, state = ctx.r5.u32;
  const float size = g_sparks < 0.0f ? g_size : g_sparks;
  const uint32_t instance = state != 0u ? REX_LOAD_U32(state + kStateInstance) : 0u;
  const bool mine = model != 0u && instance != 0u && MineChild(instance);
  if (!mine) ++g_sparks_others;
  if (mine && size == 0.0f) { ++g_sparks_out; return; }
  if (!mine || size == 1.0f || !(size > 0.0f)) {
    if (!Touched(model)) { __imp__sub_824EFA78(ctx, base); return; }
    std::lock_guard<std::recursive_mutex> lock(g_spark_mu);
    __imp__sub_824EFA78(ctx, base);
    return;
  }
  std::lock_guard<std::recursive_mutex> lock(g_spark_mu);
  if (!Touch(model)) { __imp__sub_824EFA78(ctx, base); return; }
  uint32_t was[kSparkCount];
  for (uint32_t i = 0; i < kSparkCount; ++i) {
    was[i] = REX_LOAD_U32(model + kSparkFloats[i]);
    float f;
    std::memcpy(&f, &was[i], sizeof(f));
    f *= size;
    uint32_t scaled;
    std::memcpy(&scaled, &f, sizeof(scaled));
    REX_STORE_U32(model + kSparkFloats[i], scaled);
  }
  __imp__sub_824EFA78(ctx, base);
  for (uint32_t i = 0; i < kSparkCount; ++i) REX_STORE_U32(model + kSparkFloats[i], was[i]);
  ++g_sparks_sized;
}
