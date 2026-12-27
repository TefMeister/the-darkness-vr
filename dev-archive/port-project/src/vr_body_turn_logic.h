// The Darkness VR: Jackie's body follows the headset (2026-12-07, DRK-028). Pure logic, no SDK; vr_body_turn.cpp feeds
// it; tests/body_turn/ covers it.
//
// Tefa 2026-12-07: "can you look at body turning with the hmd, re8 again is a good example of what you have done, that
// bit of lag and dead zones, side step as well"; and "body turns with the right stick in the game though, only when
// turning around physically it doesn't". (Asked first on the b035 wear, 2026-11-28: "the body turns with the head like
// RE8".)
//
// VISCERAL VILLAGE'S RECIPE (its note 2026-11-26b, each number worn and chosen by Tefa there):
//   TURN: the body stays put while the head is within a dead zone of 25 degrees ("this is really good now!"); past it
//         the body turns all the way to the head with a small lag, 0.18 s. Walking follows the head.
//   STEP: the body is not moved while the neck (9 cm behind the eyes) is within 12 cm of where the body stands; past
//         it, with the left stick at rest, the stick is pushed toward the headset at 0.18 ("that is great"; 0.5 "a dash
//         almost", 0.3 "still too fast"), so the game walks him with its own steps and collision; it stops within 6 cm
//         and gives up after 1.5 s.
//
// HOW IT IS DONE HERE: the game's own turn (the right stick, which already turns Jackie's body) is given a push of our
// own, the way ctl.level already steers the game's pitch. Whatever the game turns while no player stick turn is in it
// is added to `turned` (degrees, right +), and the headset's room is turned back by the same amount before the game
// sees the head and the controllers (vr_xr_head.cpp), so the picture, the hands and walking stay exactly where they
// were while the body turns under them. The step pushes the left stick; the spot the body stands on (the anchor, in
// the room) moves by as far as Jackie really went.
#pragma once

namespace dkbt {

struct Settings {
  // 2026-12-27 (DRK-082), Tefa: "the darkness snakes must turn with view more quickly while walking, but when standing
  // still, i want to be able to have a better look at them, so standing still doesn't turn the body before it's past 70
  // degrees". The snakes sit on the body, so they turn when the body does. Standing: dead_deg and lag_s. Walking (the
  // player's left stick): walk_dead_deg and walk_lag_s.
  float dead_deg = 60.0f;        // standing still: the head may be this far off the body before the body turns (25 until b115, Village's;
                                 // 70 in b115, worn: "the angle is just a little too wide i think, let's try 60 next time")
  float lag_s = 0.18f;           // then the body turns at (head off body) / lag_s degrees a second (Village)
  float walk_dead_deg = 8.0f;    // walking: the body follows the head almost at once (first value, not worn)
  float walk_lag_s = 0.08f;      // and faster (first value, not worn)
  float stop_deg = 2.0f;         // closer than this: the turn has caught up
  float rate_full = 180.0f;      // the game's turn at a full stick, degrees a second (learned while turning)
  float stick_min = 0.35f;       // a turn push is never smaller: 0.26 left the body 8 degrees short, the game's own
                                 // stick dead zone swallowed it [measured 2026-12-07, simulator, b082]
  float stick_max = 1.0f;
  float count_s = 0.5f;          // the game's turn is counted as ours this long after our push stops (the turn eases out)
  float jump_deg = 30.0f;        // a change of the game's yaw bigger than this in one frame is a load or a cut, not a turn
  float gsign = 1.0f;            // +1: the game's yaw (atan2(forward x, forward y)) grows when Jackie turns right
  float rsign = 1.0f;            // +1: the right stick to the right turns him right
  bool step = true;              // the room step on
  float neck_m = 0.09f;          // the neck sits this far behind the eyes (Village)
  float free_m = 0.12f;          // the neck may be this far from the anchor before a step (Village)
  float stop_m = 0.06f;          // a step stops this close (Village)
  float push = 0.4f;             // the left stick's push for a step. Village's 0.18 is inside this game's stick dead zone
                                 // (Jackie did not move; 0.3 crept and gave up; 0.4 arrived in ~0.6 s) [measured 2026-12-07, b082]
  float give_up_s = 1.5f;        // a step that has not arrived by then gives up and the anchor comes to the neck
  float units_per_m = 39.37f;    // the game's world units a metre (ik.scale)
  float teleport_units = 50.0f;  // a move of the game's camera bigger than this in one frame is not a step
};

struct In {
  float dt;                  // seconds since the last Step
  bool in_level;             // a level is drawn (menus, loads: nothing is done)
  float game_yaw_deg;        // the game's camera yaw before the head turns it: atan2(forward x, forward y) in degrees
  float game_pos[3];         // the game's camera position (world units)
  float fwd[2], right[2];    // the game camera's flat forward and right in the world (x, y), unit length
  bool head_ok;
  float head_off_deg;        // the head's turn off the body (right +): the turned-back head's own yaw
  float neck[2];             // the neck in the room as the headset gives it (x, z, metres; OpenXR: -z forward)
  bool user_turn;            // the player's right stick is turning
  bool user_walk;            // the player's left stick is walking
};

struct Out {
  float rx = 0.0f;           // the right stick's turn push (0 = none)
  float lx = 0.0f, ly = 0.0f;   // the left stick's step push, along the body's right / forward
  bool following = false, stepping = false;
};

class Body {
 public:
  Out Step(const In& in, const Settings& s);
  float Turned() const { return turned_; }   // degrees, right +: how far the room is turned back
  float Rate() const { return rate_; }       // the learned turn rate at full stick (0 = not learned yet)
  float StepOff() const { return step_off_; }   // the neck's distance from the anchor, metres
  void Reset();

 private:
  bool have_prev_ = false;
  float prev_yaw_ = 0.0f, prev_pos_[3] = {};
  float turned_ = 0.0f;
  float since_push_ = 1e9f;
  float last_rx_ = 0.0f;
  bool following_ = false;
  float rate_ = 0.0f;
  bool have_anchor_ = false;
  float anchor_[2] = {};
  bool stepping_ = false;
  float step_t_ = 0.0f, step_off_ = 0.0f;
};

// Room vectors and the room's turn-back: a turn of `turned_deg` (right +) is undone by turning the room about its up
// (+y) by +turned_deg (OpenXR: a turn about +y by a positive angle turns -z forward to the LEFT).
void RoomTurn(float turned_deg, const float in[2], float out[2]);       // (x, z) by +turned about +y
void RoomTurnBack(float turned_deg, const float in[2], float out[2]);   // the opposite
float Wrap(float deg);   // to -180 .. 180

}  // namespace dkbt
