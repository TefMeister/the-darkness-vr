// The Darkness VR: a pump gun racked by a stroke of its pump (2026-12-26, DRK-069; the plan's fault 4: "the combat
// shotgun has no rack"). Pure logic, no SDK; vr_one_gun.cpp feeds it; tests/pump/ covers it.
//
// The pump IS the shotgun's front grip (Tefa 2026-11-01), and the left hand docked there slides along the fore-end and
// aims the gun. So the stroke is read from the hands themselves: with the left grip docked on the pump and the LEFT
// TRIGGER closing the hand (the slide's own rule: LG docks, LT closes), how much nearer the left controller has come to
// the right one along the barrel since the trigger closed. Pulled back kRackShare of the travel and then let go, or
// pushed forward again under kHomeShare = one rack (the same shares as the slide, vr_gun_parts.h).
#pragma once

namespace dkpump {

constexpr float kRackShare = 0.8f;
constexpr float kHomeShare = 0.2f;

class Pump {
 public:
  // on = docked on the pump with the hand closed; back = the left controller along the barrel from the right one
  // (+ = toward the player); travel = the stroke's length. True = a rack ended on this sample.
  bool Step(bool on, float back, float travel) {
    bool racked = false;
    if (!on || travel <= 0.0f) {
      racked = closed_ && armed_;          // let go while pulled back: it springs home
      closed_ = false;
      armed_ = false;
      pulled_ = 0.0f;
      return racked;
    }
    if (!closed_) {
      closed_ = true;
      from_ = back;
      armed_ = false;
    }
    float p = back - from_;
    if (p < 0.0f) { from_ = back; p = 0.0f; }   // pushed further forward than where it closed: the stroke starts there
    if (p > travel) p = travel;
    pulled_ = p;
    if (p >= kRackShare * travel) armed_ = true;
    if (armed_ && p <= kHomeShare * travel) {
      racked = true;
      armed_ = false;
    }
    return racked;
  }
  float pulled() const { return pulled_; }   // how far the pump is back now, 0 .. travel
  bool closed() const { return closed_; }

 private:
  bool closed_ = false, armed_ = false;
  float from_ = 0.0f, pulled_ = 0.0f;
};

}  // namespace dkpump
