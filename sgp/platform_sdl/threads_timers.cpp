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
BOOL QueryPerformanceCounter(LARGE_INTEGER *counter)
{
	counter->QuadPart = (LONGLONG)SDL_GetPerformanceCounter();
	return TRUE;
}

BOOL QueryPerformanceFrequency(LARGE_INTEGER *frequency)
{
	frequency->QuadPart = (LONGLONG)SDL_GetPerformanceFrequency();
	return TRUE;
}

// ---------- sync ----------
HANDLE CreateEvent(void *, BOOL manualReset, BOOL initiallySignaled, const char *)
{
	return new EventHandle(manualReset, initiallySignaled);
}

BOOL SetEvent(HANDLE handle)
{
	if (!handle)
		return FALSE;
	auto *event = static_cast<EventHandle *>(static_cast<HandleObject *>(handle));
	std::lock_guard<std::mutex> lock(event->mutex);
	event->isSignaled = true;
	return TRUE;
}

DWORD WaitForSingleObject(HANDLE handle, DWORD timeoutMilliseconds)
{
	if (!handle)
		return WAIT_FAILED;
	auto *object = static_cast<HandleObject *>(handle);
	if (object->kind != HANDLE_KIND_EVENT)
		return WAIT_FAILED;
	auto *event = static_cast<EventHandle *>(object);
	DWORD waitedMilliseconds = 0;
	for (;;)
	{
		{
			std::lock_guard<std::mutex> lock(event->mutex);
			if (event->isSignaled)
			{
				if (!event->isManualReset)
					event->isSignaled = false;
				return WAIT_OBJECT_0;
			}
		}
		if (timeoutMilliseconds != INFINITE && waitedMilliseconds >= timeoutMilliseconds)
			return WAIT_TIMEOUT;
		usleep(1000);
		++waitedMilliseconds;
	}
}

BOOL CloseHandle(HANDLE handle)
{
	if (!handle || handle == INVALID_HANDLE_VALUE)
		return FALSE;
	auto *object = static_cast<HandleObject *>(handle);
	if (object->kind == HANDLE_KIND_FILE)
	{
		close(static_cast<FileHandle *>(object)->fileDescriptor);
		delete static_cast<FileHandle *>(object);
	}
	else if (object->kind == HANDLE_KIND_EVENT)
	{
		delete static_cast<EventHandle *>(object);
	}
	else if (object->kind == HANDLE_KIND_FIND)
	{
		FindClose(handle);
	}
	return TRUE;
}

void InitializeCriticalSection(CRITICAL_SECTION *criticalSection)
{
	criticalSection->impl = new std::recursive_mutex;
}

void DeleteCriticalSection(CRITICAL_SECTION *criticalSection)
{
	delete static_cast<std::recursive_mutex *>(criticalSection->impl);
	criticalSection->impl = nullptr;
}

void EnterCriticalSection(CRITICAL_SECTION *criticalSection)
{
	static_cast<std::recursive_mutex *>(criticalSection->impl)->lock();
}

void LeaveCriticalSection(CRITICAL_SECTION *criticalSection)
{
	static_cast<std::recursive_mutex *>(criticalSection->impl)->unlock();
}

HANDLE CreateThread(void *, size_t, LPTHREAD_START_ROUTINE threadFunction, LPVOID argument, DWORD, DWORD *threadId)
{
	if (threadId)
		*threadId = 1;
	std::thread(threadFunction, argument).detach();
	return new EventHandle(true, false);
}

// ---------- multimedia timers (thread per timer; TODO: fold into the SDL timer work) ----------
namespace {
struct MultimediaTimer
{
	std::atomic<bool> isRunning{true};
	std::thread thread;
};

std::mutex g_multimediaTimersLock;
std::vector<MultimediaTimer *> g_multimediaTimers;   // timer id N is at index N - 1
}

MMRESULT timeGetDevCaps(TIMECAPS *capabilities, UINT)
{
	capabilities->wPeriodMin = 1;
	capabilities->wPeriodMax = 1000;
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

MMRESULT timeSetEvent(UINT delayMilliseconds, UINT, LPTIMECALLBACK callback, DWORD userData, UINT)
{
	auto *timer = new MultimediaTimer;
	UINT timerId;
	{
		std::lock_guard<std::mutex> lock(g_multimediaTimersLock);
		g_multimediaTimers.push_back(timer);
		timerId = (UINT)g_multimediaTimers.size();
	}
	timer->thread = std::thread([timer, delayMilliseconds, callback, userData, timerId]()
	{
		while (timer->isRunning)
		{
			usleep(delayMilliseconds * 1000);
			if (timer->isRunning)
				callback(timerId, 0, userData, 0, 0);
		}
	});
	return timerId;
}

MMRESULT timeKillEvent(UINT timerId)
{
	MultimediaTimer *timer = nullptr;
	{
		std::lock_guard<std::mutex> lock(g_multimediaTimersLock);
		if (timerId >= 1 && timerId <= g_multimediaTimers.size())
		{
			timer = g_multimediaTimers[timerId - 1];
			g_multimediaTimers[timerId - 1] = nullptr;
		}
	}
	if (timer)
	{
		timer->isRunning = false;
		timer->thread.join();
		delete timer;
	}
	return 0;
}

// SetTimer with a TIMERPROC (sgp/timer.cpp's Clock, which advances GetClock()) runs the callback on a helper thread.
// SetTimer without one would post WM_TIMER to run GameLoop on the main thread; the game loop is already driven by the
// JA2 notify thread (Timer Control.cpp), so that variant stays a no-op.
namespace {
struct WindowTimer
{
	std::atomic<bool> isRunning{true};
	std::thread thread;
};

std::mutex g_windowTimersLock;
std::map<UINT_PTR, WindowTimer *> g_windowTimers;
}

BOOL KillTimer(HWND, UINT_PTR timerId)
{
	WindowTimer *timer = nullptr;
	{
		std::lock_guard<std::mutex> lock(g_windowTimersLock);
		auto found = g_windowTimers.find(timerId);
		if (found != g_windowTimers.end())
		{
			timer = found->second;
			g_windowTimers.erase(found);
		}
	}
	if (timer)
	{
		timer->isRunning = false;
		timer->thread.join();
		delete timer;
	}
	return TRUE;
}

UINT_PTR SetTimer(HWND window, UINT_PTR timerId, UINT intervalMilliseconds, TIMERPROC timerProcedure)
{
	if (!timerProcedure)
		return timerId;
	KillTimer(window, timerId);
	auto *timer = new WindowTimer;
	const UINT sleepMilliseconds = intervalMilliseconds ? intervalMilliseconds : 1;
	timer->thread = std::thread([timer, window, timerId, sleepMilliseconds, timerProcedure]()
	{
		while (timer->isRunning)
		{
			timerProcedure(window, WM_TIMER, timerId, GetTickCount());
			usleep(sleepMilliseconds * 1000);
		}
	});
	std::lock_guard<std::mutex> lock(g_windowTimersLock);
	g_windowTimers[timerId] = timer;
	return timerId;
}

DWORD GetCurrentThreadId()
{
	return (DWORD)SDL_ThreadID();
}

BOOL TryEnterCriticalSection(CRITICAL_SECTION *criticalSection)
{
	return static_cast<std::recursive_mutex *>(criticalSection->impl)->try_lock();
}

DWORD WaitForMultipleObjects(DWORD handleCount, const HANDLE *handles, BOOL waitForAll, DWORD timeoutMilliseconds)
{
	DWORD waitedMilliseconds = 0;
	for (;;)
	{
		for (DWORD i = 0; i < handleCount; ++i)
		{
			if (WaitForSingleObject(handles[i], 0) == WAIT_OBJECT_0)
				return WAIT_OBJECT_0 + i;
		}
		if (timeoutMilliseconds != INFINITE && waitedMilliseconds >= timeoutMilliseconds)
			return WAIT_TIMEOUT;
		usleep(1000);
		++waitedMilliseconds;
	}
}

DWORD WaitForMultipleObjectsEx(DWORD handleCount, const HANDLE *handles, BOOL waitForAll, DWORD timeoutMilliseconds, BOOL)
{
	return WaitForMultipleObjects(handleCount, handles, waitForAll, timeoutMilliseconds);
}
#endif
