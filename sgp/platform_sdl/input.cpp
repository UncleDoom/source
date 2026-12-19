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

int virtualKeyFromSdlKey(SDL_Keycode k)
{
	if (k >= 'a' && k <= 'z')
		return k - 32;
	if (k >= '0' && k <= '9')
		return k;
	switch (k)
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
	if (k >= SDLK_F1 && k <= SDLK_F12)
		return VK_F1 + (k - SDLK_F1);
	return 0;
}

// Last mouse position in game (logical) coordinates. SDL already scales event coordinates to the renderer's logical size,
// so this, not the OS cursor (window points), is what GetCursorPos must report for the game's coordinates to agree.
std::atomic<int> g_mouseX{0}, g_mouseY{0};

void processMouseEvent(UINT m, int x, int y, DWORD data)
{
	// Keep the position inside the game picture, as a fullscreen Windows game's cursor is. When the picture is letterboxed
	// (e.g. 16:9 on a 3:2 screen), SDL reports positions in the black bars, such as negative y above the picture, and
	// the tactical edge scroll tests 'y == 0' for the top edge, so scrolling up only worked on the picture's top row.
	if (SDL_Renderer *r = g_window ? SDL_GetRenderer(g_window) : nullptr)
	{
		int lw = 0, lh = 0;
		SDL_RenderGetLogicalSize(r, &lw, &lh);
		if (lw > 0 && lh > 0)
		{
			x = x < 0 ? 0 : (x >= lw ? lw - 1 : x);
			y = y < 0 ? 0 : (y >= lh ? lh - 1 : y);
		}
	}
	g_mouseX = x;
	g_mouseY = y;
	// Windows hands mouse hooks SCREEN coordinates (input.cpp converts them with ScreenToClient); SDL gives window ones
	int wx = 0, wy = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &wx, &wy);
	MOUSEHOOKSTRUCTEX mh = {};
	mh.pt.x = x + wx;
	mh.pt.y = y + wy;
	mh.hwnd = g_window;
	mh.mouseData = data;
	if (g_mouseHook)
		g_mouseHook(0 /*HC_ACTION*/, (WPARAM)m, (LPARAM)&mh);
}
}

namespace platform_sdl {
void translatePendingSdlEvents()
{
	SDL_Event e;
	while (SDL_PollEvent(&e))
	{
		switch (e.type)
		{
		case SDL_QUIT:
			queueMessage(WM_CLOSE, 0, 0);
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
		{
			int vk = virtualKeyFromSdlKey(e.key.keysym.sym);
			if (!vk)
				break;
			bool alt = (e.key.keysym.mod & KMOD_ALT) != 0;
			bool down = e.type == SDL_KEYDOWN;
			LPARAM l = 1 | ((LPARAM)(e.key.keysym.scancode & 0xFF) << 16) | (alt ? (LPARAM)KF_ALTDOWN << 16 : 0) | (down ? 0 : (LPARAM)1 << 31) | ((down && e.key.repeat) ? (LPARAM)1 << 30 : 0);
			queueMessage(alt ? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (down ? WM_KEYDOWN : WM_KEYUP), (WPARAM)vk, l);
			break;
		}
		case SDL_TEXTINPUT:
		{
			wchar_t w[64];
			int n = MultiByteToWideChar(CP_UTF8, 0, e.text.text, -1, w, 64);
			for (int i = 0; i < n - 1; ++i)
				queueMessage(WM_CHAR, (WPARAM)w[i], 1);
			break;
		}
		case SDL_MOUSEMOTION:
			processMouseEvent(WM_MOUSEMOVE, e.motion.x, e.motion.y, 0);
			break;
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
		{
			bool d = e.type == SDL_MOUSEBUTTONDOWN;
			UINT m = 0;
			if (e.button.button == SDL_BUTTON_LEFT)
			{
				m = d ? WM_LBUTTONDOWN : WM_LBUTTONUP;
			}
			else if (e.button.button == SDL_BUTTON_RIGHT)
			{
				m = d ? WM_RBUTTONDOWN : WM_RBUTTONUP;
			}
			else if (e.button.button == SDL_BUTTON_MIDDLE)
			{
				m = d ? WM_MBUTTONDOWN : WM_MBUTTONUP;
			}
			else if (e.button.button == SDL_BUTTON_X1 || e.button.button == SDL_BUTTON_X2)
			{
				processMouseEvent(d ? WM_XBUTTONDOWN : WM_XBUTTONUP, e.button.x, e.button.y, (DWORD)(e.button.button == SDL_BUTTON_X1 ? XBUTTON1 : XBUTTON2) << 16);
				break;
			}
			if (m)
				processMouseEvent(m, e.button.x, e.button.y, 0);
			break;
		}
		case SDL_MOUSEWHEEL:
		{
			int x = g_mouseX, y = g_mouseY;
			processMouseEvent(WM_MOUSEWHEEL, x, y, (DWORD)((int16_t)(e.wheel.y * WHEEL_DELTA)) << 16);
			break;
		}
		case SDL_WINDOWEVENT:
			if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
			{
				queueMessage(WM_SETFOCUS, 0, 0);
				queueMessage(WM_ACTIVATEAPP, 1, 0);
			}
			else if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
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
static bool isVirtualKeyDown(int vk)
{
	const Uint8 *ks = SDL_GetKeyboardState(nullptr);
	switch (vk)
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
		return ks[SDL_SCANCODE_LSHIFT];
	case VK_RSHIFT:
		return ks[SDL_SCANCODE_RSHIFT];
	case VK_LCONTROL:
		return ks[SDL_SCANCODE_LCTRL];
	case VK_RCONTROL:
		return ks[SDL_SCANCODE_RCTRL];
	case VK_LMENU:
		return ks[SDL_SCANCODE_LALT];
	case VK_RMENU:
		return ks[SDL_SCANCODE_RALT];
	}
	if (vk <= 0)
		return false;
	for (int sc = 0; sc < SDL_NUM_SCANCODES; ++sc)
	{
		if (ks[sc] && virtualKeyFromSdlKey(SDL_GetKeyFromScancode((SDL_Scancode)sc)) == vk)
			return true;
	}
	return false;
}

static bool isVirtualKeyToggled(int vk)
{
	const SDL_Keymod m = SDL_GetModState();
	return (vk == VK_CAPITAL && (m & KMOD_CAPS)) || (vk == VK_NUMLOCK && (m & KMOD_NUM)) || (vk == VK_SCROLL && (m & KMOD_SCROLL));
}

SHORT GetAsyncKeyState(int vk)
{
	return isVirtualKeyDown(vk) ? (SHORT)0x8000 : 0;
}

SHORT GetKeyState(int vk)
{
	return (SHORT)((isVirtualKeyDown(vk) ? 0x8000 : 0) | (isVirtualKeyToggled(vk) ? 1 : 0));
}

// ---------- mouse hooks ----------
HHOOK SetWindowsHookEx(int id, HOOKPROC fn, HINSTANCE, DWORD)
{
	if (id == WH_MOUSE)
		g_mouseHook = fn;
	return (HHOOK)fn;
}

BOOL UnhookWindowsHookEx(HHOOK h)
{
	if ((HOOKPROC)h == g_mouseHook)
		g_mouseHook = nullptr;
	return TRUE;
}

LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM)
{
	return 0;
}

// ---------- cursor ----------
BOOL GetCursorPos(POINT *p)
{
	int wx = 0, wy = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &wx, &wy);
	p->x = wx + g_mouseX;
	p->y = wy + g_mouseY;
	return TRUE;
}

HCURSOR SetCursor(HCURSOR c)
{
	return c;   // the game draws its own software cursor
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

BOOL ClipCursor(const RECT *r)
{
	const bool grab = r != nullptr;
	runOnMainThread([=]()
	{
		if (g_window)
			SDL_SetWindowGrab(g_window, grab ? SDL_TRUE : SDL_FALSE);
	});
	return TRUE;
}

BOOL GetClipCursor(RECT *r)
{
	return GetClientRect(g_window, r);
}

extern "C++" void ja2_LogicalToWindow(int lx, int ly, int *wx, int *wy);

BOOL SetCursorPos(int x, int y)
{
	int wx = 0, wy = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &wx, &wy);
	const int lx = x - wx, ly = y - wy;
	g_mouseX = lx;
	g_mouseY = ly;
	runOnMainThread([=]()
	{
		if (g_window)
		{
			int px = 0, py = 0;
			ja2_LogicalToWindow(lx, ly, &px, &py);
			SDL_WarpMouseInWindow(g_window, px, py);
		}
	});
	return TRUE;
}
#endif
