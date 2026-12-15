// Win32 API subset implemented on top of POSIX / SDL2 for the macOS build.
// Declarations live in compat/win_compat.h. Anything that is only partly implemented is marked TODO.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <SDL.h>
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <string>
#include <vector>
#include <dirent.h>
#include <fnmatch.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <sys/sysctl.h>
#include <mach/mach_time.h>

// ---------- handles ----------
namespace {
enum HKind { HK_FILE, HK_EVENT, HK_FIND };
struct HObj { HKind kind; };
struct HFile : HObj { int fd; HFile(int f) : fd(f) { kind = HK_FILE; } };
struct HEvent : HObj { std::mutex m; bool set = false; bool manual; HEvent(bool man, bool init) : set(init), manual(man) { kind = HK_EVENT; } };
struct HFind : HObj { DIR *d = nullptr; std::string dir, pat; HFind() { kind = HK_FIND; } };
}

DWORD GetLastError() { return (DWORD)errno; }

// ---------- cursor / messages (TODO: wire to the SDL window once the video layer exists) ----------
BOOL GetCursorPos(POINT *p) { int x = 0, y = 0; SDL_GetMouseState(&x, &y); p->x = x; p->y = y; return TRUE; }
BOOL ScreenToClient(HWND, POINT *) { return TRUE; }
BOOL PeekMessage(MSG *, HWND, UINT, UINT, UINT) { return FALSE; }
BOOL GetMessage(MSG *, HWND, UINT, UINT) { return FALSE; }
BOOL TranslateMessage(const MSG *) { return FALSE; }
LRESULT DispatchMessage(const MSG *) { return 0; }
DWORD GetWindowThreadProcessId(HWND, DWORD *pid) { if (pid) *pid = (DWORD)getpid(); return 0; }
HKL GetKeyboardLayout(DWORD) { return nullptr; }

// ---------- time ----------
BOOL QueryPerformanceCounter(LARGE_INTEGER *li) { li->QuadPart = (LONGLONG)SDL_GetPerformanceCounter(); return TRUE; }
BOOL QueryPerformanceFrequency(LARGE_INTEGER *li) { li->QuadPart = (LONGLONG)SDL_GetPerformanceFrequency(); return TRUE; }

// ---------- sync ----------
HANDLE CreateEvent(void *, BOOL manual, BOOL initial, const char *) { return new HEvent(manual, initial); }
BOOL SetEvent(HANDLE h) { if (!h) return FALSE; auto *e = static_cast<HEvent *>(static_cast<HObj *>(h)); std::lock_guard<std::mutex> g(e->m); e->set = true; return TRUE; }
DWORD WaitForSingleObject(HANDLE h, DWORD ms) {
	if (!h) return WAIT_FAILED;
	auto *o = static_cast<HObj *>(h); if (o->kind != HK_EVENT) return WAIT_FAILED;
	auto *e = static_cast<HEvent *>(o);
	DWORD waited = 0;
	for (;;) {
		{ std::lock_guard<std::mutex> g(e->m); if (e->set) { if (!e->manual) e->set = false; return WAIT_OBJECT_0; } }
		if (ms != INFINITE && waited >= ms) return WAIT_TIMEOUT;
		usleep(1000); ++waited;
	}
}
BOOL CloseHandle(HANDLE h) {
	if (!h || h == INVALID_HANDLE_VALUE) return FALSE;
	auto *o = static_cast<HObj *>(h);
	if (o->kind == HK_FILE) { close(static_cast<HFile *>(o)->fd); delete static_cast<HFile *>(o); }
	else if (o->kind == HK_EVENT) delete static_cast<HEvent *>(o);
	else if (o->kind == HK_FIND) { FindClose(h); }
	return TRUE;
}
void InitializeCriticalSection(CRITICAL_SECTION *cs) { cs->impl = new std::recursive_mutex; }
void DeleteCriticalSection(CRITICAL_SECTION *cs) { delete static_cast<std::recursive_mutex *>(cs->impl); cs->impl = nullptr; }
void EnterCriticalSection(CRITICAL_SECTION *cs) { static_cast<std::recursive_mutex *>(cs->impl)->lock(); }
void LeaveCriticalSection(CRITICAL_SECTION *cs) { static_cast<std::recursive_mutex *>(cs->impl)->unlock(); }
HANDLE CreateThread(void *, size_t, LPTHREAD_START_ROUTINE fn, LPVOID arg, DWORD, DWORD *id) {
	if (id) *id = 1; std::thread(fn, arg).detach(); return new HEvent(true, false); }

// ---------- multimedia timers (thread per timer; TODO: fold into the SDL timer work) ----------
namespace {
struct MMTimer { std::atomic<bool> run{true}; std::thread th; };
std::mutex g_mmLock; std::vector<MMTimer *> g_mm;
}
MMRESULT timeGetDevCaps(TIMECAPS *tc, UINT) { tc->wPeriodMin = 1; tc->wPeriodMax = 1000; return 0; }
MMRESULT timeBeginPeriod(UINT) { return 0; }
MMRESULT timeEndPeriod(UINT) { return 0; }
MMRESULT timeSetEvent(UINT delay, UINT, LPTIMECALLBACK cb, DWORD user, UINT) {
	auto *t = new MMTimer; UINT id;
	{ std::lock_guard<std::mutex> g(g_mmLock); g_mm.push_back(t); id = (UINT)g_mm.size(); }
	t->th = std::thread([t, delay, cb, user, id]() { while (t->run) { usleep(delay * 1000); if (t->run) cb(id, 0, user, 0, 0); } });
	return id;
}
MMRESULT timeKillEvent(UINT id) {
	MMTimer *t = nullptr; { std::lock_guard<std::mutex> g(g_mmLock); if (id >= 1 && id <= g_mm.size()) { t = g_mm[id - 1]; g_mm[id - 1] = nullptr; } }
	if (t) { t->run = false; t->th.join(); delete t; } return 0;
}
BOOL KillTimer(HWND, UINT_PTR) { return TRUE; }
UINT_PTR SetTimer(HWND, UINT_PTR id, UINT, TIMERPROC) { return id; }   // TODO: sgp/timer.cpp clock via SDL timer
DWORD GetCurrentThreadId() { return (DWORD)SDL_ThreadID(); }
BOOL TryEnterCriticalSection(CRITICAL_SECTION *cs) { return static_cast<std::recursive_mutex *>(cs->impl)->try_lock(); }
DWORD WaitForMultipleObjects(DWORD n, const HANDLE *h, BOOL all, DWORD ms) {
	DWORD waited = 0;
	for (;;) { for (DWORD i = 0; i < n; ++i) if (WaitForSingleObject(h[i], 0) == WAIT_OBJECT_0) return WAIT_OBJECT_0 + i;
		if (ms != INFINITE && waited >= ms) return WAIT_TIMEOUT; usleep(1000); ++waited; } }
DWORD WaitForMultipleObjectsEx(DWORD n, const HANDLE *h, BOOL all, DWORD ms, BOOL) { return WaitForMultipleObjects(n, h, all, ms); }
void _makepath(char *out, const char *drive, const char *dir, const char *fname, const char *ext) {
	std::string s = (dir ? dir : ""); if (!s.empty() && s.back() != '/' && s.back() != '\\') s += '/'; s += fname ? fname : ""; if (ext && *ext && *ext != '.') s += '.'; s += ext ? ext : ""; strcpy(out, s.c_str()); }
SHORT GetAsyncKeyState(int) { return 0; }   // TODO: map VK_* onto SDL_GetKeyboardState in the input layer
SHORT GetKeyState(int) { return 0; }

// ---------- files ----------
HANDLE CreateFile(const char *path, DWORD access, DWORD, void *, DWORD disp, DWORD, HANDLE) {
	int fl = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
	if (disp == CREATE_ALWAYS) fl |= O_CREAT | O_TRUNC; else if (disp == OPEN_ALWAYS) fl |= O_CREAT;
	int fd = open(path, fl, 0644); if (fd < 0) return INVALID_HANDLE_VALUE; return new HFile(fd);
}
static void unixToFileTime(time_t t, FILETIME *ft) { uint64_t v = ((uint64_t)t + 11644473600ull) * 10000000ull; ft->dwLowDateTime = (DWORD)v; ft->dwHighDateTime = (DWORD)(v >> 32); }
BOOL GetFileTime(HANDLE h, FILETIME *c, FILETIME *a, FILETIME *w) {
	auto *o = static_cast<HObj *>(h); if (!o || o->kind != HK_FILE) return FALSE;
	struct stat st; if (fstat(static_cast<HFile *>(o)->fd, &st)) return FALSE;
	if (c) unixToFileTime(st.st_ctime, c); if (a) unixToFileTime(st.st_atime, a); if (w) unixToFileTime(st.st_mtime, w); return TRUE;
}
BOOL FileTimeToSystemTime(const FILETIME *ft, SYSTEMTIME *st) {
	uint64_t v = ((uint64_t)ft->dwHighDateTime << 32) | ft->dwLowDateTime; time_t t = (time_t)(v / 10000000ull - 11644473600ull);
	struct tm tmv; gmtime_r(&t, &tmv);
	st->wYear = tmv.tm_year + 1900; st->wMonth = tmv.tm_mon + 1; st->wDayOfWeek = tmv.tm_wday; st->wDay = tmv.tm_mday;
	st->wHour = tmv.tm_hour; st->wMinute = tmv.tm_min; st->wSecond = tmv.tm_sec; st->wMilliseconds = 0; return TRUE;
}
BOOL SystemTimeToTzSpecificLocalTime(void *, SYSTEMTIME *in, SYSTEMTIME *out) {
	struct tm tmv = {}; tmv.tm_year = in->wYear - 1900; tmv.tm_mon = in->wMonth - 1; tmv.tm_mday = in->wDay; tmv.tm_hour = in->wHour; tmv.tm_min = in->wMinute; tmv.tm_sec = in->wSecond;
	time_t t = timegm(&tmv); struct tm lt; localtime_r(&t, &lt);
	*out = *in; out->wYear = lt.tm_year + 1900; out->wMonth = lt.tm_mon + 1; out->wDay = lt.tm_mday; out->wHour = lt.tm_hour; out->wMinute = lt.tm_min; out->wSecond = lt.tm_sec; return TRUE;
}
HANDLE FindFirstFile(const char *spec, WIN32_FIND_DATA *fd) {
	std::string s(spec); for (auto &c : s) if (c == '\\') c = '/';
	size_t sl = s.rfind('/'); auto *f = new HFind; f->dir = sl == std::string::npos ? "." : s.substr(0, sl); f->pat = sl == std::string::npos ? s : s.substr(sl + 1);
	if (f->pat == "*.*") f->pat = "*";
	f->d = opendir(f->dir.c_str()); if (!f->d) { delete f; return INVALID_HANDLE_VALUE; }
	if (!FindNextFile(f, fd)) { FindClose(f); return INVALID_HANDLE_VALUE; } return f;
}
BOOL FindNextFile(HANDLE h, WIN32_FIND_DATA *fd) {
	auto *f = static_cast<HFind *>(static_cast<HObj *>(h));
	while (struct dirent *e = readdir(f->d)) {
		if (fnmatch(f->pat.c_str(), e->d_name, FNM_CASEFOLD)) continue;
		memset(fd, 0, sizeof *fd); strncpy(fd->cFileName, e->d_name, MAX_PATH - 1);
		fd->dwFileAttributes = (e->d_type == DT_DIR) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL; return TRUE;
	}
	return FALSE;
}
BOOL FindClose(HANDLE h) { auto *f = static_cast<HFind *>(static_cast<HObj *>(h)); if (f->d) closedir(f->d); delete f; return TRUE; }
void _splitpath(const char *path, char *drive, char *dir, char *fname, char *ext) {
	std::string s(path); for (auto &c : s) if (c == '\\') c = '/';
	if (drive) drive[0] = 0;
	size_t sl = s.rfind('/'); std::string d = sl == std::string::npos ? "" : s.substr(0, sl + 1), f = sl == std::string::npos ? s : s.substr(sl + 1);
	size_t dot = f.rfind('.'); std::string e = dot == std::string::npos ? "" : f.substr(dot); if (dot != std::string::npos) f = f.substr(0, dot);
	if (dir) strcpy(dir, d.c_str()); if (fname) strcpy(fname, f.c_str()); if (ext) strcpy(ext, e.c_str());
}

// ---------- .ini ----------
DWORD GetPrivateProfileString(const char *sec, const char *key, const char *def, char *out, DWORD n, const char *file) {
	std::string cur, val = def ? def : ""; FILE *fp = fopen(file, "r");
	if (fp) { char line[1024]; while (fgets(line, sizeof line, fp)) {
		std::string l(line); while (!l.empty() && (l.back() == '\n' || l.back() == '\r')) l.pop_back();
		if (!l.empty() && l[0] == '[') { cur = l.substr(1, l.find(']') - 1); continue; }
		size_t eq = l.find('='); if (eq == std::string::npos || strcasecmp(cur.c_str(), sec) || strcasecmp(l.substr(0, eq).c_str(), key)) continue;
		val = l.substr(eq + 1); break; } fclose(fp); }
	strncpy(out, val.c_str(), n ? n - 1 : 0); if (n) out[n - 1] = 0; return (DWORD)strlen(out);
}
UINT GetPrivateProfileInt(const char *sec, const char *key, int def, const char *file) {
	char b[64]; GetPrivateProfileString(sec, key, "", b, sizeof b, file); return b[0] ? (UINT)atoi(b) : (UINT)def; }

// ---------- system / memory ----------
BOOL GetVersionEx(OSVERSIONINFO *v) { v->dwMajorVersion = 10; v->dwMinorVersion = 0; v->dwBuildNumber = 0; v->dwPlatformId = VER_PLATFORM_WIN32_NT; v->szCSDVersion[0] = 0; return TRUE; }
void GlobalMemoryStatus(MEMORYSTATUS *m) {
	uint64_t mem = 0; size_t len = sizeof mem; sysctlbyname("hw.memsize", &mem, &len, nullptr, 0);
	memset(m, 0, sizeof *m); m->dwLength = sizeof *m; m->dwTotalPhys = m->dwAvailPhys = (size_t)(mem > 0xFFFFFFFFull ? 0xFFFFFFFFull : mem); m->dwTotalVirtual = m->dwAvailVirtual = m->dwTotalPhys; }
HANDLE GetProcessHeap() { return (HANDLE)1; }
HANDLE HeapAlloc(HANDLE, DWORD flags, size_t n) { return (flags & HEAP_ZERO_MEMORY) ? calloc(1, n) : malloc(n); }
BOOL HeapFree(HANDLE, DWORD, void *p) { free(p); return TRUE; }
void *VirtualAlloc(void *, size_t n, DWORD, DWORD) { return calloc(1, n); }
BOOL VirtualFree(void *p, size_t, DWORD) { free(p); return TRUE; }
BOOL VirtualLock(void *, size_t) { return TRUE; }
BOOL VirtualUnlock(void *, size_t) { return TRUE; }

// ---------- clipboard / global memory ----------
HGLOBAL GlobalAlloc(UINT, size_t n) { return calloc(1, n ? n : 1); }
HGLOBAL GlobalFree(HGLOBAL h) { free(h); return nullptr; }
void *GlobalLock(HGLOBAL h) { return h; }
BOOL GlobalUnlock(HGLOBAL) { return TRUE; }
BOOL OpenClipboard(HWND) { return TRUE; }
BOOL CloseClipboard() { return TRUE; }
BOOL EmptyClipboard() { return TRUE; }
BOOL IsClipboardFormatAvailable(UINT) { return SDL_HasClipboardText(); }
HANDLE GetClipboardData(UINT) {
	char *t = SDL_GetClipboardText(); if (!t) return nullptr; size_t n = strlen(t);
	wchar_t *w = (wchar_t *)calloc(n + 1, sizeof(wchar_t)); MultiByteToWideChar(CP_UTF8, 0, t, (int)n, w, (int)n); SDL_free(t); return w; }   // leaked per call; TODO
HANDLE SetClipboardData(UINT, HANDLE h) {
	const wchar_t *w = (const wchar_t *)h; std::string u; for (; *w; ++w) { if (*w < 0x80) u += (char)*w; else if (*w < 0x800) { u += (char)(0xC0 | (*w >> 6)); u += (char)(0x80 | (*w & 0x3F)); } else { u += (char)(0xE0 | (*w >> 12)); u += (char)(0x80 | ((*w >> 6) & 0x3F)); u += (char)(0x80 | (*w & 0x3F)); } }
	SDL_SetClipboardText(u.c_str()); return h; }
#endif
