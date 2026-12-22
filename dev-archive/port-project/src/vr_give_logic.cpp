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
    // 2026-12-22 (DRK-027): the guns never reached, by the names the server registry (Content\Registry\Sv.xcr) has
    // for them [measured 2026-12-22, static]. Each draws only in a level whose archives hold its model: the .50 and
    // the SO2 in the New York levels (NY3_Mansion has both), the Mauser and the WW1 rifle in the Otherworld (OW1_Trench).
    "weapon_gun_50cal",          // 15 the .50 pistol
    "weapon_SO2",                // 16 the SO2 pistol
    "weapon_ww1_gun_mauser_01",  // 17 the Mauser pistol (Otherworld)
    "weapon_ww1_rifle_01",       // 18 the WW1 rifle (Otherworld)
    "weapon_smg_silenced",       // 19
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
    seen_ms_.push_back(0);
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
  // 2026-12-03 (b075): only on its own character's tick; 2026-12-22: the first name that is this character's, whatever
  // waits ahead of it for another
  for (size_t i = static_cast<size_t>(at_); i < names_.size(); ++i) {
    const uint32_t target = targets_[i];
    if (target == 0u || target == key) {
      *out = names_[i];
      Drop(i);
      last_ms_ = now_ms;
      return true;
    }
    if (seen_ms_[i] == 0) seen_ms_[i] = now_ms;
    else if (now_ms - seen_ms_[i] > kStaleMs) { Drop(i); --i; }
  }
  return false;
}

void Queue::Drop(size_t i) {
  names_.erase(names_.begin() + static_cast<long long>(i));
  targets_.erase(targets_.begin() + static_cast<long long>(i));
  seen_ms_.erase(seen_ms_.begin() + static_cast<long long>(i));
}

void Queue::Clear() {
  names_.clear();
  targets_.clear();
  seen_ms_.clear();
  at_ = 0;
}

}  // namespace dkgive
