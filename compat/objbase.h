// Minimal COM scaffolding (C-interface style, CINTERFACE) so the DirectDraw headers parse on macOS.
#pragma once
#include "compat/win_compat.h"
#ifdef __cplusplus
#ifndef JA2_COM_DEFINED
#define JA2_COM_DEFINED
typedef struct _GUID { uint32_t Data1; uint16_t Data2; uint16_t Data3; uint8_t Data4[8]; } GUID;
typedef GUID IID, CLSID, *LPGUID;
typedef const GUID &REFGUID;
typedef const GUID &REFIID;
typedef const GUID &REFCLSID;
#define interface struct
#define STDMETHODCALLTYPE
#define STDMETHODVCALLTYPE
#define STDAPICALLTYPE
#define STDMETHOD(m)      HRESULT (STDMETHODCALLTYPE *m)
#define STDMETHOD_(t, m)  t (STDMETHODCALLTYPE *m)
#define STDMETHODIMP      HRESULT
#define STDAPI            HRESULT
#define PURE
#define THIS_  INTERFACE *This,
#define THIS   INTERFACE *This
#define DECLARE_INTERFACE(i)     typedef struct i i; typedef struct i##Vtbl i##Vtbl; struct i { const struct i##Vtbl *lpVtbl; }; struct i##Vtbl
#define DECLARE_INTERFACE_(i, b) DECLARE_INTERFACE(i)
#ifndef MAKE_HRESULT
#define MAKE_HRESULT(sev, fac, code) ((HRESULT)(((uint32_t)(sev) << 31) | ((uint32_t)(fac) << 16) | ((uint32_t)(code))))
#endif
#define CO_E_NOTINITIALIZED ((HRESULT)0x800401F0L)
#define E_NOINTERFACE ((HRESULT)0x80004002L)
#define E_OUTOFMEMORY ((HRESULT)0x8007000EL)
#define E_INVALIDARG  ((HRESULT)0x80070057L)
#define E_NOTIMPL     ((HRESULT)0x80004001L)
#ifdef INITGUID
#define DEFINE_GUID(n, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) extern "C" const GUID n = { l, w1, w2, { b1, b2, b3, b4, b5, b6, b7, b8 } }
#else
#define DEFINE_GUID(n, l, w1, w2, b1, b2, b3, b4, b5, b6, b7, b8) extern "C" const GUID n
#endif
typedef struct IUnknown IUnknown;
typedef IUnknown *LPUNKNOWN;
typedef struct IUnknownVtbl { HRESULT (*QueryInterface)(IUnknown *, REFIID, void **); ULONG (*AddRef)(IUnknown *); ULONG (*Release)(IUnknown *); } IUnknownVtbl;
struct IUnknown { const IUnknownVtbl *lpVtbl; };
#endif
#endif
