// Process-level pieces: the command line, module path and OS version, the remaining small Win32 calls, the 2-byte
// std::wstring instantiation, the crash-report stubs, and a backtrace on fatal signals.
// Declarations live in compat/win_compat.h.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <SDL.h>
#include <string>

// libc++.dylib ships basic_string<wchar_t> compiled for 4-byte wchar_t. Instantiate it here (2-byte, -fshort-wchar) so every
// call binds to this executable's copy (weak-def-coalesce) instead of the dylib's.
template class std::basic_string<wchar_t>;

BOOL GetVersionEx(OSVERSIONINFO *versionInfo)
{
	versionInfo->dwMajorVersion = 10;
	versionInfo->dwMinorVersion = 0;
	versionInfo->dwBuildNumber = 0;
	versionInfo->dwPlatformId = VER_PLATFORM_WIN32_NT;
	versionInfo->szCSDVersion[0] = 0;
	return TRUE;
}

BOOL FreeConsole()
{
	return TRUE;
}

int lstrcmpiW(const wchar_t *first, const wchar_t *second)
{
	return ja2w_wcsicmp(first, second);
}

DWORD GetModuleFileNameA(HMODULE, char *buffer, DWORD bufferSize)
{
	char *basePath = SDL_GetBasePath();
	std::string executablePath = basePath ? basePath : "./";
	if (basePath)
		SDL_free(basePath);
	executablePath += "JA2";
	strncpy(buffer, executablePath.c_str(), bufferSize);
	if (bufferSize)
		buffer[bufferSize - 1] = 0;
	return (DWORD)strlen(buffer);
}

HMODULE GetModuleHandleW(const wchar_t *)
{
	return (HMODULE)1;
}

// The command line as Windows would give it: arguments joined with spaces, quoted when they contain a space. main()
// stores it; "-KEY=value" arguments then override the [Ja2 Settings] in Ja2.ini (sgp.cpp, PopulateSectionFromCommandLine).
// "--skip-intro" is a shorthand for "-PLAY_INTRO=0" (no logo and intro videos).
static std::wstring g_commandLine = L"JA2";

void JA2MacSetCommandLine(int argc, char **argv)
{
	std::wstring commandLine = L"JA2";
	for (int i = 1; i < argc; ++i)
	{
		std::string argument = argv[i];
		if (argument == "--skip-intro")
			argument = "-PLAY_INTRO=0";
		wchar_t wideArgument[1024];
		const int wideLength = MultiByteToWideChar(CP_UTF8, 0, argument.c_str(), -1, wideArgument, 1024);
		if (wideLength <= 0)
			continue;
		const bool needsQuotes = argument.find(' ') != std::string::npos;
		commandLine += L' ';
		if (needsQuotes)
			commandLine += L'"';
		commandLine += wideArgument;
		if (needsQuotes)
			commandLine += L'"';
	}
	g_commandLine = commandLine;
}

const wchar_t *GetCommandLineW()
{
	return g_commandLine.c_str();
}

HINSTANCE ShellExecuteA(HWND, const char *, const char *, const char *, const char *, int)
{
	return nullptr;
}

void *AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER_T)
{
	return nullptr;   // crash reporter disabled on macOS
}

// ---------- crash reporting: disabled on macOS (it parses PDBs and uses SEH) ----------
#include "crash_report.h"
namespace sgp {
void raiseAssertException(unsigned, const char *, const char *)
{
}

void writeExceptionBacktrace(_EXCEPTION_POINTERS *)
{
}

void setCrashBuildId(const char *)
{
}

const char *crashBuildId()
{
	return "";
}

unsigned long imageFingerprint()
{
	return 0;
}

const wchar_t *crashReportMessage()
{
	return nullptr;
}

void setCrashUserHandle(const wchar_t *)
{
}

void processCrashTelemetry(const wchar_t *)
{
}
}
#endif

// ---- debug aid: print a native backtrace on fatal signals (set JA2_NO_CRASH_HANDLER to disable) ----
#include <signal.h>
#include <stdlib.h>
#include <execinfo.h>
#include <unistd.h>
static void printBacktraceOnFatalSignal(int signalNumber)
{
	void *frames[48];
	int frameCount = backtrace(frames, 48);
	const char banner[] = "\n*** JA2 fatal signal, backtrace:\n";
	write(2, banner, sizeof(banner) - 1);
	backtrace_symbols_fd(frames, frameCount, 2);
	signal(signalNumber, SIG_DFL);   // then re-raise, so the default action (crash report, core) still happens
	raise(signalNumber);
}

__attribute__((constructor)) static void installFatalSignalHandler()
{
	if (getenv("JA2_NO_CRASH_HANDLER"))
		return;
	signal(SIGSEGV, printBacktraceOnFatalSignal);
	signal(SIGBUS, printBacktraceOnFatalSignal);
	signal(SIGABRT, printBacktraceOnFatalSignal);
	signal(SIGILL, printBacktraceOnFatalSignal);
	signal(SIGTRAP, printBacktraceOnFatalSignal);
}
