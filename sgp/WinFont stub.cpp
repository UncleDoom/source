// GDI-based fonts (CJK / Windows system fonts) are not available on macOS; the bitmap SGP fonts are used instead.
// TODO: SDL_ttf / CoreText if the Chinese or Russian builds are ever needed.
#include "sgp.h"
#include "WinFont.h"

INT32 WinFontMap[MAX_WINFONTMAP];
INT32 TOOLTIP_IFONT = -1;
INT32 TOOLTIP_IFONT_BOLD = -1;

void InitWinFonts() {}
void ShutdownWinFonts() {}
void InitTooltipFonts() {}
void ShutdownTooltipFonts() {}
INT32 CreateWinFont(LOGFONT &) { return -1; }
void DeleteWinFont(INT32) {}
void SetWinFontBackColor(INT32, COLORVAL *) {}
void SetWinFontForeColor(INT32, COLORVAL *) {}
void PrintWinFont(UINT32, INT32, INT32, INT32, STR16, ...) {}
INT16 WinFontStringPixLength(const CHAR16 *, INT32) { return 0; }
INT16 GetWinFontHeight(INT32) { return 0; }
