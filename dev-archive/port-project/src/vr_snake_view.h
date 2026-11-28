// The Darkness VR: the Creeping Dark's ride held level (vr_snake_view.cpp), 2026-11-28.
#pragma once

namespace dksnake {

// True while the game's last camera came from the Creeping Dark (the steered snake): its camera function
// sub_82699568 answered "use my view" within the last moment.
bool ViewNow();
// ctl.snake_level (DK_VR_SNAKE_LEVEL, default 0): 1 = while the snake is ridden the drawn view is rebuilt level
// even when it points straight up or down (a wall) and right side up even on a ceiling.
bool LevelOn();
// The camera hook hands over each ordinary (not the snake's) view's down row, so the upright side is learnt.
void NoteOrdinary(const float down[3]);
// Rebuilds the right / down / forward rows of the snake's view level and right side up. False = left as it was.
bool Level(float right[3], float down[3], float fwd[3]);
// The camera hook calls this on every build the snake's camera did not answer, so a ride's end is logged once.
void NoteNotSnake();

}  // namespace dksnake
