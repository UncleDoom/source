// Private to sgp/platform_sdl: what a Win32 HANDLE points to in this implementation.
// Files (files.cpp) and events/threads (threads_timers.cpp) hand these out; CloseHandle tells them apart by kind.
#pragma once
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <mutex>
#include <string>
#include <dirent.h>

namespace platform_sdl {
enum HandleKind
{
	HANDLE_KIND_FILE,
	HANDLE_KIND_EVENT,
	HANDLE_KIND_FIND
};

struct HandleObject
{
	HandleKind kind;
};

struct FileHandle : HandleObject
{
	int fd;

	FileHandle(int f) : fd(f)
	{
		kind = HANDLE_KIND_FILE;
	}
};

struct EventHandle : HandleObject
{
	std::mutex m;
	bool set = false;
	bool manual;

	EventHandle(bool man, bool init) : set(init), manual(man)
	{
		kind = HANDLE_KIND_EVENT;
	}
};

struct FindHandle : HandleObject
{
	DIR *d = nullptr;
	std::string dir, pat;

	FindHandle()
	{
		kind = HANDLE_KIND_FIND;
	}
};
}
#endif
