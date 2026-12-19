// Win32 clipboard (Unicode text only), on the SDL2 clipboard.
// Declarations live in compat/win_compat.h.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <SDL.h>
#include <string>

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
#endif
