// Win32 window, message queue and message box, on an SDL2 window.
//   SDL events are turned into the WM_* messages / mouse-hook calls the game's input.cpp and
//   sgp.cpp already understand (see input.cpp), so the existing WindowProcedure/hook code keeps working.
// Declarations live in compat/win_compat.h and compat/win_window.h.
#include <pthread.h>
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include "window_internal.h"
#include <SDL.h>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <vector>

using namespace platform_sdl;

namespace {
WNDPROC g_wndProc = nullptr;
bool g_quitPosted = false;
int g_quitCode = 0;
std::deque<MSG> g_queue;
std::vector<std::string> g_regMsgs;
}

namespace platform_sdl {
SDL_Window *g_window = nullptr;

void queueMessage(UINT m, WPARAM w, LPARAM l)
{
	MSG msg = {};
	msg.hwnd = g_window;
	msg.message = m;
	msg.wParam = w;
	msg.lParam = l;
	msg.time = GetTickCount();
	g_queue.push_back(msg);
}
}

// TODO: wire to the SDL window once the video layer exists
DWORD GetWindowThreadProcessId(HWND, DWORD *pid)
{
	if (pid)
		*pid = (DWORD)getpid();
	return 0;
}

ATOM RegisterClass(const WNDCLASS *wc)
{
	g_wndProc = wc->lpfnWndProc;
	return 1;
}

HWND CreateWindowEx(DWORD, const char *, const char *title, DWORD style, int x, int y, int w, int h, HWND, HMENU, HINSTANCE, void *)
{
	if (!SDL_WasInit(SDL_INIT_VIDEO))
		SDL_InitSubSystem(SDL_INIT_VIDEO);
	Uint32 fl = SDL_WINDOW_SHOWN | ((style & WS_POPUP) ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) | SDL_WINDOW_ALLOW_HIGHDPI;
	g_window = SDL_CreateWindow(title ? title : "JA2", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, fl);
	if (g_window && g_wndProc)
	{
		MSG m = {};
		g_wndProc(g_window, WM_CREATE, 0, 0);
		(void)m;
	}
	SDL_StartTextInput();
	ShowCursor(false);
	return g_window;
}

// AppKit-backed SDL window calls must run on the main thread. Calls made from the game thread are queued and run by the
// main thread's message pump (PeekMessage); they are all fire-and-forget, so running them a moment later is fine.
namespace {
std::mutex g_mainCallsLock;
std::vector<std::function<void()>> g_mainCalls;
}

namespace platform_sdl {
void runOnMainThread(std::function<void()> fn)
{
	if (pthread_main_np())
	{
		fn();
		return;
	}
	std::lock_guard<std::mutex> g(g_mainCallsLock);
	g_mainCalls.push_back(std::move(fn));
}
}

namespace {
void runQueuedMainThreadCalls()
{
	std::vector<std::function<void()>> calls;
	{
		std::lock_guard<std::mutex> g(g_mainCallsLock);
		calls.swap(g_mainCalls);
	}
	for (auto &fn : calls)
		fn();
}
}

BOOL ShowWindow(HWND h, int cmd)
{
	runOnMainThread([=]()
	{
		if (!h)
			return FALSE;
		if (cmd == SW_HIDE)
			SDL_HideWindow((SDL_Window *)h);
		else if (cmd == SW_MINIMIZE)
			SDL_MinimizeWindow((SDL_Window *)h);
		else if (cmd == SW_RESTORE)
			SDL_RestoreWindow((SDL_Window *)h);
		else
			SDL_ShowWindow((SDL_Window *)h);
		return TRUE;
	});
	return TRUE;
}

BOOL UpdateWindow(HWND)
{
	return TRUE;
}

HWND SetFocus(HWND h)
{
	runOnMainThread([=]()
	{
		if (h)
			SDL_RaiseWindow((SDL_Window *)h);
		return h;
	});
	return h;
}

BOOL SetForegroundWindow(HWND h)
{
	return SetFocus(h) != nullptr;
}

HWND FindWindowEx(HWND, HWND, const char *, const char *)
{
	return nullptr;   // single-instance check: never finds another
}

BOOL IsWindowVisible(HWND h)
{
	return h && !(SDL_GetWindowFlags((SDL_Window *)h) & SDL_WINDOW_HIDDEN);
}

BOOL GetClientRect(HWND h, RECT *r)
{
	int w = 0, hh = 0;
	if (h)
		SDL_GetWindowSize((SDL_Window *)h, &w, &hh);
	r->left = r->top = 0;
	r->right = w;
	r->bottom = hh;
	return TRUE;
}

BOOL ClientToScreen(HWND h, POINT *p)
{
	int x = 0, y = 0;
	if (h)
		SDL_GetWindowPosition((SDL_Window *)h, &x, &y);
	p->x += x;
	p->y += y;
	return TRUE;
}

BOOL ScreenToClient(HWND h, POINT *p)
{
	int x = 0, y = 0;
	if (h)
		SDL_GetWindowPosition((SDL_Window *)h, &x, &y);
	p->x -= x;
	p->y -= y;
	return TRUE;
}

BOOL AdjustWindowRectEx(RECT *, DWORD, BOOL, DWORD)
{
	return TRUE;
}

BOOL OffsetRect(RECT *r, int dx, int dy)
{
	r->left += dx;
	r->right += dx;
	r->top += dy;
	r->bottom += dy;
	return TRUE;
}

BOOL SetWindowPos(HWND h, HWND, int x, int y, int, int, UINT)
{
	runOnMainThread([=]()
	{
		if (h)
			SDL_SetWindowPosition((SDL_Window *)h, x, y);
		return TRUE;
	});
	return TRUE;
}

LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM)
{
	return 0;
}

void PostQuitMessage(int code)
{
	g_quitPosted = true;
	g_quitCode = code;
}

UINT RegisterWindowMessage(const char *name)
{
	g_regMsgs.push_back(name);
	return 0xC000 + (UINT)g_regMsgs.size();
}

int MessageBox(HWND, const char *text, const char *caption, UINT type)
{
	fprintf(stderr, "MessageBox [%s]: %s\n", caption ? caption : "", text ? text : "");
	if (!pthread_main_np())
		return 1;   // AppKit windows may only be touched from the main thread; the game thread just logs
	SDL_ShowSimpleMessageBox((type & MB_ICONERROR) ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_WARNING, caption ? caption : "", text ? text : "", g_window);
	return 1;
}

int MessageBoxW(HWND h, const wchar_t *text, const wchar_t *caption, UINT type)
{
	char t[2048], c[256];
	WideCharToMultiByte(CP_UTF8, 0, text, -1, t, sizeof t, nullptr, nullptr);
	WideCharToMultiByte(CP_UTF8, 0, caption, -1, c, sizeof c, nullptr, nullptr);
	return MessageBox(h, t, c, type);
}

extern "C++" void ja2_PresentIfDirty();

SDL_Window *ja2_GetSDLWindow()
{
	return g_window;
}

BOOL PeekMessage(MSG *m, HWND, UINT, UINT, UINT flags)
{
	// Window messages belong to the main thread (as on Windows, where another thread's queue is simply empty). AppKit also
	// throws if events are pumped anywhere else, so the game thread (e.g. DequeueAllKeyBoardEvents) just sees no messages.
	if (!pthread_main_np())
		return FALSE;
	runQueuedMainThreadCalls();
	ja2_PresentIfDirty();
	if (g_queue.empty())
		translatePendingSdlEvents();
	if (g_queue.empty())
	{
		if (g_quitPosted)
		{
			*m = MSG{};
			m->message = WM_QUIT;
			m->wParam = (WPARAM)g_quitCode;
			return TRUE;
		}
		return FALSE;
	}
	*m = g_queue.front();
	if (flags & PM_REMOVE)
		g_queue.pop_front();
	return TRUE;
}

BOOL GetMessage(MSG *m, HWND, UINT, UINT)
{
	// On Windows a message (timer, paint, mouse) wakes GetMessage almost at once, so WinMain's loop soon sees the game
	// thread's gfProgramIsRunning = FALSE (main menu Exit). Here nothing else arrives while idle, and the game only quit
	// on the next key press. Return a no-op WM_NULL after a short idle time so the caller re-checks its loop condition.
	for (Uint32 start = SDL_GetTicks();;)
	{
		if (PeekMessage(m, nullptr, 0, 0, PM_REMOVE))
			return m->message != WM_QUIT;
		if (SDL_GetTicks() - start >= 50)
		{
			*m = MSG{};
			m->hwnd = g_window;
			m->message = WM_NULL;
			return TRUE;
		}
		SDL_Delay(1);
	}
}

BOOL TranslateMessage(const MSG *)
{
	return TRUE;
}

LRESULT DispatchMessage(const MSG *m)
{
	return g_wndProc ? g_wndProc(m->hwnd, m->message, m->wParam, m->lParam) : 0;
}
#endif
