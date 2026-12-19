// Private to sgp/platform_sdl: what a Win32 HANDLE points to in this implementation.
// Files (files.cpp) and events/threads (threads_timers.cpp) hand these out; CloseHandle tells them apart by kind.
#pragma once
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <mutex>
#include <string>
#include <dirent.h>

namespace platform_sdl {
enum HKind
{
	HK_FILE,
	HK_EVENT,
	HK_FIND
};

struct HObj
{
	HKind kind;
};

struct HFile : HObj
{
	int fd;

	HFile(int f) : fd(f)
	{
		kind = HK_FILE;
	}
};

struct HEvent : HObj
{
	std::mutex m;
	bool set = false;
	bool manual;

	HEvent(bool man, bool init) : set(init), manual(man)
	{
		kind = HK_EVENT;
	}
};

struct HFind : HObj
{
	DIR *d = nullptr;
	std::string dir, pat;

	HFind()
	{
		kind = HK_FIND;
	}
};
}
#endif
