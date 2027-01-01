// The Darkness VR: one gun in the right hand, and the left hand docks on it with the left grip (vr_one_gun.cpp),
// 2026-11-29, DRK-004.
#pragma once

#include <cstdint>

namespace dkgun {

// Registers the gun.* and dock.* bridge variables; safe to call more than once (the bridge's start calls it).
void RegisterVars();
// gun.one (DK_VR_ONE_GUN, default 1): the player's left-hand gun is not drawn and never fired.
bool OneGunOn();
// The pad read hands over the controllers' raw buttons (SDK patch 11): the left grip is 0x0100.
void NotePad(uint32_t raw_buttons);
// 2026-11-30: and the left trigger (0..1): it closes the docked hand on the slide or in the magazine well.
void NoteLeftTrigger(float value);
// 2026-12-11 (DRK-039): the right trigger, 0..1 (the Hand poses tab's "trigger pulled" spot for the right hand)
void NoteRightTrigger(float value);
float RightTrigger();
// 2026-12-11 (DRK-039): a zone's spot on the gun as the last dock step used it: world units along the right
// controller's rows {right, back, up}, its reach, and the world units a metre. False = this gun has no such zone.
bool ZoneSpot(int zone, float spot_units[3], float* reach_units, float* units_per_metre);
// The hand hook hands over the ClientData of every hand-IK object of the player's kind it meets.
void NotePlayerKind(uint32_t client_data);
// The hand hook, once per feed of a player's object with both controllers known (axes as rows X, Y, F in the world):
// while docked, left_pt is moved to the dock spot on the gun. True = docked.
// gun_held = a gun is out AND both controllers are seen; serial = the controller reading's number (dkxr::HandSample).
bool DockStep(bool gun_held, uint32_t serial, const float right_pt[3], const float right_ax[3][3], const float left_ax[3][3], float left_pt[3]);
// The rotation hook: the axes the left hand takes while docked (riding with the gun). False = not docked.
// 2026-12-28 (vr_shot_clock.cpp): is this held-item record the drawn player's RIGHT-hand gun?
bool IsRightRecord(uint8_t* base, uint32_t record);
bool IsPlayersRecord(uint8_t* base, uint32_t record);   // either hand's
bool DockAxes(float out[3][3]);
// 2026-12-11 (DRK-039, Enhanced VR Presence's Grip zones rows; PORTING.md step 9): THE APP HOLDS THE LEFT HAND ON A ZONE.
// zone = dkparts::kGrip / kSlide / kWell, or dkparts::kNone = the hand is its controller's again; lg = the app says the
// left grip is held. While a zone is held and a gun is out, DockStep takes the zone's middle (as its last solve placed
// it) for the left controller's place, and the app's grip beside the real one: the dock's own rules then run on that
// hand exactly as on a worn one (the same swap as Village's puppet.h). vr_evp_link.cpp sets it from evp.json and
// clears it when the app is gone.
void AppHold(int zone, bool lg);
int AppHoldZone();   // the zone held now, or dkparts::kNone
// 2026-12-22 (DRK-039 "Moves"; vr_part_move_logic.h; the same words as Visceral RE8's partmove.h): A GUN'S MOVING PART
// PLAYED FRAME BY FRAME WITH THE HAND KEYED ALONG IT. Three tracks are kept for the gun in hand, read from the app's
// tracks.json by vr_evp_link.cpp:
//   kMoveRack  "rack"      the slide's row ("part") on a gun with one, or the front grip's row on a pump gun: 0 = at
//                          rest, 1 = fully pulled; the hand rides the part back along the barrel
//   kMoveMag   "mag-pull"  the well's row on a magazine pistol: 0 = seated, 1 = one magazine length down the handle;
//                          the hand rides it, and the pistol's own magazine is drawn there
//   kMoveSaid  any other move the app names with its hand on a zone (its "hold-<row>" keys: the hand's place and
//              turn on a part that does not move)
// AppMove: which of them the app plays now (-1 = none) and its step. While the app's hand is on that move's zone the
// part is pulled step / steps of its travel and the hand gets the keys' place and turn at that frame. In play, a real
// pull of the slide (LG + LT) reads the same keys by how far it is pulled. No keys = nothing added, as before.
// The app's move never touches the rounds.
enum Move { kMoveRack = 0, kMoveMag = 1, kMoveSaid = 2, kMoveTracks = 3 };
constexpr const char* kMoveRackName = "rack";
constexpr const char* kMoveMagName = "mag-pull";
void AppMove(int which, float step);
void SetTrack(int which, const void* dkmove_track);   // a dkmove::Track (vr_part_move_logic.h), copied
struct PartNow {
  bool rack_row_part;      // the "part" row has the rack move on the gun in hand
  bool rack_row_grip;      // the "grip" row has it (a pump)
  bool mag_row_well;       // the "well" row has the magazine's pull
  const char* rack_title;  // "Slide rack", "Pump action", "Bolt rack"
  const char* joint;       // what the part is, for the app's status line ("" = no part is pulled now)
  bool ok;                 // a part is pulled by someone now
  float p;                 // how far, 0..1
  int by;                  // 0 nobody, 1 the app, 2 the hand
  int which;               // the move in use (-1 = none)
  int zone;                // the zone that move's hand is on (dkparts::Zone, -1 = none)
  float step;
  int steps;
};
void PartGet(PartNow* out);
// 2026-12-22 (DRK-039, the fingers per key): the key frames of a move's track, rounded to whole frames, at most max.
int TrackKeys(int which, int* at, int max);
// 2026-12-03 (DRK-024, a long gun in both hands, vr_two_hand_logic.h). The holster readout hands over the right
// hand's item (its vtable = its class, its + 328 class number, its + 320 number; 0 = none).
void NoteHeldItem(uint32_t vtable, uint32_t cls, uint32_t number);
// The hand hook, before the dock: with a long gun docked on its front grip, the right controller's axes turned so the
// barrel points at the left controller. True = out holds them (and the rotation hook gets them from TwoHandAxes).
bool TwoHandAim(const float right_pt[3], const float right_ax[3][3], const float left_pt[3], float out[3][3]);
bool TwoHandAxes(float out[3][3]);


// ---- the Grip Zones window's link (vr_zones_link.cpp) ----
// The dock's zones (dkparts::Zone: 0 "grip" front grip, 1 "part" slide, 2 "well" magazine well) in metres and the
// window's meaning: +x = to the gun's LEFT, y = up (out of the right controller's top), z = forward (where it points),
// r = how near the left controller must be to dock.
struct ZoneNow {
  float x_m, y_m, z_m, r_m;
  float hand_m;      // the left controller's distance from the spot at the last hand solve
  uint32_t gun;      // the model in the right hand's held-item record (0 = no gun out)
  bool docked;       // docked on THIS zone
  // 2026-12-07 (DRK-027, vr_gun_table.h): the gun in hand has this zone at all (an unknown gun: every zone, as before),
  // and what the part is on it ("pump", "bolt", ...; "" = the zone's old name)
  bool on;
  const char* label;
};
void ZoneGet(int zone, ZoneNow* out);
void ZoneBuiltIn(int zone, ZoneNow* out);             // the port's own numbers (what RESET in the window gives)
void ZoneSet(int zone, float x_m, float y_m, float z_m, float r_m);
// 2026-12-07 (DRK-027): whether those numbers are the gun's OWN in zones.json (its number's entry) or only "default" /
// built in, and the gun's "on" for the zone there (true when the file says nothing). A gun placed on its model
// (vr_gun_table.h) takes its own entry's numbers, and the model's place otherwise ("default" is the pistols' spots).
void ZoneOwn(int zone, bool own_spot, bool own_r, bool on);
// 2026-12-07 (DRK-027): the right controller as the last hand solve placed the gun from (its point and axes as rows
// {right, back, up}, the two-hand turn included). False = none in the last kHandFreshMs, or it was moving (then a draw
// a frame later would not match it).
bool LastHandFrame(float pt[3], float ax[3][3]);
// 2026-12-28 (DRK-039): the same, moving or not: where the last solve put the right hand's gun (for things that ride it
// in the same frame, vr_spheres.cpp; learning the gun's place in the hand needs the still one above)
bool HandFrameNow(float pt[3], float ax[3][3]);
// 2027-01-01 (DRK-039, Enhanced VR Presence step E; vr_zone_shapes_logic.h): A ZONE SHAPED WITH NODES, AND THE GRIP ANIMATION
// ZONE. vr_zones_link.cpp reads a row's two shapes out of zones.json and hands them over (a dkshape::Row, copied; a row
// with neither = "not shaped": the reach, as before).
//   the grip zone with nodes     "is the left controller inside" asks the shape (vr_gun_parts.h In::shaped); the dock, its
//                                middle and the nearest-zone rule are as they were
//   the grip animation zone      a FREE left hand inside a row's animation zone (about the middle of the row's part: the
//                                slide's / the pump's own place on the model, whatever the grip zone was tuned to; a row with
//                                no part or no such zone: its grip zone) is `depth` of the way in, 0 at the edge .. 1 at the
//                                middle. The row's move "near-<row>" in tracks.json is read at depth x its steps and shifts
//                                and turns the drawn hand (no keys: nothing moves), and the fingers take
//                                "<gun> @ ready at <spot> @ <frame>" (vr_gun_poses.cpp). This is Village's HAND APPROACH.
//   the app's HAND APPROACH      evp.json "zone" + "move": "near-<row>" + "step" + "near_dir": the app's hand stands on the
//                                line from the shape's edge to its middle and the slider walks it in (AppNear).
void ZoneShapes(int zone, const void* dkshape_row);
struct ShapeNow {
  int nodes;         // the grip zone's nodes (1 = the plain sphere)
  bool anim;         // the row has a grip animation zone
  bool onpart;       // the row rides a moving part (the slide's row; a pump's front grip)
  float at_m[3];     // where the row stands, the file's axes (left, up, forward), metres: from its part's middle when it
                     // rides one, else from the right hand
};
void ShapeGet(int zone, ShapeNow* out);
constexpr int kMoveNear = 3;                 // PartNow::which while a hand comes onto a row (no part is pulled: ok = false)
constexpr const char* kMoveNearPrefix = "near-";
void SetNearTrack(int zone, const void* dkmove_track);   // the row's "near-<row>" track of the gun in hand, copied
void AppNear(bool on, const float dir_file[3]);          // the app plays its zone's approach from that side (AppMove's step is its frame)
int NearKeys(int zone, int* at, int max);                // that track's key frames
struct NearNow {
  int zone;          // the row the left hand is coming onto (dkparts::Zone), -1 = none
  int by;            // 0 nobody, 1 the app's hand, 2 the real hand
  bool keyed;        // that row has a "near-<row>" move (two keys or more)
  float depth;       // 0 at the edge .. 1 at the middle
};
void NearGet(NearNow* out);
// The hand hook hands over its world units per metre (ik.scale) and the right hand's gun (record A's model).
void NoteHand(float units_per_metre, uint32_t right_gun_model);

}  // namespace dkgun

namespace dkzones {
void Start();   // starts the Grip Zones link's file thread; safe to call more than once
}

namespace dkevp {
void Start();   // 2026-12-06: Enhanced VR Presence's link (vr_evp_link.cpp): the fly camera, evp_state.json; safe to call more than once
}
