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

// One name per `gap_ms`, never before `not_before_ms`: the game gets a tick between two items.
class Queue {
 public:
  void Push(const std::vector<std::string>& names);
  void HoldUntil(int64_t ms) { not_before_ms_ = ms; }
  // The next name when its time has come; false = nothing now.
  bool Next(int64_t now_ms, int64_t gap_ms, std::string* out);
  int Waiting() const { return static_cast<int>(names_.size()) - at_; }
  void Clear();

 private:
  std::vector<std::string> names_;
  int at_ = 0;
  int64_t last_ms_ = INT64_MIN / 2;
  int64_t not_before_ms_ = 0;
};

}  // namespace dkgive
