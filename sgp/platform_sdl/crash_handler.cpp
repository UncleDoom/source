// Prints a backtrace when the game dies of a fatal signal (crash handler for the macOS port).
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
