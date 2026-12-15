// Minimal Win32 / MSVC compatibility layer for the macOS (JA2_MACOS) build.
// BOOLEAN, BYTE and the Sir-Tech integer types are NOT defined here: sgp/types.h owns them.
#ifndef JA2_WIN_COMPAT_H
#define JA2_WIN_COMPAT_H

#ifdef JA2_MACOS

#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <strings.h>
#include <stdio.h>
#include <stdlib.h>
#include <limits.h>
#include <ctype.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

// ---- MSVC keywords / calling conventions ----
#define __int64        long long
#define __forceinline  inline __attribute__((always_inline))
#define __stdcall
#define __cdecl
#define __fastcall
#define __declspec(x)
#define WINAPI
#define CALLBACK
#define PASCAL
#define APIENTRY
#define FAR
#define NEAR
#define CONST const
#define __in
#define __out
#define _CRTIMP
#define __int32 int
#define __int16 short
#define __int8  char

// ---- Win32 scalar types (fixed width: LLP64 semantics on an LP64 host) ----
typedef int            BOOL;
typedef uint32_t       DWORD;
typedef uint16_t       WORD;
typedef uint32_t       UINT;
typedef int32_t        LONG;
typedef uint32_t       ULONG;
typedef int64_t        LONGLONG;
typedef uint64_t       ULONGLONG;
typedef int16_t        SHORT;
typedef uint16_t       USHORT;
typedef int            INT;
typedef float          FLOAT_;
typedef void          *LPVOID;
typedef const void    *LPCVOID;
typedef void          *HANDLE;
typedef void          *HWND;
typedef void          *HINSTANCE;
typedef void          *HMODULE;
typedef void          *HDC;
typedef void          *HICON;
typedef void          *HCURSOR;
typedef void          *HBITMAP;
typedef void          *HFONT;
typedef void          *HMENU;
typedef void          *HKEY;
typedef uintptr_t      WPARAM;
typedef intptr_t       LPARAM;
typedef intptr_t       LRESULT;
typedef char          *LPSTR;
typedef const char    *LPCSTR;
typedef char           CHAR;
typedef wchar_t        WCHAR;
typedef DWORD         *LPDWORD;
typedef BOOL          *LPBOOL;
typedef uint8_t       *LPBYTE;
typedef uint32_t       HRESULT_;
typedef int32_t        HRESULT;
typedef uintptr_t      ULONG_PTR;
typedef intptr_t       LONG_PTR;
typedef uintptr_t      DWORD_PTR;
typedef uintptr_t      UINT_PTR;
typedef intptr_t       INT_PTR;
typedef uint32_t       COLORREF;

typedef struct tagPOINT { LONG x; LONG y; } POINT;
typedef struct tagRECT  { LONG left; LONG top; LONG right; LONG bottom; } RECT;

typedef RECT          *LPRECT;
typedef const RECT    *LPCRECT;
typedef POINT         *LPPOINT;
typedef struct tagPALETTEENTRY { uint8_t peRed, peGreen, peBlue, peFlags; } PALETTEENTRY, *LPPALETTEENTRY;
typedef struct _RGNDATAHEADER { DWORD dwSize, iType, nCount, nRgnSize; RECT rcBound; } RGNDATAHEADER;
typedef struct _RGNDATA { RGNDATAHEADER rdh; char Buffer[1]; } RGNDATA, *LPRGNDATA;
typedef struct _FILETIME { DWORD dwLowDateTime; DWORD dwHighDateTime; } FILETIME, *LPFILETIME;
typedef struct _SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; } SYSTEMTIME;
typedef struct tagLOGFONTA { LONG lfHeight, lfWidth, lfEscapement, lfOrientation, lfWeight;
	uint8_t lfItalic, lfUnderline, lfStrikeOut, lfCharSet, lfOutPrecision, lfClipPrecision, lfQuality, lfPitchAndFamily;
	char lfFaceName[32]; } LOGFONT, LOGFONTA;
#define CP_ACP  0
#define CP_UTF8 65001
typedef union _LARGE_INTEGER {
	struct { DWORD LowPart; LONG HighPart; };
	LONGLONG QuadPart;
} LARGE_INTEGER;

#ifndef TRUE
#define TRUE 1
#endif
#ifndef FALSE
#define FALSE 0
#endif
#define MAX_PATH 260
#define INVALID_HANDLE_VALUE ((HANDLE)(intptr_t)-1)
#define S_OK 0
#define E_FAIL ((HRESULT)0x80004005)
#define FAILED(hr)    ((HRESULT)(hr) < 0)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define LOWORD(l) ((WORD)((uintptr_t)(l) & 0xffff))
#define HIWORD(l) ((WORD)(((uintptr_t)(l) >> 16) & 0xffff))
#define LOBYTE(w) ((uint8_t)((uintptr_t)(w) & 0xff))
#define HIBYTE(w) ((uint8_t)(((uintptr_t)(w) >> 8) & 0xff))
#define RGB(r,g,b) ((COLORREF)(((uint8_t)(r)) | ((WORD)((uint8_t)(g)) << 8) | (((DWORD)(uint8_t)(b)) << 16)))
#define ZeroMemory(p,n) memset((p),0,(n))
#define CopyMemory(d,s,n) memcpy((d),(s),(n))
#define MoveMemory(d,s,n) memmove((d),(s),(n))
#define FillMemory(p,n,v) memset((p),(v),(n))

#ifndef __min
#define __min(a,b) (((a) < (b)) ? (a) : (b))
#define __max(a,b) (((a) > (b)) ? (a) : (b))
#endif
#ifndef _countof
#define _countof(a) (sizeof(a)/sizeof((a)[0]))
#endif
#ifndef min
#define min(a,b) (((a) < (b)) ? (a) : (b))
#endif
#ifndef max
#define max(a,b) (((a) > (b)) ? (a) : (b))
#endif


#ifdef __cplusplus
#include <mach/mach_time.h>
#include <chrono>
extern "C++" {
inline DWORD GetTickCount() { using namespace std::chrono; return (DWORD)duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count(); }
inline DWORD timeGetTime() { return GetTickCount(); }
#ifndef YieldProcessor
#endif
inline void Sleep(DWORD ms) { usleep(ms * 1000u); }
// UTF-8 -> UTF-16 (2-byte wchar_t); returns number of units written incl. terminator when cb == -1
inline int MultiByteToWideChar(UINT cp, DWORD, const char *s, int cb, wchar_t *d, int cap) {
	size_t n = cb < 0 ? strlen(s) + 1 : (size_t)cb; int w = 0; size_t i = 0;
	while (i < n) {
		unsigned c = (unsigned char)s[i++]; unsigned cpnt = c;
		if (cp == 65001 && c >= 0xC0) {
			int extra = c >= 0xF0 ? 3 : c >= 0xE0 ? 2 : 1; cpnt = c & (0x3F >> extra);
			while (extra-- && i < n) cpnt = (cpnt << 6) | ((unsigned char)s[i++] & 0x3F);
		}
		if (cpnt >= 0x10000) { cpnt -= 0x10000; if (d && w + 1 < cap) { d[w] = (wchar_t)(0xD800 + (cpnt >> 10)); d[w+1] = (wchar_t)(0xDC00 + (cpnt & 0x3FF)); } w += 2; }
		else { if (d && w < cap) d[w] = (wchar_t)cpnt; ++w; }
	}
	return w;
}
inline int WideCharToMultiByte(UINT cp, DWORD, const wchar_t *s, int cc, char *d, int cap, const char *, BOOL *) {
	size_t n = cc < 0 ? ja2w_wcslen(s) + 1 : (size_t)cc; int w = 0;
	for (size_t i = 0; i < n; ++i) {
		unsigned c = s[i];
		if (cp == 65001 && c >= 0x80) {
			unsigned char b[3]; int k;
			if (c < 0x800) { b[0] = 0xC0 | (c >> 6); b[1] = 0x80 | (c & 0x3F); k = 2; }
			else { b[0] = 0xE0 | (c >> 12); b[1] = 0x80 | ((c >> 6) & 0x3F); b[2] = 0x80 | (c & 0x3F); k = 3; }
			for (int j = 0; j < k; ++j) { if (d && w < cap) d[w] = (char)b[j]; ++w; }
		} else { if (d && w < cap) d[w] = (char)c; ++w; }
	}
	return w;
}
}
#endif

// ---- MSVC CRT names ----
#define stricmp     strcasecmp
#define _stricmp    strcasecmp
#define strnicmp    strncasecmp
#define _strnicmp   strncasecmp
#define _snprintf   snprintf
#define _vsnprintf  vsnprintf
#define _strdup     strdup
#define _unlink     unlink
#define _getcwd     getcwd
#define _chdir      chdir
#define _access     access
#define _mkdir(p)   mkdir((p), 0777)
#define _fileno     fileno
#define _fseeki64   fseeko
#define _ftelli64   ftello
#define _stat       stat
#define _alloca     alloca
#define _MAX_PATH   MAX_PATH
#define _MAX_FNAME  256
#define _MAX_EXT    256
#define _MAX_DIR    260
#define _MAX_DRIVE  3

#ifdef __cplusplus
extern "C++" {
inline char *_strupr(char *s) { for (char *p = s; *p; ++p) *p = (char)toupper((unsigned char)*p); return s; }
inline char *_strlwr(char *s) { for (char *p = s; *p; ++p) *p = (char)tolower((unsigned char)*p); return s; }
inline char *_itoa(int v, char *buf, int radix) {
	if (radix == 10) { snprintf(buf, 34, "%d", v); return buf; }
	if (radix == 16) { snprintf(buf, 34, "%x", (unsigned)v); return buf; }
	if (radix == 8)  { snprintf(buf, 34, "%o", (unsigned)v); return buf; }
	// generic radix
	char tmp[40]; int n = 0; unsigned u = (unsigned)v;
	if (!u) tmp[n++] = '0';
	while (u) { int d = u % radix; tmp[n++] = (char)(d < 10 ? '0' + d : 'a' + d - 10); u /= radix; }
	for (int i = 0; i < n; ++i) buf[i] = tmp[n - 1 - i];
	buf[n] = 0; return buf;
}
inline char *itoa(int v, char *buf, int radix) { return _itoa(v, buf, radix); }
}
#endif


// ---- more Win32 surface used by the game (implemented in sgp/macos_platform.cpp unless inline) ----
#ifdef __cplusplus
#include <mutex>
#include <stdarg.h>
typedef LONG *LPLONG; typedef wchar_t *LPWSTR; typedef const wchar_t *LPCWSTR; typedef const char *LPCTSTR; typedef char *LPTSTR; typedef char TCHAR;
typedef void *HHOOK; typedef void *HGLOBAL; typedef void *HRGN; typedef void *HPALETTE; typedef void *HBRUSH; typedef void *HPEN; typedef void *HGDIOBJ; typedef void *HKL;
typedef struct tagRGBQUAD { uint8_t rgbBlue, rgbGreen, rgbRed, rgbReserved; } RGBQUAD;
typedef struct tagWAVEFORMATEX { WORD wFormatTag, nChannels; DWORD nSamplesPerSec, nAvgBytesPerSec; WORD nBlockAlign, wBitsPerSample, cbSize; } WAVEFORMATEX, *LPWAVEFORMATEX;
typedef struct tagMSG { HWND hwnd; UINT message; WPARAM wParam; LPARAM lParam; DWORD time; POINT pt; } MSG, *LPMSG;
typedef struct tagMOUSEHOOKSTRUCT { POINT pt; HWND hwnd; UINT wHitTestCode; ULONG_PTR dwExtraInfo; } MOUSEHOOKSTRUCT;
typedef struct tagMOUSEHOOKSTRUCTEX { POINT pt; HWND hwnd; UINT wHitTestCode; ULONG_PTR dwExtraInfo; DWORD mouseData; } MOUSEHOOKSTRUCTEX;
typedef struct _MEMORYSTATUS { DWORD dwLength, dwMemoryLoad; size_t dwTotalPhys, dwAvailPhys, dwTotalPageFile, dwAvailPageFile, dwTotalVirtual, dwAvailVirtual; } MEMORYSTATUS, *LPMEMORYSTATUS;
typedef struct _OSVERSIONINFO { DWORD dwOSVersionInfoSize, dwMajorVersion, dwMinorVersion, dwBuildNumber, dwPlatformId; char szCSDVersion[128]; } OSVERSIONINFO;
typedef std::recursive_mutex *CRITICAL_SECTION_IMPL;
typedef struct _CRITICAL_SECTION { void *impl; } CRITICAL_SECTION, *LPCRITICAL_SECTION;
typedef struct _SECURITY_ATTRIBUTES { DWORD nLength; void *lpSecurityDescriptor; BOOL bInheritHandle; } SECURITY_ATTRIBUTES, *LPSECURITY_ATTRIBUTES;
typedef struct _EXCEPTION_POINTERS EXCEPTION_POINTERS;
typedef struct _WIN32_FIND_DATAA { DWORD dwFileAttributes; FILETIME ftCreationTime, ftLastAccessTime, ftLastWriteTime; DWORD nFileSizeHigh, nFileSizeLow; char cFileName[MAX_PATH]; } WIN32_FIND_DATA;

#define GENERIC_READ 0x80000000u
#define GENERIC_WRITE 0x40000000u
#define FILE_SHARE_READ 1
#define FILE_SHARE_WRITE 2
#define OPEN_EXISTING 3
#define CREATE_ALWAYS 2
#define OPEN_ALWAYS 4
#define FILE_ATTRIBUTE_NORMAL 0x80
#define FILE_ATTRIBUTE_DIRECTORY 0x10
#define INFINITE 0xFFFFFFFFu
#define WAIT_OBJECT_0 0
#define WAIT_ABANDONED 0x80
#define WAIT_ABANDONED_0 0x80
#define MAXIMUM_WAIT_OBJECTS 64
#define WAIT_TIMEOUT 0x102
#define WAIT_FAILED 0xFFFFFFFFu
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define PAGE_READWRITE 4
#define EXCEPTION_EXECUTE_HANDLER 1
#define CF_UNICODETEXT 13
#define CF_TEXT 1
#define PM_NOREMOVE 0
#define PM_REMOVE 1
#define WM_MOUSEWHEEL 0x020A
#define WM_XBUTTONDOWN 0x020B
#define WM_XBUTTONUP 0x020C
#define XBUTTON1 1
#define XBUTTON2 2
#define WHEEL_DELTA 120
#define OUT_DEFAULT_PRECIS 0
#define CLIP_DEFAULT_PRECIS 0
#define ANTIALIASED_QUALITY 4
#define DEFAULT_CHARSET 1
#define VARIABLE_PITCH 2
#define FF_DONTCARE 0
#define FW_NORMAL 400
#define FW_BOLD 700
#define MAXUINT8 0xFFu
#define MAXUINT16 0xFFFFu
#define MAXUINT32 0xFFFFFFFFu
#define MAXINT32 0x7FFFFFFF
#define _abs64(x) ((__int64)llabs((long long)(x)))
#define OutputDebugString(s) ((void)fputs((s), stderr))
#define OutputDebugStringA(s) ((void)fputs((s), stderr))

extern "C++" {
template<size_t N> inline int sprintf_s(char (&buf)[N], const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, N, fmt, ap); va_end(ap); return r; }
inline int sprintf_s(char *buf, size_t n, const char *fmt, ...) { va_list ap; va_start(ap, fmt); int r = vsnprintf(buf, n, fmt, ap); va_end(ap); return r; }
BOOL GetCursorPos(POINT *p);                 // sgp/macos_platform.cpp (SDL)
BOOL ScreenToClient(HWND, POINT *p);
BOOL QueryPerformanceCounter(LARGE_INTEGER *);
BOOL QueryPerformanceFrequency(LARGE_INTEGER *);
DWORD WaitForSingleObject(HANDLE, DWORD);
BOOL CloseHandle(HANDLE);
HANDLE CreateFile(const char *, DWORD, DWORD, void *, DWORD, DWORD, HANDLE);
BOOL GetFileTime(HANDLE, FILETIME *, FILETIME *, FILETIME *);
BOOL FileTimeToSystemTime(const FILETIME *, SYSTEMTIME *);
BOOL SystemTimeToTzSpecificLocalTime(void *, SYSTEMTIME *, SYSTEMTIME *);
DWORD GetPrivateProfileString(const char *, const char *, const char *, char *, DWORD, const char *);
UINT GetPrivateProfileInt(const char *, const char *, int, const char *);
BOOL GetVersionEx(OSVERSIONINFO *);
void GlobalMemoryStatus(MEMORYSTATUS *);
HANDLE GetProcessHeap();
BOOL VirtualLock(void *, size_t);
BOOL VirtualUnlock(void *, size_t);
BOOL OpenClipboard(HWND);
BOOL CloseClipboard();
BOOL EmptyClipboard();
HANDLE GetClipboardData(UINT);
HANDLE SetClipboardData(UINT, HANDLE);
BOOL IsClipboardFormatAvailable(UINT);
void *GlobalLock(HGLOBAL);
BOOL GlobalUnlock(HGLOBAL);
HGLOBAL GlobalAlloc(UINT, size_t);
HGLOBAL GlobalFree(HGLOBAL);
BOOL PeekMessage(MSG *, HWND, UINT, UINT, UINT);
BOOL GetMessage(MSG *, HWND, UINT, UINT);
BOOL TranslateMessage(const MSG *);
LRESULT DispatchMessage(const MSG *);
DWORD GetWindowThreadProcessId(HWND, DWORD *);
HKL GetKeyboardLayout(DWORD);
void InitializeCriticalSection(CRITICAL_SECTION *);
void DeleteCriticalSection(CRITICAL_SECTION *);
void EnterCriticalSection(CRITICAL_SECTION *);
void LeaveCriticalSection(CRITICAL_SECTION *);
}

#include "compat/win_vk.h"
#define ERROR_INSUFFICIENT_BUFFER 122
#define HEAP_ZERO_MEMORY 8
#define GMEM_DDESHARE 0x2000
#define VER_PLATFORM_WIN32s 0
#define VER_PLATFORM_WIN32_WINDOWS 1
#define VER_PLATFORM_WIN32_NT 2
#define EXCEPTION_ACCESS_VIOLATION 0xC0000005u
#define EXCEPTION_CONTINUE_SEARCH 0
#define CLR_INVALID 0xFFFFFFFFu
#define RDH_RECTANGLES 1
#define LPTR 0x40
#define __try try
#define __except(x) catch(...)
#define LF_FACESIZE 32
#define YieldProcessor() ((void)0)
#define TIME_PERIODIC 1
#define TIMERR_NOERROR 0
typedef void VOID;
typedef UINT MMRESULT;
typedef struct timecaps_tag { UINT wPeriodMin, wPeriodMax; } TIMECAPS;
typedef void (*LPTIMECALLBACK)(UINT, UINT, DWORD, DWORD, DWORD);   // DWORD (not DWORD_PTR): matches the game's callbacks
typedef void (*TIMERPROC)(HWND, UINT, UINT_PTR, DWORD);
typedef DWORD (*LPTHREAD_START_ROUTINE)(LPVOID);
typedef struct HRSRC__ *HRSRC;
extern "C++" {
DWORD GetLastError();
HANDLE HeapAlloc(HANDLE, DWORD, size_t);
BOOL HeapFree(HANDLE, DWORD, void *);
HANDLE FindFirstFile(const char *, WIN32_FIND_DATA *);
BOOL FindNextFile(HANDLE, WIN32_FIND_DATA *);
BOOL FindClose(HANDLE);
void _splitpath(const char *, char *drive, char *dir, char *fname, char *ext);
BOOL SetEvent(HANDLE);
HANDLE CreateEvent(void *, BOOL, BOOL, const char *);
BOOL KillTimer(HWND, UINT_PTR);
void *VirtualAlloc(void *, size_t, DWORD, DWORD);
BOOL VirtualFree(void *, size_t, DWORD);
MMRESULT timeGetDevCaps(TIMECAPS *, UINT);
MMRESULT timeBeginPeriod(UINT);
MMRESULT timeEndPeriod(UINT);
MMRESULT timeSetEvent(UINT, UINT, LPTIMECALLBACK, DWORD, UINT);
UINT_PTR SetTimer(HWND, UINT_PTR, UINT, TIMERPROC);
void _makepath(char *, const char *, const char *, const char *, const char *);
SHORT GetAsyncKeyState(int);
SHORT GetKeyState(int);
DWORD WaitForMultipleObjects(DWORD, const HANDLE *, BOOL, DWORD);
DWORD WaitForMultipleObjectsEx(DWORD, const HANDLE *, BOOL, DWORD, BOOL);
BOOL TryEnterCriticalSection(CRITICAL_SECTION *);
DWORD GetCurrentThreadId();
MMRESULT timeKillEvent(UINT);
HANDLE CreateThread(void *, size_t, LPTHREAD_START_ROUTINE, LPVOID, DWORD, DWORD *);
}
#define GMEM_MOVEABLE 2
#define GMEM_ZEROINIT 0x40
#define GHND 0x42
#endif

#ifdef __cplusplus
#include "compat/win_window.h"
// RAII replacement for SEH __try/__finally pairs that only release a critical section
struct Ja2CsLeave { CRITICAL_SECTION *cs; explicit Ja2CsLeave(CRITICAL_SECTION *c) : cs(c) {} ~Ja2CsLeave() { LeaveCriticalSection(cs); } };
#endif
#endif // JA2_MACOS
#endif // JA2_WIN_COMPAT_H
