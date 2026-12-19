// Win32 keyboard and mouse input, mouse hooks and cursor, on SDL2 events and state.
// translatePendingSdlEvents() turns SDL events into the WM_* messages and mouse-hook calls the game's input.cpp and sgp.cpp understand.
// Declarations live in compat/win_compat.h and compat/win_window.h.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include "window_internal.h"
#include <SDL.h>
#include <atomic>

using namespace platform_sdl;

namespace {
HOOKPROC g_mouseHook = nullptr;

int virtualKeyFromSdlKey(SDL_Keycode key)
{
	if (key >= 'a' && key <= 'z')
		return key - 32;
	if (key >= '0' && key <= '9')
		return key;
	switch (key)
	{
	case SDLK_BACKSPACE:
		return VK_BACK;
	case SDLK_TAB:
		return VK_TAB;
	case SDLK_RETURN:
		return VK_RETURN;
	case SDLK_ESCAPE:
		return VK_ESCAPE;
	case SDLK_SPACE:
		return VK_SPACE;
	case SDLK_PAGEUP:
		return VK_PRIOR;
	case SDLK_PAGEDOWN:
		return VK_NEXT;
	case SDLK_END:
		return VK_END;
	case SDLK_HOME:
		return VK_HOME;
	case SDLK_LEFT:
		return VK_LEFT;
	case SDLK_UP:
		return VK_UP;
	case SDLK_RIGHT:
		return VK_RIGHT;
	case SDLK_DOWN:
		return VK_DOWN;
	case SDLK_INSERT:
		return VK_INSERT;
	case SDLK_DELETE:
		return VK_DELETE;
	case SDLK_PAUSE:
		return VK_PAUSE;
	case SDLK_CAPSLOCK:
		return VK_CAPITAL;
	// Windows reports modifiers in WM_KEYDOWN/WM_SYSKEYDOWN as the generic VK_SHIFT/VK_CONTROL/VK_MENU, never the
	// left/right VK_L*/VK_R* codes; SGP's KeyDown() only recognises SHIFT/CTRL/ALT (16/17/18) and treats anything
	// else as a typed key (e.g. VK_LSHIFT = 160 ended up as a character in the IMP name fields).
	case SDLK_LSHIFT:
	case SDLK_RSHIFT:
		return VK_SHIFT;
	case SDLK_LCTRL:
	case SDLK_RCTRL:
		return VK_CONTROL;
	case SDLK_LALT:
	case SDLK_RALT:
		return VK_MENU;
	case SDLK_NUMLOCKCLEAR:
		return VK_NUMLOCK;
	case SDLK_SCROLLLOCK:
		return VK_SCROLL;
	case SDLK_PRINTSCREEN:
		return VK_SNAPSHOT;
	case SDLK_KP_0:
		return VK_NUMPAD0;
	case SDLK_KP_1:
		return VK_NUMPAD1;
	case SDLK_KP_2:
		return VK_NUMPAD2;
	case SDLK_KP_3:
		return VK_NUMPAD3;
	case SDLK_KP_4:
		return VK_NUMPAD4;
	case SDLK_KP_5:
		return VK_NUMPAD5;
	case SDLK_KP_6:
		return VK_NUMPAD6;
	case SDLK_KP_7:
		return VK_NUMPAD7;
	case SDLK_KP_8:
		return VK_NUMPAD8;
	case SDLK_KP_9:
		return VK_NUMPAD9;
	case SDLK_KP_MULTIPLY:
		return VK_MULTIPLY;
	case SDLK_KP_PLUS:
		return VK_ADD;
	case SDLK_KP_MINUS:
		return VK_SUBTRACT;
	case SDLK_KP_PERIOD:
		return VK_DECIMAL;
	case SDLK_KP_DIVIDE:
		return VK_DIVIDE;
	case SDLK_KP_ENTER:
		return VK_RETURN;
	case SDLK_SEMICOLON:
		return VK_OEM_1;
	case SDLK_EQUALS:
		return VK_OEM_PLUS;
	case SDLK_COMMA:
		return VK_OEM_COMMA;
	case SDLK_MINUS:
		return VK_OEM_MINUS;
	case SDLK_PERIOD:
		return VK_OEM_PERIOD;
	case SDLK_SLASH:
		return VK_OEM_2;
	case SDLK_BACKQUOTE:
		return VK_OEM_3;
	case SDLK_LEFTBRACKET:
		return VK_OEM_4;
	case SDLK_BACKSLASH:
		return VK_OEM_5;
	case SDLK_RIGHTBRACKET:
		return VK_OEM_6;
	case SDLK_QUOTE:
		return VK_OEM_7;
	}
	if (key >= SDLK_F1 && key <= SDLK_F12)
		return VK_F1 + (key - SDLK_F1);
	return 0;
}

// Last mouse position in game (logical) coordinates. SDL already scales event coordinates to the renderer's logical size,
// so this, not the OS cursor (window points), is what GetCursorPos must report for the game's coordinates to agree.
std::atomic<int> g_mouseX{0}, g_mouseY{0};

void processMouseEvent(UINT messageId, int x, int y, DWORD data)
{
	// Keep the position inside the game picture, as a fullscreen Windows game's cursor is. When the picture is letterboxed
	// (e.g. 16:9 on a 3:2 screen), SDL reports positions in the black bars, such as negative y above the picture, and
	// the tactical edge scroll tests 'y == 0' for the top edge, so scrolling up only worked on the picture's top row.
	if (SDL_Renderer *renderer = g_window ? SDL_GetRenderer(g_window) : nullptr)
	{
		int logicalWidth = 0, logicalHeight = 0;
		SDL_RenderGetLogicalSize(renderer, &logicalWidth, &logicalHeight);
		if (logicalWidth > 0 && logicalHeight > 0)
		{
			x = x < 0 ? 0 : (x >= logicalWidth ? logicalWidth - 1 : x);
			y = y < 0 ? 0 : (y >= logicalHeight ? logicalHeight - 1 : y);
		}
	}
	g_mouseX = x;
	g_mouseY = y;
	// Windows hands mouse hooks SCREEN coordinates (input.cpp converts them with ScreenToClient); SDL gives window ones
	int windowX = 0, windowY = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &windowX, &windowY);
	MOUSEHOOKSTRUCTEX hookData = {};
	hookData.pt.x = x + windowX;
	hookData.pt.y = y + windowY;
	hookData.hwnd = g_window;
	hookData.mouseData = data;
	if (g_mouseHook)
		g_mouseHook(0 /*HC_ACTION*/, (WPARAM)messageId, (LPARAM)&hookData);
}
}

namespace platform_sdl {
void translatePendingSdlEvents()
{
	SDL_Event event;
	while (SDL_PollEvent(&event))
	{
		switch (event.type)
		{
		case SDL_QUIT:
			queueMessage(WM_CLOSE, 0, 0);
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
		{
			int virtualKey = virtualKeyFromSdlKey(event.key.keysym.sym);
			if (!virtualKey)
				break;
			bool isAltDown = (event.key.keysym.mod & KMOD_ALT) != 0;
			bool isKeyDown = event.type == SDL_KEYDOWN;
			LPARAM keyLParam = 1 | ((LPARAM)(event.key.keysym.scancode & 0xFF) << 16) | (isAltDown ? (LPARAM)KF_ALTDOWN << 16 : 0) | (isKeyDown ? 0 : (LPARAM)1 << 31) | ((isKeyDown && event.key.repeat) ? (LPARAM)1 << 30 : 0);
			queueMessage(isAltDown ? (isKeyDown ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (isKeyDown ? WM_KEYDOWN : WM_KEYUP), (WPARAM)virtualKey, keyLParam);
			break;
		}
		case SDL_TEXTINPUT:
		{
			wchar_t wideText[64];
			int wideLength = MultiByteToWideChar(CP_UTF8, 0, event.text.text, -1, wideText, 64);
			for (int i = 0; i < wideLength - 1; ++i)
				queueMessage(WM_CHAR, (WPARAM)wideText[i], 1);
			break;
		}
		case SDL_MOUSEMOTION:
			processMouseEvent(WM_MOUSEMOVE, event.motion.x, event.motion.y, 0);
			break;
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
		{
			bool isButtonDown = event.type == SDL_MOUSEBUTTONDOWN;
			UINT messageId = 0;
			if (event.button.button == SDL_BUTTON_LEFT)
			{
				messageId = isButtonDown ? WM_LBUTTONDOWN : WM_LBUTTONUP;
			}
			else if (event.button.button == SDL_BUTTON_RIGHT)
			{
				messageId = isButtonDown ? WM_RBUTTONDOWN : WM_RBUTTONUP;
			}
			else if (event.button.button == SDL_BUTTON_MIDDLE)
			{
				messageId = isButtonDown ? WM_MBUTTONDOWN : WM_MBUTTONUP;
			}
			else if (event.button.button == SDL_BUTTON_X1 || event.button.button == SDL_BUTTON_X2)
			{
				processMouseEvent(isButtonDown ? WM_XBUTTONDOWN : WM_XBUTTONUP, event.button.x, event.button.y, (DWORD)(event.button.button == SDL_BUTTON_X1 ? XBUTTON1 : XBUTTON2) << 16);
				break;
			}
			if (messageId)
				processMouseEvent(messageId, event.button.x, event.button.y, 0);
			break;
		}
		case SDL_MOUSEWHEEL:
		{
			int x = g_mouseX, y = g_mouseY;
			processMouseEvent(WM_MOUSEWHEEL, x, y, (DWORD)((int16_t)(event.wheel.y * WHEEL_DELTA)) << 16);
			break;
		}
		case SDL_WINDOWEVENT:
			if (event.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
			{
				queueMessage(WM_SETFOCUS, 0, 0);
				queueMessage(WM_ACTIVATEAPP, 1, 0);
			}
			else if (event.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
			{
				queueMessage(WM_KILLFOCUS, 0, 0);
				queueMessage(WM_ACTIVATEAPP, 0, 0);
			}
			break;
		}
	}
}
}

HKL GetKeyboardLayout(DWORD)
{
	return nullptr;
}

// ---------- key state (GetKeyState / GetAsyncKeyState) ----------
// Answered from SDL's live keyboard/mouse state. A key counts as the VK that virtualKeyFromSdlKey() gives for it, so these agree
// with the VKs in WM_KEYDOWN; the left/right modifier VKs and the mouse button VKs are handled explicitly.
// SDL updates this state in the main thread's event pump; reading it from the game thread is a benign race.
static bool isVirtualKeyDown(int virtualKey)
{
	const Uint8 *keyboardState = SDL_GetKeyboardState(nullptr);
	switch (virtualKey)
	{
	case VK_LBUTTON:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
	case VK_RBUTTON:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
	case VK_MBUTTON:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_MIDDLE)) != 0;
	case VK_XBUTTON1:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_X1)) != 0;
	case VK_XBUTTON2:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_X2)) != 0;
	case VK_LSHIFT:
		return keyboardState[SDL_SCANCODE_LSHIFT];
	case VK_RSHIFT:
		return keyboardState[SDL_SCANCODE_RSHIFT];
	case VK_LCONTROL:
		return keyboardState[SDL_SCANCODE_LCTRL];
	case VK_RCONTROL:
		return keyboardState[SDL_SCANCODE_RCTRL];
	case VK_LMENU:
		return keyboardState[SDL_SCANCODE_LALT];
	case VK_RMENU:
		return keyboardState[SDL_SCANCODE_RALT];
	}
	if (virtualKey <= 0)
		return false;
	for (int scancode = 0; scancode < SDL_NUM_SCANCODES; ++scancode)
	{
		if (keyboardState[scancode] && virtualKeyFromSdlKey(SDL_GetKeyFromScancode((SDL_Scancode)scancode)) == virtualKey)
			return true;
	}
	return false;
}

static bool isVirtualKeyToggled(int virtualKey)
{
	const SDL_Keymod modifiers = SDL_GetModState();
	return (virtualKey == VK_CAPITAL && (modifiers & KMOD_CAPS)) || (virtualKey == VK_NUMLOCK && (modifiers & KMOD_NUM)) || (virtualKey == VK_SCROLL && (modifiers & KMOD_SCROLL));
}

SHORT GetAsyncKeyState(int virtualKey)
{
	return isVirtualKeyDown(virtualKey) ? (SHORT)0x8000 : 0;
}

SHORT GetKeyState(int virtualKey)
{
	return (SHORT)((isVirtualKeyDown(virtualKey) ? 0x8000 : 0) | (isVirtualKeyToggled(virtualKey) ? 1 : 0));
}

// ---------- mouse hooks ----------
HHOOK SetWindowsHookEx(int hookType, HOOKPROC hookProcedure, HINSTANCE, DWORD)
{
	if (hookType == WH_MOUSE)
		g_mouseHook = hookProcedure;
	return (HHOOK)hookProcedure;
}

BOOL UnhookWindowsHookEx(HHOOK hook)
{
	if ((HOOKPROC)hook == g_mouseHook)
		g_mouseHook = nullptr;
	return TRUE;
}

LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM)
{
	return 0;
}

// ---------- cursor ----------
BOOL GetCursorPos(POINT *point)
{
	int windowX = 0, windowY = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &windowX, &windowY);
	point->x = windowX + g_mouseX;
	point->y = windowY + g_mouseY;
	return TRUE;
}

HCURSOR SetCursor(HCURSOR cursor)
{
	return cursor;   // the game draws its own software cursor
}

int ShowCursor(BOOL show)
{
	runOnMainThread([=]()
	{
		SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE);
		return show;
	});
	return show;
}

BOOL ClipCursor(const RECT *clipRect)
{
	const bool shouldGrab = clipRect != nullptr;
	runOnMainThread([=]()
	{
		if (g_window)
			SDL_SetWindowGrab(g_window, shouldGrab ? SDL_TRUE : SDL_FALSE);
	});
	return TRUE;
}

BOOL GetClipCursor(RECT *clipRect)
{
	return GetClientRect(g_window, clipRect);
}

extern "C++" void ja2_LogicalToWindow(int logicalX, int logicalY, int *windowX, int *windowY);

BOOL SetCursorPos(int screenX, int screenY)
{
	int windowX = 0, windowY = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &windowX, &windowY);
	const int logicalX = screenX - windowX, logicalY = screenY - windowY;
	g_mouseX = logicalX;
	g_mouseY = logicalY;
	runOnMainThread([=]()
	{
		if (g_window)
		{
			int windowPixelX = 0, windowPixelY = 0;
			ja2_LogicalToWindow(logicalX, logicalY, &windowPixelX, &windowPixelY);
			SDL_WarpMouseInWindow(g_window, windowPixelX, windowPixelY);
		}
	});
	return TRUE;
}
#endif
