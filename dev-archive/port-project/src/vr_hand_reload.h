// The Darkness VR: the hand reload in the game (2026-11-30, DRK-015). See vr_hand_reload.cpp.
#pragma once

#include <cstdint>

namespace dkreload {

void RegisterVars();
// The game thread (the holster readout): the item in the right hand, its number (+ 320), how many more of that number
// with rounds in them inventory 0 holds (the spare pistols), and the fullest of them (0 = none).
// spare_keeps (2026-12-26, DRK-066): rounds the spare item never gives away (1 for the hidden left gun)
void NoteHeld(uint32_t item, uint32_t number, int spares, uint32_t spare_item, int spare_keeps = 0);
// The game thread, every character tick: a magazine pushed home takes its rounds out of the spare.
void GameTick(uint8_t* base);
// The pad thread: the left grip's rising edge with the left hand at the left hip; the left grip let go.
void LeftGripAtHip();
void LeftGripReleased();
// The hand hook (vr_one_gun.cpp): a magazine pushed home in the well; a full rack.
void Seated();
void Racked();
// A magazine is in the left hand (then only the well can catch the hand).
bool MagazineInHand();
// 2026-12-26 (DRK-069): what the left hand holds is loose ammunition for a rounds gun (shells, a clip): it goes in the
// moment the hand reaches the loading zone (vr_one_gun.cpp calls Seated), with no docking there.
bool LooseAmmoInHand();
// 2026-12-28 (DRK-069): how many rounds the ammunition in the left hand puts into the gun (what is seen in the palm).
int GoesIn();
// The trigger is held back: the last round held, or a rack due.
bool HoldFire();
// 2026-12-02, what is SEEN (vr_gun_model.cpp, vr_gun_parts.cpp): the slide is locked back (the same two states);
// a magazine sits in the gun; how many old magazines have dropped out so far; one is in the left hand.
bool SlideLocked();
// 2026-12-03 (DRK-025, Tefa: "have B eject the mag. no LG docked, it falls on the floor, hand docked on the bottom of
// the mag + B ejects it into Jackies palm"):
// B is the eject's while the pistol is in the right hand (reload.eject on): the game then gets no B.
bool EjectOwnsB();
// The pad thread, every read: B held (only while EjectOwnsB). Its press asks for an eject.
void NoteB(bool down);
// The hand thread (vr_one_gun.cpp, after the zones): an eject asked for? Then it decides whether the left hand catches
// it and answers with EjectDecided; the game thread does the rest on its next tick.
bool TakeEjectAsk();
void EjectDecided(bool catch_it, float well_dist);
void Look(bool* magazine_in_gun, unsigned* drops, bool* magazine_in_hand);

}  // namespace dkreload
