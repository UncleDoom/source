// Win32 events, waits, critical sections, threads, timers and the performance counter, on std::thread and SDL2.
// Declarations live in compat/win_compat.h. Anything that is only partly implemented is marked TODO.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include "handles.h"
#include <SDL.h>
#include <atomic>
#include <map>
#include <mutex>
#include <thread>
#include <vector>

using namespace platform_sdl;

// ---------- time ----------
BOOL QueryPerformanceCounter(LARGE_INTEGER *li)
{
	li->QuadPart = (LONGLONG)SDL_GetPerformanceCounter();
	return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER *li)
{
	li->QuadPart = (LONGLONG)SDL_GetPerformanceFrequency();
	return TRUE;
}

// ---------- sync ----------
HANDLE CreateEvent(void *, BOOL manual, BOOL initial, const char *)
{
	return new HEvent(manual, initial);
}

BOOL SetEvent(HANDLE h)
{
	if (!h)
		return FALSE;
	auto *e = static_cast<HEvent *>(static_cast<HObj *>(h));
	std::lock_guard<std::mutex> g(e->m);
	e->set = true;
	return TRUE;
}

DWORD WaitForSingleObject(HANDLE h, DWORD ms)
{
	if (!h)
		return WAIT_FAILED;
	auto *o = static_cast<HObj *>(h);
	if (o->kind != HK_EVENT)
		return WAIT_FAILED;
	auto *e = static_cast<HEvent *>(o);
	DWORD waited = 0;
	for (;;)
	{
		{
			std::lock_guard<std::mutex> g(e->m);
			if (e->set)
			{
				if (!e->manual)
					e->set = false;
				return WAIT_OBJECT_0;
			}
		}
		if (ms != INFINITE && waited >= ms)
			return WAIT_TIMEOUT;
		usleep(1000);
		++waited;
	}
}

BOOL CloseHandle(HANDLE h)
{
	if (!h || h == INVALID_HANDLE_VALUE)
		return FALSE;
	auto *o = static_cast<HObj *>(h);
	if (o->kind == HK_FILE)
	{
		close(static_cast<HFile *>(o)->fd);
		delete static_cast<HFile *>(o);
	}
	else if (o->kind == HK_EVENT)
	{
		delete static_cast<HEvent *>(o);
	}
	else if (o->kind == HK_FIND)
	{
		FindClose(h);
	}
	return TRUE;
}

void InitializeCriticalSection(CRITICAL_SECTION *cs)
{
	cs->impl = new std::recursive_mutex;
}

void DeleteCriticalSection(CRITICAL_SECTION *cs)
{
	delete static_cast<std::recursive_mutex *>(cs->impl);
	cs->impl = nullptr;
}

void EnterCriticalSection(CRITICAL_SECTION *cs)
{
	static_cast<std::recursive_mutex *>(cs->impl)->lock();
}

void LeaveCriticalSection(CRITICAL_SECTION *cs)
{
	static_cast<std::recursive_mutex *>(cs->impl)->unlock();
}

HANDLE CreateThread(void *, size_t, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD, DWORD *id)
{
	if (id)
		*id = 1;
	std::thread(fn, arg).detach();
	return new HEvent(true, false);
}

// ---------- multimedia timers (thread per timer; TODO: fold into the SDL timer work) ----------
namespace {
struct MMTimer
{
	std::atomic<bool> run{true};
	std::thread th;
};

std::mutex g_mmLock;
std::vector<MMTimer *> g_mm;
}

MMRESULT timeGetDevCaps(TIMECAPS *tc, UINT)
{
	tc->wPeriodMin = 1;
	tc->wPeriodMax = 1000;
	return 0;
}

MMRESULT timeBeginPeriod(UINT)
{
	return 0;
}

MMRESULT timeEndPeriod(UINT)
{
	return 0;
}

MMRESULT timeSetEvent(UINT delay, UINT, LPTIMECALLBACK cb, DWORD user, UINT)
{
	auto *t = new MMTimer;
	UINT id;
	{
		std::lock_guard<std::mutex> g(g_mmLock);
		g_mm.push_back(t);
		id = (UINT)g_mm.size();
	}
	t->th = std::thread([t, delay, cb, user, id]()
	{
		while (t->run)
		{
			usleep(delay * 1000);
			if (t->run)
				cb(id, 0, user, 0, 0);
		}
	});
	return id;
}

MMRESULT timeKillEvent(UINT id)
{
	MMTimer *t = nullptr;
	{
		std::lock_guard<std::mutex> g(g_mmLock);
		if (id >= 1 && id <= g_mm.size())
		{
			t = g_mm[id - 1];
			g_mm[id - 1] = nullptr;
		}
	}
	if (t)
	{
		t->run = false;
		t->th.join();
		delete t;
	}
	return 0;
}

// SetTimer with a TIMERPROC (sgp/timer.cpp's Clock, which advances GetClock()) runs the callback on a helper thread.
// SetTimer without one would post WM_TIMER to run GameLoop on the main thread; the game loop is already driven by the
// JA2 notify thread (Timer Control.cpp), so that variant stays a no-op.
namespace {
struct WinTimer
{
	std::atomic<bool> run{true};
	std::thread th;
};

std::mutex g_winTimersLock;
std::map<UINT_PTR, WinTimer *> g_winTimers;
}

BOOL KillTimer(HWND, UINT_PTR id)
{
	WinTimer *t = nullptr;
	{
		std::lock_guard<std::mutex> g(g_winTimersLock);
		auto it = g_winTimers.find(id);
		if (it != g_winTimers.end())
		{
			t = it->second;
			g_winTimers.erase(it);
		}
	}
	if (t)
	{
		t->run = false;
		t->th.join();
		delete t;
	}
	return TRUE;
}

UINT_PTR SetTimer(HWND h, UINT_PTR id, UINT elapse, TIMERPROC proc)
{
	if (!proc)
		return id;
	KillTimer(h, id);
	auto *t = new WinTimer;
	const UINT ms = elapse ? elapse : 1;
	t->th = std::thread([t, h, id, ms, proc]()
	{
		while (t->run)
		{
			proc(h, WM_TIMER, id, GetTickCount());
			usleep(ms * 1000);
		}
	});
	std::lock_guard<std::mutex> g(g_winTimersLock);
	g_winTimers[id] = t;
	return id;
}

DWORD GetCurrentThreadId()
{
	return (DWORD)SDL_ThreadID();
}

BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs)
{
	return static_cast<std::recursive_mutex *>(cs->impl)->try_lock();
}

DWORD WaitForMultipleObjects(DWORD n, const HANDLE *h, BOOL all, DWORD ms)
{
	DWORD waited = 0;
	for (;;)
	{
		for (DWORD i = 0; i < n; ++i)
		{
			if (WaitForSingleObject(h[i], 0) == WAIT_OBJECT_0)
				return WAIT_OBJECT_0 + i;
		}
		if (ms != INFINITE && waited >= ms)
			return WAIT_TIMEOUT;
		usleep(1000);
		++waited;
	}
}

DWORD WaitForMultipleObjectsEx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL)
{
	return WaitForMultipleObjects(n, h, all, ms);
}
#endif
