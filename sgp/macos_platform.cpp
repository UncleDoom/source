#include <map>
#include <functional>
#include <pthread.h>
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

// libc++.dylib ships basic_string<wchar_t> compiled for 4-byte wchar_t. Instantiate it here (2-byte, -fshort-wchar) so every
// call binds to this executable's copy (weak-def-coalesce) instead of the dylib's.
template class std::basic_string<wchar_t>;

// ---------- handles ----------
namespace {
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

DWORD GetLastError()
{
	return (DWORD)errno;
}

// ---------- cursor / messages (TODO: wire to the SDL window once the video layer exists) ----------
DWORD GetWindowThreadProcessId(HWND, DWORD *pid)
{
	if (pid)
		*pid = (DWORD)getpid();
	return 0;
}

HKL GetKeyboardLayout(DWORD)
{
	return nullptr;
}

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

void _makepath(char *out, const char *drive, const char *dir, const char *fname, const char *ext)
{
	std::string s = (dir ? dir : "");
	if (!s.empty() && s.back() != '/' && s.back() != '\\')
		s += '/';
	s += fname ? fname : "";
	if (ext && *ext && *ext != '.')
		s += '.';
	s += ext ? ext : "";
	strcpy(out, s.c_str());
}

// ---------- files ----------
HANDLE CreateFile(const char *path, DWORD access, DWORD, void *, DWORD disp, DWORD, HANDLE)
{
	int fl = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
	if (disp == CREATE_ALWAYS)
		fl |= O_CREAT | O_TRUNC;
	else if (disp == OPEN_ALWAYS)
		fl |= O_CREAT;
	int fd = open(path, fl, 0644);
	if (fd < 0)
		return INVALID_HANDLE_VALUE;
	return new HFile(fd);
}

static void unixToFileTime(time_t t, FILETIME *ft)
{
	uint64_t v = ((uint64_t)t + 11644473600ull) * 10000000ull;
	ft->dwLowDateTime = (DWORD)v;
	ft->dwHighDateTime = (DWORD)(v >> 32);
}

BOOL GetFileTime(HANDLE h, FILETIME *c, FILETIME *a, FILETIME *w)
{
	auto *o = static_cast<HObj *>(h);
	if (!o || o->kind != HK_FILE)
		return FALSE;
	struct stat st;
	if (fstat(static_cast<HFile *>(o)->fd, &st))
		return FALSE;
	if (c)
		unixToFileTime(st.st_ctime, c);
	if (a)
		unixToFileTime(st.st_atime, a);
	if (w)
		unixToFileTime(st.st_mtime, w);
	return TRUE;
}

BOOL FileTimeToSystemTime(const FILETIME *ft, SYSTEMTIME *st)
{
	uint64_t v = ((uint64_t)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
	time_t t = (time_t)(v / 10000000ull - 11644473600ull);
	struct tm tmv;
	gmtime_r(&t, &tmv);
	st->wYear = tmv.tm_year + 1900;
	st->wMonth = tmv.tm_mon + 1;
	st->wDayOfWeek = tmv.tm_wday;
	st->wDay = tmv.tm_mday;
	st->wHour = tmv.tm_hour;
	st->wMinute = tmv.tm_min;
	st->wSecond = tmv.tm_sec;
	st->wMilliseconds = 0;
	return TRUE;
}

BOOL SystemTimeToTzSpecificLocalTime(void *, SYSTEMTIME *in, SYSTEMTIME *out)
{
	struct tm tmv = {};
	tmv.tm_year = in->wYear - 1900;
	tmv.tm_mon = in->wMonth - 1;
	tmv.tm_mday = in->wDay;
	tmv.tm_hour = in->wHour;
	tmv.tm_min = in->wMinute;
	tmv.tm_sec = in->wSecond;
	time_t t = timegm(&tmv);
	struct tm lt;
	localtime_r(&t, &lt);
	*out = *in;
	out->wYear = lt.tm_year + 1900;
	out->wMonth = lt.tm_mon + 1;
	out->wDay = lt.tm_mday;
	out->wHour = lt.tm_hour;
	out->wMinute = lt.tm_min;
	out->wSecond = lt.tm_sec;
	return TRUE;
}

HANDLE FindFirstFile(const char *spec, WIN32_FIND_DATA *fd)
{
	std::string s(spec);
	for (auto &c : s)
	{
		if (c == '\\')
			c = '/';
	}
	size_t sl = s.rfind('/');
	auto *f = new HFind;
	f->dir = sl == std::string::npos ? "." : s.substr(0, sl);
	f->pat = sl == std::string::npos ? s : s.substr(sl + 1);
	if (f->pat == "*.*")
		f->pat = "*";
	f->d = opendir(f->dir.c_str());
	if (!f->d)
	{
		delete f;
		return INVALID_HANDLE_VALUE;
	}
	if (!FindNextFile(f, fd))
	{
		FindClose(f);
		return INVALID_HANDLE_VALUE;
	}
	return f;
}

BOOL FindNextFile(HANDLE h, WIN32_FIND_DATA *fd)
{
	auto *f = static_cast<HFind *>(static_cast<HObj *>(h));
	while (struct dirent *e = readdir(f->d))
	{
		if (fnmatch(f->pat.c_str(), e->d_name, FNM_CASEFOLD))
			continue;
		memset(fd, 0, sizeof *fd);
		strncpy(fd->cFileName, e->d_name, MAX_PATH - 1);
		fd->dwFileAttributes = (e->d_type == DT_DIR) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
		return TRUE;
	}
	return FALSE;
}

BOOL FindClose(HANDLE h)
{
	auto *f = static_cast<HFind *>(static_cast<HObj *>(h));
	if (f->d)
		closedir(f->d);
	delete f;
	return TRUE;
}

void _splitpath(const char *path, char *drive, char *dir, char *fname, char *ext)
{
	std::string s(path);
	for (auto &c : s)
	{
		if (c == '\\')
			c = '/';
	}
	if (drive)
		drive[0] = 0;
	size_t sl = s.rfind('/');
	std::string d = sl == std::string::npos ? "" : s.substr(0, sl + 1), f = sl == std::string::npos ? s : s.substr(sl + 1);
	size_t dot = f.rfind('.');
	std::string e = dot == std::string::npos ? "" : f.substr(dot);
	if (dot != std::string::npos)
		f = f.substr(0, dot);
	if (dir)
		strcpy(dir, d.c_str());
	if (fname)
		strcpy(fname, f.c_str());
	if (ext)
		strcpy(ext, e.c_str());
}

// ---------- .ini ----------
DWORD GetPrivateProfileString(const char *sec, const char *key, const char *def, char *out, DWORD n, const char *file)
{
	std::string cur, val = def ? def : "";
	FILE *fp = fopen(file, "r");
	if (fp)
	{
		char line[1024];
		while (fgets(line, sizeof line, fp))
		{
			std::string l(line);
			while (!l.empty() && (l.back() == '\n' || l.back() == '\r'))
				l.pop_back();
			if (!l.empty() && l[0] == '[')
			{
				cur = l.substr(1, l.find(']') - 1);
				continue;
			}
			size_t eq = l.find('=');
			if (eq == std::string::npos || strcasecmp(cur.c_str(), sec) || strcasecmp(l.substr(0, eq).c_str(), key))
				continue;
			val = l.substr(eq + 1);
			break;
		}
		fclose(fp);
	}
	strncpy(out, val.c_str(), n ? n - 1 : 0);
	if (n)
		out[n - 1] = 0;
	return (DWORD)strlen(out);
}

UINT GetPrivateProfileInt(const char *sec, const char *key, int def, const char *file)
{
	char b[64];
	GetPrivateProfileString(sec, key, "", b, sizeof b, file);
	return b[0] ? (UINT)atoi(b) : (UINT)def;
}

// ---------- system / memory ----------
BOOL GetVersionEx(OSVERSIONINFO *v)
{
	v->dwMajorVersion = 10;
	v->dwMinorVersion = 0;
	v->dwBuildNumber = 0;
	v->dwPlatformId = VER_PLATFORM_WIN32_NT;
	v->szCSDVersion[0] = 0;
	return TRUE;
}

void GlobalMemoryStatus(MEMORYSTATUS *m)
{
	uint64_t mem = 0;
	size_t len = sizeof mem;
	sysctlbyname("hw.memsize", &mem, &len, nullptr, 0);
	memset(m, 0, sizeof *m);
	m->dwLength = sizeof *m;
	m->dwTotalPhys = m->dwAvailPhys = (size_t)(mem > 0xFFFFFFFFull ? 0xFFFFFFFFull : mem);
	m->dwTotalVirtual = m->dwAvailVirtual = m->dwTotalPhys;
}

HANDLE GetProcessHeap()
{
	return (HANDLE)1;
}

HANDLE HeapAlloc(HANDLE, DWORD flags, size_t n)
{
	return (flags & HEAP_ZERO_MEMORY) ? calloc(1, n) : malloc(n);
}

BOOL HeapFree(HANDLE, DWORD, void *p)
{
	free(p);
	return TRUE;
}

void *VirtualAlloc(void *, size_t n, DWORD, DWORD)
{
	return calloc(1, n);
}

BOOL VirtualFree(void *p, size_t, DWORD)
{
	free(p);
	return TRUE;
}

BOOL VirtualLock(void *, size_t)
{
	return TRUE;
}

BOOL VirtualUnlock(void *, size_t)
{
	return TRUE;
}

// ---------- clipboard / global memory ----------
HGLOBAL GlobalAlloc(UINT, size_t n)
{
	return calloc(1, n ? n : 1);
}

HGLOBAL GlobalFree(HGLOBAL h)
{
	free(h);
	return nullptr;
}

void *GlobalLock(HGLOBAL h)
{
	return h;
}

BOOL GlobalUnlock(HGLOBAL)
{
	return TRUE;
}

BOOL OpenClipboard(HWND)
{
	return TRUE;
}

BOOL CloseClipboard()
{
	return TRUE;
}

BOOL EmptyClipboard()
{
	return TRUE;
}

BOOL IsClipboardFormatAvailable(UINT)
{
	return SDL_HasClipboardText();
}

HANDLE GetClipboardData(UINT)
{
	char *t = SDL_GetClipboardText();
	if (!t)
		return nullptr;
	size_t n = strlen(t);
	wchar_t *w = (wchar_t *)calloc(n + 1, sizeof(wchar_t));
	MultiByteToWideChar(CP_UTF8, 0, t, (int)n, w, (int)n);
	SDL_free(t);
	return w;   // leaked per call; TODO
}

HANDLE SetClipboardData(UINT, HANDLE h)
{
	const wchar_t *w = (const wchar_t *)h;
	std::string u;
	for (; *w; ++w)
	{
		if (*w < 0x80)
		{
			u += (char)*w;
		}
		else if (*w < 0x800)
		{
			u += (char)(0xC0 | (*w >> 6));
			u += (char)(0x80 | (*w & 0x3F));
		}
		else
		{
			u += (char)(0xE0 | (*w >> 12));
			u += (char)(0x80 | ((*w >> 6) & 0x3F));
			u += (char)(0x80 | (*w & 0x3F));
		}
	}
	SDL_SetClipboardText(u.c_str());
	return h;
}

// ======================================================================
// Windows, messages and hooks on SDL2
//   SDL events are turned into the WM_* messages / mouse-hook calls the game's input.cpp and
//   sgp.cpp already understand, so the existing WindowProcedure/hook code keeps working.
// ======================================================================
#include <deque>
namespace {
SDL_Window *g_window = nullptr;
WNDPROC g_wndProc = nullptr;
HOOKPROC g_mouseHook = nullptr;
bool g_quitPosted = false;
int g_quitCode = 0;
std::deque<MSG> g_queue;
std::vector<std::string> g_regMsgs;

int vkFromKey(SDL_Keycode k)
{
	if (k >= 'a' && k <= 'z')
		return k - 32;
	if (k >= '0' && k <= '9')
		return k;
	switch (k)
	{
	case SDLK_BACKSPACE:
		return VK_BACK;
	case SDLK_TAB:
		return VK_TAB;
	case SDLK_RETURN:
		return VK_RETURN;
	case SDLK_ESCAPE:
		return VK_ESCAPE;
	case SDLK_SPACE:
		return VK_SPACE;
	case SDLK_PAGEUP:
		return VK_PRIOR;
	case SDLK_PAGEDOWN:
		return VK_NEXT;
	case SDLK_END:
		return VK_END;
	case SDLK_HOME:
		return VK_HOME;
	case SDLK_LEFT:
		return VK_LEFT;
	case SDLK_UP:
		return VK_UP;
	case SDLK_RIGHT:
		return VK_RIGHT;
	case SDLK_DOWN:
		return VK_DOWN;
	case SDLK_INSERT:
		return VK_INSERT;
	case SDLK_DELETE:
		return VK_DELETE;
	case SDLK_PAUSE:
		return VK_PAUSE;
	case SDLK_CAPSLOCK:
		return VK_CAPITAL;
	// Windows reports modifiers in WM_KEYDOWN/WM_SYSKEYDOWN as the generic VK_SHIFT/VK_CONTROL/VK_MENU, never the
	// left/right VK_L*/VK_R* codes; SGP's KeyDown() only recognises SHIFT/CTRL/ALT (16/17/18) and treats anything
	// else as a typed key (e.g. VK_LSHIFT = 160 ended up as a character in the IMP name fields).
	case SDLK_LSHIFT:
	case SDLK_RSHIFT:
		return VK_SHIFT;
	case SDLK_LCTRL:
	case SDLK_RCTRL:
		return VK_CONTROL;
	case SDLK_LALT:
	case SDLK_RALT:
		return VK_MENU;
	case SDLK_NUMLOCKCLEAR:
		return VK_NUMLOCK;
	case SDLK_SCROLLLOCK:
		return VK_SCROLL;
	case SDLK_PRINTSCREEN:
		return VK_SNAPSHOT;
	case SDLK_KP_0:
		return VK_NUMPAD0;
	case SDLK_KP_1:
		return VK_NUMPAD1;
	case SDLK_KP_2:
		return VK_NUMPAD2;
	case SDLK_KP_3:
		return VK_NUMPAD3;
	case SDLK_KP_4:
		return VK_NUMPAD4;
	case SDLK_KP_5:
		return VK_NUMPAD5;
	case SDLK_KP_6:
		return VK_NUMPAD6;
	case SDLK_KP_7:
		return VK_NUMPAD7;
	case SDLK_KP_8:
		return VK_NUMPAD8;
	case SDLK_KP_9:
		return VK_NUMPAD9;
	case SDLK_KP_MULTIPLY:
		return VK_MULTIPLY;
	case SDLK_KP_PLUS:
		return VK_ADD;
	case SDLK_KP_MINUS:
		return VK_SUBTRACT;
	case SDLK_KP_PERIOD:
		return VK_DECIMAL;
	case SDLK_KP_DIVIDE:
		return VK_DIVIDE;
	case SDLK_KP_ENTER:
		return VK_RETURN;
	case SDLK_SEMICOLON:
		return VK_OEM_1;
	case SDLK_EQUALS:
		return VK_OEM_PLUS;
	case SDLK_COMMA:
		return VK_OEM_COMMA;
	case SDLK_MINUS:
		return VK_OEM_MINUS;
	case SDLK_PERIOD:
		return VK_OEM_PERIOD;
	case SDLK_SLASH:
		return VK_OEM_2;
	case SDLK_BACKQUOTE:
		return VK_OEM_3;
	case SDLK_LEFTBRACKET:
		return VK_OEM_4;
	case SDLK_BACKSLASH:
		return VK_OEM_5;
	case SDLK_RIGHTBRACKET:
		return VK_OEM_6;
	case SDLK_QUOTE:
		return VK_OEM_7;
	}
	if (k >= SDLK_F1 && k <= SDLK_F12)
		return VK_F1 + (k - SDLK_F1);
	return 0;
}

void post(UINT m, WPARAM w, LPARAM l)
{
	MSG msg = {};
	msg.hwnd = g_window;
	msg.message = m;
	msg.wParam = w;
	msg.lParam = l;
	msg.time = GetTickCount();
	g_queue.push_back(msg);
}

// Last mouse position in game (logical) coordinates. SDL already scales event coordinates to the renderer's logical size,
// so this, not the OS cursor (window points), is what GetCursorPos must report for the game's coordinates to agree.
std::atomic<int> g_mouseX{0}, g_mouseY{0};

void mouseEvent(UINT m, int x, int y, DWORD data)
{
	// Keep the position inside the game picture, as a fullscreen Windows game's cursor is. When the picture is letterboxed
	// (e.g. 16:9 on a 3:2 screen), SDL reports positions in the black bars, such as negative y above the picture, and
	// the tactical edge scroll tests 'y == 0' for the top edge, so scrolling up only worked on the picture's top row.
	if (SDL_Renderer *r = g_window ? SDL_GetRenderer(g_window) : nullptr)
	{
		int lw = 0, lh = 0;
		SDL_RenderGetLogicalSize(r, &lw, &lh);
		if (lw > 0 && lh > 0)
		{
			x = x < 0 ? 0 : (x >= lw ? lw - 1 : x);
			y = y < 0 ? 0 : (y >= lh ? lh - 1 : y);
		}
	}
	g_mouseX = x;
	g_mouseY = y;
	// Windows hands mouse hooks SCREEN coordinates (input.cpp converts them with ScreenToClient); SDL gives window ones
	int wx = 0, wy = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &wx, &wy);
	MOUSEHOOKSTRUCTEX mh = {};
	mh.pt.x = x + wx;
	mh.pt.y = y + wy;
	mh.hwnd = g_window;
	mh.mouseData = data;
	if (g_mouseHook)
		g_mouseHook(0 /*HC_ACTION*/, (WPARAM)m, (LPARAM)&mh);
}

void pumpSDL()
{
	SDL_Event e;
	while (SDL_PollEvent(&e))
	{
		switch (e.type)
		{
		case SDL_QUIT:
			post(WM_CLOSE, 0, 0);
			break;
		case SDL_KEYDOWN:
		case SDL_KEYUP:
		{
			int vk = vkFromKey(e.key.keysym.sym);
			if (!vk)
				break;
			bool alt = (e.key.keysym.mod & KMOD_ALT) != 0;
			bool down = e.type == SDL_KEYDOWN;
			LPARAM l = 1 | ((LPARAM)(e.key.keysym.scancode & 0xFF) << 16) | (alt ? (LPARAM)KF_ALTDOWN << 16 : 0) | (down ? 0 : (LPARAM)1 << 31) | ((down && e.key.repeat) ? (LPARAM)1 << 30 : 0);
			post(alt ? (down ? WM_SYSKEYDOWN : WM_SYSKEYUP) : (down ? WM_KEYDOWN : WM_KEYUP), (WPARAM)vk, l);
			break;
		}
		case SDL_TEXTINPUT:
		{
			wchar_t w[64];
			int n = MultiByteToWideChar(CP_UTF8, 0, e.text.text, -1, w, 64);
			for (int i = 0; i < n - 1; ++i)
				post(WM_CHAR, (WPARAM)w[i], 1);
			break;
		}
		case SDL_MOUSEMOTION:
			mouseEvent(WM_MOUSEMOVE, e.motion.x, e.motion.y, 0);
			break;
		case SDL_MOUSEBUTTONDOWN:
		case SDL_MOUSEBUTTONUP:
		{
			bool d = e.type == SDL_MOUSEBUTTONDOWN;
			UINT m = 0;
			if (e.button.button == SDL_BUTTON_LEFT)
			{
				m = d ? WM_LBUTTONDOWN : WM_LBUTTONUP;
			}
			else if (e.button.button == SDL_BUTTON_RIGHT)
			{
				m = d ? WM_RBUTTONDOWN : WM_RBUTTONUP;
			}
			else if (e.button.button == SDL_BUTTON_MIDDLE)
			{
				m = d ? WM_MBUTTONDOWN : WM_MBUTTONUP;
			}
			else if (e.button.button == SDL_BUTTON_X1 || e.button.button == SDL_BUTTON_X2)
			{
				mouseEvent(d ? WM_XBUTTONDOWN : WM_XBUTTONUP, e.button.x, e.button.y, (DWORD)(e.button.button == SDL_BUTTON_X1 ? XBUTTON1 : XBUTTON2) << 16);
				break;
			}
			if (m)
				mouseEvent(m, e.button.x, e.button.y, 0);
			break;
		}
		case SDL_MOUSEWHEEL:
		{
			int x = g_mouseX, y = g_mouseY;
			mouseEvent(WM_MOUSEWHEEL, x, y, (DWORD)((int16_t)(e.wheel.y * WHEEL_DELTA)) << 16);
			break;
		}
		case SDL_WINDOWEVENT:
			if (e.window.event == SDL_WINDOWEVENT_FOCUS_GAINED)
			{
				post(WM_SETFOCUS, 0, 0);
				post(WM_ACTIVATEAPP, 1, 0);
			}
			else if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
			{
				post(WM_KILLFOCUS, 0, 0);
				post(WM_ACTIVATEAPP, 0, 0);
			}
			break;
		}
	}
}
}

// ---------- key state (GetKeyState / GetAsyncKeyState) ----------
// Answered from SDL's live keyboard/mouse state. A key counts as the VK that vkFromKey() gives for it, so these agree
// with the VKs in WM_KEYDOWN; the left/right modifier VKs and the mouse button VKs are handled explicitly.
// SDL updates this state in the main thread's event pump; reading it from the game thread is a benign race.
static bool MacVkDown(int vk)
{
	const Uint8 *ks = SDL_GetKeyboardState(nullptr);
	switch (vk)
	{
	case VK_LBUTTON:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_LEFT)) != 0;
	case VK_RBUTTON:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_RIGHT)) != 0;
	case VK_MBUTTON:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_MIDDLE)) != 0;
	case VK_XBUTTON1:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_X1)) != 0;
	case VK_XBUTTON2:
		return (SDL_GetMouseState(nullptr, nullptr) & SDL_BUTTON(SDL_BUTTON_X2)) != 0;
	case VK_LSHIFT:
		return ks[SDL_SCANCODE_LSHIFT];
	case VK_RSHIFT:
		return ks[SDL_SCANCODE_RSHIFT];
	case VK_LCONTROL:
		return ks[SDL_SCANCODE_LCTRL];
	case VK_RCONTROL:
		return ks[SDL_SCANCODE_RCTRL];
	case VK_LMENU:
		return ks[SDL_SCANCODE_LALT];
	case VK_RMENU:
		return ks[SDL_SCANCODE_RALT];
	}
	if (vk <= 0)
		return false;
	for (int sc = 0; sc < SDL_NUM_SCANCODES; ++sc)
	{
		if (ks[sc] && vkFromKey(SDL_GetKeyFromScancode((SDL_Scancode)sc)) == vk)
			return true;
	}
	return false;
}

static bool MacVkToggled(int vk)
{
	const SDL_Keymod m = SDL_GetModState();
	return (vk == VK_CAPITAL && (m & KMOD_CAPS)) || (vk == VK_NUMLOCK && (m & KMOD_NUM)) || (vk == VK_SCROLL && (m & KMOD_SCROLL));
}

SHORT GetAsyncKeyState(int vk)
{
	return MacVkDown(vk) ? (SHORT)0x8000 : 0;
}

SHORT GetKeyState(int vk)
{
	return (SHORT)((MacVkDown(vk) ? 0x8000 : 0) | (MacVkToggled(vk) ? 1 : 0));
}

ATOM RegisterClass(const WNDCLASS *wc)
{
	g_wndProc = wc->lpfnWndProc;
	return 1;
}

HWND CreateWindowEx(DWORD, const char *, const char *title, DWORD style, int x, int y, int w, int h, HWND, HMENU, HINSTANCE, void *)
{
	if (!SDL_WasInit(SDL_INIT_VIDEO))
		SDL_InitSubSystem(SDL_INIT_VIDEO);
	Uint32 fl = SDL_WINDOW_SHOWN | ((style & WS_POPUP) ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) | SDL_WINDOW_ALLOW_HIGHDPI;
	g_window = SDL_CreateWindow(title ? title : "JA2", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, fl);
	if (g_window && g_wndProc)
	{
		MSG m = {};
		g_wndProc(g_window, WM_CREATE, 0, 0);
		(void)m;
	}
	SDL_StartTextInput();
	ShowCursor(false);
	return g_window;
}

// AppKit-backed SDL window calls must run on the main thread. Calls made from the game thread are queued and run by the
// main thread's message pump (PeekMessage); they are all fire-and-forget, so running them a moment later is fine.
namespace {
std::mutex g_mainCallsLock;
std::vector<std::function<void()>> g_mainCalls;

void onMain(std::function<void()> fn)
{
	if (pthread_main_np())
	{
		fn();
		return;
	}
	std::lock_guard<std::mutex> g(g_mainCallsLock);
	g_mainCalls.push_back(std::move(fn));
}

void runMainCalls()
{
	std::vector<std::function<void()>> calls;
	{
		std::lock_guard<std::mutex> g(g_mainCallsLock);
		calls.swap(g_mainCalls);
	}
	for (auto &fn : calls)
		fn();
}
}

BOOL ShowWindow(HWND h, int cmd)
{
	onMain([=]()
	{
		if (!h)
			return FALSE;
		if (cmd == SW_HIDE)
			SDL_HideWindow((SDL_Window *)h);
		else if (cmd == SW_MINIMIZE)
			SDL_MinimizeWindow((SDL_Window *)h);
		else if (cmd == SW_RESTORE)
			SDL_RestoreWindow((SDL_Window *)h);
		else
			SDL_ShowWindow((SDL_Window *)h);
		return TRUE;
	});
	return TRUE;
}

BOOL UpdateWindow(HWND)
{
	return TRUE;
}

HWND SetFocus(HWND h)
{
	onMain([=]()
	{
		if (h)
			SDL_RaiseWindow((SDL_Window *)h);
		return h;
	});
	return h;
}

BOOL SetForegroundWindow(HWND h)
{
	return SetFocus(h) != nullptr;
}

HWND FindWindowEx(HWND, HWND, const char *, const char *)
{
	return nullptr;   // single-instance check: never finds another
}

BOOL IsWindowVisible(HWND h)
{
	return h && !(SDL_GetWindowFlags((SDL_Window *)h) & SDL_WINDOW_HIDDEN);
}

BOOL GetClientRect(HWND h, RECT *r)
{
	int w = 0, hh = 0;
	if (h)
		SDL_GetWindowSize((SDL_Window *)h, &w, &hh);
	r->left = r->top = 0;
	r->right = w;
	r->bottom = hh;
	return TRUE;
}

BOOL ClientToScreen(HWND h, POINT *p)
{
	int x = 0, y = 0;
	if (h)
		SDL_GetWindowPosition((SDL_Window *)h, &x, &y);
	p->x += x;
	p->y += y;
	return TRUE;
}

BOOL ScreenToClient(HWND h, POINT *p)
{
	int x = 0, y = 0;
	if (h)
		SDL_GetWindowPosition((SDL_Window *)h, &x, &y);
	p->x -= x;
	p->y -= y;
	return TRUE;
}

BOOL GetCursorPos(POINT *p)
{
	int wx = 0, wy = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &wx, &wy);
	p->x = wx + g_mouseX;
	p->y = wy + g_mouseY;
	return TRUE;
}

BOOL AdjustWindowRectEx(RECT *, DWORD, BOOL, DWORD)
{
	return TRUE;
}

BOOL OffsetRect(RECT *r, int dx, int dy)
{
	r->left += dx;
	r->right += dx;
	r->top += dy;
	r->bottom += dy;
	return TRUE;
}

BOOL SetWindowPos(HWND h, HWND, int x, int y, int, int, UINT)
{
	onMain([=]()
	{
		if (h)
			SDL_SetWindowPosition((SDL_Window *)h, x, y);
		return TRUE;
	});
	return TRUE;
}

HCURSOR SetCursor(HCURSOR c)
{
	return c;   // the game draws its own software cursor
}

int ShowCursor(BOOL show)
{
	onMain([=]()
	{
		SDL_ShowCursor(show ? SDL_ENABLE : SDL_DISABLE);
		return show;
	});
	return show;
}

BOOL ClipCursor(const RECT *r)
{
	const bool grab = r != nullptr;
	onMain([=]()
	{
		if (g_window)
			SDL_SetWindowGrab(g_window, grab ? SDL_TRUE : SDL_FALSE);
	});
	return TRUE;
}

BOOL GetClipCursor(RECT *r)
{
	return GetClientRect(g_window, r);
}

extern "C++" void ja2_LogicalToWindow(int lx, int ly, int *wx, int *wy);

BOOL SetCursorPos(int x, int y)
{
	int wx = 0, wy = 0;
	if (g_window)
		SDL_GetWindowPosition(g_window, &wx, &wy);
	const int lx = x - wx, ly = y - wy;
	g_mouseX = lx;
	g_mouseY = ly;
	onMain([=]()
	{
		if (g_window)
		{
			int px = 0, py = 0;
			ja2_LogicalToWindow(lx, ly, &px, &py);
			SDL_WarpMouseInWindow(g_window, px, py);
		}
	});
	return TRUE;
}

LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM)
{
	return 0;
}

void PostQuitMessage(int code)
{
	g_quitPosted = true;
	g_quitCode = code;
}

UINT RegisterWindowMessage(const char *name)
{
	g_regMsgs.push_back(name);
	return 0xC000 + (UINT)g_regMsgs.size();
}

int MessageBox(HWND, const char *text, const char *caption, UINT type)
{
	fprintf(stderr, "MessageBox [%s]: %s\n", caption ? caption : "", text ? text : "");
	if (!pthread_main_np())
		return 1;   // AppKit windows may only be touched from the main thread; the game thread just logs
	SDL_ShowSimpleMessageBox((type & MB_ICONERROR) ? SDL_MESSAGEBOX_ERROR : SDL_MESSAGEBOX_WARNING, caption ? caption : "", text ? text : "", g_window);
	return 1;
}

int MessageBoxW(HWND h, const wchar_t *text, const wchar_t *caption, UINT type)
{
	char t[2048], c[256];
	WideCharToMultiByte(CP_UTF8, 0, text, -1, t, sizeof t, nullptr, nullptr);
	WideCharToMultiByte(CP_UTF8, 0, caption, -1, c, sizeof c, nullptr, nullptr);
	return MessageBox(h, t, c, type);
}

BOOL FreeConsole()
{
	return TRUE;
}

HHOOK SetWindowsHookEx(int id, HOOKPROC fn, HINSTANCE, DWORD)
{
	if (id == WH_MOUSE)
		g_mouseHook = fn;
	return (HHOOK)fn;
}

BOOL UnhookWindowsHookEx(HHOOK h)
{
	if ((HOOKPROC)h == g_mouseHook)
		g_mouseHook = nullptr;
	return TRUE;
}

LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM)
{
	return 0;
}

int lstrcmpiW(const wchar_t *a, const wchar_t *b)
{
	return ja2w_wcsicmp(a, b);
}

DWORD GetModuleFileNameA(HMODULE, char *buf, DWORD n)
{
	char *p = SDL_GetBasePath();
	std::string s = p ? p : "./";
	if (p)
		SDL_free(p);
	s += "JA2";
	strncpy(buf, s.c_str(), n);
	if (n)
		buf[n - 1] = 0;
	return (DWORD)strlen(buf);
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
	std::wstring cmd = L"JA2";
	for (int i = 1; i < argc; ++i)
	{
		std::string a = argv[i];
		if (a == "--skip-intro")
			a = "-PLAY_INTRO=0";
		wchar_t w[1024];
		const int n = MultiByteToWideChar(CP_UTF8, 0, a.c_str(), -1, w, 1024);
		if (n <= 0)
			continue;
		const bool quote = a.find(' ') != std::string::npos;
		cmd += L' ';
		if (quote)
			cmd += L'"';
		cmd += w;
		if (quote)
			cmd += L'"';
	}
	g_commandLine = cmd;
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

extern "C++" void ja2_PresentIfDirty();

SDL_Window *ja2_GetSDLWindow()
{
	return g_window;
}

BOOL PeekMessage(MSG *m, HWND, UINT, UINT, UINT flags)
{
	// Window messages belong to the main thread (as on Windows, where another thread's queue is simply empty). AppKit also
	// throws if events are pumped anywhere else, so the game thread (e.g. DequeueAllKeyBoardEvents) just sees no messages.
	if (!pthread_main_np())
		return FALSE;
	runMainCalls();
	ja2_PresentIfDirty();
	if (g_queue.empty())
		pumpSDL();
	if (g_queue.empty())
	{
		if (g_quitPosted)
		{
			*m = MSG{};
			m->message = WM_QUIT;
			m->wParam = (WPARAM)g_quitCode;
			return TRUE;
		}
		return FALSE;
	}
	*m = g_queue.front();
	if (flags & PM_REMOVE)
		g_queue.pop_front();
	return TRUE;
}

BOOL GetMessage(MSG *m, HWND, UINT, UINT)
{
	// On Windows a message (timer, paint, mouse) wakes GetMessage almost at once, so WinMain's loop soon sees the game
	// thread's gfProgramIsRunning = FALSE (main menu Exit). Here nothing else arrives while idle, and the game only quit
	// on the next key press. Return a no-op WM_NULL after a short idle time so the caller re-checks its loop condition.
	for (Uint32 start = SDL_GetTicks();;)
	{
		if (PeekMessage(m, nullptr, 0, 0, PM_REMOVE))
			return m->message != WM_QUIT;
		if (SDL_GetTicks() - start >= 50)
		{
			*m = MSG{};
			m->hwnd = g_window;
			m->message = WM_NULL;
			return TRUE;
		}
		SDL_Delay(1);
	}
}

BOOL TranslateMessage(const MSG *)
{
	return TRUE;
}

LRESULT DispatchMessage(const MSG *m)
{
	return g_wndProc ? g_wndProc(m->hwnd, m->message, m->wParam, m->lParam) : 0;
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
#include <execinfo.h>
#include <unistd.h>
static void Ja2FatalSignal(int sig)
{
	void *frames[48];
	int n = backtrace(frames, 48);
	const char msg[] = "\n*** JA2 fatal signal, backtrace:\n";
	write(2, msg, sizeof(msg) - 1);
	backtrace_symbols_fd(frames, n, 2);
	signal(sig, SIG_DFL);
	raise(sig);
}

__attribute__((constructor)) static void Ja2InstallCrashHandler()
{
	if (getenv("JA2_NO_CRASH_HANDLER"))
		return;
	signal(SIGSEGV, Ja2FatalSignal);
	signal(SIGBUS, Ja2FatalSignal);
	signal(SIGABRT, Ja2FatalSignal);
	signal(SIGILL, Ja2FatalSignal);
	signal(SIGTRAP, Ja2FatalSignal);
}
