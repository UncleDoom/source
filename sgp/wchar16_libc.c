// 2-byte replacements for the libc wide-character memory/string primitives.
//
// The port builds with -fshort-wchar (wchar_t is 16 bits, as on Windows, because the game data and saved games use UTF-16).
// libc++'s std::char_traits<wchar_t> (and so every std::wstring) lowers to __builtin_wcslen / wmemcpy / wmemmove / wmemcmp /
// wmemchr / wmemset, i.e. calls into libSystem, which assumes a 4-byte wchar_t. Defining them here makes the executable's own
// versions win (two-level namespace: references from the executable bind to the executable's definitions first).
// Deliberately no <wchar.h> and no wchar_t: everything is spelled with uint16_t.
#include <stddef.h>
#include <stdint.h>

typedef uint16_t w16;

size_t wcslen(const w16 *s) { const w16 *p = s; while (*p) ++p; return (size_t)(p - s); }
w16 *wmemcpy(w16 *d, const w16 *s, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = s[i]; return d; }
w16 *wmemmove(w16 *d, const w16 *s, size_t n)
{
	if (d <= s || d >= s + n) { for (size_t i = 0; i < n; ++i) d[i] = s[i]; }
	else { for (size_t i = n; i > 0; --i) d[i - 1] = s[i - 1]; }
	return d;
}
int wmemcmp(const w16 *a, const w16 *b, size_t n) { for (size_t i = 0; i < n; ++i) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1; return 0; }
w16 *wmemchr(const w16 *s, w16 c, size_t n) { for (size_t i = 0; i < n; ++i) if (s[i] == c) return (w16 *)(s + i); return NULL; }
w16 *wmemset(w16 *d, w16 c, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = c; return d; }
int wcscmp(const w16 *a, const w16 *b) { while (*a && *a == *b) { ++a; ++b; } return (int)*a - (int)*b; }
int wcsncmp(const w16 *a, const w16 *b, size_t n) { for (; n; --n, ++a, ++b) { if (*a != *b) return (int)*a - (int)*b; if (!*a) return 0; } return 0; }
w16 *wcscpy(w16 *d, const w16 *s) { w16 *r = d; while ((*d++ = *s++)) {} return r; }
w16 *wcsncpy(w16 *d, const w16 *s, size_t n) { size_t i = 0; for (; i < n && s[i]; ++i) d[i] = s[i]; for (; i < n; ++i) d[i] = 0; return d; }
w16 *wcscat(w16 *d, const w16 *s) { w16 *r = d; while (*d) ++d; while ((*d++ = *s++)) {} return r; }
w16 *wcschr(const w16 *s, w16 c) { for (;; ++s) { if (*s == c) return (w16 *)s; if (!*s) return NULL; } }
