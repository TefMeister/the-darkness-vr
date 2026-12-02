// The Darkness VR: the hand reload's rules, pure logic (2026-11-30, DRK-015). vr_hand_reload.cpp feeds it; tests/reload/
// covers it.
//
// Tefa 2026-11-30 (answers 8 and 9): the magazine comes from the LEFT HIP with the left grip; an empty closed hand is
// fine until there is a magazine model. The rules of 2026-10-31 (every game with hand-racked guns): the slide locks back
// only after the LAST round is fired, so only then is a rack due after the new magazine; a rack any other time is
// cosmetic; a semi-automatic throws its casing at the shot.
//
// The Darkness's pistols are the SWAP kind (no magazines in the game's data; an empty pistol is thrown away and a spare
// drawn) [measured 2026-11-30]. So here: the game never sees the last round go (the shot hook keeps it: "empty" is
// ours), the trigger is held back while empty or while a rack is due, a magazine is handed to the left hand only while
// a spare pistol is carried, and a magazine pushed home asks the game for its own swap (a fresh full pistol).
#pragma once

namespace dkrl {

class Reload {
 public:
  // The shot hook: this shot would take the last round (the game was told 0 rounds were used).
  void ShotWouldEmpty() { empty_ = true; }
  // The left grip squeezed at the left hip. True = a magazine is now in the left hand.
  bool TakeMagazine(bool spare_carried);
  // The left grip let go while holding one (not seated): it is dropped.
  void DropMagazine() { magazine_ = false; }
  // The hand pushed a magazine home in the well. True = the game is to be asked for its swap.
  bool Seat();
  // A full rack by hand.
  void Rack() { rack_due_ = false; }
  // The weapon in the right hand changed to another kind (holster): its own state starts clean.
  void WeaponChanged();

  bool HoldFire() const { return empty_ || rack_due_; }
  bool Empty() const { return empty_; }
  bool RackDue() const { return rack_due_; }
  bool MagazineInHand() const { return magazine_; }
  // 2026-12-02, the magazine SEEN (vr_gun_model.cpp): one sits in the gun until a new one is taken from the hip (the
  // old one drops out then; an eject of its own, Village's B, is a later job) and again once the new one is home.
  // Only the look: the rounds are the game's and stay where they were.
  bool MagazineInGun() const { return gun_magazine_; }
  // Counts up by one each time the old magazine drops out of the gun (the drawing starts its fall on a change).
  unsigned Drops() const { return drops_; }
  // The game thread takes the swap request once.
  bool TakeSwapRequest();
  // Whether the gun was empty (its held-back round not to be counted) when the magazine went home.
  bool WasEmptyAtSeat() const { return was_empty_at_seat_; }

 private:
  bool empty_ = false;
  bool rack_due_ = false;
  bool magazine_ = false;
  bool swap_ = false;
  bool was_empty_at_seat_ = false;
  bool gun_magazine_ = true;
  unsigned drops_ = 0;
};

}  // namespace dkrl
