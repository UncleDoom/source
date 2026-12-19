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
WNDPROC g_windowProcedure = nullptr;
bool g_isQuitPosted = false;
int g_quitExitCode = 0;
std::deque<MSG> g_messageQueue;
std::vector<std::string> g_registeredMessageNames;   // message N is 0xC000 + N
}

namespace platform_sdl {
SDL_Window *g_window = nullptr;

void queueMessage(UINT messageId, WPARAM wParam, LPARAM lParam)
{
	MSG message = {};
	message.hwnd = g_window;
	message.message = messageId;
	message.wParam = wParam;
	message.lParam = lParam;
	message.time = GetTickCount();
	g_messageQueue.push_back(message);
}
}

// TODO: wire to the SDL window once the video layer exists
DWORD GetWindowThreadProcessId(HWND, DWORD *processId)
{
	if (processId)
		*processId = (DWORD)getpid();
	return 0;
}

ATOM RegisterClass(const WNDCLASS *windowClass)
{
	g_windowProcedure = windowClass->lpfnWndProc;
	return 1;
}

HWND CreateWindowEx(DWORD, const char *, const char *title, DWORD style, int x, int y, int width, int height, HWND, HMENU, HINSTANCE, void *)
{
	if (!SDL_WasInit(SDL_INIT_VIDEO))
		SDL_InitSubSystem(SDL_INIT_VIDEO);
	Uint32 windowFlags = SDL_WINDOW_SHOWN | ((style & WS_POPUP) ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) | SDL_WINDOW_ALLOW_HIGHDPI;
	g_window = SDL_CreateWindow(title ? title : "JA2", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height, windowFlags);
	if (g_window && g_windowProcedure)
	{
		MSG unusedMessage = {};
		g_windowProcedure(g_window, WM_CREATE, 0, 0);
		(void)unusedMessage;
	}
	SDL_StartTextInput();
	ShowCursor(false);
	return g_window;
}

// AppKit-backed SDL window calls must run on the main thread. Calls made from the game thread are queued and run by the
// main thread's message pump (PeekMessage); they are all fire-and-forget, so running them a moment later is fine.
namespace {
std::mutex g_mainThreadCallsLock;
std::vector<std::function<void()>> g_mainThreadCalls;
}

namespace platform_sdl {
void runOnMainThread(std::function<void()> call)
{
	if (pthread_main_np())
	{
		call();
		return;
	}
	std::lock_guard<std::mutex> lock(g_mainThreadCallsLock);
	g_mainThreadCalls.push_back(std::move(call));
}
}

namespace {
void runQueuedMainThreadCalls()
{
	std::vector<std::function<void()>> calls;
	{
		std::lock_guard<std::mutex> lock(g_mainThreadCallsLock);
		calls.swap(g_mainThreadCalls);
	}
	for (auto &call : calls)
		call();
}
}

BOOL ShowWindow(HWND window, int showCommand)
{
	runOnMainThread([=]()
	{
		if (!window)
			return FALSE;
		if (showCommand == SW_HIDE)
			SDL_HideWindow((SDL_Window *)window);
		else if (showCommand == SW_MINIMIZE)
			SDL_MinimizeWindow((SDL_Window *)window);
		else if (showCommand == SW_RESTORE)
			SDL_RestoreWindow((SDL_Window *)window);
		else
			SDL_ShowWindow((SDL_Window *)window);
		return TRUE;
	});
	return TRUE;
}

BOOL UpdateWindow(HWND)
{
	return TRUE;
}

HWND SetFocus(HWND window)
{
	runOnMainThread([=]()
	{
		if (window)
			SDL_RaiseWindow((SDL_Window *)window);
		return window;
	});
	return window;
}

BOOL SetForegroundWindow(HWND window)
{
	return SetFocus(window) != nullptr;
}

HWND FindWindowEx(HWND, HWND, const char *, const char *)
{
	return nullptr;   // single-instance check: never finds another
}

BOOL IsWindowVisible(HWND window)
{
	return window && !(SDL_GetWindowFlags((SDL_Window *)window) & SDL_WINDOW_HIDDEN);
}

BOOL GetClientRect(HWND window, RECT *rect)
{
	int width = 0, height = 0;
	if (window)
		SDL_GetWindowSize((SDL_Window *)window, &width, &height);
	rect->left = rect->top = 0;
	rect->right = width;
	rect->bottom = height;
	return TRUE;
}

BOOL ClientToScreen(HWND window, POINT *point)
{
	int windowX = 0, windowY = 0;
	if (window)
		SDL_GetWindowPosition((SDL_Window *)window, &windowX, &windowY);
	point->x += windowX;
	point->y += windowY;
	return TRUE;
}

BOOL ScreenToClient(HWND window, POINT *point)
{
	int windowX = 0, windowY = 0;
	if (window)
		SDL_GetWindowPosition((SDL_Window *)window, &windowX, &windowY);
	point->x -= windowX;
	point->y -= windowY;
	return TRUE;
}

BOOL AdjustWindowRectEx(RECT *, DWORD, BOOL, DWORD)
{
	return TRUE;
}

BOOL OffsetRect(RECT *rect, int offsetX, int offsetY)
{
	rect->left += offsetX;
	rect->right += offsetX;
	rect->top += offsetY;
	rect->bottom += offsetY;
	return TRUE;
}

BOOL SetWindowPos(HWND window, HWND, int x, int y, int, int, UINT)
{
	runOnMainThread([=]()
	{
		if (window)
			SDL_SetWindowPosition((SDL_Window *)window, x, y);
		return TRUE;
	});
	return TRUE;
}

LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM)
{
	return 0;
}

void PostQuitMessage(int exitCode)
{
	g_isQuitPosted = true;
	g_quitExitCode = exitCode;
}

UINT RegisterWindowMessage(const char *name)
{
	g_registeredMessageNames.push_back(name);
	return 0xC000 + (UINT)g_registeredMessageNames.size();
}

int MessageBox(HWND, const char *text, const char *caption, UINT type)
{
	fprintf(stderr, "MessageBox [%s]: %s\n", caption ? caption : "", text ? text : "");
	if (!pthread_main_np())
		return 1;   // AppKit windows may only be touched from the main thread; the game thread just logs
	SDL_ShowSimpleMessageBox((type & MB_ICONERROR) ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_WARNING, caption ? caption : "", text ? text : "", g_window);
	return 1;
}

int MessageBoxW(HWND window, const wchar_t *text, const wchar_t *caption, UINT type)
{
	char utf8Text[2048], utf8Caption[256];
	WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8Text, sizeof utf8Text, nullptr, nullptr);
	WideCharToMultiByte(CP_UTF8, 0, caption, -1, utf8Caption, sizeof utf8Caption, nullptr, nullptr);
	return MessageBox(window, utf8Text, utf8Caption, type);
}

extern "C++" void ja2_PresentIfDirty();

SDL_Window *ja2_GetSDLWindow()
{
	return g_window;
}

BOOL PeekMessage(MSG *message, HWND, UINT, UINT, UINT flags)
{
	// Window messages belong to the main thread (as on Windows, where another thread's queue is simply empty). AppKit also
	// throws if events are pumped anywhere else, so the game thread (e.g. DequeueAllKeyBoardEvents) just sees no messages.
	if (!pthread_main_np())
		return FALSE;
	runQueuedMainThreadCalls();
	ja2_PresentIfDirty();
	if (g_messageQueue.empty())
		translatePendingSdlEvents();
	if (g_messageQueue.empty())
	{
		if (g_isQuitPosted)
		{
			*message = MSG{};
			message->message = WM_QUIT;
			message->wParam = (WPARAM)g_quitExitCode;
			return TRUE;
		}
		return FALSE;
	}
	*message = g_messageQueue.front();
	if (flags & PM_REMOVE)
		g_messageQueue.pop_front();
	return TRUE;
}

BOOL GetMessage(MSG *message, HWND, UINT, UINT)
{
	// On Windows a message (timer, paint, mouse) wakes GetMessage almost at once, so WinMain's loop soon sees the game
	// thread's gfProgramIsRunning = FALSE (main menu Exit). Here nothing else arrives while idle, and the game only quit
	// on the next key press. Return a no-op WM_NULL after a short idle time so the caller re-checks its loop condition.
	for (Uint32 startTicks = SDL_GetTicks();;)
	{
		if (PeekMessage(message, nullptr, 0, 0, PM_REMOVE))
			return message->message != WM_QUIT;
		if (SDL_GetTicks() - startTicks >= 50)
		{
			*message = MSG{};
			message->hwnd = g_window;
			message->message = WM_NULL;
			return TRUE;
		}
		SDL_Delay(1);
	}
}

BOOL TranslateMessage(const MSG *)
{
	return TRUE;
}

LRESULT DispatchMessage(const MSG *message)
{
	return g_windowProcedure ? g_windowProcedure(message->hwnd, message->message, message->wParam, message->lParam) : 0;
}
#endif
