// The Darkness VR: a test switch that puts items into Jackie's inventory by template name (2026-12-03, DRK-024).
// Pure logic, no SDK: which names a request means, and the pace they are handed over at. vr_give.cpp calls the
// game with them; tests/give/ covers this file.
//
// Testing only, never shipped switched on (the standing "unlock everything first" rule): off unless DK_GIVE is set
// or a give.* value is written through the bridge.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace dkgive {

// The item templates of `Content/Gui/CubeWnd.xcr` (INGAME_ITEM) and the two the game's own giveall names
// [measured 2026-12-03, static]. 1-based for the bridge (give.item); the first kLongGuns are in every story level's
// `_Common.XDF` [measured 2026-12-03, note section 5], the rest may be missing from a level.
constexpr int kLongGuns = 5;
int Count();
const char* Name(int index_from_1);   // nullptr outside 1 .. Count()

// A request as text -> template names, in order, no doubles:
//   "long"            the five long guns every story level has
//   "all"             the whole table
//   "3"               the table's third name
//   "weapon_SMG"      a name as it is (letters, digits and '_' only, 1 .. 63 long; anything else is dropped)
//   "long,9,weapon_x" any mix, separated by commas or spaces
std::vector<std::string> Parse(const std::string& text);

// True for a name the game may be handed: 1 .. 63 of [A-Za-z0-9_].
bool SafeName(const std::string& name);

// 2026-12-03 (b074): DK_GIVE once per key (vr_give.cpp: the character's RPG object, its inventories). The first run
// of b073 queued 4654 names: two player characters (Jackie and the game's drawn copy) take turns at the tick, and
// "a character other than the last one" read every turn as new. Remembers the newest kOnceKeys keys; 0 never counts.
constexpr int kOnceKeys = 16;
class Once {
 public:
  bool First(uint32_t key);   // true the first time this key is met (since the last Clear)
  void Clear() { keys_.clear(); }
  const std::vector<uint32_t>& Keys() const { return keys_; }

 private:
  std::vector<uint32_t> keys_;
};

// A safety net: a queue never holds more than this many names (the whole table twice over).
constexpr int kMaxWaiting = 28;

// One name per `gap_ms`, never before `not_before_ms`: the game gets a tick between two items.
// 2026-12-03 (b075): each name may carry its TARGET (a key, as Once): it is handed over only on a tick of that key.
// The b074 run gave the 10 names to whichever of the two Jackies ticked next, so each got half; the game draws the
// one and plays the other, so both get the whole list. Target 0 = any tick (the live give.* before b075, the tests).
constexpr int64_t kStaleMs = 5000;

class Queue {
 public:
  void Push(const std::vector<std::string>& names, uint32_t target = 0u);
  void HoldUntil(int64_t ms) { not_before_ms_ = ms; }
  // The next name when its time has come and this tick's key is its target; false = nothing now.
  // 2026-12-22 (port b089 run): a name for another character no longer holds the ones behind it back (the copy of
  // Jackie met at the level's start stopped ticking, and every later give.item waited behind its name for good); one
  // that has waited kStaleMs for a character that does not come is dropped.
  bool Next(int64_t now_ms, int64_t gap_ms, uint32_t key, std::string* out);
  bool Next(int64_t now_ms, int64_t gap_ms, std::string* out) { return Next(now_ms, gap_ms, 0u, out); }
  int Waiting() const { return static_cast<int>(names_.size()) - at_; }
  void Clear();

 private:
  void Drop(size_t i);
  std::vector<std::string> names_;
  std::vector<uint32_t> targets_;
  std::vector<int64_t> seen_ms_;   // when Next first met the entry (0 = not yet): one for a character that never ticks again is dropped
  int at_ = 0;
  int64_t last_ms_ = INT64_MIN / 2;
  int64_t not_before_ms_ = 0;
};

}  // namespace dkgive
