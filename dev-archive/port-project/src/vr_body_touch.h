// The Darkness VR: Jackie's hands bump into his own body, into each other and into the gun (vr_body_touch.cpp),
// 2026-12-02, idea 1.
#pragma once

namespace dktouch {

void RegisterVars();
// The hand hook (vr_hand_ik.cpp), twice a frame: left = false moves only the right hand (out of the head and chest),
// before the dock; left = true moves the free left hand, after it. rows = the camera's 4x4 rows (right, down, fwd,
// pos), have / pts = the hands (0 left, 1 right) in world units, changed in place; right_ax = the right controller's
// rows (nullptr = no rotation: the gun is skipped).
void Touch(const float rows[16], const bool have[2], float pts[2][3], bool left, bool gun, const float (*right_ax)[3],
           bool left_docked);

// 2026-12-17 (DRK-043, vr_fingers.cpp): the gun's shape as the last hand solve had it (world units; a line with a
// radius), and whether the left hand was docked on the gun then. False = no gun out, or nothing solved in the last
// half second.
bool GunShape(float a[3], float b[3], float* r, bool* left_docked);

}  // namespace dktouch
