// The Darkness VR: which items a give request means, and their pace (2026-12-03, DRK-024). See vr_give_logic.h.
#include "vr_give_logic.h"

#include <cstdlib>

namespace dkgive {

namespace {

const char* const kTable[] = {
    "weapon_ShgCombat",    // 1  the five long guns of every story level
    "weapon_ShgRiot",      // 2
    "Weapon_Automatic",    // 3
    "weapon_SMG",          // 4
    "weapon_Tactical",     // 5
    "weapon_OW_Rifle_1",   // 6  the Otherworld's
    "weapon_OW_Rifle_2",   // 7
    "weapon_Revolver_01",  // 8
    "weapon_Revolver_02",  // 9
    "weapon_Revolver_03",  // 10
    "weapon_Ancient_1",    // 11 the two the game's own giveall hands out
    "weapon_Ancient_2",    // 12
    "weapon_Heligun",      // 13
    "weapon_nailgun",      // 14
};
constexpr int kCount = static_cast<int>(sizeof(kTable) / sizeof(kTable[0]));
constexpr size_t kMaxName = 63;

bool AllDigits(const std::string& s) {
  if (s.empty()) return false;
  for (char c : s) if (c < '0' || c > '9') return false;
  return true;
}

void Add(std::vector<std::string>* out, const std::string& name) {
  for (const std::string& have : *out) if (have == name) return;
  out->push_back(name);
}

}  // namespace

int Count() { return kCount; }

const char* Name(int i) { return (i >= 1 && i <= kCount) ? kTable[i - 1] : nullptr; }

bool SafeName(const std::string& name) {
  if (name.empty() || name.size() > kMaxName) return false;
  for (char c : name) {
    const bool ok = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
    if (!ok) return false;
  }
  return true;
}

std::vector<std::string> Parse(const std::string& text) {
  std::vector<std::string> out;
  size_t i = 0;
  while (i <= text.size()) {
    size_t j = i;
    while (j < text.size() && text[j] != ',' && text[j] != ' ' && text[j] != ';') ++j;
    const std::string word = text.substr(i, j - i);
    i = j + 1;
    if (word.empty()) continue;
    if (word == "long") {
      for (int k = 1; k <= kLongGuns; ++k) Add(&out, kTable[k - 1]);
    } else if (word == "all") {
      for (int k = 1; k <= kCount; ++k) Add(&out, kTable[k - 1]);
    } else if (AllDigits(word)) {
      if (word.size() <= 3) {
        const char* n = Name(std::atoi(word.c_str()));
        if (n != nullptr) Add(&out, n);
      }
    } else if (SafeName(word)) {
      Add(&out, word);
    }
  }
  return out;
}

void Queue::Push(const std::vector<std::string>& names, uint32_t target) {
  if (at_ >= static_cast<int>(names_.size())) Clear();
  for (const std::string& n : names) {
    if (Waiting() >= kMaxWaiting) break;   // 2026-12-03 (b074): the safety net
    names_.push_back(n);
    targets_.push_back(target);
  }
}

bool Once::First(uint32_t key) {
  if (key == 0u) return false;
  for (uint32_t k : keys_) if (k == key) return false;
  if (static_cast<int>(keys_.size()) >= kOnceKeys) keys_.erase(keys_.begin());
  keys_.push_back(key);
  return true;
}

bool Queue::Next(int64_t now_ms, int64_t gap_ms, uint32_t key, std::string* out) {
  if (at_ >= static_cast<int>(names_.size())) return false;
  if (now_ms < not_before_ms_ || now_ms - last_ms_ < gap_ms) return false;
  const uint32_t target = targets_[static_cast<size_t>(at_)];
  if (target != 0u && target != key) return false;   // 2026-12-03 (b075): only on its own character's tick
  *out = names_[static_cast<size_t>(at_)];
  ++at_;
  last_ms_ = now_ms;
  return true;
}

void Queue::Clear() {
  names_.clear();
  targets_.clear();
  at_ = 0;
}

}  // namespace dkgive
