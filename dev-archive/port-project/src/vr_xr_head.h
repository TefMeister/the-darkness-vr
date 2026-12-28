// The Darkness VR: the headset turns the game camera (DK_XR_HEAD=1), 2026-10-25. See vr_xr_head.cpp.
#pragma once

#include <cstdint>

namespace dkxr {

// True when DK_XR=1 (SDK patch 09 sends each pair to the headset) and DK_XR_HEAD=1.
bool HeadOn();

// No pair number known for this camera build (a filler packet, or eye by packet off).
constexpr uint32_t kNoPair = 0xFFFFFFFFu;

// Turns the camera's rows (forward, right, up; 3 floats each) by the head's rotation, in the camera's
// own frame. With a pair number (the SDK's: game sequence / (2 * DK_STEREO_PERIOD)) the head is
// sampled once per pair and both eyes use that sample; dk_xr_pair_sample then tells the SDK which
// sample the pair was drawn with (2026-10-28). Without one: sampled on first_eye, as before.
void TurnCamera(float fwd[3], float right[3], float up[3], bool first_eye, uint32_t pair);

// The newest view buffer, copied at every camera build (2026-10-28, for the hand hooks): the 16 floats
// of sub_823F9B00's output, +0 right, +16 screen-down, +32 forward, +48 position (dossier 6d).
void NoteView(uint8_t* base, uint32_t out);
// Copies the newest view buffer into rows[16]; false until the first camera build.
bool LastView(float rows[16]);
// The same before the lean was laid on (2026-12-28, DRK-095): the place the GAME looks from. For whose shot it is and which body
// is the player's; everything that turns the room into the world takes LastView.
void NoteGameView(uint8_t* base, uint32_t out);
bool LastGameView(float rows[16]);
// The lean of the head sample this pair is drawn with, metres right / up / forward in the body's axes; after TurnCamera.
void LeanOf(uint32_t pair, bool mirrored_too, float lean[3]);

// The motion controllers (SDK patch 10, rex_xr_sample_hands), taken with every head sample so both are
// for the same moment and in the same OpenXR local space (+X right, +Y up, -Z forward, metres).
struct HandSample {
  float head_q[4] = {0, 0, 0, 1};   // the head's orientation, x y z w
  float head_p[3] = {0, 0, 0};      // the head's position
  float grip[2][7] = {{0, 0, 0, 0, 0, 0, 1}, {0, 0, 0, 0, 0, 0, 1}};   // left, right: px py pz qx qy qz qw
  // 2026-12-01 (DRK-021): the pointing poses (rex_xr_hands_aim; the ray is each pose's -Z), valid with flags 0x100
  // (left) and 0x200 (right) when the SDK gave them for this very sample.
  float aim[2][7] = {{0, 0, 0, 0, 0, 0, 1}, {0, 0, 0, 0, 0, 0, 1}};
  uint32_t flags = 0;               // DK_XR_HAND_* bits from the SDK (0x02 left position, 0x20 right position)
  uint32_t serial = 0;              // counts samples; 0 = none yet
  float turned = 0.0f;              // how far all of it was turned back by the body's own turn, degrees (vr_body_turn.cpp)
};
// Copies the newest controller sample; false until the SDK has given one.
bool LastHands(HandSample* out);
// The same in the headset's own room, the turning back undone: for what the headset itself hangs in the room (the wheels).
bool LastHandsInRoom(HandSample* out);

// THE FLY CAMERA (2026-12-06, Enhanced VR Presence; vr_evp_link.cpp switches it). While on, everything in the game
// that reads the head (LastHands, the turned rows NoteView keeps) gets the head as it was when it went on; FlyView then
// moves the view buffer to the real, flying head, for the picture only. Called in the camera hook after NoteView.
void SetFly(bool on);
bool FlyNow();
void FlyView(uint8_t* base, uint32_t out, uint32_t pair);
void RegisterFlyVars();   // fly.scale, fly.cm

}  // namespace dkxr
