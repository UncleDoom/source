// Win32 heap, virtual and global memory, and the memory status query, on the C heap.
// Declarations live in compat/win_compat.h.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <sys/sysctl.h>

void GlobalMemoryStatus(MEMORYSTATUS *status)
{
	uint64_t physicalMemoryBytes = 0;
	size_t valueSize = sizeof physicalMemoryBytes;
	sysctlbyname("hw.memsize", &physicalMemoryBytes, &valueSize, nullptr, 0);
	memset(status, 0, sizeof *status);
	status->dwLength = sizeof *status;
	status->dwTotalPhys = status->dwAvailPhys = (size_t)(physicalMemoryBytes > 0xFFFFFFFFull ? 0xFFFFFFFFull : physicalMemoryBytes);
	status->dwTotalVirtual = status->dwAvailVirtual = status->dwTotalPhys;
}

HANDLE GetProcessHeap()
{
	return (HANDLE)1;
}

HANDLE HeapAlloc(HANDLE, DWORD flags, size_t size)
{
	return (flags & HEAP_ZERO_MEMORY) ? calloc(1, size) : malloc(size);
}

BOOL HeapFree(HANDLE, DWORD, void *memory)
{
	free(memory);
	return TRUE;
}

void *VirtualAlloc(void *, size_t size, DWORD, DWORD)
{
	return calloc(1, size);
}

BOOL VirtualFree(void *memory, size_t, DWORD)
{
	free(memory);
	return TRUE;
}

BOOL VirtualLock(void *, size_t)
{
	return TRUE;
}

BOOL VirtualUnlock(void *, size_t)
{
	return TRUE;
}

// ---------- global memory (the clipboard's data blocks) ----------
HGLOBAL GlobalAlloc(UINT, size_t size)
{
	return calloc(1, size ? size : 1);
}

HGLOBAL GlobalFree(HGLOBAL memory)
{
	free(memory);
	return nullptr;
}

void *GlobalLock(HGLOBAL memory)
{
	return memory;
}

BOOL GlobalUnlock(HGLOBAL)
{
	return TRUE;
}
#endif
