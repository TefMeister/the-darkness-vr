// The Darkness VR: a side picture drawn once per eye pair (2026-12-27, DRK-073 stage 1). Pure logic, no SDK;
// vr_mono.cpp feeds it, tests/mono/ covers it.
//
// WHAT THE PASS LEDGER SHOWED [measured 2026-12-27, NY3_Mansion, pretend headset, SDK patch 23]: every frame the game
// first draws the whole scene into a small picture (a 512 x 512 viewport in the same 1280-wide surface as the real view,
// so the surface pitch does not tell them apart: the water's mirror image, resolved into a texture
// the water's draws read), then the real view. The small picture is 56 % of a frame's draws in daylight (4,961 of 8,811)
// and 51 % in the dark (2,935 of 5,745), and it is drawn again for the second eye, from a camera 6 cm to the side.
//
// THE RULE: the second eye's frame of an INTACT pair leaves that picture out: the first eye's stays in the texture.
// Intact = the packet played just before this one was the first eye of the same pair (its game sequence number is one
// lower). After a dropped or repeated frame the second eye draws everything itself, so a stale picture is never older
// than one eye.
// What it costs: both eyes see the same mirror picture, so what is mirrored has no depth of its own in the water (it
// lies at the picture's distance). A switch, so it can be judged worn.
#pragma once

#include <cstdint>

namespace dkmono {

struct Settings {
  bool on = false;
  uint32_t size = (512u << 16) | 512u;   // the side picture's viewport, (width << 16) | height, guest pixels (0 = nothing is left out)
  // 2026-12-27 (b113): the side picture is also 51 to 56 % of the FIRST eye's draws. every = 2 draws it for every second
  // pair only (3 = every third ...); in between both eyes read the picture of an earlier pair, so what is mirrored
  // moves at half the rate and trails a turn of the head by one pair. 1 = every pair (b112).
  int every = 1;
};

class Pairs {
 public:
  // The main thread, when a packet starts to play: its eye (0 first, 1 second, < 0 none: a filler or a loading screen)
  // and its game sequence number. A packet played twice (the game's extra pass) is one packet. Returns the viewport size
  // the frame leaves out (0 = none).
  uint32_t Play(int eye, uint32_t seq, const Settings& s) {
    if (!have_ || seq != cur_seq_ || eye != cur_eye_) {
      prev_eye_ = have_ ? cur_eye_ : -1;
      prev_seq_ = cur_seq_;
      cur_eye_ = eye;
      cur_seq_ = seq;
      have_ = true;
      if (eye < 0) {
        drawn_ = false;                     // a filler or a loading screen: the picture kept is not trusted after it
      } else if (eye == 0) {
        // the first eye: drawn in full unless a picture is kept and this pair is one of the pairs in between
        ++pairs_;
        first_skips_ = s.on && s.every > 1 && drawn_ && pairs_ % static_cast<uint32_t>(s.every) != 0u;
        if (!first_skips_) drawn_ = true;
      }
    }
    if (!s.on) return 0u;
    if (cur_eye_ == 0) return first_skips_ ? s.size : 0u;
    const bool intact = cur_eye_ == 1 && prev_eye_ == 0 && prev_seq_ + 1u == cur_seq_;
    return intact && drawn_ ? s.size : 0u;
  }

 private:
  bool have_ = false;
  bool drawn_ = false;                      // a side picture drawn by a full first-eye frame is in the texture
  bool first_skips_ = false;                // the first eye at hand leaves it out too (every > 1)
  uint32_t pairs_ = 0;
  int cur_eye_ = -1, prev_eye_ = -1;
  uint32_t cur_seq_ = 0, prev_seq_ = 0;
};

// THE GAME'S SIDE (2026-12-27, DRK-073, port b114). The drawing layer only skips the side picture's draws; the game's
// own thread still walks the scene for it and writes its draws into the packet. The game builds every side view in one
// function (sub_825E5BC8: per visible side view a copy of the main view, the scene drawn through it, a resolve into
// the view's texture) [inferred-static 2026-12-27]. Leaving that call out is the game's own "no side view in sight"
// path; the view kept and the texture kept are the first eye's, and the water reads both.
// The rule is the same as Pairs', asked on the game thread when a packet is FILLED:
//   - the second eye leaves the side views out when the packet filled just before it (sequence number one lower) was
//     a first eye that built them, or left them out by this rule;
//   - with every > 1 the first eye of the pairs in between leaves them out too;
//   - never unless a packet with side views built has been PLAYED since the last filler or loading screen (live), so
//     a texture nothing was ever drawn into is not read.
class Builds {
 public:
  // Before the game builds a packet's side views. The function may run more than once for one packet (one call per
  // scene): the answer is made once per packet. Returns true = leave the side views out.
  bool Skip(int eye, uint32_t seq, bool live, const Settings& s) {
    if (!have_ || seq != cur_seq_) {
      const bool prev_first_ok = have_ && cur_seq_ + 1u == seq && cur_eye_ == 0 && (cur_built_ || cur_skip_);
      have_ = true;
      cur_seq_ = seq;
      cur_eye_ = eye;
      cur_built_ = false;
      cur_skip_ = false;
      if (eye == 0) ++pairs_;
      if (s.on && live) {
        if (eye == 0) cur_skip_ = s.every > 1 && pairs_ % static_cast<uint32_t>(s.every) != 0u;
        else if (eye == 1) cur_skip_ = prev_first_ok;
      }
    }
    return cur_skip_;
  }
  // After the game's own function ran for this packet: did it build at least one side view.
  void Built(uint32_t seq, bool any) {
    if (have_ && seq == cur_seq_ && any) cur_built_ = true;
  }

 private:
  bool have_ = false, cur_built_ = false, cur_skip_ = false;
  int cur_eye_ = -1;
  uint32_t cur_seq_ = 0, pairs_ = 0;
};

// Which packets had side views built, for the main thread's "live": one slot per sequence number.
constexpr uint32_t kBuiltSlots = 64u;

// The table the drawing thread reads: one slot per frame, by the number of swaps issued before it.
// tag = ((index + 1) << 8) | 1 once written; a slot is reused kSlots frames later.
constexpr uint64_t kSlots = 1024u;
inline uint64_t Tag(uint64_t index) { return ((index + 1u) << 8) | 1u; }

}  // namespace dkmono
