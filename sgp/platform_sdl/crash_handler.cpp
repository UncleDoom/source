// Crash handler for the macOS port. When the game dies of a fatal signal it prints, to stderr (the terminal, or
// ja2_macos.log when the game was not started from one):
//   - which signal, the address of a bad memory access, and on which thread;
//   - a backtrace with function names and source file:line for the game's own frames (looked up by atos in the debug
//     info; the build keeps line tables for this);
//   - in an AddressSanitizer build, ASan's own report (what was accessed and where that memory came from), which ASan
//     otherwise writes only to its log_path file.
// Set JA2_NO_CRASH_HANDLER to turn it off. Everything here runs inside a signal handler of a process that is about to
// die: it avoids malloc and stdio streams, and is best effort.
#include <dlfcn.h>
#include <fcntl.h>
#include <limits.h>
#include <mach-o/dyld.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ucontext.h>
#include <sys/wait.h>
#include <unistd.h>

#if defined(__has_feature)
#if __has_feature(address_sanitizer)
#define JA2_ADDRESS_SANITIZER_BUILD 1
#include <sanitizer/asan_interface.h>
#endif
#endif

namespace {
const int MAX_FRAMES = 64;
const int ATOS_TIMEOUT_MILLISECONDS = 15000;

char g_executablePath[PATH_MAX];
volatile sig_atomic_t g_isAddressSanitizerReportPrinted = 0;

void writeText(const char *text)
{
	write(STDERR_FILENO, text, strlen(text));
}

const char *describeSignal(int signalNumber)
{
	switch (signalNumber)
	{
	case SIGSEGV:
		return "SIGSEGV (access to unmapped or protected memory)";
	case SIGBUS:
		return "SIGBUS (bad memory access)";
	case SIGABRT:
		return "SIGABRT (abort: failed assert, uncaught exception, or a sanitizer report)";
	case SIGILL:
		return "SIGILL (illegal instruction, e.g. __builtin_trap)";
	case SIGTRAP:
		return "SIGTRAP (trap instruction, e.g. a debug break)";
	case SIGFPE:
		return "SIGFPE (arithmetic error, e.g. integer division by zero)";
	default:
		return "fatal signal";
	}
}

void printSignalSummary(int signalNumber, const siginfo_t *signalInfo)
{
	char line[256];
	snprintf(line, sizeof line, "\n*** JA2 crashed: %s\n", describeSignal(signalNumber));
	writeText(line);
	if (signalNumber == SIGSEGV || signalNumber == SIGBUS)
	{
		const uintptr_t faultAddress = (uintptr_t)signalInfo->si_addr;
		snprintf(line, sizeof line, "    bad address: 0x%lx%s\n", (unsigned long)faultAddress,
			faultAddress < 0x10000 ? " (near 0: most likely a NULL pointer, or NULL plus a field offset)" : "");
		writeText(line);
	}
	char threadName[64] = "";
	pthread_getname_np(pthread_self(), threadName, sizeof threadName);
	uint64_t threadId = 0;
	pthread_threadid_np(nullptr, &threadId);
	snprintf(line, sizeof line, "    thread: %s%s%s (id %llu)\n", pthread_main_np() ? "main thread" : "not the main thread",
		threadName[0] ? ", " : "", threadName, (unsigned long long)threadId);
	writeText(line);
}

// Runs atos on addresses inside the game executable. Its output, one line per address and in the same order, goes to
// output (NUL-terminated). Returns false if atos could not be run.
bool symbolizeWithAtos(void *const *addresses, int addressCount, char *output, size_t outputSize)
{
	output[0] = 0;
	if (addressCount == 0 || !g_executablePath[0])
		return false;
	char loadAddress[32];
	snprintf(loadAddress, sizeof loadAddress, "%p", (const void *)_dyld_get_image_header(0));   // image 0 is the executable
	char addressTexts[MAX_FRAMES][32];
	const char *arguments[5 + MAX_FRAMES + 1] = {"/usr/bin/atos", "-o", g_executablePath, "-l", loadAddress};
	int argumentCount = 5;
	for (int i = 0; i < addressCount; ++i)
	{
		snprintf(addressTexts[i], sizeof addressTexts[i], "%p", addresses[i]);
		arguments[argumentCount++] = addressTexts[i];
	}
	arguments[argumentCount] = nullptr;

	int outputPipe[2];
	if (pipe(outputPipe) != 0)
		return false;
	const pid_t atosProcess = fork();
	if (atosProcess < 0)
	{
		close(outputPipe[0]);
		close(outputPipe[1]);
		return false;
	}
	if (atosProcess == 0)
	{
		dup2(outputPipe[1], STDOUT_FILENO);
		const int nullDevice = open("/dev/null", O_WRONLY);
		dup2(nullDevice, STDERR_FILENO);
		close(outputPipe[0]);
		close(outputPipe[1]);
		execv(arguments[0], (char *const *)arguments);
		_exit(127);
	}
	close(outputPipe[1]);

	size_t outputLength = 0;
	pollfd readable = {outputPipe[0], POLLIN, 0};
	while (outputLength + 1 < outputSize && poll(&readable, 1, ATOS_TIMEOUT_MILLISECONDS) > 0)
	{
		const ssize_t bytesRead = read(outputPipe[0], output + outputLength, outputSize - 1 - outputLength);
		if (bytesRead <= 0)
			break;
		outputLength += (size_t)bytesRead;
	}
	output[outputLength] = 0;
	close(outputPipe[0]);
	kill(atosProcess, SIGKILL);   // in case it timed out; harmless if it already exited
	waitpid(atosProcess, nullptr, 0);
	return outputLength > 0;
}

// Copies the next line of text (up to '\n') to line and advances text past it.
void takeLine(const char *&text, char *line, size_t lineSize)
{
	size_t length = 0;
	while (*text && *text != '\n')
	{
		if (length + 1 < lineSize)
			line[length++] = *text;
		++text;
	}
	if (*text == '\n')
		++text;
	line[length] = 0;
}

bool isInSameFunction(const void *first, const void *second)
{
	Dl_info firstInfo;
	Dl_info secondInfo;
	return dladdr(first, &firstInfo) && dladdr(second, &secondInfo) && firstInfo.dli_saddr == secondInfo.dli_saddr;
}

// The interrupted thread's call stack, from its registers. backtrace() would only follow the saved frame records,
// which leaves out the function that faulted when it is a leaf that never saved one.
int collectFrames(const ucontext_t *context, void **frames)
{
#if defined(__arm64__)
	void *const programCounter = (void *)context->uc_mcontext->__ss.__pc;
	void *const linkRegister = (void *)context->uc_mcontext->__ss.__lr;
	uintptr_t framePointer = (uintptr_t)context->uc_mcontext->__ss.__fp;
#elif defined(__x86_64__)
	void *const programCounter = (void *)context->uc_mcontext->__ss.__rip;
	void *const linkRegister = nullptr;
	uintptr_t framePointer = (uintptr_t)context->uc_mcontext->__ss.__rbp;
#endif
	int frameCount = 0;
	frames[frameCount++] = programCounter;
	// Each frame record is {caller's frame record, return address}.
	const void *firstReturnAddress = framePointer ? ((void *const *)framePointer)[1] : nullptr;
	// A leaf function keeps its return address in the link register only. After a call inside a non-leaf function the
	// link register points back into that same function, so only take it when it is somewhere else.
	if (linkRegister && linkRegister != firstReturnAddress && !isInSameFunction(linkRegister, programCounter))
		frames[frameCount++] = linkRegister;
	while (framePointer && (framePointer % sizeof(void *)) == 0 && frameCount < MAX_FRAMES)
	{
		void *const *frameRecord = (void *const *)framePointer;
		if (!frameRecord[1])
			break;
		frames[frameCount++] = frameRecord[1];
		const uintptr_t callerFramePointer = (uintptr_t)frameRecord[0];
		if (callerFramePointer <= framePointer)   // stacks grow down: a caller's record is always higher
			break;
		framePointer = callerFramePointer;
	}
	return frameCount;
}

void printBacktrace(const ucontext_t *context)
{
	void *frames[MAX_FRAMES];
	const int frameCount = collectFrames(context, frames);

	// Look up the game's own frames with atos. Every frame but the interrupted one is a return address, which points
	// after the call; one byte back gives the line of the call itself.
	const void *executableHeader = _dyld_get_image_header(0);
	void *executableAddresses[MAX_FRAMES];
	int executableAddressCount = 0;
	for (int i = 0; i < frameCount; ++i)
	{
		Dl_info frameInfo;
		if (dladdr(frames[i], &frameInfo) && frameInfo.dli_fbase == executableHeader)
			executableAddresses[executableAddressCount++] = (char *)frames[i] - (i == 0 ? 0 : 1);
	}
	static char atosOutput[MAX_FRAMES * 512];
	const bool isSymbolized = symbolizeWithAtos(executableAddresses, executableAddressCount, atosOutput, sizeof atosOutput);
	const char *nextAtosLine = atosOutput;

	writeText("    backtrace (innermost first):\n");
	for (int i = 0; i < frameCount; ++i)
	{
		char line[1024];
		Dl_info frameInfo;
		const bool isKnown = dladdr(frames[i], &frameInfo) != 0;
		if (isKnown && frameInfo.dli_fbase == executableHeader && isSymbolized)
		{
			char atosLine[900];
			takeLine(nextAtosLine, atosLine, sizeof atosLine);
			snprintf(line, sizeof line, "    #%-2d %s\n", i, atosLine);
		}
		else if (isKnown)
		{
			const char *imagePath = frameInfo.dli_fname ? frameInfo.dli_fname : "?";
			const char *imageName = strrchr(imagePath, '/') ? strrchr(imagePath, '/') + 1 : imagePath;
			const char *symbolName = frameInfo.dli_sname ? frameInfo.dli_sname : "?";
			const long offset = frameInfo.dli_saddr ? (long)((char *)frames[i] - (char *)frameInfo.dli_saddr) : 0;
			snprintf(line, sizeof line, "    #%-2d %s (in %s) + %ld\n", i, symbolName, imageName, offset);
		}
		else
		{
			snprintf(line, sizeof line, "    #%-2d %p\n", i, frames[i]);
		}
		writeText(line);
	}
}

void handleFatalSignal(int signalNumber, siginfo_t *signalInfo, void *context)
{
	if (signalNumber == SIGABRT && g_isAddressSanitizerReportPrinted)
	{
		char line[128];
		snprintf(line, sizeof line, "*** (AddressSanitizer report above; run_ja2_asan.sh also keeps it in gamedir/ja2_asan.%d)\n", (int)getpid());
		writeText(line);
	}
	else
	{
		printSignalSummary(signalNumber, signalInfo);
		printBacktrace((const ucontext_t *)context);
	}
	// SA_RESETHAND has restored the default action: re-raise, so the system crash report is still written
	raise(signalNumber);
}

#ifdef JA2_ADDRESS_SANITIZER_BUILD
void printAddressSanitizerReport(const char *report)
{
	writeText("\n*** JA2 stopped by AddressSanitizer:\n");
	writeText(report);
	g_isAddressSanitizerReportPrinted = 1;
}
#endif
}

// Called first thing in main() (sgp.cpp). A static-initialiser would not do: nothing else refers to this file, so the
// linker would leave it out of the executable.
void JA2MacInstallCrashHandler()
{
	if (getenv("JA2_NO_CRASH_HANDLER"))
		return;
	uint32_t pathSize = sizeof g_executablePath;
	if (_NSGetExecutablePath(g_executablePath, &pathSize) != 0)
		g_executablePath[0] = 0;

	struct sigaction action = {};
	action.sa_sigaction = handleFatalSignal;
	action.sa_flags = SA_SIGINFO | SA_RESETHAND;
	sigemptyset(&action.sa_mask);
#ifdef JA2_ADDRESS_SANITIZER_BUILD
	// ASan reports bad memory accesses itself (and better: which allocation the address belongs to), then aborts;
	// so keep its SIGSEGV/SIGBUS handlers and just copy its report to stderr.
	__asan_set_error_report_callback(printAddressSanitizerReport);
	const int handledSignals[] = {SIGABRT, SIGILL, SIGTRAP};
#else
	const int handledSignals[] = {SIGSEGV, SIGBUS, SIGABRT, SIGILL, SIGTRAP, SIGFPE};
#endif
	for (int signalNumber : handledSignals)
		sigaction(signalNumber, &action, nullptr);
}
