// Bink video has no macOS runtime: intro/outro .bik movies are skipped.
// (Smacker .smk playback goes through Cinematics.cpp and is unaffected.)
#include "sgp.h"
#include "Cinematics Bink.h"

void BinkInitialize(HWND, UINT32, UINT32) {}
BOOLEAN BinkPollFlics(void) { return FALSE; }
void BinkCloseFlic(BINKFLIC *) {}
void BinkShutdownVideo(void) {}
BINKFLIC *BinkPlayFlic(const CHAR8 *, UINT32, UINT32, UINT32) { return NULL; }
