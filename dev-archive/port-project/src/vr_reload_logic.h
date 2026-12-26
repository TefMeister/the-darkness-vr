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
//
// 2026-12-03 (DRK-025, Tefa: "have B eject the mag. no LG docked, it falls on the floor, hand docked on the bottom of
// the mag + B ejects it into Jackies palm"). The shared gun rules (PREFERENCES.md, "how hand-racked guns behave",
// 2026-10-31): a magazine keeps its own rounds; pulling one from a gun that still has rounds leaves one in the
// chamber, which can be fired with the magazine out; then the slide locks back and the next magazine needs a rack.
// The rounds stay in the game's ONE count (item + 396): a magazine out of the gun is ours to know about, the count is
// not split. The chamber round fired with the magazine out is a real shot (the game counts it); after it the trigger
// is held. A magazine dropped to the floor leaves its rounds in the count (Village's "the non-spent bullets will still
// be in my inventory", 2026-10-25): the next magazine from the hip is topped up from them first.
#pragma once

namespace dkrl {

class Reload {
 public:
  // The shot hook: this shot would take the last round (the game was told 0 rounds were used, so its count now holds
  // one round that is not really there: "held back").
  void ShotWouldEmpty() { empty_ = true; held_round_ = true; chamber_ = false; }
  // The shot hook: a shot the game counted normally. With the magazine out it was the chamber round: the slide locks.
  void Shot();
  // B (DRK-025): the magazine comes out of the gun. `counted` = the gun's rounds as the game counts them now;
  // `catch_it` = the left hand takes it (else it falls). Returns kNoMagazine when none is in the gun.
  enum EjectResult { kNoMagazine = 0, kFell = 1, kToHand = 2 };
  EjectResult Eject(int counted, bool catch_it);
  // The left grip squeezed at the left hip. True = a magazine is now in the left hand.
  // drops_old (2026-12-26, DRK-069): the magazine in the gun drops out as the new one is taken (a magazine gun); false =
  // the gun keeps what is in it (shells, a clip, loose rounds: nothing comes out of such a gun).
  bool TakeMagazine(bool spare_carried, bool drops_old = true);
  // The left grip let go while holding one (not seated): it is dropped.
  void DropMagazine();
  // The hand pushed a magazine home in the well. True = it went in. A fresh one (from the hip) asks the game thread for
  // its fill (TakeSwapRequest); the gun's own one, put back, keeps its rounds and asks for nothing.
  // rack_live (2026-12-26): the hand can rack this gun; one that cannot (a revolver) owes no rack after an empty reload.
  bool Seat(bool rack_live = true);
  // A full rack by hand.
  void Rack() { rack_due_ = false; }
  // The weapon in the right hand changed to another kind (holster): its own state starts clean.
  void WeaponChanged();

  // Held: empty, a rack due, or the magazine out and the chamber already fired.
  bool HoldFire() const { return empty_ || rack_due_ || (!gun_magazine_ && !chamber_); }
  bool Empty() const { return empty_; }
  bool HeldRound() const { return held_round_; }   // the game's count holds one round that is not really there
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
  // Whether the game's count held one held-back round (not to be counted) when a fresh magazine went home.
  bool HeldRoundAtSeat() const { return held_round_at_seat_; }
  // DRK-025: the magazine in the left hand is the gun's own (ejected into the palm), and the rounds it holds.
  bool OwnMagazineInHand() const { return magazine_ && own_; }
  int OwnRounds() const { return own_rounds_; }
  // A round in the chamber while the magazine is out.
  bool Chambered() const { return chamber_; }

 private:
  bool empty_ = false;
  bool rack_due_ = false;
  bool magazine_ = false;
  bool swap_ = false;
  bool held_round_ = false;          // the game's count holds one held-back round
  bool held_round_at_seat_ = false;
  bool chamber_ = true;              // with the magazine out: a round still in the chamber
  bool own_ = false;                 // the magazine in the left hand is the gun's own
  int own_rounds_ = 0;
  bool gun_magazine_ = true;
  unsigned drops_ = 0;
};

}  // namespace dkrl
