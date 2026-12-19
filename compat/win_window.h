// Window / message / hook scaffolding for the macOS build. Backed by SDL2 in sgp/platform_sdl/ (window.cpp, input.cpp).
#pragma once
#include "compat/win_compat.h"
#ifdef __cplusplus
#define WM_NULL 0x0000
#define WM_CREATE 0x0001
#define WM_DESTROY 0x0002
#define WM_MOVE 0x0003
#define WM_SIZE 0x0005
#define WM_ACTIVATE 0x0006
#define WM_SETFOCUS 0x0007
#define WM_KILLFOCUS 0x0008
#define WM_CLOSE 0x0010
#define WM_QUIT 0x0012
#define WM_ACTIVATEAPP 0x001C
#define WM_SETCURSOR 0x0020
#define WM_GETMINMAXINFO 0x0024
#define WM_KEYFIRST 0x0100
#define WM_KEYDOWN 0x0100
#define WM_KEYUP 0x0101
#define WM_CHAR 0x0102
#define WM_SYSKEYDOWN 0x0104
#define WM_SYSKEYUP 0x0105
#define WM_KEYLAST 0x0109
#define WM_TIMER 0x0113
#define WM_MOUSEMOVE 0x0200
#define WM_LBUTTONDOWN 0x0201
#define WM_LBUTTONUP 0x0202
#define WM_RBUTTONDOWN 0x0204
#define WM_RBUTTONUP 0x0205
#define WM_MBUTTONDOWN 0x0207
#define WM_MBUTTONUP 0x0208
#define WM_DEVICECHANGE 0x0219
#define WM_USER 0x0400
#define KF_ALTDOWN 0x2000
#define WH_MOUSE 7
#define WH_KEYBOARD_LL 13
#define CS_HREDRAW 2
#define CS_VREDRAW 1
#define WS_POPUP 0x80000000u
#define WS_VISIBLE 0x10000000u
#define WS_SYSMENU 0x00080000u
#define WS_MAXIMIZEBOX 0x00010000u
#define WS_OVERLAPPEDWINDOW 0x00CF0000u
#define WS_EX_APPWINDOW 0x00040000u
#define WS_EX_TOPMOST 0x00000008u
#define SWP_NOSIZE 1
#define SWP_NOZORDER 4
#define SWP_SHOWWINDOW 0x40
#define SW_HIDE 0
#define SW_MINIMIZE 6
#define SW_RESTORE 9
#define MB_OK 0
#define MB_ICONERROR 0x10
#define MB_ICONEXCLAMATION 0x30
#define MB_TASKMODAL 0x2000
#define MSH_MOUSEWHEEL "MSWHEEL_ROLLMSG"
#define MAKEINTRESOURCE(i) ((const char *)(uintptr_t)(WORD)(i))
#define IS_ERROR(hr) (((uint32_t)(hr) >> 31) == 1)
#define EXCEPTION_ILLEGAL_INSTRUCTION 0xC000001Du
#define EXCEPTION_IN_PAGE_ERROR 0xC0000006u
#define EXCEPTION_STACK_OVERFLOW 0xC00000FDu
#define EXCEPTION_ARRAY_BOUNDS_EXCEEDED 0xC000008Cu
#define EXCEPTION_INT_DIVIDE_BY_ZERO 0xC0000094u
#define EXCEPTION_PRIV_INSTRUCTION 0xC0000096u

typedef LRESULT (*WNDPROC)(HWND, UINT, WPARAM, LPARAM);
typedef LRESULT (*HOOKPROC)(int, WPARAM, LPARAM);
typedef struct tagWNDCLASS { UINT style; WNDPROC lpfnWndProc; int cbClsExtra, cbWndExtra; HINSTANCE hInstance; HICON hIcon; HCURSOR hCursor; HBRUSH hbrBackground; const char *lpszMenuName; const char *lpszClassName; } WNDCLASS;
typedef struct tagMINMAXINFO { POINT ptReserved, ptMaxSize, ptMaxPosition, ptMinTrackSize, ptMaxTrackSize; } MINMAXINFO;
struct _EXCEPTION_RECORD { DWORD ExceptionCode; DWORD ExceptionFlags; void *ExceptionAddress; };
struct _EXCEPTION_POINTERS { _EXCEPTION_RECORD *ExceptionRecord; void *ContextRecord; };
typedef LONG (*PVECTORED_EXCEPTION_HANDLER_T)(_EXCEPTION_POINTERS *);

extern "C++" {
typedef WORD ATOM;
ATOM RegisterClass(const WNDCLASS *);
HWND CreateWindowEx(DWORD, const char *cls, const char *title, DWORD style, int x, int y, int w, int h, HWND, HMENU, HINSTANCE, void *);
BOOL ShowWindow(HWND, int);
BOOL UpdateWindow(HWND);
HWND SetFocus(HWND);
BOOL SetForegroundWindow(HWND);
HWND FindWindowEx(HWND, HWND, const char *, const char *);
BOOL IsWindowVisible(HWND);
BOOL GetClientRect(HWND, RECT *);
BOOL ClientToScreen(HWND, POINT *);
BOOL AdjustWindowRectEx(RECT *, DWORD, BOOL, DWORD);
BOOL OffsetRect(RECT *, int, int);
BOOL SetWindowPos(HWND, HWND, int, int, int, int, UINT);
HCURSOR SetCursor(HCURSOR);
int ShowCursor(BOOL);
BOOL ClipCursor(const RECT *);
BOOL GetClipCursor(RECT *);
BOOL SetCursorPos(int, int);
LRESULT DefWindowProc(HWND, UINT, WPARAM, LPARAM);
void PostQuitMessage(int);
UINT RegisterWindowMessage(const char *);
int MessageBox(HWND, const char *, const char *, UINT);
int MessageBoxW(HWND, const wchar_t *, const wchar_t *, UINT);
BOOL FreeConsole();
HHOOK SetWindowsHookEx(int, HOOKPROC, HINSTANCE, DWORD);
BOOL UnhookWindowsHookEx(HHOOK);
LRESULT CallNextHookEx(HHOOK, int, WPARAM, LPARAM);
int lstrcmpiW(const wchar_t *, const wchar_t *);
DWORD GetModuleFileNameA(HMODULE, char *, DWORD);
HMODULE GetModuleHandleW(const wchar_t *);
const wchar_t *GetCommandLineW();
HINSTANCE ShellExecuteA(HWND, const char *, const char *, const char *, const char *, int);
void *AddVectoredExceptionHandler(ULONG, PVECTORED_EXCEPTION_HANDLER_T);
}
#endif
