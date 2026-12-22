# 2026-12-22 Gold Digger: two facts from the Moves runs' logs (port b088, pretend headset)

From: the /lm session's own read of its three runs' shelved logs. For: the modding lane (DRK-039).

1. **The hand's push off the gun fires during the app's magazine move.** While the app played the magazine's pull the log
   has `[TOUCH] the left hand met the gun (moved 0.7 units)` `[measured 2026-12-22, simulator, n=1 line]`. So the body-touch
   push (vr_body_touch.cpp) acts on a hand the app is holding on a move, about 1.8 cm. The move's own readout
   (`moves.hand_*`) is taken before that push, so the test passed; what is DRAWN may sit 0.7 units off the keyed place.
   To decide: no push on a hand a move holds (as a docked hand already "bends to nothing" in vr_fingers_logic.h's
   `skip_arm`), or keep it. Not chased.
2. **The pistol's learned place in the hand differed between two launches of the same build.** First launch: origin 0.04
   right 0.01 back -0.01 up, the barrel 7 degrees off the controller's line (-0.12 -0.99 0.04). Third launch: origin 0.22
   right -0.70 back 1.36 up, the barrel exactly on it (-0.00 -1.00 0.00) `[measured 2026-12-22, simulator, n=1 each]`.
   The robot's gun hold (`puppet.py hold the-darkness`) was set in both; in the third the hands were started after the
   level was live. `[hypothesis]`: the first was learned while the gun's own hand pose file had not been taken yet. It
   matters for the magazine's move, whose travel line comes from that learned place.
