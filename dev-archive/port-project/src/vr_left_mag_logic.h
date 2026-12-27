// The Darkness VR: the left hand is LENT the held gun's own model, so its magazine can be seen in that hand
// (2026-12-27, DRK-069; Tefa after wearing b108: "Mags need to appear in hand for all guns"). Pure logic, no SDK;
// vr_left_mag.cpp does the reading and writing, tests/left_mag/ covers this.
//
// Until now a magazine in the left hand was the game's SECOND pistol with all but its magazine folded away
// (vr_gun_model_logic.h): seen only while the game itself had put a second gun in the left hand. A rifle, a shotgun, an
// SMG or a single pistol has no second gun there, so the hand was closed and empty.
//
// WHY THE GAME NEVER ASKS [inferred-static 2026-12-27, generated code of sub_82165D20 at 0x82168190.. and sub_82129D90]:
// both character drawers set the left-hand item up (sub_821D4BC8 on record B, ClientData + 9872) only when
//   - record B's model number (u16 at ClientData + 9914 = record + 42) is not 0,
//   - the flags byte at ClientData + 10104 has bit 0x8 set and bit 0x2 clear,
//   - and (ClientData + 388 | + 404 | + 408) has bit 0x20 clear (left alone here).
// Record A (the right hand) is asked about first, under the same rules with its own flags byte at + 10064.
//
// SO: while a magazine is to be seen in the left hand and record B is EMPTY, the fields the drawer reads from record B are
// written from record A's (the same model), with the left hand's own bone and attach point, at the moment the drawer asks
// about record A, which is just before it looks at record B. Only on the ClientData that is DRAWN (a draw copy, not the one
// the game's rules run on, vr_one_gun.cpp), only these fields, and they are put back as they were the moment the magazine
// is gone, unless the game has written them itself meanwhile (then they are the game's and are left alone).
#pragma once

#include <cstdint>

namespace dklend {

// What the drawer reads of a held-item record (sub_821D4BC8 and its callers), and the hand's flags byte.
struct Fields {
  uint16_t f36 = 0, f38 = 0, f40 = 0;   // record + 36, + 38, + 40 (copied into the draw's own state; meaning not read out)
  uint16_t model = 0;                   // record + 42: the model number, 0 = nothing held
  uint8_t attach = 0;                   // record + 50: the attach point on the body
  uint8_t f54 = 0;                      // record + 54
  uint8_t bone = 0;                     // record + 59: the bone the item rides on
  uint32_t f64 = 0;                     // record + 64
  uint8_t flags = 0;                    // the hand's flags byte (ClientData + 10064 / + 10104)
  bool operator==(const Fields& o) const {
    return f36 == o.f36 && f38 == o.f38 && f40 == o.f40 && model == o.model && attach == o.attach && f54 == o.f54 &&
           bone == o.bone && f64 == o.f64 && flags == o.flags;
  }
};

constexpr uint8_t kLeftBone = 23u;      // record B's bone and attach point whenever the game filled it itself
constexpr uint8_t kLeftAttach = 1u;     // [measured: every "[GUN] ... record B" line of the kept run logs, 679 of them]
constexpr uint8_t kFlagDrawn = 0x8u;    // the flags byte: must be set ...
constexpr uint8_t kFlagHidden = 0x2u;   // ... and this one clear, or the drawer skips the hand's item

// Record B as it is lent: record A's look in the left hand.
inline Fields Lent(const Fields& a) {
  Fields w = a;
  w.bone = kLeftBone;
  w.attach = kLeftAttach;
  w.flags = static_cast<uint8_t>((a.flags | kFlagDrawn) & ~kFlagHidden);
  return w;
}

struct State {
  bool lent = false;
  uint32_t cd = 0;                      // the drawn ClientData record B was lent on
  Fields wrote;                         // what was written there
  Fields saved;                         // what stood there before
};

struct Act {
  bool write = false;                   // write `fields` into record B
  Fields fields;
  bool lent_now = false, restored = false, taken = false;   // for the counters
  bool refreshed = false;               // record B stood as before the loan again (the draw copy was made anew)
};

// One step, at the drawer's question about record A (at_a) or about record B (!at_a) of the drawn ClientData `cd`.
//   want  a magazine is to be seen in the left hand and the right hand's gun has one that comes out
//   a, b  the two records as they stand
// Lending happens only at record A's question (the drawer has not looked at B yet); giving back at either.
inline Act Step(State* s, bool at_a, uint32_t cd, bool want, const Fields& a, const Fields& b) {
  Act act;
  if (s->lent && s->cd != cd) s->lent = false;          // another body is drawn now: the old one is not ours to touch
  if (s->lent && !(b == s->wrote)) {
    s->lent = false;
    // [verified-live 2026-12-27, b109, simulator]: the drawn ClientData is made anew from the game's own every frame, so
    // a lent record B reads empty again at the next draw. That is `refreshed` (it is simply lent again below while
    // wanted). Anything else there was written by the game itself: it is the game's (`taken`).
    if (b == s->saved) act.refreshed = true; else act.taken = true;
  }
  if (s->lent && (!want || a.model != s->wrote.model)) {   // the magazine is gone, or another gun is in the right hand
    s->lent = false;
    act.write = true;
    act.fields = s->saved;
    act.restored = true;
    if (!(at_a && want && s->saved.model == 0u && a.model != 0u)) return act;
    // another gun, and its magazine is wanted at once: lent again from what stood there before
    Act again;
    again.write = true;
    again.fields = Lent(a);
    again.lent_now = again.restored = true;
    s->lent = true;
    s->cd = cd;
    s->wrote = again.fields;
    return again;
  }
  if (!s->lent && at_a && want && b.model == 0u && a.model != 0u) {
    s->saved = b;
    s->wrote = Lent(a);
    s->lent = true;
    s->cd = cd;
    act.write = true;
    act.fields = s->wrote;
    act.lent_now = true;
    act.taken = false;
  }
  return act;
}

}  // namespace dklend
