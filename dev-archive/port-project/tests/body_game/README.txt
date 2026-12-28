The Body tab's hooks (vr_hand_ik.cpp, vr_hand_poser_link.cpp, vr_body.cpp, vr_body_logic.cpp, DRK-039) run against THE
GAME'S OWN hand step and arm solve, with no game started (2026-12-28).
Needs the build folder (the generated code, the SDK's libraries, the unpacked image), so tests/run_all.py leaves it out.
Run from this folder:
  python run.py
Expect every line PASS and FAILS=0 (26 lines). About a minute; everything it makes is in a temporary folder and gone after.
What is real: the 34 game functions from sub_821BF988 and sub_821EE4E0 down, as the build compiles them; the four files
above as they ship; body.json read by the port's own Poll. What is stood in for: the skeleton (17 of Jackie's bones, their
measured bind places), the poses (random), the controllers, the fingers, the gun code, the kick, and sub_821B8300, the
game's own hand IK (its calls to the arm solve are made for it, one or two an arm; the rest of it is left out).
Not covered: the picture; how the skin looks at a stretched elbow; which of the player's two bodies is the drawn one;
character+10396 in play; several game threads at once.
Nothing of the game may be copied beside these files.
