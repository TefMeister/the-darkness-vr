// SDK patch 26 (The Darkness VR, 2027-01-01, DRK-073): the card's own time, per pass.
//
// The pass ledger (patch 23) says how long the DRAWING THREAD spent on each pass. That is the
// processor's time. This keeps the list of time stamps the GRAPHICS CARD itself takes on its own
// queue while a ledger is recorded: one where a pass starts, one where it ends, one at each resolve,
// one at each swap. The time between two stamps is what the card spent on what lies between them.
//
// Nothing here knows a graphics API or a game: the command processor asks for a slot number per
// stamp and puts a Direct3D time-stamp query with that number into its command list; when the card
// has answered, it hands the answers back and gets the file's text. So all of it runs in a number
// test. The sums are done by dev-archive/build-scripts/dk_card.py.
//
// Kinds of stamp:
//   F  a swap: frame `frame` begins here (the last one of a recording carries the frame count)
//   B  pass `seq` of frame `frame` begins, or carries on in a new command list
//   E  that pass stops (its layout changed, a resolve came, or the command list ended)
//   R  resolve `seq` begins; it lasts until the next stamp
#ifndef REX_GRAPHICS_DK_CARD_TIMES_H_
#define REX_GRAPHICS_DK_CARD_TIMES_H_

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace rex::graphics {

class DkCardTimes {
 public:
  // One query slot per stamp. A stamp that would pass this is counted, not taken.
  static constexpr uint32_t kCapacity = 32768;

  // 0 off; 1 only the swaps (what a frame costs the card as a whole, and the measure of what the
  // other stamps cost); 2 every pass and resolve too.
  static constexpr uint32_t kModeOff = 0;
  static constexpr uint32_t kModeFrames = 1;
  static constexpr uint32_t kModePasses = 2;

  struct Stamp {
    char kind = 'F';
    uint32_t frame = 0;
    uint32_t seq = 0;
    uint64_t submission = 0;  // which hand-over to the card the stamp went in
  };

  void Begin(uint32_t mode) {
    stamps_.clear();
    dropped_ = 0;
    mode_ = mode > kModePasses ? kModePasses : mode;
  }
  void End() { mode_ = kModeOff; }
  uint32_t mode() const { return mode_; }
  uint32_t count() const { return uint32_t(stamps_.size()); }
  uint32_t dropped() const { return dropped_; }
  const std::vector<Stamp>& stamps() const { return stamps_; }

  // The slot for a new stamp, or -1 when none is to be taken (off, not wanted in this mode, full).
  int Add(char kind, uint32_t frame, uint32_t seq, uint64_t submission) {
    if (mode_ == kModeOff || (mode_ == kModeFrames && kind != 'F')) {
      return -1;
    }
    if (stamps_.size() >= kCapacity) {
      ++dropped_;
      return -1;
    }
    Stamp stamp;
    stamp.kind = kind;
    stamp.frame = frame;
    stamp.seq = seq;
    stamp.submission = submission;
    stamps_.push_back(stamp);
    return int(stamps_.size() - 1);
  }

  // The file. `ticks` holds the card's answer for every slot, `frequency` its ticks per second.
  std::string ToText(const uint64_t* ticks, uint64_t frequency, const char* note) const {
    std::string out;
    char line[256];
    auto add = [&](int length) {
      if (length > 0) {
        out.append(line, size_t(length) < sizeof(line) ? size_t(length) : sizeof(line) - 1);
      }
    };
    add(std::snprintf(line, sizeof(line), "# dk card times v1\t%s\n", note ? note : ""));
    add(std::snprintf(line, sizeof(line), "# frequency\t%llu\n", (unsigned long long)frequency));
    add(std::snprintf(line, sizeof(line), "# mode\t%u\n", mode_));
    add(std::snprintf(line, sizeof(line), "# dropped\t%u\n", dropped_));
    out += "# S\tslot\tkind\tframe\tseq\tsubmission\tticks\n";
    for (size_t i = 0; i < stamps_.size(); ++i) {
      const Stamp& s = stamps_[i];
      add(std::snprintf(line, sizeof(line), "S\t%u\t%c\t%u\t%u\t%llu\t%llu\n", unsigned(i), s.kind,
                        s.frame, s.seq, (unsigned long long)s.submission,
                        (unsigned long long)ticks[i]));
    }
    return out;
  }

 private:
  std::vector<Stamp> stamps_;
  uint32_t dropped_ = 0;
  uint32_t mode_ = kModeOff;
};

}  // namespace rex::graphics

#endif  // REX_GRAPHICS_DK_CARD_TIMES_H_
