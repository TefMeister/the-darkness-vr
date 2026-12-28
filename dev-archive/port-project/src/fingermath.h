// fingermath.h -- rebuild 2 (2026-12-16, RE8-164 stage 1; design: modding-notes/2026-12-16d-finger-collision-design.md):
// EACH FINGER BONE AS ITS OWN SHAPE. No game call in here: plain numbers in, plain numbers out, so
// tests/fingertest.cpp runs the shipped sums with no game (tools/build.sh), as wallmath.h's are.
//
// Tefa, 2026-12-15: "each individual finger's joint has it's own collision with the rest of the body, weapons and the
// game world".
//
// THE SHAPES. Every shape is a TUBE WITH ROUND ENDS: a line from a to b and a radius (a ball is a tube with a == b).
//   a finger   three tubes: knuckle joint -> middle joint -> last joint -> the tip (the tip is not a joint: it is the
//              last bone carried on by TIP_K of its own length)
//   the palm   one tube from the wrist to the middle finger's knuckle
//   a forearm  one tube from the elbow to the wrist
// A hand is 5 fingers x 3 tubes + the palm + the forearm = 17 shapes.
// STAGE 1 ONLY MEASURES: for each finger of one hand, the smallest gap (surface to surface, metres; negative = inside)
// to any shape of the OTHER arm, and which shape that was. Nothing is pushed or bent here.
#pragma once
#include <cmath>

namespace vr8::fingermath {

struct V { float x, y, z; };
inline V operator+(V a, V b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V operator-(V a, V b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V operator*(V a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V a) { return std::sqrt(dot(a, a)); }

struct Tube { V a, b; float r; float air = 0.0f; bool sole_air = false; };   // air: the gap this shape keeps (2026-12-17, Tefa's question 13);
// sole_air (2026-12-19, RE8-199): this shape's air alone counts where a finger meets it (the gun: the finger rests ON the metal)

constexpr int FINGERS = 5, BONES = 3;            // index, middle, ring, little, thumb; knuckle, middle, tip bone
constexpr int SHAPES = FINGERS * BONES + 2;      // + the palm (15) + the forearm (16)
constexpr int PALM = FINGERS * BONES, FOREARM = PALM + 1;
constexpr float TIP_K = 0.8f;                    // the tip bone's length, in lengths of the bone before it

struct Sizes { float knuckle_r, middle_r, tip_r, thumb_r, palm_r, arm_r; };   // metres
// 2026-12-17 (RE8-164 stage 2, Tefa's question 13): each shape kind's own air, metres, the same order as Sizes. Where two
// shapes meet, the larger of their two airs is the gap a bent finger keeps (all equal = b249's one number).
struct Airs { float knuckle, middle, tip, thumb, palm, arm; };
// 2026-12-18 (RE8-179, Tefa: "i can basically make a finger out of these balls"): an arm also carries up to EXTRA_MAX
// ADDED zone spheres (handzones.json, placed in the app). They are more shapes of that arm: the OTHER arm's fingers are
// measured against them as against its own 17, numbered SHAPES, SHAPES + 1 ... A finger is never measured against its
// own arm, so added shapes overlapping inside one hand change nothing.
constexpr int EXTRA_MAX = 128;
struct Arm { Tube shape[SHAPES]; bool gone[FINGERS]; Tube extra[EXTRA_MAX]; int extras = 0; };   // gone: a finger that is not there (Ethan's left hand after the bite)
// the arm's shape number o: its own 17 first, then its added ones
inline const Tube& shape_at(const Arm& a, int o) { return o < SHAPES ? a.shape[o] : a.extra[o - SHAPES]; }
inline int shapes_of(const Arm& a) { return SHAPES + (a.extras < 0 ? 0 : a.extras > EXTRA_MAX ? EXTRA_MAX : a.extras); }
constexpr float GONE_M = 0.012f;                 // a finger whose two first bones together are shorter than this is not there
struct Gaps {
    float gap[FINGERS];       // the smallest gap of that finger to the other arm (negative = inside)
    int with[FINGERS];        // the other arm's shape it was measured to (0..16; 17 on: an added zone sphere)
    V at[FINGERS], normal[FINGERS];   // the point on the finger's own line nearest the other shape; the way out of it
    float air[FINGERS];       // the air kept there: the larger of the finger bone's and the other shape's (metres)
};

// the two points, one on each tube's middle line, that are nearest each other (Ericson, Real-Time Collision Detection 5.1.9)
inline void nearest_points(const Tube& p, const Tube& q, V& on_p, V& on_q) {
    const V d1 = p.b - p.a, d2 = q.b - q.a, r = p.a - q.a;
    const float a = dot(d1, d1), e = dot(d2, d2), f = dot(d2, r);
    float s = 0.0f, t = 0.0f;
    const float EPS = 1e-10f;
    auto clamp01 = [](float v) { return v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v; };
    if (a <= EPS && e <= EPS) { on_p = p.a; on_q = q.a; return; }
    if (a <= EPS) { t = clamp01(f / e); }
    else {
        const float c = dot(d1, r);
        if (e <= EPS) { s = clamp01(-c / a); }
        else {
            const float b = dot(d1, d2), denom = a * e - b * b;
            s = denom > EPS ? clamp01((b * f - c * e) / denom) : 0.0f;
            t = (b * s + f) / e;
            if (t < 0.0f) { t = 0.0f; s = clamp01(-c / a); }
            else if (t > 1.0f) { t = 1.0f; s = clamp01((b - c) / a); }
        }
    }
    on_p = p.a + d1 * s;
    on_q = q.a + d2 * t;
}
inline float gap(const Tube& p, const Tube& q, V& on_p, V& on_q) {
    nearest_points(p, q, on_p, on_q);
    return len(on_p - on_q) - p.r - q.r;
}

// one arm's 17 shapes from its joints. finger[f][0..2] = that finger's knuckle, middle and last joint, in the order
// index, middle, ring, little, thumb.
inline Arm build(const V finger[FINGERS][BONES], V wrist, V elbow, const Sizes& s, const Airs& air = {}) {
    Arm arm{};
    for (int f = 0; f < FINGERS; ++f) {
        const bool thumb = f == FINGERS - 1;
        const V tip = finger[f][2] + (finger[f][2] - finger[f][1]) * TIP_K;
        arm.shape[f * BONES + 0] = {finger[f][0], finger[f][1], thumb ? s.thumb_r : s.knuckle_r, thumb ? air.thumb : air.knuckle};
        arm.shape[f * BONES + 1] = {finger[f][1], finger[f][2], thumb ? s.thumb_r : s.middle_r, thumb ? air.thumb : air.middle};
        arm.shape[f * BONES + 2] = {finger[f][2], tip, thumb ? s.thumb_r : s.tip_r, thumb ? air.thumb : air.tip};
        arm.gone[f] = len(finger[f][1] - finger[f][0]) + len(finger[f][2] - finger[f][1]) < GONE_M;
    }
    arm.shape[PALM] = {wrist, finger[1][0], s.palm_r, air.palm};
    arm.shape[FOREARM] = {elbow, wrist, s.arm_r, air.arm};
    return arm;
}

// each finger of `me` against every shape of `other`
inline Gaps measure(const Arm& me, const Arm& other) {
    Gaps out{};
    for (int f = 0; f < FINGERS; ++f) {
        out.gap[f] = 1e9f;
        out.with[f] = -1;
        if (me.gone[f]) continue;                                      // a finger that is not there touches nothing
        for (int b = 0; b < BONES; ++b)
            for (int o = 0; o < shapes_of(other); ++o) {
                if (o < PALM && other.gone[o / BONES]) continue;       // and nothing touches it
                V pm{}, po{};
                const float g = gap(me.shape[f * BONES + b], shape_at(other, o), pm, po);
                if (g >= out.gap[f]) continue;
                out.gap[f] = g;
                out.with[f] = o;
                out.air[f] = shape_at(other, o).sole_air ? shape_at(other, o).air : std::fmax(me.shape[f * BONES + b].air, shape_at(other, o).air);
                out.at[f] = pm;
                const V n = pm - po;
                const float l = len(n);
                out.normal[f] = l > 1e-5f ? n * (1.0f / l) : V{0, 1, 0};
            }
    }
    return out;
}

// 2026-12-19 (RE8-198): each finger of `me` against a plain list of shapes (the gun's own, gunshapes.cpp); `with` is the
// list's index
// first_bone (RE8-199 wrap): 1 = only the finger's two outer bones count (the knuckle bone cannot be carried to the gun by
// bending; the wrap closes the finger until its outer bones touch)
inline Gaps measure_tubes(const Arm& me, const Tube* list, int n, int first_bone = 0) {
    Gaps out{};
    for (int f = 0; f < FINGERS; ++f) {
        out.gap[f] = 1e9f;
        out.with[f] = -1;
        if (me.gone[f]) continue;
        for (int b = first_bone; b < BONES; ++b)
            for (int o = 0; o < n; ++o) {
                V pm{}, po{};
                const float g = gap(me.shape[f * BONES + b], list[o], pm, po);
                if (g >= out.gap[f]) continue;
                out.gap[f] = g;
                out.with[f] = o;
                out.air[f] = list[o].sole_air ? list[o].air : std::fmax(me.shape[f * BONES + b].air, list[o].air);
                out.at[f] = pm;
                const V d = pm - po;
                const float l = len(d);
                out.normal[f] = l > 1e-5f ? d * (1.0f / l) : V{0, 1, 0};
            }
    }
    return out;
}

// ---- which way a finger should bend, from EVERYTHING it is inside (2026-12-16 night) ----
// The first two forms asked only the ONE nearest shape. The per-frame trace (fingertrace.csv, the robot's hand glided
// slowly through the other) showed what that does: a finger deep between two shapes has the nearest one change from
// frame to frame, each with the opposite way out, and the bend stepped 3 degrees one way and 3 back: the twitch.
// Here every pair (one of the finger's bones, one of the other arm's shapes) that overlaps has a say, weighed by its
// depth: `along` is the net of them (-1..1). Shapes that push opposite ways cancel: the finger holds still (and the
// hand's push, stage 4, has to clear it).
struct Knuckle { V at, axis; };                    // the finger's first joint and its bending line, in the world
struct Turn { float along, lever_m; };
inline V cross(V a, V b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline Turn turn_of(const Arm& me, const Arm& other, int f, const Knuckle& k, float lever_min_m) {
    float sum = 0.0f, total = 0.0f, weight = 0.0f, levers = 0.0f;
    if (me.gone[f]) return {0.0f, 0.0f};
    for (int b = 0; b < BONES; ++b)
        for (int o = 0; o < shapes_of(other); ++o) {
            if (o < PALM && other.gone[o / BONES]) continue;
            V pm{}, po{};
            const float g = gap(me.shape[f * BONES + b], shape_at(other, o), pm, po);
            if (g >= 0.0f) continue;
            total += -g;
            const V n = pm - po, move = cross(k.axis, pm - k.at);   // the way out; where more bend carries the point
            const float nl = len(n), l = len(move);
            if (nl < 1e-5f || l < lever_min_m) continue;            // middle lines crossing, or at the knuckle: no say
            const float a = dot(move * (1.0f / l), n * (1.0f / nl));
            sum += -g * a;
            weight += -g * std::fabs(a);
            levers += -g * std::fabs(a) * l;
        }
    if (total <= 0.0f) return {0.0f, 0.0f};
    return {sum / total, weight > 0.0f ? levers / weight : 0.0f};
}

// ---- the bend's rule (stage 3, second form 2026-12-16 after Tefa's first look: "there is twitching") ----
// One finger's bend for the next frame. gap_mm: its gap now (negative = inside). lever_m: how far its touched point
// moves for one radian of bend at the knuckle (0 = not known). along: +1 when more bend is the way out, -1 when less
// is, near 0 when the way out is across the bend.
// WHY IT IS A SHARE: both hands' fingers see the SAME overlap and both answer it. The first form gave each one more
// than the whole overlap a frame (a fixed 0.6 degrees a millimetre), so two fingers together threw each other out past
// the air they keep, ran back, and went in again: a slow swing. Here each takes `take` of what would clear the overlap,
// worked out from its own lever, so two fingers together still take less than the whole.
struct BendRule { float take, step_max, air_mm, back_take, back_max, lever_k, lever_min_m, across; };
inline float bend_next(float bend, float gap_mm, float lever_m, float along, float max_deg, const BendRule& r) {
    const float mm_per_deg = lever_m * r.lever_k * 1000.0f * 3.14159265f / 180.0f;
    if (gap_mm < 0.0f) {
        if (lever_m < r.lever_min_m || std::fabs(along) <= r.across) return bend;   // touched at the knuckle, or from the side: the hand's push
        const float sure = (std::fabs(along) - r.across) / (1.0f - r.across);   // just past "from the side": a small step, not a full one
        const float step = std::fmin(r.step_max, -gap_mm / mm_per_deg * r.take) * sure;
        bend += along > 0.0f ? step : -step;
    } else if (gap_mm > r.air_mm && bend != 0.0f) {
        const float per = lever_m >= r.lever_min_m ? mm_per_deg : 2.0f;
        const float back = std::fmin(std::fmin(r.back_max, (gap_mm - r.air_mm) / per * r.back_take), std::fabs(bend));
        bend += bend > 0.0f ? -back : back;
    }
    return bend > max_deg ? max_deg : bend < -max_deg ? -max_deg : bend;
}

// ---- WRAP (2026-12-19, RE8-199, Tefa: "Ethan's hand is always touching the weapon with all the available 3 fingers of his
// left hand, but not clipping through") ----
// While the left hand holds a part of the gun (or a magazine), a finger with AIR between it and the gun closes onto it:
// toward = +1 when more bend carries the finger's nearest point toward the gun, -1 when less bend does. The step is the
// same share of what would close the gap as the push out takes of an overlap, so the finger settles ON the metal (its
// air) in a few frames and never jumps. Inside the gun the ordinary push out (bend_next) answers, so the two meet at the
// surface. Within WRAP_TOL_MM of its air a finger holds still: no hunting back and forth.
constexpr float WRAP_TOL_MM = 0.4f;
inline float wrap_next(float bend, float gap_mm, float lever_m, float toward, float max_deg, const BendRule& r) {
    const float want = gap_mm - r.air_mm;
    if (gap_mm < 0.0f || want <= WRAP_TOL_MM) return bend;
    if (lever_m < r.lever_min_m || std::fabs(toward) <= r.across) return bend;   // at the knuckle, or the gun is beside the finger's swing
    const float mm_per_deg = lever_m * r.lever_k * 1000.0f * 3.14159265f / 180.0f;
    const float sure = (std::fabs(toward) - r.across) / (1.0f - r.across);
    const float step = std::fmin(r.step_max, want / mm_per_deg * r.take) * sure;
    bend += toward > 0.0f ? step : -step;
    return bend > max_deg ? max_deg : bend < -max_deg ? -max_deg : bend;
}
// which way the finger's bend carries its point `at` relative to a shape whose way out (from the shape to the finger) is
// `out`: +1 = more bend goes toward the shape. lever: how far `at` moves for a radian of bend
inline Turn toward_of(const Knuckle& k, V at, V out) {
    const V move = cross(k.axis, at - k.at);
    const float l = len(move), ol = len(out);
    if (l < 1e-6f || ol < 1e-6f) return {0.0f, l};
    return {-dot(move * (1.0f / l), out * (1.0f / ol)), l};
}

} // namespace vr8::fingermath
