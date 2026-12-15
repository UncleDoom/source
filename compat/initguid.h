#pragma once
#include "compat/objbase.h"
#ifdef __cplusplus
#ifndef INITGUID
#define INITGUID
#undef DEFINE_GUID
#define DEFINE_GUID(n, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) extern "C" const GUID n = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }
#endif
#endif
