// See vr_reload_logic.h.
#include "vr_reload_logic.h"

namespace dkrl {

bool Reload::TakeMagazine(bool spare_carried) {
  if (!magazine_ && spare_carried) {
    magazine_ = true;
    if (gun_magazine_) {          // the old one drops out of the gun as the new one is taken
      gun_magazine_ = false;
      ++drops_;
    }
  }
  return magazine_;
}

bool Reload::Seat() {
  if (!magazine_) return false;   // an empty hand pushed into the well: nothing
  magazine_ = false;
  gun_magazine_ = true;
  swap_ = true;
  was_empty_at_seat_ = empty_;
  if (empty_) rack_due_ = true;   // the slide was locked back: the new magazine needs a rack
  empty_ = false;
  return true;
}

void Reload::WeaponChanged() {
  empty_ = false;
  rack_due_ = false;
  swap_ = false;
  gun_magazine_ = true;
}

bool Reload::TakeSwapRequest() {
  const bool s = swap_;
  swap_ = false;
  return s;
}

}  // namespace dkrl
