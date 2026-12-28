// See vr_shot_clock_logic.h: the shot's clock, the recoil kick's keys and FIRE held on a frame, the rules (DRK-039).
#include "vr_shot_clock_logic.h"

#include <algorithm>
#include <cmath>

#include "vr_json_mini.h"

namespace dkkick {
namespace {

constexpr float kDegToRad = 0.01745329252f;
constexpr int kBack = 1, kUp = 2;            // vr_gun_parts.h's rows: right, back, up
// Village's built-in: out in two frames, back by frame ten
const Keys kBuiltIn = {{0, 0, 0, 0}, {2, 2.5f, 0.6f, 7.0f}, {10, 0, 0, 0}};
// a self-loading gun's slide: back in two frames, a frame there, home by the sixth
struct SlideKey { float frame, share; };
constexpr SlideKey kSlide[] = {{0, 0}, {2, 1}, {3, 1}, {6, 0}};

float Clamp(float v, float lim) { return std::clamp(v, -lim, lim); }

}  // namespace

bool Parse(const std::string& text, Guns* out) {
  dkjson::Val v;
  if (!dkjson::Parse(text, &v) || v.kind != dkjson::Val::OBJ) return false;
  Guns fresh;
  for (const auto& [name, entry] : v.obj) {
    const dkjson::Val* keys = entry.get("keys");
    if (keys == nullptr || keys->kind != dkjson::Val::ARR) continue;
    Keys list;
    for (const auto& k : keys->arr) {
      if (k.kind != dkjson::Val::ARR || k.arr.size() < 4) continue;
      bool ok = true;
      for (int i = 0; i < 4; ++i) ok = ok && k.arr[i].kind == dkjson::Val::NUM && std::isfinite(k.arr[i].n);
      if (!ok) continue;
      list.push_back({std::max(0.0f, static_cast<float>(k.arr[0].n)), Clamp(static_cast<float>(k.arr[1].n), kBackMax),
                      Clamp(static_cast<float>(k.arr[2].n), kUpMax), Clamp(static_cast<float>(k.arr[3].n), kPitchMax)});
    }
    std::stable_sort(list.begin(), list.end(), [](const Key& a, const Key& b) { return a.frame < b.frame; });
    if (!list.empty()) fresh[name] = std::move(list);
  }
  *out = std::move(fresh);
  return true;
}

const Keys& KeysFor(const Guns& guns, unsigned gun) {
  if (auto it = guns.find(std::to_string(gun)); it != guns.end()) return it->second;
  if (auto it = guns.find("default"); it != guns.end()) return it->second;
  return kBuiltIn;
}

Kick At(const Keys& keys, float frame) {
  if (keys.empty() || frame < keys.front().frame) return {};
  if (frame == keys.front().frame) return {keys.front().back, keys.front().up, keys.front().pitch};
  for (size_t i = 1; i < keys.size(); ++i) {
    if (frame > keys[i].frame) continue;
    const Key &a = keys[i - 1], &b = keys[i];
    const float t = b.frame > a.frame ? (frame - a.frame) / (b.frame - a.frame) : 1.0f;
    return {a.back + (b.back - a.back) * t, a.up + (b.up - a.up) * t, a.pitch + (b.pitch - a.pitch) * t};
  }
  return {};                                 // past the last key: the gun is back
}

float Length(const Keys& keys) { return std::max(kFramesMin, (keys.empty() ? 0.0f : keys.back().frame) + kFramesAfter); }

float SlideShare(float frame) {
  constexpr int n = sizeof(kSlide) / sizeof(kSlide[0]);
  if (frame <= kSlide[0].frame || frame >= kSlide[n - 1].frame) return 0.0f;
  for (int i = 1; i < n; ++i)
    if (frame <= kSlide[i].frame)
      return kSlide[i - 1].share + (kSlide[i].share - kSlide[i - 1].share) * (frame - kSlide[i - 1].frame) / (kSlide[i].frame - kSlide[i - 1].frame);
  return 0.0f;
}

const char* StateName(int s) { return s == kArmed ? "armed" : s == kHeld ? "held" : s == kSlow ? "slow" : "idle"; }

void Clock::Say(const Said& s, double now_s) {
  const bool again = s.fire && (!said_.fire || s.seq != said_.seq);
  if (held_ && (!s.fire || again)) {         // LET GO (or FIRE again): the shot runs out from the frame it stood on
    held_ = false;
    rate_ = 1.0f;
    t0_ = now_s - static_cast<double>(last_frame_ / kFps);
    carry_ = {};
  }
  if (again) armed_ = true;
  if (!s.fire) {
    armed_ = false;
    if (slow_) {                             // the slow run goes on at full speed from where it is
      slow_ = false;
      rate_ = 1.0f;
      t0_ = now_s - static_cast<double>(last_frame_ / kFps);
    }
  }
  said_ = s;
}

void Clock::Shot(double now_s, unsigned gun) {
  if (gun == 0u || (in_shot_ && gun == gun_ && (held_ || slow_))) return;   // the shot looked at stays; more rounds do not restart it
  carry_ = in_shot_ && gun == gun_ ? last_ : Kick{};
  in_shot_ = true;
  gun_ = gun;
  t0_ = now_s;
  last_frame_ = 0.0f;
  rate_ = 1.0f;
  held_ = slow_ = false;
  if (armed_) {
    armed_ = false;
    if (said_.slow > 0.0f && said_.slow < 100.0f) {
      slow_ = true;
      rate_ = said_.slow * 0.01f;
    } else {
      held_ = true;
      carry_ = {};
    }
  }
}

Now Clock::Step(double now_s, unsigned gun, const Keys& keys) {
  Now n;
  n.frames = Length(keys);
  if (in_shot_ && gun != gun_) in_shot_ = held_ = slow_ = false;   // put away or swapped: the shot is over, a hold too
  if (in_shot_) {
    float frame = held_ ? std::clamp(said_.frame, 0.0f, n.frames) : static_cast<float>((now_s - t0_) * kFps * rate_);
    if (frame < 0.0f) frame = 0.0f;
    if (!held_ && frame >= n.frames) {
      in_shot_ = slow_ = false;
    } else {
      n.in_shot = true;
      n.frame = last_frame_ = frame;
      n.kick = At(keys, frame);
      const float rest = held_ ? 0.0f : std::max(0.0f, 1.0f - frame / kCarryFrames);
      n.kick.back += carry_.back * rest;
      n.kick.up += carry_.up * rest;
      n.kick.pitch += carry_.pitch * rest;
      n.slide = SlideShare(frame);
    }
  }
  if (!in_shot_) carry_ = {};
  last_ = n.kick;
  n.state = held_ ? kHeld : slow_ ? kSlow : armed_ ? kArmed : kIdle;
  return n;
}

void Turn(const Kick& k, float ax[3][3]) {
  if (k.pitch == 0.0f) return;
  // muzzle up: the muzzle (minus back) goes toward up, as vr_gun_aim.cpp's pitch
  const float a = k.pitch * kDegToRad, c = std::cos(a), s = std::sin(a);
  for (int i = 0; i < 3; ++i) {
    const float b = ax[kBack][i], u = ax[kUp][i];
    ax[kBack][i] = c * b - s * u;
    ax[kUp][i] = c * u + s * b;
  }
}

void Lay(const Kick& k, float units_per_cm, Pose* p) {
  for (int i = 0; i < 3; ++i) p->pt[i] += units_per_cm * (k.back * p->ax[kBack][i] + k.up * p->ax[kUp][i]);
  Turn(k, p->ax);
}

void UndoDir(const Pose& aimed, const Pose& kicked, float d[3]) {
  float out[3] = {0, 0, 0};
  for (int k = 0; k < 3; ++k) {
    const float along = d[0] * kicked.ax[k][0] + d[1] * kicked.ax[k][1] + d[2] * kicked.ax[k][2];
    for (int i = 0; i < 3; ++i) out[i] += along * aimed.ax[k][i];
  }
  for (int i = 0; i < 3; ++i) d[i] = out[i];
}

void UndoPoint(const Pose& aimed, const Pose& kicked, float p[3]) {
  float d[3];
  for (int i = 0; i < 3; ++i) d[i] = p[i] - kicked.pt[i];
  UndoDir(aimed, kicked, d);
  for (int i = 0; i < 3; ++i) p[i] = aimed.pt[i] + d[i];
}

}  // namespace dkkick
