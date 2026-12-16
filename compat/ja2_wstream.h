// Minimal wide-character output streams for the macOS build.
//
// With -fshort-wchar, wchar_t is 2 bytes but libc++'s prebuilt std::basic_ostream<wchar_t> / num_put<wchar_t> /
// ctype<wchar_t> (in libc++.dylib) assume 4. Using them corrupts memory, so the game's std::wstringstream / std::wostream /
// std::wcout uses go through these classes instead (the sources were renamed to ja2_wstringstream etc.).
// Only what the game uses is implemented: operator<< for strings / integers / floats / bool / pointers, std::endl,
// std::hex / std::dec, str(), clear(), flush().
#pragma once
#ifdef __cplusplus
#ifdef JA2_MACOS
#include <string>
#include <ostream>
#include <ios>
#include <stdio.h>
#include <stdlib.h>

class ja2_wostream {
public:
	virtual ~ja2_wostream() {}
	ja2_wostream &operator<<(const wchar_t *s) { if (s) m_s.append(s); else m_s.append(L"(null)"); return *this; }
	ja2_wostream &operator<<(wchar_t c) { m_s.push_back(c); return *this; }
	ja2_wostream &operator<<(const std::wstring &s) { m_s.append(s); return *this; }
	ja2_wostream &operator<<(const char *s) { if (!s) s = "(null)"; for (; *s; ++s) m_s.push_back((wchar_t)(unsigned char)*s); return *this; }
	ja2_wostream &operator<<(char c) { m_s.push_back((wchar_t)(unsigned char)c); return *this; }
	ja2_wostream &operator<<(const std::string &s) { return *this << s.c_str(); }
	ja2_wostream &operator<<(bool b) { return *this << (b ? L"1" : L"0"); }
	ja2_wostream &operator<<(short v) { return num((long long)v, true); }
	ja2_wostream &operator<<(unsigned short v) { return num((long long)v, false); }
	ja2_wostream &operator<<(int v) { return num((long long)v, true); }
	ja2_wostream &operator<<(unsigned int v) { return num((long long)v, false); }
	ja2_wostream &operator<<(long v) { return num((long long)v, true); }
	ja2_wostream &operator<<(unsigned long v) { return num((long long)v, false); }
	ja2_wostream &operator<<(long long v) { return num(v, true); }
	ja2_wostream &operator<<(unsigned long long v) { return num((long long)v, false); }
	ja2_wostream &operator<<(unsigned char v) { return num((long long)v, false); }
	ja2_wostream &operator<<(signed char v) { return num((long long)v, true); }
	ja2_wostream &operator<<(float v) { return *this << (double)v; }
	ja2_wostream &operator<<(double v) { char b[400]; snprintf(b, sizeof b, m_fixed ? "%f" : "%g", v); return *this << b; }
	ja2_wostream &operator<<(const void *p) { char b[32]; snprintf(b, sizeof b, "%p", p); return *this << b; }
	ja2_wostream &operator<<(std::ostream &(*fn)(std::ostream &)) {
		if (fn == static_cast<std::ostream &(*)(std::ostream &)>(std::endl)) { m_s.push_back(L'\n'); flush(); }
		else if (fn == static_cast<std::ostream &(*)(std::ostream &)>(std::flush)) flush();
		return *this; }
	ja2_wostream &operator<<(std::ios_base &(*fn)(std::ios_base &)) {
		if (fn == static_cast<std::ios_base &(*)(std::ios_base &)>(std::hex)) m_hex = true; else if (fn == static_cast<std::ios_base &(*)(std::ios_base &)>(std::dec)) m_hex = false; else if (fn == static_cast<std::ios_base &(*)(std::ios_base &)>(std::fixed)) m_fixed = true;
		return *this; }
	virtual void flush() {}
	std::wstring str() const { return m_s; }
	void str(const std::wstring &s) { m_s = s; m_pos = 0; m_fail = false; }
	void clear() { m_fail = false; }
	bool good() const { return !m_fail; }
	bool fail() const { return m_fail; }
	explicit operator bool() const { return !m_fail; }
	bool operator!() const { return m_fail; }
	void write(const wchar_t *s, std::streamsize n) { m_s.append(s, (size_t)n); }
	// --- minimal formatted input (vfs::convertTo, XML id parsing) ---
	ja2_wostream &operator>>(int &v) { long long x; if (readInt(x)) v = (int)x; return *this; }
	ja2_wostream &operator>>(unsigned int &v) { long long x; if (readInt(x)) v = (unsigned)x; return *this; }
	ja2_wostream &operator>>(short &v) { long long x; if (readInt(x)) v = (short)x; return *this; }
	ja2_wostream &operator>>(unsigned short &v) { long long x; if (readInt(x)) v = (unsigned short)x; return *this; }
	ja2_wostream &operator>>(long &v) { long long x; if (readInt(x)) v = (long)x; return *this; }
	ja2_wostream &operator>>(unsigned long &v) { long long x; if (readInt(x)) v = (unsigned long)x; return *this; }
	ja2_wostream &operator>>(long long &v) { long long x; if (readInt(x)) v = x; return *this; }
	ja2_wostream &operator>>(unsigned long long &v) { long long x; if (readInt(x)) v = (unsigned long long)x; return *this; }
	ja2_wostream &operator>>(unsigned char &v) { long long x; if (readInt(x)) v = (unsigned char)x; return *this; }
	ja2_wostream &operator>>(bool &v) { long long x; if (readInt(x)) v = x != 0; return *this; }
	ja2_wostream &operator>>(double &v) { std::string t; if (readTok(t)) v = strtod(t.c_str(), nullptr); return *this; }
	ja2_wostream &operator>>(float &v) { std::string t; if (readTok(t)) v = (float)strtod(t.c_str(), nullptr); return *this; }
	ja2_wostream &operator>>(std::wstring &v) { skipWs(); size_t b = m_pos; while (m_pos < m_s.size() && !isWs(m_s[m_pos])) ++m_pos; if (b == m_pos) m_fail = true; else v.assign(m_s, b, m_pos - b); return *this; }
protected:
	std::wstring m_s;
	bool m_hex = false;
	bool m_fixed = false;
	bool m_fail = false;
	size_t m_pos = 0;
	static bool isWs(wchar_t c) { return c == L' ' || c == L'\t' || c == L'\n' || c == L'\r'; }
	void skipWs() { while (m_pos < m_s.size() && isWs(m_s[m_pos])) ++m_pos; }
	bool readTok(std::string &t) { skipWs(); size_t b = m_pos; while (m_pos < m_s.size() && !isWs(m_s[m_pos])) { t.push_back((char)m_s[m_pos]); ++m_pos; } if (b == m_pos) { m_fail = true; return false; } return true; }
	bool readInt(long long &out) {
		std::string t; if (!readTok(t)) return false; char *e = nullptr; out = strtoll(t.c_str(), &e, m_hex ? 16 : 10);
		if (e == t.c_str()) { m_fail = true; return false; } m_pos -= (t.size() - (size_t)(e - t.c_str())); return true; }
	ja2_wostream &num(long long v, bool sign) {
		char b[32];
		if (m_hex) snprintf(b, sizeof b, "%llx", (unsigned long long)v); else if (sign) snprintf(b, sizeof b, "%lld", v); else snprintf(b, sizeof b, "%llu", (unsigned long long)v);
		return *this << b; }
};

class ja2_wstringstream : public ja2_wostream {
public:
	ja2_wstringstream() {}
	explicit ja2_wstringstream(const std::wstring &init) { m_s = init; }
};

// stands in for std::wcout: converts to UTF-8 on flush
class ja2_wcout_t : public ja2_wostream {
public:
	void flush() override {
		std::string u;
		for (wchar_t c : m_s) { unsigned v = c; if (v < 0x80) u += (char)v; else if (v < 0x800) { u += (char)(0xC0 | (v >> 6)); u += (char)(0x80 | (v & 0x3F)); } else { u += (char)(0xE0 | (v >> 12)); u += (char)(0x80 | ((v >> 6) & 0x3F)); u += (char)(0x80 | (v & 0x3F)); } }
		fwrite(u.data(), 1, u.size(), stdout); fflush(stdout); m_s.clear(); }
};
inline ja2_wcout_t &ja2_wcout_instance() { static ja2_wcout_t o; return o; }
#define ja2_wcout (ja2_wcout_instance())
#else
// Every other build (upstream Windows: MSVC / clang-cl) has a working 2-byte wchar_t standard library:
// the ja2_* names are plain aliases, so the code compiles to exactly what it did before the rename.
// Force-included from the root CMakeLists.txt (/FI), like compat/wchar_compat.h is on macOS.
#include <sstream>
#include <ostream>
#include <iostream>
typedef std::wstringstream ja2_wstringstream;
typedef std::wostream ja2_wostream;
#define ja2_wcout std::wcout
#endif
#endif
