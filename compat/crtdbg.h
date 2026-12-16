#pragma once
#include "compat/win_compat.h"
#define _CrtCheckMemory() 1
#define _ASSERTE(x) ((void)0)
#define _CrtSetDbgFlag(x) 0
