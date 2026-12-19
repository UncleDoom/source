// Win32 heap, virtual and global memory, and the memory status query, on the C heap.
// Declarations live in compat/win_compat.h.
#ifdef JA2_MACOS
#include "compat/win_compat.h"
#include <sys/sysctl.h>

void GlobalMemoryStatus(MEMORYSTATUS *m)
{
	uint64_t mem = 0;
	size_t len = sizeof mem;
	sysctlbyname("hw.memsize", &mem, &len, nullptr, 0);
	memset(m, 0, sizeof *m);
	m->dwLength = sizeof *m;
	m->dwTotalPhys = m->dwAvailPhys = (size_t)(mem > 0xFFFFFFFFull ? 0xFFFFFFFFull : mem);
	m->dwTotalVirtual = m->dwAvailVirtual = m->dwTotalPhys;
}

HANDLE GetProcessHeap()
{
	return (HANDLE)1;
}

HANDLE HeapAlloc(HANDLE, DWORD flags, size_t n)
{
	return (flags & HEAP_ZERO_MEMORY) ? calloc(1, n) : malloc(n);
}

BOOL HeapFree(HANDLE, DWORD, void *p)
{
	free(p);
	return TRUE;
}

void *VirtualAlloc(void *, size_t n, DWORD, DWORD)
{
	return calloc(1, n);
}

BOOL VirtualFree(void *p, size_t, DWORD)
{
	free(p);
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
HGLOBAL GlobalAlloc(UINT, size_t n)
{
	return calloc(1, n ? n : 1);
}

HGLOBAL GlobalFree(HGLOBAL h)
{
	free(h);
	return nullptr;
}

void *GlobalLock(HGLOBAL h)
{
	return h;
}

BOOL GlobalUnlock(HGLOBAL)
{
	return TRUE;
}
#endif
