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

void _makepath(char *out, const char *drive, const char *directory, const char *fileName, const char *extension)
{
	std::string path = (directory ? directory : "");
	if (!path.empty() && path.back() != '/' && path.back() != '\\')
		path += '/';
	path += fileName ? fileName : "";
	if (extension && *extension && *extension != '.')
		path += '.';
	path += extension ? extension : "";
	strcpy(out, path.c_str());
}

// ---------- files ----------
HANDLE CreateFile(const char *path, DWORD access, DWORD, void *, DWORD creationDisposition, DWORD, HANDLE)
{
	int openFlags = (access & GENERIC_WRITE) ? ((access & GENERIC_READ) ? O_RDWR : O_WRONLY) : O_RDONLY;
	if (creationDisposition == CREATE_ALWAYS)
		openFlags |= O_CREAT | O_TRUNC;
	else if (creationDisposition == OPEN_ALWAYS)
		openFlags |= O_CREAT;
	int fileDescriptor = open(path, openFlags, 0644);
	if (fileDescriptor < 0)
		return INVALID_HANDLE_VALUE;
	return new FileHandle(fileDescriptor);
}

// FILETIME counts 100 ns intervals since 1601-01-01; Unix time counts seconds since 1970-01-01
static void unixTimeToFileTime(time_t unixTime, FILETIME *fileTime)
{
	uint64_t intervals = ((uint64_t)unixTime + 11644473600ull) * 10000000ull;
	fileTime->dwLowDateTime = (DWORD)intervals;
	fileTime->dwHighDateTime = (DWORD)(intervals >> 32);
}

BOOL GetFileTime(HANDLE handle, FILETIME *creationTime, FILETIME *lastAccessTime, FILETIME *lastWriteTime)
{
	auto *object = static_cast<HandleObject *>(handle);
	if (!object || object->kind != HANDLE_KIND_FILE)
		return FALSE;
	struct stat fileStatus;
	if (fstat(static_cast<FileHandle *>(object)->fileDescriptor, &fileStatus))
		return FALSE;
	if (creationTime)
		unixTimeToFileTime(fileStatus.st_ctime, creationTime);
	if (lastAccessTime)
		unixTimeToFileTime(fileStatus.st_atime, lastAccessTime);
	if (lastWriteTime)
		unixTimeToFileTime(fileStatus.st_mtime, lastWriteTime);
	return TRUE;
}

BOOL FileTimeToSystemTime(const FILETIME *fileTime, SYSTEMTIME *systemTime)
{
	uint64_t intervals = ((uint64_t)fileTime->dwHighDateTime << 32) | fileTime->dwLowDateTime;
	time_t unixTime = (time_t)(intervals / 10000000ull - 11644473600ull);
	struct tm utcTime;
	gmtime_r(&unixTime, &utcTime);
	systemTime->wYear = utcTime.tm_year + 1900;
	systemTime->wMonth = utcTime.tm_mon + 1;
	systemTime->wDayOfWeek = utcTime.tm_wday;
	systemTime->wDay = utcTime.tm_mday;
	systemTime->wHour = utcTime.tm_hour;
	systemTime->wMinute = utcTime.tm_min;
	systemTime->wSecond = utcTime.tm_sec;
	systemTime->wMilliseconds = 0;
	return TRUE;
}

BOOL SystemTimeToTzSpecificLocalTime(void *, SYSTEMTIME *in, SYSTEMTIME *out)
{
	struct tm utcTime = {};
	utcTime.tm_year = in->wYear - 1900;
	utcTime.tm_mon = in->wMonth - 1;
	utcTime.tm_mday = in->wDay;
	utcTime.tm_hour = in->wHour;
	utcTime.tm_min = in->wMinute;
	utcTime.tm_sec = in->wSecond;
	time_t unixTime = timegm(&utcTime);
	struct tm localTime;
	localtime_r(&unixTime, &localTime);
	*out = *in;
	out->wYear = localTime.tm_year + 1900;
	out->wMonth = localTime.tm_mon + 1;
	out->wDay = localTime.tm_mday;
	out->wHour = localTime.tm_hour;
	out->wMinute = localTime.tm_min;
	out->wSecond = localTime.tm_sec;
	return TRUE;
}

HANDLE FindFirstFile(const char *searchPath, WIN32_FIND_DATA *findData)
{
	std::string path(searchPath);
	for (auto &character : path)
	{
		if (character == '\\')
			character = '/';
	}
	size_t lastSlash = path.rfind('/');
	auto *search = new FindHandle;
	search->directoryPath = lastSlash == std::string::npos ? "." : path.substr(0, lastSlash);
	search->pattern = lastSlash == std::string::npos ? path : path.substr(lastSlash + 1);
	if (search->pattern == "*.*")
		search->pattern = "*";
	search->directory = opendir(search->directoryPath.c_str());
	if (!search->directory)
	{
		delete search;
		return INVALID_HANDLE_VALUE;
	}
	if (!FindNextFile(search, findData))
	{
		FindClose(search);
		return INVALID_HANDLE_VALUE;
	}
	return search;
}

BOOL FindNextFile(HANDLE handle, WIN32_FIND_DATA *findData)
{
	auto *search = static_cast<FindHandle *>(static_cast<HandleObject *>(handle));
	while (struct dirent *entry = readdir(search->directory))
	{
		if (fnmatch(search->pattern.c_str(), entry->d_name, FNM_CASEFOLD))
			continue;
		memset(findData, 0, sizeof *findData);
		strncpy(findData->cFileName, entry->d_name, MAX_PATH - 1);
		findData->dwFileAttributes = (entry->d_type == DT_DIR) ? FILE_ATTRIBUTE_DIRECTORY : FILE_ATTRIBUTE_NORMAL;
		return TRUE;
	}
	return FALSE;
}

BOOL FindClose(HANDLE handle)
{
	auto *search = static_cast<FindHandle *>(static_cast<HandleObject *>(handle));
	if (search->directory)
		closedir(search->directory);
	delete search;
	return TRUE;
}

void _splitpath(const char *path, char *drive, char *directory, char *fileName, char *extension)
{
	std::string normalizedPath(path);
	for (auto &character : normalizedPath)
	{
		if (character == '\\')
			character = '/';
	}
	if (drive)
		drive[0] = 0;
	size_t lastSlash = normalizedPath.rfind('/');
	std::string directoryPart = lastSlash == std::string::npos ? "" : normalizedPath.substr(0, lastSlash + 1), fileNamePart = lastSlash == std::string::npos ? normalizedPath : normalizedPath.substr(lastSlash + 1);
	size_t lastDot = fileNamePart.rfind('.');
	std::string extensionPart = lastDot == std::string::npos ? "" : fileNamePart.substr(lastDot);
	if (lastDot != std::string::npos)
		fileNamePart = fileNamePart.substr(0, lastDot);
	if (directory)
		strcpy(directory, directoryPart.c_str());
	if (fileName)
		strcpy(fileName, fileNamePart.c_str());
	if (extension)
		strcpy(extension, extensionPart.c_str());
}

// ---------- .ini ----------
DWORD GetPrivateProfileString(const char *section, const char *key, const char *defaultValue, char *out, DWORD outSize, const char *iniPath)
{
	std::string currentSection, value = defaultValue ? defaultValue : "";
	FILE *file = fopen(iniPath, "r");
	if (file)
	{
		char lineBuffer[1024];
		while (fgets(lineBuffer, sizeof lineBuffer, file))
		{
			std::string line(lineBuffer);
			while (!line.empty() && (line.back() == '\n' || line.back() == '\r'))
				line.pop_back();
			if (!line.empty() && line[0] == '[')
			{
				currentSection = line.substr(1, line.find(']') - 1);
				continue;
			}
			size_t equalsSign = line.find('=');
			if (equalsSign == std::string::npos || strcasecmp(currentSection.c_str(), section) || strcasecmp(line.substr(0, equalsSign).c_str(), key))
				continue;
			value = line.substr(equalsSign + 1);
			break;
		}
		fclose(file);
	}
	strncpy(out, value.c_str(), outSize ? outSize - 1 : 0);
	if (outSize)
		out[outSize - 1] = 0;
	return (DWORD)strlen(out);
}

UINT GetPrivateProfileInt(const char *section, const char *key, int defaultValue, const char *iniPath)
{
	char valueText[64];
	GetPrivateProfileString(section, key, "", valueText, sizeof valueText, iniPath);
	return valueText[0] ? (UINT)atoi(valueText) : (UINT)defaultValue;
}
#endif
