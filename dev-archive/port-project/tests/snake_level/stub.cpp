#include "rex/hook.h"
void __imp__sub_82699568(Ctx&, unsigned char*) {}

// the watch of port b047 (vr_snake_watch.cpp) only reads and logs; the levelling under test does not use it (2026-12-24)
#include "vr_snake_view.h"
namespace dksnake {
void WatchSnakeCall(uint32_t, uint32_t, uint32_t, uint32_t) {}
void RegisterWatchVars() {}
}  // namespace dksnake
