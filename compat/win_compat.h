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

#endif // JA2_MACOS
#endif // JA2_WIN_COMPAT_H
