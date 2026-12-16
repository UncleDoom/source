// UTF-16 wide-string layer for the macOS build.
//
// The game stores text as 2-byte wchar_t (MSVC). We compile with -fshort-wchar, so wchar_t, L"" literals and
// CHAR16 are 2 bytes just like on Windows. The C library's wcs*/swprintf assume 4-byte wchar_t, so every
// such name is redirected here. This header is force-included (-include) before any other header, so
// libc++'s own uses of wcslen/wmemcpy (std::wstring) are redirected too.
#ifndef JA2_WCHAR_COMPAT_H
#define JA2_WCHAR_COMPAT_H

#ifdef __cplusplus
#ifdef JA2_MACOS

#include <wchar.h>
#include <wctype.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static_assert(sizeof(wchar_t) == 2, "build with -fshort-wchar");

#define JA2W_FN static inline

JA2W_FN size_t ja2w_wcslen(const wchar_t *s) { const wchar_t *p = s; while (*p) ++p; return (size_t)(p - s); }
JA2W_FN size_t ja2w_wcsnlen(const wchar_t *s, size_t n) { size_t i = 0; while (i < n && s[i]) ++i; return i; }
JA2W_FN wchar_t *ja2w_wcscpy(wchar_t *d, const wchar_t *s) { wchar_t *r = d; while ((*d++ = *s++)) {} return r; }
JA2W_FN wchar_t *ja2w_wcsncpy(wchar_t *d, const wchar_t *s, size_t n) {
	size_t i = 0; for (; i < n && s[i]; ++i) d[i] = s[i]; for (; i < n; ++i) d[i] = 0; return d; }
JA2W_FN wchar_t *ja2w_wcscat(wchar_t *d, const wchar_t *s) { ja2w_wcscpy(d + ja2w_wcslen(d), s); return d; }
JA2W_FN wchar_t *ja2w_wcsncat(wchar_t *d, const wchar_t *s, size_t n) {
	wchar_t *e = d + ja2w_wcslen(d); size_t i = 0; for (; i < n && s[i]; ++i) e[i] = s[i]; e[i] = 0; return d; }
JA2W_FN int ja2w_wcscmp(const wchar_t *a, const wchar_t *b) {
	while (*a && *a == *b) { ++a; ++b; } return (int)*a - (int)*b; }
JA2W_FN int ja2w_wcsncmp(const wchar_t *a, const wchar_t *b, size_t n) {
	for (; n; --n, ++a, ++b) { if (*a != *b) return (int)*a - (int)*b; if (!*a) return 0; } return 0; }
JA2W_FN wint_t ja2w_towlower(wint_t c) { return (c >= 'A' && c <= 'Z') ? c + 32 : ((c >= 0xC0 && c <= 0xDE && c != 0xD7) ? c + 32 : c); }
JA2W_FN wint_t ja2w_towupper(wint_t c) { return (c >= 'a' && c <= 'z') ? c - 32 : ((c >= 0xE0 && c <= 0xFE && c != 0xF7) ? c - 32 : c); }
JA2W_FN int ja2w_wcsicmp(const wchar_t *a, const wchar_t *b) {
	while (*a && ja2w_towlower(*a) == ja2w_towlower(*b)) { ++a; ++b; } return (int)ja2w_towlower(*a) - (int)ja2w_towlower(*b); }
JA2W_FN int ja2w_wcsnicmp(const wchar_t *a, const wchar_t *b, size_t n) {
	for (; n; --n, ++a, ++b) { int d = (int)ja2w_towlower(*a) - (int)ja2w_towlower(*b); if (d) return d; if (!*a) return 0; } return 0; }
JA2W_FN wchar_t *ja2w_wcschr(const wchar_t *s, wchar_t c) { for (;; ++s) { if (*s == c) return (wchar_t *)s; if (!*s) return nullptr; } }
JA2W_FN wchar_t *ja2w_wcsrchr(const wchar_t *s, wchar_t c) { const wchar_t *r = nullptr; for (;; ++s) { if (*s == c) r = s; if (!*s) return (wchar_t *)r; } }
JA2W_FN wchar_t *ja2w_wcsstr(const wchar_t *h, const wchar_t *n) {
	if (!*n) return (wchar_t *)h; size_t nl = ja2w_wcslen(n);
	for (; *h; ++h) if (*h == *n && !ja2w_wcsncmp(h, n, nl)) return (wchar_t *)h; return nullptr; }
JA2W_FN size_t ja2w_wcscspn(const wchar_t *s, const wchar_t *r) { size_t i = 0; for (; s[i]; ++i) if (ja2w_wcschr(r, s[i])) break; return i; }
JA2W_FN size_t ja2w_wcsspn(const wchar_t *s, const wchar_t *a) { size_t i = 0; for (; s[i]; ++i) if (!ja2w_wcschr(a, s[i]) || !s[i]) break; return i; }
JA2W_FN wchar_t *ja2w_wcspbrk(const wchar_t *s, const wchar_t *r) { for (; *s; ++s) if (ja2w_wcschr(r, *s)) return (wchar_t *)s; return nullptr; }
JA2W_FN wchar_t *ja2w_wcstok(wchar_t *s, const wchar_t *delim) {
	static wchar_t *save = nullptr; if (s) save = s; if (!save) return nullptr;
	save += ja2w_wcsspn(save, delim); if (!*save) { save = nullptr; return nullptr; }
	wchar_t *tok = save; save += ja2w_wcscspn(save, delim);
	if (*save) *save++ = 0; else save = nullptr; return tok; }
JA2W_FN wchar_t *ja2w_wcsupr(wchar_t *s) { for (wchar_t *p = s; *p; ++p) *p = (wchar_t)ja2w_towupper(*p); return s; }
JA2W_FN wchar_t *ja2w_wcslwr(wchar_t *s) { for (wchar_t *p = s; *p; ++p) *p = (wchar_t)ja2w_towlower(*p); return s; }
JA2W_FN wchar_t *ja2w_wmemcpy(wchar_t *d, const wchar_t *s, size_t n) { memcpy(d, s, n * 2); return d; }
JA2W_FN wchar_t *ja2w_wmemmove(wchar_t *d, const wchar_t *s, size_t n) { memmove(d, s, n * 2); return d; }
JA2W_FN wchar_t *ja2w_wmemset(wchar_t *d, wchar_t c, size_t n) { for (size_t i = 0; i < n; ++i) d[i] = c; return d; }
JA2W_FN int ja2w_wmemcmp(const wchar_t *a, const wchar_t *b, size_t n) {
	for (size_t i = 0; i < n; ++i) if (a[i] != b[i]) return (int)a[i] - (int)b[i]; return 0; }
JA2W_FN const wchar_t *ja2w_wmemchr(const wchar_t *s, wchar_t c, size_t n) { for (size_t i = 0; i < n; ++i) if (s[i] == c) return s + i; return nullptr; }
JA2W_FN wint_t ja2w_iswspace(wint_t c) { return c == ' ' || (c >= 9 && c <= 13) || c == 0xA0; }
JA2W_FN wint_t ja2w_iswdigit(wint_t c) { return c >= '0' && c <= '9'; }
JA2W_FN wint_t ja2w_iswupper(wint_t c) { return ja2w_towlower(c) != c; }
JA2W_FN wint_t ja2w_iswlower(wint_t c) { return ja2w_towupper(c) != c; }
JA2W_FN wint_t ja2w_iswalpha(wint_t c) { return ja2w_iswupper(c) || ja2w_iswlower(c) || c >= 0x100; }
JA2W_FN wint_t ja2w_iswalnum(wint_t c) { return ja2w_iswalpha(c) || ja2w_iswdigit(c); }
JA2W_FN wint_t ja2w_iswpunct(wint_t c) { return c > 32 && c < 127 && !ja2w_iswalnum(c); }
JA2W_FN wint_t ja2w_iswxdigit(wint_t c) { return ja2w_iswdigit(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }

// --- narrow <-> wide (Latin-1 for the narrow side; UTF-8 handled by MultiByteToWideChar in win_compat.h) ---
JA2W_FN size_t ja2w_wcstombs(char *d, const wchar_t *s, size_t n) {
	size_t i = 0; for (; s[i] && (!d || i < n); ++i) if (d) d[i] = (char)s[i];
	if (d && i < n) d[i] = 0; return i; }
JA2W_FN size_t ja2w_mbstowcs(wchar_t *d, const char *s, size_t n) {
	size_t i = 0; for (; s[i] && (!d || i < n); ++i) if (d) d[i] = (wchar_t)(unsigned char)s[i];
	if (d && i < n) d[i] = 0; return i; }

// --- numeric conversion ---
JA2W_FN long ja2w_wcstol(const wchar_t *s, wchar_t **end, int base) {
	char b[96]; size_t i = 0; for (; s[i] && i < 95 && s[i] < 128; ++i) b[i] = (char)s[i]; b[i] = 0;
	char *e; long v = strtol(b, &e, base); if (end) *end = (wchar_t *)s + (e - b); return v; }
JA2W_FN unsigned long ja2w_wcstoul(const wchar_t *s, wchar_t **end, int base) {
	char b[96]; size_t i = 0; for (; s[i] && i < 95 && s[i] < 128; ++i) b[i] = (char)s[i]; b[i] = 0;
	char *e; unsigned long v = strtoul(b, &e, base); if (end) *end = (wchar_t *)s + (e - b); return v; }
JA2W_FN double ja2w_wcstod(const wchar_t *s, wchar_t **end) {
	char b[96]; size_t i = 0; for (; s[i] && i < 95 && s[i] < 128; ++i) b[i] = (char)s[i]; b[i] = 0;
	char *e; double v = strtod(b, &e); if (end) *end = (wchar_t *)s + (e - b); return v; }
JA2W_FN int ja2w_wtoi(const wchar_t *s) { return (int)ja2w_wcstol(s, nullptr, 10); }
JA2W_FN long ja2w_wtol(const wchar_t *s) { return ja2w_wcstol(s, nullptr, 10); }
JA2W_FN wchar_t *ja2w_itow(int v, wchar_t *buf, int radix) {
	char t[40]; if (radix == 16) snprintf(t, 40, "%x", (unsigned)v); else if (radix == 8) snprintf(t, 40, "%o", (unsigned)v);
	else snprintf(t, 40, "%d", v);
	size_t i = 0; for (; t[i]; ++i) buf[i] = (wchar_t)t[i]; buf[i] = 0; return buf; }
JA2W_FN wchar_t *ja2w_ltow(long v, wchar_t *buf, int radix) { return ja2w_itow((int)v, buf, radix); }

// --- printf family with MSVC semantics: %s/%c take wide, %S/%C/%hs/%hc take narrow ---
// narrowMark: used by the narrow (char) printf wrappers below. Bytes >= 0x80 that come from narrow sources (the
// format itself, %hs strings, narrow %c) are emitted as U+F700+byte so they can be put back byte-for-byte, while
// real wide characters get UTF-8 encoded.
#define JA2N_MARK(b) ((wchar_t)(0xF700 | (unsigned char)(b)))
JA2W_FN int ja2w_vformat(wchar_t *out, size_t cap, const wchar_t *fmt, va_list ap, bool narrowMark) {
	size_t n = 0;
	auto put = [&](wchar_t c) { if (out && n + 1 < cap) out[n] = c; ++n; };
	while (*fmt) {
		if (*fmt != '%') { put(*fmt++); continue; }
		++fmt;
		if (*fmt == '%') { put('%'); ++fmt; continue; }
		char spec[48]; int sl = 0; spec[sl++] = '%';
		bool left = false; bool zero = false;
		for (;; ++fmt) {
			if (*fmt == '-') left = true; else if (*fmt == '0') zero = true;
			else if (*fmt == '+' || *fmt == ' ' || *fmt == '#') {} else break;
			if (sl < 8) spec[sl++] = (char)*fmt;
		}
		int width = -1, prec = -1;
		if (*fmt == '*') { width = va_arg(ap, int); if (width < 0) { left = true; width = -width; } ++fmt; if (sl < 12) { spec[sl++] = '*'; } }
		else if (*fmt >= '0' && *fmt <= '9') { width = 0; while (*fmt >= '0' && *fmt <= '9') { width = width * 10 + (*fmt - '0'); ++fmt; } }
		bool starw = (sl > 0 && spec[sl-1] == '*'); (void)starw;
		if (*fmt == '.') { ++fmt; prec = 0;
			if (*fmt == '*') { prec = va_arg(ap, int); ++fmt; } else while (*fmt >= '0' && *fmt <= '9') { prec = prec * 10 + (*fmt - '0'); ++fmt; } }
		// rebuild spec without width stars: flags only, we pad ourselves for strings, snprintf for numbers
		char flags[8]; int fl = 0; for (int i = 1; i < sl && spec[i] != '*'; ++i) flags[fl++] = spec[i]; flags[fl] = 0;
		int lmod = 0; // 1=h 2=l 3=ll/I64 4=w
		if (*fmt == 'h') { lmod = 1; ++fmt; if (*fmt == 'h') ++fmt; }
		else if (*fmt == 'l') { ++fmt; if (*fmt == 'l') { lmod = 3; ++fmt; } else lmod = 2; }
		else if (*fmt == 'I' && fmt[1] == '6' && fmt[2] == '4') { lmod = 3; fmt += 3; }
		else if (*fmt == 'I' && fmt[1] == '3' && fmt[2] == '2') { lmod = 0; fmt += 3; }
		else if (*fmt == 'z' || *fmt == 'j' || *fmt == 't') { lmod = 3; ++fmt; }
		else if (*fmt == 'w') { lmod = 4; ++fmt; }
		wchar_t t = *fmt ? *fmt++ : 0;
		if (t == 's' || t == 'S') {
			bool wide = (t == 's') ? (lmod != 1) : (lmod == 2 || lmod == 4);
			const wchar_t *ws = nullptr; const char *ns = nullptr; size_t len = 0;
			if (wide) { ws = va_arg(ap, const wchar_t *); if (!ws) ws = L"(null)"; len = ja2w_wcslen(ws); }
			else { ns = va_arg(ap, const char *); if (!ns) ns = "(null)"; len = strlen(ns); }
			if (prec >= 0 && (size_t)prec < len) len = (size_t)prec;
			int pad = (width > (int)len) ? width - (int)len : 0;
			if (!left) while (pad-- > 0) put(' ');
			for (size_t i = 0; i < len; ++i) {
				if (wide) put(ws[i]);
				else if (narrowMark && (unsigned char)ns[i] >= 0x80) put(JA2N_MARK(ns[i]));
				else put((wchar_t)(unsigned char)ns[i]);
			}
			if (left) while (pad-- > 0) put(' ');
		} else if (t == 'c' || t == 'C') {
			bool wide = (t == 'c') ? (lmod != 1) : (lmod == 2 || lmod == 4);
			int ci = va_arg(ap, int); wchar_t c = (wchar_t)ci;
			if (!wide) { c = (wchar_t)(unsigned char)ci; if (narrowMark && c >= 0x80) c = JA2N_MARK(ci); }
			int pad = width > 1 ? width - 1 : 0;
			if (!left) while (pad-- > 0) put(' ');
			put(c);
			if (left) while (pad-- > 0) put(' ');
		} else if (t == 'd' || t == 'i' || t == 'u' || t == 'x' || t == 'X' || t == 'o') {
			char f[24]; int k = 0; f[k++] = '%'; for (int i = 0; flags[i]; ++i) f[k++] = flags[i];
			// MSVC: long is 32-bit, so %ld/%lu/%lx read an int; only ll/I64/z/j/t read 64 bits
			f[k++] = '*'; f[k++] = '.'; f[k++] = '*'; if (lmod == 3) { f[k++] = 'l'; f[k++] = 'l'; }
			f[k++] = (char)t; f[k] = 0; char tmp[80]; int w = width < 0 ? 0 : width; int p = prec;
			if (left && width >= 0) {}
			if (lmod == 3) snprintf(tmp, sizeof tmp, f, w, p, va_arg(ap, long long));
			else snprintf(tmp, sizeof tmp, f, w, p, va_arg(ap, int));
			for (char *q = tmp; *q; ++q) put((wchar_t)*q);
		} else if (t == 'f' || t == 'F' || t == 'e' || t == 'E' || t == 'g' || t == 'G') {
			char f[24]; int k = 0; f[k++] = '%'; for (int i = 0; flags[i]; ++i) f[k++] = flags[i];
			f[k++] = '*'; f[k++] = '.'; f[k++] = '*'; f[k++] = (char)t; f[k] = 0; char tmp[400];
			snprintf(tmp, sizeof tmp, f, width < 0 ? 0 : width, prec < 0 ? 6 : prec, va_arg(ap, double));
			for (char *q = tmp; *q; ++q) put((wchar_t)*q);
		} else if (t == 'p') {
			char tmp[32]; snprintf(tmp, sizeof tmp, "%p", va_arg(ap, void *));
			for (char *q = tmp; *q; ++q) put((wchar_t)*q);
		} else if (!t) break;
		else { put('%'); put(t); }
	}
	if (out && cap) out[n < cap ? n : cap - 1] = 0;
	return (int)n;
}
JA2W_FN int ja2w_vsnwprintf(wchar_t *out, size_t cap, const wchar_t *fmt, va_list ap) { return ja2w_vformat(out, cap, fmt, ap, false); }
JA2W_FN int ja2w_vswprintf(wchar_t *buf, const wchar_t *fmt, va_list ap) { return ja2w_vsnwprintf(buf, (size_t)-1 >> 1, fmt, ap); }
JA2W_FN int ja2w_vswprintf(wchar_t *buf, size_t n, const wchar_t *fmt, va_list ap) { return ja2w_vsnwprintf(buf, n, fmt, ap); }
JA2W_FN int ja2w_swprintf(wchar_t *buf, const wchar_t *fmt, ...) { va_list ap; va_start(ap, fmt); int r = ja2w_vswprintf(buf, fmt, ap); va_end(ap); return r; }
JA2W_FN int ja2w_swprintf(wchar_t *buf, size_t n, const wchar_t *fmt, ...) { va_list ap; va_start(ap, fmt); int r = ja2w_vsnwprintf(buf, n, fmt, ap); va_end(ap); return r; }
JA2W_FN int ja2w_snwprintf(wchar_t *buf, size_t n, const wchar_t *fmt, ...) { va_list ap; va_start(ap, fmt); int r = ja2w_vsnwprintf(buf, n, fmt, ap); va_end(ap); return r; }
JA2W_FN int ja2w_vsnwprintf_ret(wchar_t *buf, size_t n, const wchar_t *fmt, va_list ap) { return ja2w_vsnwprintf(buf, n, fmt, ap); }

// swscanf: only numeric conversions are used by the game; run the narrow sscanf on a narrowed copy
// MSVC size modifiers are rewritten: %ld/%lu/%lx store 32 bits (drop the l), %I64d -> %lld, %I32d -> %d.
JA2W_FN void ja2w_scanfmt_msvc(char *f) {
	char *o = f;
	for (const char *i = f; *i;) {
		if (*i != '%') { *o++ = *i++; continue; }
		*o++ = *i++;
		if (*i == '%') { *o++ = *i++; continue; }
		while (*i == '*' || (*i >= '0' && *i <= '9')) *o++ = *i++;
		if (i[0] == 'I' && i[1] == '6' && i[2] == '4') { *o++ = 'l'; *o++ = 'l'; i += 3; }
		else if (i[0] == 'I' && i[1] == '3' && i[2] == '2') i += 3;
		else if (i[0] == 'l' && i[1] && strchr("diouxXn", i[1])) ++i;
	}
	*o = 0;
}
JA2W_FN int ja2w_swscanf(const wchar_t *s, const wchar_t *fmt, ...) {
	char sb[512], fb[128]; ja2w_wcstombs(sb, s, 511); sb[511] = 0; ja2w_wcstombs(fb, fmt, 127); fb[127] = 0;
	ja2w_scanfmt_msvc(fb);
	va_list ap; va_start(ap, fmt); int r = vsscanf(sb, fb, ap); va_end(ap); return r; }

#define wcslen ja2w_wcslen
#define wcsnlen ja2w_wcsnlen
#define wcscpy ja2w_wcscpy
#define wcsncpy ja2w_wcsncpy
#define wcscat ja2w_wcscat
#define wcsncat ja2w_wcsncat
#define wcscmp ja2w_wcscmp
#define wcsncmp ja2w_wcsncmp
#define wcsicmp ja2w_wcsicmp
#define _wcsicmp ja2w_wcsicmp
#define _wcsnicmp ja2w_wcsnicmp
#define wcscspn ja2w_wcscspn
#define wcsspn ja2w_wcsspn
#define wcsstr ja2w_wcsstr
#define wcschr ja2w_wcschr
#define wcsrchr ja2w_wcsrchr
#define wcspbrk ja2w_wcspbrk
#define wcstok ja2w_wcstok
#define _wcsupr ja2w_wcsupr
#define _wcslwr ja2w_wcslwr
#define wmemcpy ja2w_wmemcpy
#define wmemmove ja2w_wmemmove
#define wmemset ja2w_wmemset
#define wmemcmp ja2w_wmemcmp
#define wmemchr ja2w_wmemchr
#define towlower ja2w_towlower
#define towupper ja2w_towupper
#define iswspace ja2w_iswspace
#define iswdigit ja2w_iswdigit
#define iswupper ja2w_iswupper
#define iswlower ja2w_iswlower
#define iswalpha ja2w_iswalpha
#define iswalnum ja2w_iswalnum
#define iswpunct ja2w_iswpunct
#define iswxdigit ja2w_iswxdigit
#define wcstombs ja2w_wcstombs
#define mbstowcs ja2w_mbstowcs
#define wcstol ja2w_wcstol
#define wcstoul ja2w_wcstoul
#define wcstod ja2w_wcstod
#define _wtoi ja2w_wtoi
#define _wtol ja2w_wtol
#define _itow ja2w_itow
#define _ltow ja2w_ltow
#define swprintf ja2w_swprintf
#define vswprintf ja2w_vswprintf
#define _snwprintf ja2w_snwprintf
#define _vsnwprintf ja2w_vsnwprintf_ret
#define swscanf ja2w_swscanf
#define wcscpy_s(d, n, s) ((void)ja2w_wcsncpy((d), (s), (n)), 0)
#define wcscat_s(d, n, s) ((void)ja2w_wcscat((d), (s)), 0)

#include "compat/ja2_wstream.h"

// --- narrow printf family with MSVC semantics -------------------------------------------------------------
// macOS libc reads %S/%ls as 4-byte wchar_t (we have 2-byte) and %ld as 64-bit; MSVC means a UTF-16 string and
// 32 bits. Narrow calls are run through the wide formatter above: the format is widened with %s/%c -> %hs/%hc
// and %S/%C -> %s/%c, then the result is narrowed (narrow bytes verbatim, wide chars as UTF-8). See PRINTF_AUDIT.md.
JA2W_FN void ja2n_widen_fmt(wchar_t *d, const char *f) {
	while (*f) {
		if (*f != '%') { unsigned char b = (unsigned char)*f++; *d++ = b >= 0x80 ? JA2N_MARK(b) : (wchar_t)b; continue; }
		*d++ = (wchar_t)*f++;
		if (*f == '%') { *d++ = '%'; ++f; continue; }
		while (*f && strchr("-+ #0123456789.*", *f)) *d++ = (wchar_t)*f++;
		if (*f == 's' || *f == 'c') { *d++ = 'h'; *d++ = (wchar_t)*f++; }   // narrow string/char
		else if (*f == 'S') { *d++ = 's'; ++f; }                           // wide string
		else if (*f == 'C') { *d++ = 'c'; ++f; }                           // wide char
	}
	*d = 0;
}
// returns the number of bytes the full text needs; writes at most cap-1 bytes plus NUL
JA2W_FN size_t ja2n_narrow(char *out, size_t cap, const wchar_t *w) {
	size_t n = 0;
	auto put = [&](unsigned char b) { if (out && n + 1 < cap) out[n] = (char)b; ++n; };
	for (; *w; ++w) {
		unsigned c = (unsigned short)*w;
		if ((c & 0xFF00) == 0xF700) put((unsigned char)c);
		else if (c < 0x80) put((unsigned char)c);
		else if (c < 0x800) { put(0xC0 | (c >> 6)); put(0x80 | (c & 0x3F)); }
		else if (c >= 0xD800 && c < 0xDC00 && (unsigned short)w[1] >= 0xDC00 && (unsigned short)w[1] < 0xE000) {
			unsigned cp = 0x10000 + ((c - 0xD800) << 10) + ((unsigned short)*++w - 0xDC00);
			put(0xF0 | (cp >> 18)); put(0x80 | ((cp >> 12) & 0x3F)); put(0x80 | ((cp >> 6) & 0x3F)); put(0x80 | (cp & 0x3F));
		}
		else { put(0xE0 | (c >> 12)); put(0x80 | ((c >> 6) & 0x3F)); put(0x80 | (c & 0x3F)); }
	}
	if (out && cap) out[n < cap ? n : cap - 1] = 0;
	return n;
}
JA2W_FN int ja2n_vsnprintf(char *out, size_t cap, const char *fmt, va_list ap) {
	if (!fmt) { if (out && cap) *out = 0; return 0; }
	size_t fl = strlen(fmt);
	wchar_t fsmall[256]; wchar_t *wf = fl * 2 + 1 <= 256 ? fsmall : (wchar_t *)malloc((fl * 2 + 1) * sizeof(wchar_t));
	ja2n_widen_fmt(wf, fmt);
	wchar_t small[1024]; wchar_t *wb = small;
	va_list a2; va_copy(a2, ap);
	int wn = ja2w_vformat(small, 1024, wf, a2, true);
	va_end(a2);
	if (wn >= 1024) {
		wb = (wchar_t *)malloc(((size_t)wn + 1) * sizeof(wchar_t));
		va_copy(a2, ap); ja2w_vformat(wb, (size_t)wn + 1, wf, a2, true); va_end(a2);
	}
	size_t r = ja2n_narrow(out, cap, wb);
	if (wb != small) free(wb);
	if (wf != fsmall) free(wf);
	return (int)r;
}
JA2W_FN int ja2n_snprintf(char *o, size_t n, const char *f, ...) { va_list ap; va_start(ap, f); int r = ja2n_vsnprintf(o, n, f, ap); va_end(ap); return r; }
JA2W_FN int ja2n_vsprintf(char *o, const char *f, va_list ap) { return ja2n_vsnprintf(o, (size_t)-1 >> 1, f, ap); }
JA2W_FN int ja2n_sprintf(char *o, const char *f, ...) { va_list ap; va_start(ap, f); int r = ja2n_vsprintf(o, f, ap); va_end(ap); return r; }
JA2W_FN int ja2n_vfprintf(FILE *fp, const char *f, va_list ap) {
	char small[1024]; va_list a2; va_copy(a2, ap); int n = ja2n_vsnprintf(small, sizeof small, f, a2); va_end(a2);
	char *b = small;
	if (n >= (int)sizeof small) { b = (char *)malloc((size_t)n + 1); va_copy(a2, ap); ja2n_vsnprintf(b, (size_t)n + 1, f, a2); va_end(a2); }
	size_t w = fwrite(b, 1, (size_t)n, fp);
	if (b != small) free(b);
	return w == (size_t)n ? n : -1;
}
JA2W_FN int ja2n_fprintf(FILE *fp, const char *f, ...) { va_list ap; va_start(ap, f); int r = ja2n_vfprintf(fp, f, ap); va_end(ap); return r; }

// object-like so <cstdio>'s `using ::snprintf;` becomes `using ::ja2n_snprintf;`. Undef first: Apple's
// fortify headers define some of these as function-like macros.
#undef sprintf
#undef snprintf
#undef vsprintf
#undef vsnprintf
#undef fprintf
#undef vfprintf
#define sprintf ja2n_sprintf
#define snprintf ja2n_snprintf
#define vsprintf ja2n_vsprintf
#define vsnprintf ja2n_vsnprintf
#define fprintf ja2n_fprintf
#define vfprintf ja2n_vfprintf
// <cstdio> was already parsed above (via <string>), so std::snprintf etc. would name nothing: provide them.
namespace std { using ::ja2n_sprintf; using ::ja2n_snprintf; using ::ja2n_vsprintf; using ::ja2n_vsnprintf; using ::ja2n_fprintf; using ::ja2n_vfprintf; }

#endif // JA2_MACOS
#endif // __cplusplus
#endif
