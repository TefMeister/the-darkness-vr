// The Darkness VR: Enhanced VR Presence's Timings tab on the port, the rules (2026-12-28, DRK-039): A SHOT'S CLOCK, THE
// RECOIL KICK read on it, FIRE HELD on a frame. Pure logic, no SDK; vr_shot_clock.cpp feeds it, tests/shot_clock/ covers it.
//
// Tefa, 2026-12-06 (for Village): "a FIRE animation button and slider for the shooting animation with all guns ... same for
// recoil kick, to make sure that hands ride the gun all the way through the recoil animation". 2026-12-28: "please work on
// bringing full functionality of EVP to the darkness"; on the kick: "only the gun as in village" (the shot's line stays).
//
// IN VILLAGE a shot's frames are the gun's own firing clip. HERE they are a clock of ours, in the GAME's time (it slows down
// itself on some kills): a frame is 1/60 s after the shot left (kFps), up to Length() frames.
// THE FILE is Village's kick.json: {"default": {"keys": [[frame, back_cm, up_cm, muzzle_up_deg], ...]}, "3046": {...}};
// a gun with keys of its own uses them whole, else "default", else the built-in; straight lines from key to key; past the
// last key the gun is back.
// THE WORDS (evp.json): "fire" + "fire_seq" (a new number = armed for the next shot), "fire_frame" (the frame to hold),
// "fire_slow" (percent; 0 = hold). Said back: idle / armed / held / slow.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace dkkick {

constexpr float kFps = 60.0f;
constexpr float kFramesMin = 20.0f;          // a shot's length when its keys end sooner
constexpr float kFramesAfter = 2.0f;         // the app's slider stops two frames before the end (its FireLast): the last key stays in reach
constexpr float kBackMax = 15.0f, kUpMax = 10.0f, kPitchMax = 45.0f;   // cm, cm, degrees: the app's own ends
constexpr float kCarryFrames = 2.0f;         // a shot fired while the last one's kick still shows: that rest fades over this many

struct Key { float frame, back, up, pitch; };          // cm back, cm up, degrees muzzle up
struct Kick { float back = 0.0f, up = 0.0f, pitch = 0.0f; };
using Keys = std::vector<Key>;
using Guns = std::map<std::string, Keys>;              // "default", "<gun number>"

bool Parse(const std::string& text, Guns* out);        // false = not a whole object (half-written): keep the last good one
const Keys& KeysFor(const Guns& guns, unsigned gun);
Kick At(const Keys& keys, float frame);
float Length(const Keys& keys, float slide_frames = 0.0f);   // frames; slide_frames = the gun's own slide is home (dkgt::FireFrames)

enum State : int { kIdle = 0, kArmed, kHeld, kSlow };
const char* StateName(int s);

// whole = the whole game is slowed for PLAY SLOW, and now_s with it: the clock itself keeps its pace then
struct Said { bool fire = false; double seq = 0.0; float frame = 0.0f, slow = 0.0f; bool whole = false; };
struct Now {
  int state = kIdle;
  bool in_shot = false;        // a shot's frames run or are held
  float frame = 0.0f, frames = 0.0f;
  Kick kick;
};

class Clock {
 public:
  void Say(const Said& s, double now_s);               // the app's words, every poll (the app gone = Said{})
  void Shot(double now_s, unsigned gun);               // a shot of the player's left the gun
  // once a hand sample; gun = the one in the right hand (0 = none)
  Now Step(double now_s, unsigned gun, const Keys& keys, float slide_frames = 0.0f);

 private:
  Said said_;
  bool armed_ = false, held_ = false, slow_ = false, in_shot_ = false;
  double t0_ = 0.0;
  float rate_ = 1.0f, last_frame_ = 0.0f;
  unsigned gun_ = 0;
  Kick carry_, last_;
};

// The kick laid on the gun: the right controller's point and axes (rows right, back, up: vr_gun_parts.h) moved in place, the
// turn about the grip. units_per_cm: world units a centimetre.
struct Pose { float pt[3]; float ax[3][3]; };
void Lay(const Kick& k, float units_per_cm, Pose* p);
void Turn(const Kick& k, float ax[3][3]);              // the axes alone
// A place / a direction on the kicked gun, taken back to where it is on the gun as aimed.
void UndoPoint(const Pose& aimed, const Pose& kicked, float p[3]);
void UndoDir(const Pose& aimed, const Pose& kicked, float d[3]);

}  // namespace dkkick
