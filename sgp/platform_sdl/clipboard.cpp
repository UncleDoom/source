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
	char *utf8Text = SDL_GetClipboardText();
	if (!utf8Text)
		return nullptr;
	size_t length = strlen(utf8Text);
	wchar_t *wideText = (wchar_t *)calloc(length + 1, sizeof(wchar_t));
	MultiByteToWideChar(CP_UTF8, 0, utf8Text, (int)length, wideText, (int)length);
	SDL_free(utf8Text);
	return wideText;   // leaked per call; TODO
}

// data is a NUL-terminated UTF-16 string; it is handed to SDL as UTF-8
HANDLE SetClipboardData(UINT, HANDLE data)
{
	const wchar_t *character = (const wchar_t *)data;
	std::string utf8Text;
	for (; *character; ++character)
	{
		if (*character < 0x80)
		{
			utf8Text += (char)*character;
		}
		else if (*character < 0x800)
		{
			utf8Text += (char)(0xC0 | (*character >> 6));
			utf8Text += (char)(0x80 | (*character & 0x3F));
		}
		else
		{
			utf8Text += (char)(0xE0 | (*character >> 12));
			utf8Text += (char)(0x80 | ((*character >> 6) & 0x3F));
			utf8Text += (char)(0x80 | (*character & 0x3F));
		}
	}
	SDL_SetClipboardText(utf8Text.c_str());
	return data;
}
#endif
