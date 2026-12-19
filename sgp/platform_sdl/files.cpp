// Win32 files, directory search, file times, path splitting/joining and .ini reading, on POSIX.
// Declarations live in compat/win_compat.h.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include "handles.h"
#include <string>
#include <dirent.h>
#include <fnmatch.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>

using namespace platform_sdl;

DWORD GetLastError()
{
	return (DWORD)errno;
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
	return new FileHandle(fd);
}

static void unixTimeToFileTime(time_t t, FILETIME *ft)
{
	uint64_t v = ((uint64_t)t + 11644473600ull) * 10000000ull;
	ft->dwLowDateTime = (DWORD)v;
	ft->dwHighDateTime = (DWORD)(v >> 32);
}

BOOL GetFileTime(HANDLE h, FILETIME *c, FILETIME *a, FILETIME *w)
{
	auto *o = static_cast<HandleObject *>(h);
	if (!o || o->kind != HANDLE_KIND_FILE)
		return FALSE;
	struct stat st;
	if (fstat(static_cast<FileHandle *>(o)->fd, &st))
		return FALSE;
	if (c)
		unixTimeToFileTime(st.st_ctime, c);
	if (a)
		unixTimeToFileTime(st.st_atime, a);
	if (w)
		unixTimeToFileTime(st.st_mtime, w);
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
	auto *f = new FindHandle;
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
	auto *f = static_cast<FindHandle *>(static_cast<HandleObject *>(h));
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
	auto *f = static_cast<FindHandle *>(static_cast<HandleObject *>(h));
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
#endif
