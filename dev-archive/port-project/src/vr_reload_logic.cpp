// See vr_reload_logic.h.
#include "vr_reload_logic.h"

namespace dkrl {

bool Reload::TakeMagazine(bool spare_carried, bool drops_old) {
  if (!magazine_ && spare_carried) {
    magazine_ = true;
    own_ = false;
    if (gun_magazine_ && drops_old) {          // the old one drops out of the gun as the new one is taken
      gun_magazine_ = false;
      chamber_ = !empty_ && !rack_due_;
      ++drops_;
    }
  }
  return magazine_;
}

void Reload::Shot() {
  if (gun_magazine_) return;
  chamber_ = false;               // the chamber round, fired with the magazine out
  empty_ = true;                  // the slide locks back
}

Reload::EjectResult Reload::Eject(int counted, bool catch_it) {
  if (!gun_magazine_) return kNoMagazine;
  gun_magazine_ = false;
  chamber_ = !empty_ && !rack_due_;   // empty or a rack due: nothing in the chamber
  int in_mag = held_round_ ? 0 : counted - (chamber_ ? 1 : 0);
  if (in_mag < 0) in_mag = 0;
  if (catch_it && !magazine_) {
    magazine_ = true;
    own_ = true;
    own_rounds_ = in_mag;
    return kToHand;
  }
  ++drops_;                       // it falls; its rounds stay in the count
  return kFell;
}

void Reload::DropMagazine() {
  magazine_ = false;
  own_ = false;
}

bool Reload::Seat(bool rack_live) {
  if (!magazine_) return false;   // an empty hand pushed into the well: nothing
  magazine_ = false;
  gun_magazine_ = true;
  if (own_) {                     // the gun's own magazine back in: its rounds never left the count
    own_ = false;
    if (empty_ && own_rounds_ > 0) {   // the chamber was fired: rounds below it again, a rack is due
      empty_ = false;
      rack_due_ = rack_live;
    }
    chamber_ = true;
    return true;
  }
  swap_ = true;
  held_round_at_seat_ = held_round_;
  held_round_ = false;
  if (empty_) rack_due_ = rack_live;   // the slide was locked back: the new magazine needs a rack
  empty_ = false;
  chamber_ = true;
  return true;
}

void Reload::WeaponChanged() {
  empty_ = false;
  rack_due_ = false;
  swap_ = false;
  gun_magazine_ = true;
  chamber_ = true;
  held_round_ = false;
  own_ = false;
}

bool Reload::TakeSwapRequest() {
  const bool s = swap_;
  swap_ = false;
  return s;
}

}  // namespace dkrl
