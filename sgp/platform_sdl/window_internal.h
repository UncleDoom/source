// Private to sgp/platform_sdl: what window.cpp and input.cpp share.
#pragma once
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <SDL.h>
#include <functional>

namespace platform_sdl {
// the game's one window (window.cpp)
extern SDL_Window *g_window;

// append a message to the main thread's message queue (window.cpp)
void queueMessage(UINT messageId, WPARAM wParam, LPARAM lParam);

// run call on the main thread: now if this is the main thread, else from the next PeekMessage (window.cpp)
void runOnMainThread(std::function<void()> call);

// turn pending SDL events into messages and mouse-hook calls (input.cpp)
void translatePendingSdlEvents();
}
#endif
