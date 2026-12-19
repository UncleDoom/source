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
	int fileDescriptor;

	FileHandle(int openedFileDescriptor) : fileDescriptor(openedFileDescriptor)
	{
		kind = HANDLE_KIND_FILE;
	}
};

struct EventHandle : HandleObject
{
	std::mutex mutex;
	bool isSignaled = false;
	bool isManualReset;

	EventHandle(bool manualReset, bool initiallySignaled) : isSignaled(initiallySignaled), isManualReset(manualReset)
	{
		kind = HANDLE_KIND_EVENT;
	}
};

// an open FindFirstFile search: the directory being read and the file name pattern to match
struct FindHandle : HandleObject
{
	DIR *directory = nullptr;
	std::string directoryPath, pattern;

	FindHandle()
	{
		kind = HANDLE_KIND_FIND;
	}
};
}
#endif
