// Software DirectDraw emulation for the macOS build.
// Implements the subset of IDirectDraw/IDirectDraw2/IDirectDrawSurface(2)/IDirectDrawPalette/IDirectDrawClipper that
// sgp/video.cpp and sgp/DirectDraw Calls.cpp use, over plain memory buffers. The primary surface is presented
// through an SDL2 streaming texture (RGB565, the format the game's blitters are written for).
#ifdef JA2_MACOS
#include <pthread.h>
#include "sgp.h"
#include "ddraw.h"
#include <SDL.h>
#include <vector>
#include <string.h>
#include <algorithm>

extern "C++" SDL_Window *ja2_GetSDLWindow();   // sgp/macos_platform.cpp

namespace {
struct DDObj;
struct DDSurf;

struct DDPal
{
	const IDirectDrawPaletteVtbl *lpVtbl;
	int refs = 1;
	PALETTEENTRY e[256];
};

struct DDClip
{
	const IDirectDrawClipperVtbl *lpVtbl;
	int refs = 1;
};

struct DDSurf
{
	IDirectDrawSurface v1;     // must stay first two members: pointers to either view are handed out
	IDirectDrawSurface2 v2;
	int refs = 1;
	int w = 0, h = 0, bpp = 16, pitch = 0;
	std::vector<uint8_t> mem;
	bool primary = false;
	DDSurf *back = nullptr;     // for a flip-chain primary
	DDSurf *front = nullptr;    // for the back buffer
	DDCOLORKEY ck = {0, 0};
	bool hasCK = false;
	DDPal *pal = nullptr;
	DWORD caps = 0;
	DDObj *dd = nullptr;
	bool locked = false;
};

struct DDObj
{
	IDirectDraw v1;
	IDirectDraw2 v2;
	int refs = 1;
	int dispW = 0, dispH = 0;
};

// ================= presentation =================
SDL_Renderer *g_ren = nullptr;
SDL_Texture *g_tex = nullptr;
int g_texW = 0, g_texH = 0;
DDSurf *g_primary = nullptr;
bool g_dirty = false;
Uint32 g_lastPresent = 0;

void ensureRenderer(int w, int h)
{
	SDL_Window *win = ja2_GetSDLWindow();
	if (!win)
		return;

	if (!g_ren)
	{
		g_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED);
		if (!g_ren)
			g_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
	}
	if (!g_ren)
		return;

	if (!g_tex || g_texW != w || g_texH != h)
	{
		if (g_tex)
			SDL_DestroyTexture(g_tex);
		g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, w, h);
		g_texW = w;
		g_texH = h;
		SDL_RenderSetLogicalSize(g_ren, w, h);
	}
}

// Debug aid: JA2_SCREENSHOT=<path.bmp> writes the presented frame there (24-bit BMP) about once per second;
// a %d in the path numbers the frames.
void dumpFrame(const DDSurf *s)
{
	static const char *path = getenv("JA2_SCREENSHOT");
	if (!path)
		return;

	static Uint32 last = 0;
	Uint32 now = SDL_GetTicks();
	if (now - last < 1000)
		return;
	last = now;

	static int n = 0;
	char name[1024];
	snprintf(name, sizeof name, path, n++);   // path may contain %d for numbered frames
	FILE *f = fopen(name, "wb");
	if (!f)
		return;

	const int w = s->w, h = s->h;
	const int row = (w * 3 + 3) & ~3;   // BMP rows are padded to 4 bytes
	const uint32_t size = 54 + (uint32_t)row * h;

	uint8_t hdr[54] = {'B', 'M'};
	auto put32 = [&](int o, uint32_t v) { memcpy(hdr + o, &v, 4); };
	put32(2, size);                  // file size
	put32(10, 54);                   // offset of the pixels
	put32(14, 40);                   // BITMAPINFOHEADER size
	put32(18, (uint32_t)w);
	put32(22, (uint32_t)h);
	hdr[26] = 1;                     // planes
	hdr[28] = 24;                    // bits per pixel
	put32(34, (uint32_t)row * h);    // image size
	fwrite(hdr, 1, 54, f);

	// BMP stores rows bottom-up; convert RGB565 to BGR888
	std::vector<uint8_t> line(row, 0);
	for (int y = h - 1; y >= 0; --y)
	{
		const uint16_t *src = reinterpret_cast<const uint16_t *>(&s->mem[(size_t)y * s->pitch]);
		for (int x = 0; x < w; ++x)
		{
			uint16_t p = src[x];
			line[x * 3 + 0] = (uint8_t)((p & 0x1F) << 3);
			line[x * 3 + 1] = (uint8_t)(((p >> 5) & 0x3F) << 2);
			line[x * 3 + 2] = (uint8_t)((p >> 11) << 3);
		}
		fwrite(line.data(), 1, row, f);
	}
	fclose(f);
}

void present(bool force)
{
	if (!g_primary || !g_dirty)
		return;
	if (!pthread_main_np())
		return;   // SDL rendering (Metal) is main-thread only; the main loop (PeekMessage/GetMessage) presents

	Uint32 now = SDL_GetTicks();
	if (!force && now - g_lastPresent < 8)
		return;

	ensureRenderer(g_primary->w, g_primary->h);
	if (!g_tex)
		return;

	if (getenv("JA2_TRACE_VIDEO"))
		fprintf(stderr, "present %dx%d pitch=%d mem=%zu tex=%dx%d\n", g_primary->w, g_primary->h, g_primary->pitch, g_primary->mem.size(), g_texW, g_texH);
	dumpFrame(g_primary);

	SDL_UpdateTexture(g_tex, nullptr, g_primary->mem.data(), g_primary->pitch);
	SDL_RenderClear(g_ren);
	SDL_RenderCopy(g_ren, g_tex, nullptr, nullptr);
	SDL_RenderPresent(g_ren);
	g_dirty = false;
	g_lastPresent = now;
}

// ================= helpers =================
// A DDSurf is handed out as a pointer to its v1 or its v2 member; these convert back.
DDSurf *S1(IDirectDrawSurface *p)
{
	return reinterpret_cast<DDSurf *>(p);
}

DDSurf *S2(IDirectDrawSurface2 *p)
{
	return reinterpret_cast<DDSurf *>(reinterpret_cast<char *>(p) - offsetof(DDSurf, v2));
}

IDirectDrawSurface2 *V2(DDSurf *s)
{
	return &s->v2;
}

void fillFormat(DDSurf *s, DDPIXELFORMAT *pf)
{
	memset(pf, 0, sizeof *pf);
	pf->dwSize = sizeof *pf;
	pf->dwRGBBitCount = s->bpp;

	if (s->bpp == 8)
	{
		pf->dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8;
	}
	else
	{
		pf->dwFlags = DDPF_RGB;
		if (s->bpp == 16)
		{
			pf->dwRBitMask = 0xF800;
			pf->dwGBitMask = 0x07E0;
			pf->dwBBitMask = 0x001F;
		}
		else
		{
			pf->dwRBitMask = 0xFF0000;
			pf->dwGBitMask = 0xFF00;
			pf->dwBBitMask = 0xFF;
		}
	}
}

void fillDesc(DDSurf *s, DDSURFACEDESC *d, uint8_t *ptr)
{
	DWORD sz = d->dwSize;
	memset(d, 0, sizeof *d);
	d->dwSize = sz ? sz : sizeof *d;
	d->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
	d->dwWidth = s->w;
	d->dwHeight = s->h;
	d->lPitch = s->pitch;
	d->lpSurface = ptr;
	d->ddsCaps.dwCaps = s->caps;
	fillFormat(s, &d->ddpfPixelFormat);
}

RECT fullRect(DDSurf *s)
{
	RECT r;
	r.left = 0;
	r.top = 0;
	r.right = s->w;
	r.bottom = s->h;
	return r;
}

// Blt/BltFast: copy sr of s to dr of d (scaling if the sizes differ), or fill dr with fillColor.
HRESULT blit(DDSurf *d, RECT dr, DDSurf *s, RECT sr, bool useKey, bool colorFill, DWORD fillColor)
{
	// clip the destination, and shrink the source rectangle by the same amounts
	if (dr.left < 0 || dr.top < 0 || dr.right > d->w || dr.bottom > d->h)
	{
		RECT c = dr;
		c.left = std::max<LONG>(0, c.left);
		c.top = std::max<LONG>(0, c.top);
		c.right = std::min<LONG>(d->w, c.right);
		c.bottom = std::min<LONG>(d->h, c.bottom);
		if (s)
		{
			sr.left += c.left - dr.left;
			sr.top += c.top - dr.top;
			sr.right -= dr.right - c.right;
			sr.bottom -= dr.bottom - c.bottom;
		}
		dr = c;
	}
	if (dr.right <= dr.left || dr.bottom <= dr.top)
		return DD_OK;

	const int bp = d->bpp / 8;
	const int dw = dr.right - dr.left, dh = dr.bottom - dr.top;

	if (colorFill)
	{
		for (int y = 0; y < dh; ++y)
		{
			uint8_t *row = &d->mem[(size_t)(dr.top + y) * d->pitch + (size_t)dr.left * bp];
			if (bp == 2)
			{
				uint16_t v = (uint16_t)fillColor;
				for (int x = 0; x < dw; ++x)
					((uint16_t *)row)[x] = v;
			}
			else if (bp == 1)
			{
				memset(row, (int)fillColor, dw);
			}
			else
			{
				for (int x = 0; x < dw; ++x)
					((uint32_t *)row)[x] = fillColor;
			}
		}
		if (d->primary)
			g_dirty = true;
		return DD_OK;
	}

	if (!s || s->bpp != d->bpp)
		return DDERR_UNSUPPORTED;

	int sw = sr.right - sr.left, sh = sr.bottom - sr.top;
	if (sw <= 0 || sh <= 0)
		return DD_OK;
	if (sr.left < 0 || sr.top < 0 || sr.right > s->w || sr.bottom > s->h)
		return DD_OK;

	const uint32_t key = s->ck.dwColorSpaceLowValue, keyHi = s->ck.dwColorSpaceHighValue;
	const bool keyed = useKey && s->hasCK;

	// a blit within one surface reads from a copy, so overlapping rectangles work
	const bool overlap = (s == d);
	std::vector<uint8_t> tmp;
	const uint8_t *srcBase = s->mem.data();
	if (overlap)
	{
		tmp = s->mem;
		srcBase = tmp.data();
	}

	for (int y = 0; y < dh; ++y)
	{
		int sy = sr.top + (sh == dh ? y : y * sh / dh);
		const uint8_t *srow = srcBase + (size_t)sy * s->pitch;
		uint8_t *drow = &d->mem[(size_t)(dr.top + y) * d->pitch + (size_t)dr.left * bp];

		if (sw == dw && !keyed)
		{
			// same width, no colour key: plain row copy
			memmove(drow, srow + (size_t)sr.left * bp, (size_t)dw * bp);
			continue;
		}

		for (int x = 0; x < dw; ++x)
		{
			int sx = sr.left + (sw == dw ? x : x * sw / dw);
			uint32_t px = bp == 2 ? ((const uint16_t *)srow)[sx] : bp == 1 ? srow[sx] : ((const uint32_t *)srow)[sx];
			if (keyed && px >= key && px <= keyHi)
				continue;

			if (bp == 2)
				((uint16_t *)drow)[x] = (uint16_t)px;
			else if (bp == 1)
				drow[x] = (uint8_t)px;
			else
				((uint32_t *)drow)[x] = px;
		}
	}

	if (d->primary)
	{
		g_dirty = true;
		present(false);
	}
	return DD_OK;
}

// ================= IDirectDrawPalette =================
HRESULT P_QI(IDirectDrawPalette *, REFIID, LPVOID *)
{
	return E_NOINTERFACE;
}

ULONG P_AddRef(IDirectDrawPalette *p)
{
	return ++reinterpret_cast<DDPal *>(p)->refs;
}

ULONG P_Release(IDirectDrawPalette *p)
{
	auto *d = reinterpret_cast<DDPal *>(p);
	if (--d->refs)
		return d->refs;
	delete d;
	return 0;
}

HRESULT P_GetEntries(IDirectDrawPalette *p, DWORD, DWORD start, DWORD n, LPPALETTEENTRY out)
{
	auto *d = reinterpret_cast<DDPal *>(p);
	for (DWORD i = 0; i < n && start + i < 256; ++i)
		out[i] = d->e[start + i];
	return DD_OK;
}

HRESULT P_SetEntries(IDirectDrawPalette *p, DWORD, DWORD start, DWORD n, LPPALETTEENTRY in)
{
	auto *d = reinterpret_cast<DDPal *>(p);
	for (DWORD i = 0; i < n && start + i < 256; ++i)
		d->e[start + i] = in[i];
	return DD_OK;
}

// fills every vtable slot that has no implementation
HRESULT notImplP()
{
	return E_NOTIMPL;
}

IDirectDrawPaletteVtbl g_palVtbl;

// ================= IDirectDrawClipper =================
HRESULT C_QI(IDirectDrawClipper *, REFIID, LPVOID *)
{
	return E_NOINTERFACE;
}

ULONG C_AddRef(IDirectDrawClipper *p)
{
	return ++reinterpret_cast<DDClip *>(p)->refs;
}

ULONG C_Release(IDirectDrawClipper *p)
{
	auto *d = reinterpret_cast<DDClip *>(p);
	if (--d->refs)
		return d->refs;
	delete d;
	return 0;
}

HRESULT C_Ok2(IDirectDrawClipper *, DWORD, HWND)
{
	return DD_OK;
}

HRESULT C_SetClipList(IDirectDrawClipper *, LPRGNDATA, DWORD)
{
	return DD_OK;
}

IDirectDrawClipperVtbl g_clipVtbl;

// ================= IDirectDrawSurface / 2: shared implementation =================
bool sameGuid(REFIID a, const GUID &b)
{
	return !memcmp(&a, &b, sizeof(GUID));
}

HRESULT S_QI_common(DDSurf *s, REFIID iid, LPVOID *out)
{
	if (sameGuid(iid, IID_IDirectDrawSurface))
	{
		++s->refs;
		*out = &s->v1;
		return DD_OK;
	}
	if (sameGuid(iid, IID_IDirectDrawSurface2))
	{
		++s->refs;
		*out = &s->v2;
		return DD_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

ULONG S_Release_common(DDSurf *s)
{
	if (--s->refs)
		return s->refs;

	if (s == g_primary)
		g_primary = nullptr;
	if (s->back)
	{
		s->back->front = nullptr;
		delete s->back;
	}
	if (s->pal)
		P_Release(reinterpret_cast<IDirectDrawPalette *>(s->pal));
	delete s;
	return 0;
}

HRESULT S_Blt_common(DDSurf *d, LPRECT dr, DDSurf *s, LPRECT sr, DWORD flags, LPDDBLTFX fx)
{
	RECT drr = dr ? *dr : fullRect(d);
	RECT srr = s ? (sr ? *sr : fullRect(s)) : RECT{0, 0, 0, 0};
	bool fill = (flags & DDBLT_COLORFILL) && fx;
	return blit(d, drr, s, srr, (flags & DDBLT_KEYSRC) != 0, fill, fill ? fx->dwFillColor : 0);
}

HRESULT S_BltFast_common(DDSurf *d, DWORD x, DWORD y, DDSurf *s, LPRECT sr, DWORD flags)
{
	RECT srr = sr ? *sr : fullRect(s);
	RECT drr;
	drr.left = (LONG)x;
	drr.top = (LONG)y;
	drr.right = (LONG)x + (srr.right - srr.left);
	drr.bottom = (LONG)y + (srr.bottom - srr.top);
	return blit(d, drr, s, srr, (flags & DDBLTFAST_SRCCOLORKEY) != 0, false, 0);
}

HRESULT S_Flip_common(DDSurf *s)
{
	if (s->back && s->primary)
	{
		memcpy(s->mem.data(), s->back->mem.data(), s->mem.size());
		g_dirty = true;
		present(true);
	}
	return DD_OK;
}

HRESULT S_Lock_common(DDSurf *s, LPRECT r, LPDDSURFACEDESC d, DWORD, HANDLE)
{
	uint8_t *p = s->mem.data();
	if (r)
		p += (size_t)r->top * s->pitch + (size_t)r->left * (s->bpp / 8);
	fillDesc(s, d, p);
	s->locked = true;
	return DD_OK;
}

HRESULT S_Unlock_common(DDSurf *s)
{
	s->locked = false;
	if (s->primary)
	{
		g_dirty = true;
		present(false);
	}
	return DD_OK;
}

// ================= IDirectDrawSurface (v1) thunks =================
HRESULT V1_QI(IDirectDrawSurface *p, REFIID i, LPVOID *o)
{
	return S_QI_common(S1(p), i, o);
}

ULONG V1_AddRef(IDirectDrawSurface *p)
{
	return ++S1(p)->refs;
}

ULONG V1_Release(IDirectDrawSurface *p)
{
	return S_Release_common(S1(p));
}

HRESULT V1_Blt(IDirectDrawSurface *p, LPRECT dr, LPDIRECTDRAWSURFACE s, LPRECT sr, DWORD f, LPDDBLTFX fx)
{
	return S_Blt_common(S1(p), dr, s ? S1(s) : nullptr, sr, f, fx);
}

HRESULT V1_Flip(IDirectDrawSurface *p, LPDIRECTDRAWSURFACE, DWORD)
{
	return S_Flip_common(S1(p));
}

HRESULT V1_SetClipper(IDirectDrawSurface *, LPDIRECTDRAWCLIPPER)
{
	return DD_OK;
}

HRESULT V1_SetPalette(IDirectDrawSurface *p, LPDIRECTDRAWPALETTE pal)
{
	DDSurf *s = S1(p);
	if (pal)
		P_AddRef(pal);
	if (s->pal)
		P_Release(reinterpret_cast<IDirectDrawPalette *>(s->pal));
	s->pal = reinterpret_cast<DDPal *>(pal);
	return DD_OK;
}

HRESULT V1_Restore(IDirectDrawSurface *)
{
	return DD_OK;
}

IDirectDrawSurfaceVtbl g_s1Vtbl;

// ================= IDirectDrawSurface2 thunks =================
HRESULT V2_QI(IDirectDrawSurface2 *p, REFIID i, LPVOID *o)
{
	return S_QI_common(S2(p), i, o);
}

ULONG V2_AddRef(IDirectDrawSurface2 *p)
{
	return ++S2(p)->refs;
}

ULONG V2_Release(IDirectDrawSurface2 *p)
{
	return S_Release_common(S2(p));
}

HRESULT V2_AddAttached(IDirectDrawSurface2 *, LPDIRECTDRAWSURFACE2)
{
	return DD_OK;
}

HRESULT V2_Blt(IDirectDrawSurface2 *p, LPRECT dr, LPDIRECTDRAWSURFACE2 s, LPRECT sr, DWORD f, LPDDBLTFX fx)
{
	return S_Blt_common(S2(p), dr, s ? S2(s) : nullptr, sr, f, fx);
}

HRESULT V2_BltFast(IDirectDrawSurface2 *p, DWORD x, DWORD y, LPDIRECTDRAWSURFACE2 s, LPRECT sr, DWORD f)
{
	return S_BltFast_common(S2(p), x, y, S2(s), sr, f);
}

HRESULT V2_DeleteAttached(IDirectDrawSurface2 *, DWORD, LPDIRECTDRAWSURFACE2)
{
	return DD_OK;
}

HRESULT V2_Flip(IDirectDrawSurface2 *p, LPDIRECTDRAWSURFACE2, DWORD)
{
	return S_Flip_common(S2(p));
}

HRESULT V2_GetAttached(IDirectDrawSurface2 *p, LPDDSCAPS caps, LPDIRECTDRAWSURFACE2 *out)
{
	DDSurf *s = S2(p);
	if ((caps->dwCaps & DDSCAPS_BACKBUFFER) && s->back)
	{
		++s->back->refs;
		*out = V2(s->back);
		return DD_OK;
	}
	*out = nullptr;
	return DDERR_NOTFOUND;
}

HRESULT V2_GetCaps(IDirectDrawSurface2 *p, LPDDSCAPS c)
{
	c->dwCaps = S2(p)->caps;
	return DD_OK;
}

HRESULT V2_GetColorKey(IDirectDrawSurface2 *p, DWORD, LPDDCOLORKEY k)
{
	DDSurf *s = S2(p);
	if (!s->hasCK)
		return DDERR_NOCOLORKEY;
	*k = s->ck;
	return DD_OK;
}

// GDI text (WinFont) is stubbed
HRESULT V2_GetDC(IDirectDrawSurface2 *, HDC *)
{
	return E_NOTIMPL;
}

HRESULT V2_ReleaseDC(IDirectDrawSurface2 *, HDC)
{
	return E_NOTIMPL;
}

HRESULT V2_GetPalette(IDirectDrawSurface2 *p, LPDIRECTDRAWPALETTE *out)
{
	DDSurf *s = S2(p);
	if (!s->pal)
	{
		*out = nullptr;
		return DDERR_NOPALETTEATTACHED;
	}
	P_AddRef(reinterpret_cast<IDirectDrawPalette *>(s->pal));
	*out = reinterpret_cast<IDirectDrawPalette *>(s->pal);
	return DD_OK;
}

HRESULT V2_GetSurfaceDesc(IDirectDrawSurface2 *p, LPDDSURFACEDESC d)
{
	fillDesc(S2(p), d, nullptr);
	return DD_OK;
}

HRESULT V2_Lock(IDirectDrawSurface2 *p, LPRECT r, LPDDSURFACEDESC d, DWORD f, HANDLE h)
{
	return S_Lock_common(S2(p), r, d, f, h);
}

HRESULT V2_Unlock(IDirectDrawSurface2 *p, LPVOID)
{
	return S_Unlock_common(S2(p));
}

HRESULT V2_Restore(IDirectDrawSurface2 *)
{
	return DD_OK;
}

HRESULT V2_IsLost(IDirectDrawSurface2 *)
{
	return DD_OK;
}

HRESULT V2_SetClipper(IDirectDrawSurface2 *, LPDIRECTDRAWCLIPPER)
{
	return DD_OK;
}

HRESULT V2_SetColorKey(IDirectDrawSurface2 *p, DWORD, LPDDCOLORKEY k)
{
	DDSurf *s = S2(p);
	if (!k)
	{
		s->hasCK = false;
		return DD_OK;
	}
	s->ck = *k;
	if (!s->ck.dwColorSpaceHighValue)
		s->ck.dwColorSpaceHighValue = s->ck.dwColorSpaceLowValue;   // a single colour, not a range
	s->hasCK = true;
	return DD_OK;
}

HRESULT V2_SetPalette(IDirectDrawSurface2 *p, LPDIRECTDRAWPALETTE pal)
{
	return V1_SetPalette(reinterpret_cast<IDirectDrawSurface *>(S2(p)), pal);
}

HRESULT V2_GetDDInterface(IDirectDrawSurface2 *p, LPVOID *out)
{
	*out = &S2(p)->dd->v1;
	++S2(p)->dd->refs;
	return DD_OK;
}

IDirectDrawSurface2Vtbl g_s2Vtbl;

// ================= IDirectDraw / 2 =================
DDObj *D1(IDirectDraw *p)
{
	return reinterpret_cast<DDObj *>(p);
}

DDObj *D2(IDirectDraw2 *p)
{
	return reinterpret_cast<DDObj *>(reinterpret_cast<char *>(p) - offsetof(DDObj, v2));
}

HRESULT D_QI_common(DDObj *d, REFIID iid, LPVOID *out)
{
	if (sameGuid(iid, IID_IDirectDraw))
	{
		++d->refs;
		*out = &d->v1;
		return DD_OK;
	}
	if (sameGuid(iid, IID_IDirectDraw2))
	{
		++d->refs;
		*out = &d->v2;
		return DD_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

ULONG D_Release_common(DDObj *d)
{
	if (--d->refs)
		return d->refs;
	delete d;
	return 0;
}

HRESULT D_CreatePalette_common(DWORD, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *out)
{
	auto *p = new DDPal;
	p->lpVtbl = &g_palVtbl;
	memset(p->e, 0, sizeof p->e);
	if (e)
		memcpy(p->e, e, sizeof p->e);
	*out = reinterpret_cast<IDirectDrawPalette *>(p);
	return DD_OK;
}

HRESULT D_CreateClipper_common(LPDIRECTDRAWCLIPPER *out)
{
	auto *c = new DDClip;
	c->lpVtbl = &g_clipVtbl;
	*out = reinterpret_cast<IDirectDrawClipper *>(c);
	return DD_OK;
}

DDSurf *newSurface(DDObj *dd, int w, int h, int bpp, DWORD caps)
{
	auto *s = new DDSurf;
	s->v1.lpVtbl = &g_s1Vtbl;
	s->v2.lpVtbl = &g_s2Vtbl;
	s->dd = dd;
	s->w = w;
	s->h = h;
	s->bpp = bpp;
	s->caps = caps;
	s->pitch = w * (bpp / 8);
	s->mem.assign((size_t)s->pitch * h, 0);
	return s;
}

HRESULT D_CreateSurface_common(DDObj *dd, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *out)
{
	int bpp = 16;
	if ((d->dwFlags & DDSD_PIXELFORMAT) && d->ddpfPixelFormat.dwRGBBitCount)
		bpp = (int)d->ddpfPixelFormat.dwRGBBitCount;
	if ((d->dwFlags & DDSD_ZBUFFERBITDEPTH) && d->dwZBufferBitDepth)
		bpp = (int)d->dwZBufferBitDepth;

	if (d->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE)
	{
		// the primary surface has the display mode's size (or the window's, before a mode is set)
		int w = dd->dispW, h = dd->dispH;
		if (!w)
		{
			if (SDL_Window *win = ja2_GetSDLWindow())
				SDL_GetWindowSize(win, &w, &h);
		}

		DDSurf *s = newSurface(dd, w, h, 16, d->ddsCaps.dwCaps);
		s->primary = true;
		if (d->dwFlags & DDSD_BACKBUFFERCOUNT && d->dwBackBufferCount > 0)
		{
			s->back = newSurface(dd, w, h, 16, DDSCAPS_BACKBUFFER);
			s->back->front = s;
		}
		g_primary = s;
		*out = &s->v1;
		return DD_OK;
	}

	if (!(d->dwFlags & DDSD_WIDTH) || !(d->dwFlags & DDSD_HEIGHT))
		return DDERR_INVALIDPARAMS;
	*out = &newSurface(dd, (int)d->dwWidth, (int)d->dwHeight, bpp, d->ddsCaps.dwCaps)->v1;
	return DD_OK;
}

// IDirectDraw (v1) thunks
HRESULT D1_QI(IDirectDraw *p, REFIID i, LPVOID *o)
{
	return D_QI_common(D1(p), i, o);
}

ULONG D1_AddRef(IDirectDraw *p)
{
	return ++D1(p)->refs;
}

ULONG D1_Release(IDirectDraw *p)
{
	return D_Release_common(D1(p));
}

HRESULT D1_CreatePalette(IDirectDraw *, DWORD f, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *o, IUnknown *)
{
	return D_CreatePalette_common(f, e, o);
}

HRESULT D1_CreateSurface(IDirectDraw *p, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *o, IUnknown *)
{
	return D_CreateSurface_common(D1(p), d, o);
}

HRESULT D1_SetCoop(IDirectDraw *, HWND, DWORD)
{
	return DD_OK;
}

IDirectDrawVtbl g_d1Vtbl;

// IDirectDraw2 thunks
HRESULT D2_QI(IDirectDraw2 *p, REFIID i, LPVOID *o)
{
	return D_QI_common(D2(p), i, o);
}

ULONG D2_AddRef(IDirectDraw2 *p)
{
	return ++D2(p)->refs;
}

ULONG D2_Release(IDirectDraw2 *p)
{
	return D_Release_common(D2(p));
}

HRESULT D2_CreateClipper(IDirectDraw2 *, DWORD, LPDIRECTDRAWCLIPPER *o, IUnknown *)
{
	return D_CreateClipper_common(o);
}

HRESULT D2_CreatePalette(IDirectDraw2 *, DWORD f, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *o, IUnknown *)
{
	return D_CreatePalette_common(f, e, o);
}

HRESULT D2_CreateSurface(IDirectDraw2 *p, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *o, IUnknown *)
{
	return D_CreateSurface_common(D2(p), d, o);
}

HRESULT D2_SetCoop(IDirectDraw2 *, HWND, DWORD)
{
	return DD_OK;
}

HRESULT D2_SetDisplayMode(IDirectDraw2 *p, DWORD w, DWORD h, DWORD, DWORD, DWORD)
{
	D2(p)->dispW = (int)w;
	D2(p)->dispH = (int)h;
	return DD_OK;
}

HRESULT D2_RestoreDisplayMode(IDirectDraw2 *)
{
	return DD_OK;
}

IDirectDraw2Vtbl g_d2Vtbl;

// ================= vtables =================
template <class V> void fillNotImpl(V &v)
{
	void **s = reinterpret_cast<void **>(&v);
	for (size_t i = 0; i < sizeof(V) / sizeof(void *); ++i)
		s[i] = reinterpret_cast<void *>(&notImplP);
}

bool g_init = false;

void initVtbls()
{
	if (g_init)
		return;
	g_init = true;

	fillNotImpl(g_palVtbl);
	g_palVtbl.QueryInterface = P_QI;
	g_palVtbl.AddRef = P_AddRef;
	g_palVtbl.Release = P_Release;
	g_palVtbl.GetEntries = P_GetEntries;
	g_palVtbl.SetEntries = P_SetEntries;

	fillNotImpl(g_clipVtbl);
	g_clipVtbl.QueryInterface = C_QI;
	g_clipVtbl.AddRef = C_AddRef;
	g_clipVtbl.Release = C_Release;
	g_clipVtbl.SetHWnd = C_Ok2;
	g_clipVtbl.SetClipList = C_SetClipList;

	fillNotImpl(g_s1Vtbl);
	g_s1Vtbl.QueryInterface = V1_QI;
	g_s1Vtbl.AddRef = V1_AddRef;
	g_s1Vtbl.Release = V1_Release;
	g_s1Vtbl.Blt = V1_Blt;
	g_s1Vtbl.Flip = V1_Flip;
	g_s1Vtbl.SetClipper = V1_SetClipper;
	g_s1Vtbl.SetPalette = V1_SetPalette;
	g_s1Vtbl.Restore = V1_Restore;

	fillNotImpl(g_s2Vtbl);
	g_s2Vtbl.QueryInterface = V2_QI;
	g_s2Vtbl.AddRef = V2_AddRef;
	g_s2Vtbl.Release = V2_Release;
	g_s2Vtbl.AddAttachedSurface = V2_AddAttached;
	g_s2Vtbl.Blt = V2_Blt;
	g_s2Vtbl.BltFast = V2_BltFast;
	g_s2Vtbl.DeleteAttachedSurface = V2_DeleteAttached;
	g_s2Vtbl.Flip = V2_Flip;
	g_s2Vtbl.GetAttachedSurface = V2_GetAttached;
	g_s2Vtbl.GetCaps = V2_GetCaps;
	g_s2Vtbl.GetColorKey = V2_GetColorKey;
	g_s2Vtbl.GetDC = V2_GetDC;
	g_s2Vtbl.ReleaseDC = V2_ReleaseDC;
	g_s2Vtbl.GetPalette = V2_GetPalette;
	g_s2Vtbl.GetSurfaceDesc = V2_GetSurfaceDesc;
	g_s2Vtbl.IsLost = V2_IsLost;
	g_s2Vtbl.Lock = V2_Lock;
	g_s2Vtbl.Restore = V2_Restore;
	g_s2Vtbl.SetClipper = V2_SetClipper;
	g_s2Vtbl.SetColorKey = V2_SetColorKey;
	g_s2Vtbl.SetPalette = V2_SetPalette;
	g_s2Vtbl.Unlock = V2_Unlock;
	g_s2Vtbl.GetDDInterface = V2_GetDDInterface;

	fillNotImpl(g_d1Vtbl);
	g_d1Vtbl.QueryInterface = D1_QI;
	g_d1Vtbl.AddRef = D1_AddRef;
	g_d1Vtbl.Release = D1_Release;
	g_d1Vtbl.CreatePalette = D1_CreatePalette;
	g_d1Vtbl.CreateSurface = D1_CreateSurface;
	g_d1Vtbl.SetCooperativeLevel = D1_SetCoop;

	fillNotImpl(g_d2Vtbl);
	g_d2Vtbl.QueryInterface = D2_QI;
	g_d2Vtbl.AddRef = D2_AddRef;
	g_d2Vtbl.Release = D2_Release;
	g_d2Vtbl.CreateClipper = D2_CreateClipper;
	g_d2Vtbl.CreatePalette = D2_CreatePalette;
	g_d2Vtbl.CreateSurface = D2_CreateSurface;
	g_d2Vtbl.SetCooperativeLevel = D2_SetCoop;
	g_d2Vtbl.SetDisplayMode = D2_SetDisplayMode;
	g_d2Vtbl.RestoreDisplayMode = D2_RestoreDisplayMode;
}
}

// ================= entry points =================
extern "C++" void ja2_PresentIfDirty()
{
	present(false);
}

// game (logical) coordinates -> SDL window coordinates; the renderer scales the 1366x768-style frame to the window size
extern "C++" void ja2_LogicalToWindow(int lx, int ly, int *wx, int *wy)
{
	if (!g_ren)
	{
		*wx = lx;
		*wy = ly;
		return;
	}
	SDL_RenderLogicalToWindow(g_ren, (float)lx, (float)ly, wx, wy);
}

HRESULT WINAPI DirectDrawCreate(GUID *, LPDIRECTDRAW *out, IUnknown *)
{
	initVtbls();
	auto *d = new DDObj;
	d->v1.lpVtbl = &g_d1Vtbl;
	d->v2.lpVtbl = &g_d2Vtbl;
	*out = &d->v1;
	return DD_OK;
}

HRESULT WINAPI DirectDrawCreateClipper(DWORD, LPDIRECTDRAWCLIPPER *out, IUnknown *)
{
	initVtbls();
	return D_CreateClipper_common(out);
}
#endif
