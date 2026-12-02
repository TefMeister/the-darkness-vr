// The Darkness VR: the hand reload in the game (2026-11-30, DRK-015). See vr_hand_reload.cpp.
#pragma once

#include <cstdint>

namespace dkreload {

void RegisterVars();
// The game thread (the holster readout): the item in the right hand, its number (+ 320), how many more of that number
// with rounds in them inventory 0 holds (the spare pistols), and the fullest of them (0 = none).
void NoteHeld(uint32_t item, uint32_t number, int spares, uint32_t spare_item);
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
// The trigger is held back: the last round held, or a rack due.
bool HoldFire();
// 2026-12-02, what is SEEN (vr_gun_model.cpp, vr_gun_parts.cpp): the slide is locked back (the same two states);
// a magazine sits in the gun; how many old magazines have dropped out so far; one is in the left hand.
bool SlideLocked();
void Look(bool* magazine_in_gun, unsigned* drops, bool* magazine_in_hand);

}  // namespace dkreload
