// The Darkness VR: every campaign gun, its grip zones on its own model (2026-12-07, DRK-027). Pure logic, no SDK;
// vr_gun_model.cpp tells which gun is drawn in the right hand and where its model sits, vr_one_gun.cpp puts the zones
// on it; tests/gun_table/ covers it.
//
// Tefa 2026-12-07: "can you work through The Darkness weapons and two handing, and adding grip zones to every gun?
// again taking inspiration from re8".
//
// WHAT RE8 (Visceral Village) DOES, and is done here the same way: every place the left hand can take hold is a zone
// riding the GUN (a sphere round one of the gun's own parts, moved by an offset), not a spot in the air beside the right
// hand; each gun has only the zones it has parts for (Tefa 2026-10-30: "fewer zones per gun"): long guns a front grip,
// pump shotguns the pump as their front grip (2026-11-01: "the pump is the shotgun's front handle"), revolvers a grip
// handle and no magazine; and zones.json can switch any zone on or off per gun ("on").
//
// WHERE THE NUMBERS COME FROM [measured 2026-12-07, static]: each gun's model file read out of the game's archives
// (staging/the-darkness-vr/gun-model-2026-12-07/survey.py and slices.py, the way gun_1911.xmd was read on 2026-12-02):
// its skeleton (bone count, pivots: how a gun is told apart while it is drawn) and, per bone, where its points are. The
// model's own space: +x along the barrel to the muzzle, +z up, y the side; world units (about inches). The origin sits
// at the top of the pistol grip on every gun (the handle hangs below it, the barrel runs ahead of it). Which part is
// what is read from its shape [inferred-static]: the pump is the part on the tube under the barrel that only slides,
// the magazine the part hanging under the receiver, the cocking handle the small part on the side.
//
// THE PISTOLS (2026-12-07, Tefa: "switch to village way please"): no front grip, the left hand holds the magazine, as
// on Village. Their slide and magazine keep the zones Tefa wore and tuned around the right hand (2026-11-30: the front grip 6 cm down and 3 cm
// right): `hand_space`, the old dkparts spots, nothing moves for them. Every other gun's zones are placed on its model
// and carried to the right hand by where the game draws that model (Rel below), so a zone sits on the part whatever the
// gun's length.
//
// LIVE = the zone takes the hand and does its job now. A zone that is placed but not live is shown to the Grip Zones
// window and Enhanced VR Presence (to be seen and tuned) but never takes the hand: its job (a pump stroke, a bolt, a
// rifle magazine) is the next step, gun by gun, as on Village. The front grip of every gun is live (two hands on a long
// gun, the support hand on the rest).
#pragma once

#include <cstdint>

namespace dkgt {

constexpr int kZones = 3;                     // the dkparts zones: 0 "grip" (front grip), 1 "part" (slide / pump / bolt), 2 "well"
constexpr int kMaxNodes = 16;                 // the most bones a gun here has is 14 (the revolvers)

enum Kind : int { kUnknown = 0, kPistol, kRevolver, kBoltPistol, kSmg, kPumpShotgun, kDrumShotgun, kRifle, kBoltRifle };
const char* KindName(int kind);

struct ZoneDef {
  bool on;            // the gun has this zone at all (shown, tunable)
  bool live;          // it takes the hand now
  float at[3];        // where, in the model's own space (x along the barrel, y side, z up), world units
  float r;            // its reach, world units (a hand_space gun: r > 0 = `at` is its own spot around the right hand, {right, back, up})
  const char* label;  // what the part is on this gun ("front grip", "pump", "bolt", ...)
};

// 2026-12-23 (DRK-039 / DRK-027, port b093): the gun's own moving parts, as bones of its skeleton. vr_gun_model.cpp draws
// them moved; vr_one_gun.cpp takes the magazine's way out for the hand that pulls it.
struct Parts {
  int rack;                   // what the hand pulls back along the barrel: slide, handle, bolt or pump (-1 = none)
  int magazine;               // the magazine or drum that comes out (-1 = none, or fixed to the gun)
  float mag_down[3];          // the magazine's way out, the model's own space
  float mag_len;              // that far and it is clear of the gun: its own length, world units
  int round_first = -1;       // 2026-12-28 (DRK-069): its loose rounds are bones of its own model (the revolver), from this one ...
  int rounds = 0;             // ... this many
};

// 2026-12-26 (DRK-069, Tefa: "each of the guns in the game can be manually reloaded, has a mag in the pouch and the
// racking works"): HOW A GUN IS LOADED BY HAND.
//   kLoadMagazine  B ejects its magazine (or drum); a fresh one comes from the left hip with the left grip and is pushed home
//                  in the well zone.
//   kLoadRounds    nothing comes out of the gun. Loose ammunition (shells, a clip, a handful of rounds) comes from the left
//                  hip and goes in the moment the hand reaches the loading zone: no docking there (Tefa 2026-12-25, shotguns:
//                  "ammo in the loading zone = the animation finishes"). B stays the game's own reload.
// A gun shot dry wants a rack after it only when it has a part the hand can rack (RackLive).
enum Load : int { kLoadNone = 0, kLoadMagazine = 1, kLoadRounds = 2 };

struct Gun {
  const char* file;           // the model file in models\weapons\ (the reader's name for it)
  const char* name;           // in plain words
  Kind kind;
  int nodes;                  // its skeleton's bone count
  int pivot_bone[2];          // two bones whose pivots tell it apart (-1 = none)
  float pivot[2][3];
  bool hand_space;            // the old spots around the right hand (the pistols), not placed on the model
  ZoneDef zone[kZones];
  float fore_x[2];            // a long gun's fore-end along x: the left hand may hold it anywhere between (0, 0 = not long)
  Parts parts;
  Load load;                  // how the hand loads it (kLoadNone = the game's own reload)
  const char* ammo;           // what comes from the hip, in plain words
};

int Count();
// Is this gun loaded by OUR hand reload (vr_hand_reload.cpp: the last round held back, ammunition from the hip, a rack)?
// 2026-12-23 (b094): the three magazine pistols. 2026-12-26 (b107, DRK-069): every gun of the table.
bool HandLoaded(int gun);
Load LoadOf(int gun);                         // kLoadNone outside the table
// The hand can rack it: its slide / handle / bolt zone takes the hand, or it is a pump gun whose pump does.
bool RackLive(int gun);
bool PumpRacks(int gun);                      // the rack is a stroke of the pump (the front grip)
const Gun& At(int i);
// Which gun a drawn skeleton is: its bone count and every bone's pivot (pivots[b] for b < nodes). -1 = none of them.
int Find(int nodes, const float pivots[][3]);

// 2026-12-28 (DRK-039, DRK-093): THE SLIDE / BOLT / HANDLE ON A SHOT, as the GAME's own fire animation moves it: how far back
// (world units, along -x) on each of the PORT'S frames (vr_shot_clock.h: 1/60 s after the port hears the shot). Read by the reader out of each gun's animation graph
// and sequence file [measured from the files; the peaks 1.53 / 2.25 / 2.13 against 1.53 / 2.24 / 2.11 seen live]:
// engine-research, the timings' game half. The game draws this by itself on every shot; the port needs it to HOLD a frame.
// The game is already 1 to 4 frames into it when the port hears the shot: each curve carries that lead [verified-live
// 2026-12-28, pretend headset, build-scripts/dk_slide_trace.py, 4 to 8 shots a gun; the .50, SO2 and SMG twice].
// 0 = this gun's rack part does not move on a shot (the combat shotgun's pump, the revolver) or is not in the files read.
float FireBack(int gun, float frame);
float FireFrames(int gun);                    // the port's frame it is home again; 0 = no curve
bool FireIsOurs(int gun);                     // the Mauser: its files were not read, so the port moves the bolt by its own old curve

// WHERE THE MODEL SITS IN THE RIGHT HAND. The game's item matrix (16 floats: rows 0..2 = the model's x, y, z axes in
// the world, row 3 = its origin; a model point p lands at p * M) and the right controller the hands were placed from
// (its point and its axes as rows {right, back, up}, vr_gun_parts.h) give the model's place in the controller's own
// axes. The gun is held still in the hand, so this is the same from frame to frame: it is averaged (blend) and kept.
struct Rel {
  int samples = 0;
  float rot[3][3] = {};       // rot[k][a] = the model's axis a along the controller's axis k
  float t[3] = {};            // the model's origin in the controller's axes
  float scale = 1.0f;         // the item matrix's axis length (1 = no scaling; logged)
};
constexpr float kRelBlend = 0.1f;             // each new sample's share once the first is in
constexpr float kRelFar = 14.0f;              // an origin further than this from the right grip (about 35 cm) is not a gun in the hand
constexpr float kRelBarrel = 0.6f;            // the barrel (model +x) must point at least this much along -back
void Learn(Rel* rel, const float item[16], const float right_pt[3], const float right_ax[3][3]);
bool Sane(const Rel& rel);                    // the learned place fits a gun held in the right hand
// a model point in the controller's axes {right, back, up} (the dkparts spot)
void ToHand(const Rel& rel, const float model_pt[3], float spot[3]);
// a long gun's fore-end range in the controller's "back" coordinate (back_min = furthest ahead), at the grip zone's
// side and height; false = not a long gun
bool ForeRange(const Gun& g, const Rel& rel, float* back_min, float* back_max);

// 2026-12-07 late (DRK-027, port b080): THE GUN'S OWN HAND POSE. Measured live [verified-live 2026-12-07, simulator]:
// with the empty hands' pose (the hand poser's slot 0, which every gun has used), the game draws the pistol and the SMG
// with their barrels 28 degrees to the right of the controller's barrel line (and rolled), the shotguns and rifles
// 34-35 degrees: the game holds a gun with the wrist turned. The hand's rows are O * C (vr_hand_pose.cpp: O = the hand
// in the controller's axes, C = the controller's axes in the world), the gun's are A * hand (A = the game's own hold),
// so rel's rows (rot transposed) are A * O_used. The pose that lays the gun's barrel along the controller's line
// (model +x along -back, model +z along up, model +y to the left: kAligned, the model's axes are a mirror set) is
// O' = O_used * rot * kAligned = A^T * kAligned (the same whatever slot 0 holds).
constexpr float kAligned[3][3] = {{0.0f, -1.0f, 0.0f}, {-1.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 1.0f}};
void LineUp(const Rel& rel, const float o_used[3][3], float o_out[3][3]);

}  // namespace dkgt
