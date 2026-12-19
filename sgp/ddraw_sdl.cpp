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
struct EmulatedDirectDraw;
struct EmulatedSurface;

struct EmulatedPalette
{
	const IDirectDrawPaletteVtbl *lpVtbl;
	int refs = 1;
	PALETTEENTRY e[256];
};

struct EmulatedClipper
{
	const IDirectDrawClipperVtbl *lpVtbl;
	int refs = 1;
};

struct EmulatedSurface
{
	IDirectDrawSurface v1;     // must stay first two members: pointers to either view are handed out
	IDirectDrawSurface2 v2;
	int refs = 1;
	int w = 0, h = 0, bpp = 16, pitch = 0;
	std::vector<uint8_t> mem;
	bool primary = false;
	EmulatedSurface *back = nullptr;     // for a flip-chain primary
	EmulatedSurface *front = nullptr;    // for the back buffer
	DDCOLORKEY ck = {0, 0};
	bool hasCK = false;
	EmulatedPalette *pal = nullptr;
	DWORD caps = 0;
	EmulatedDirectDraw *dd = nullptr;
	bool locked = false;
};

struct EmulatedDirectDraw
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
EmulatedSurface *g_primary = nullptr;
bool g_dirty = false;
Uint32 g_lastPresent = 0;

void ensureRendererAndTexture(int w, int h)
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
void writeScreenshotIfRequested(const EmulatedSurface *s)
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

void presentPrimarySurface(bool force)
{
	if (!g_primary || !g_dirty)
		return;
	if (!pthread_main_np())
		return;   // SDL rendering (Metal) is main-thread only; the main loop (PeekMessage/GetMessage) presents

	Uint32 now = SDL_GetTicks();
	if (!force && now - g_lastPresent < 8)
		return;

	ensureRendererAndTexture(g_primary->w, g_primary->h);
	if (!g_tex)
		return;

	if (getenv("JA2_TRACE_VIDEO"))
		fprintf(stderr, "present %dx%d pitch=%d mem=%zu tex=%dx%d\n", g_primary->w, g_primary->h, g_primary->pitch, g_primary->mem.size(), g_texW, g_texH);
	writeScreenshotIfRequested(g_primary);

	SDL_UpdateTexture(g_tex, nullptr, g_primary->mem.data(), g_primary->pitch);
	SDL_RenderClear(g_ren);
	SDL_RenderCopy(g_ren, g_tex, nullptr, nullptr);
	SDL_RenderPresent(g_ren);
	g_dirty = false;
	g_lastPresent = now;
}

// ================= helpers =================
// An EmulatedSurface is handed out as a pointer to its v1 or its v2 member; these convert back.
EmulatedSurface *surfaceFromV1Interface(IDirectDrawSurface *p)
{
	return reinterpret_cast<EmulatedSurface *>(p);
}

EmulatedSurface *surfaceFromV2Interface(IDirectDrawSurface2 *p)
{
	return reinterpret_cast<EmulatedSurface *>(reinterpret_cast<char *>(p) - offsetof(EmulatedSurface, v2));
}

IDirectDrawSurface2 *v2InterfaceOfSurface(EmulatedSurface *s)
{
	return &s->v2;
}

void fillPixelFormat(EmulatedSurface *s, DDPIXELFORMAT *pf)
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

void fillSurfaceDescription(EmulatedSurface *s, DDSURFACEDESC *d, uint8_t *ptr)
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
	fillPixelFormat(s, &d->ddpfPixelFormat);
}

RECT wholeSurfaceRect(EmulatedSurface *s)
{
	RECT r;
	r.left = 0;
	r.top = 0;
	r.right = s->w;
	r.bottom = s->h;
	return r;
}

// Blt/BltFast: copy sr of s to dr of d (scaling if the sizes differ), or fill dr with fillColor.
HRESULT blitOrFill(EmulatedSurface *d, RECT dr, EmulatedSurface *s, RECT sr, bool useKey, bool colorFill, DWORD fillColor)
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
		presentPrimarySurface(false);
	}
	return DD_OK;
}

// ================= IDirectDrawPalette =================
HRESULT Palette_QueryInterface(IDirectDrawPalette *, REFIID, LPVOID *)
{
	return E_NOINTERFACE;
}

ULONG Palette_AddRef(IDirectDrawPalette *p)
{
	return ++reinterpret_cast<EmulatedPalette *>(p)->refs;
}

ULONG Palette_Release(IDirectDrawPalette *p)
{
	auto *d = reinterpret_cast<EmulatedPalette *>(p);
	if (--d->refs)
		return d->refs;
	delete d;
	return 0;
}

HRESULT Palette_GetEntries(IDirectDrawPalette *p, DWORD, DWORD start, DWORD n, LPPALETTEENTRY out)
{
	auto *d = reinterpret_cast<EmulatedPalette *>(p);
	for (DWORD i = 0; i < n && start + i < 256; ++i)
		out[i] = d->e[start + i];
	return DD_OK;
}

HRESULT Palette_SetEntries(IDirectDrawPalette *p, DWORD, DWORD start, DWORD n, LPPALETTEENTRY in)
{
	auto *d = reinterpret_cast<EmulatedPalette *>(p);
	for (DWORD i = 0; i < n && start + i < 256; ++i)
		d->e[start + i] = in[i];
	return DD_OK;
}

// fills every vtable slot that has no implementation
HRESULT notImplemented()
{
	return E_NOTIMPL;
}

IDirectDrawPaletteVtbl g_palVtbl;

// ================= IDirectDrawClipper =================
HRESULT Clipper_QueryInterface(IDirectDrawClipper *, REFIID, LPVOID *)
{
	return E_NOINTERFACE;
}

ULONG Clipper_AddRef(IDirectDrawClipper *p)
{
	return ++reinterpret_cast<EmulatedClipper *>(p)->refs;
}

ULONG Clipper_Release(IDirectDrawClipper *p)
{
	auto *d = reinterpret_cast<EmulatedClipper *>(p);
	if (--d->refs)
		return d->refs;
	delete d;
	return 0;
}

HRESULT Clipper_SetHWnd(IDirectDrawClipper *, DWORD, HWND)
{
	return DD_OK;
}

HRESULT Clipper_SetClipList(IDirectDrawClipper *, LPRGNDATA, DWORD)
{
	return DD_OK;
}

IDirectDrawClipperVtbl g_clipVtbl;

// ================= IDirectDrawSurface / 2: shared implementation =================
bool isSameGuid(REFIID a, const GUID &b)
{
	return !memcmp(&a, &b, sizeof(GUID));
}

HRESULT Surface_QueryInterface(EmulatedSurface *s, REFIID iid, LPVOID *out)
{
	if (isSameGuid(iid, IID_IDirectDrawSurface))
	{
		++s->refs;
		*out = &s->v1;
		return DD_OK;
	}
	if (isSameGuid(iid, IID_IDirectDrawSurface2))
	{
		++s->refs;
		*out = &s->v2;
		return DD_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

ULONG Surface_Release(EmulatedSurface *s)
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
		Palette_Release(reinterpret_cast<IDirectDrawPalette *>(s->pal));
	delete s;
	return 0;
}

HRESULT Surface_Blt(EmulatedSurface *d, LPRECT dr, EmulatedSurface *s, LPRECT sr, DWORD flags, LPDDBLTFX fx)
{
	RECT drr = dr ? *dr : wholeSurfaceRect(d);
	RECT srr = s ? (sr ? *sr : wholeSurfaceRect(s)) : RECT{0, 0, 0, 0};
	bool fill = (flags & DDBLT_COLORFILL) && fx;
	return blitOrFill(d, drr, s, srr, (flags & DDBLT_KEYSRC) != 0, fill, fill ? fx->dwFillColor : 0);
}

HRESULT Surface_BltFast(EmulatedSurface *d, DWORD x, DWORD y, EmulatedSurface *s, LPRECT sr, DWORD flags)
{
	RECT srr = sr ? *sr : wholeSurfaceRect(s);
	RECT drr;
	drr.left = (LONG)x;
	drr.top = (LONG)y;
	drr.right = (LONG)x + (srr.right - srr.left);
	drr.bottom = (LONG)y + (srr.bottom - srr.top);
	return blitOrFill(d, drr, s, srr, (flags & DDBLTFAST_SRCCOLORKEY) != 0, false, 0);
}

HRESULT Surface_Flip(EmulatedSurface *s)
{
	if (s->back && s->primary)
	{
		memcpy(s->mem.data(), s->back->mem.data(), s->mem.size());
		g_dirty = true;
		presentPrimarySurface(true);
	}
	return DD_OK;
}

HRESULT Surface_Lock(EmulatedSurface *s, LPRECT r, LPDDSURFACEDESC d, DWORD, HANDLE)
{
	uint8_t *p = s->mem.data();
	if (r)
		p += (size_t)r->top * s->pitch + (size_t)r->left * (s->bpp / 8);
	fillSurfaceDescription(s, d, p);
	s->locked = true;
	return DD_OK;
}

HRESULT Surface_Unlock(EmulatedSurface *s)
{
	s->locked = false;
	if (s->primary)
	{
		g_dirty = true;
		presentPrimarySurface(false);
	}
	return DD_OK;
}

// ================= IDirectDrawSurface (v1) thunks =================
HRESULT SurfaceV1_QueryInterface(IDirectDrawSurface *p, REFIID i, LPVOID *o)
{
	return Surface_QueryInterface(surfaceFromV1Interface(p), i, o);
}

ULONG SurfaceV1_AddRef(IDirectDrawSurface *p)
{
	return ++surfaceFromV1Interface(p)->refs;
}

ULONG SurfaceV1_Release(IDirectDrawSurface *p)
{
	return Surface_Release(surfaceFromV1Interface(p));
}

HRESULT SurfaceV1_Blt(IDirectDrawSurface *p, LPRECT dr, LPDIRECTDRAWSURFACE s, LPRECT sr, DWORD f, LPDDBLTFX fx)
{
	return Surface_Blt(surfaceFromV1Interface(p), dr, s ? surfaceFromV1Interface(s) : nullptr, sr, f, fx);
}

HRESULT SurfaceV1_Flip(IDirectDrawSurface *p, LPDIRECTDRAWSURFACE, DWORD)
{
	return Surface_Flip(surfaceFromV1Interface(p));
}

HRESULT SurfaceV1_SetClipper(IDirectDrawSurface *, LPDIRECTDRAWCLIPPER)
{
	return DD_OK;
}

HRESULT SurfaceV1_SetPalette(IDirectDrawSurface *p, LPDIRECTDRAWPALETTE pal)
{
	EmulatedSurface *s = surfaceFromV1Interface(p);
	if (pal)
		Palette_AddRef(pal);
	if (s->pal)
		Palette_Release(reinterpret_cast<IDirectDrawPalette *>(s->pal));
	s->pal = reinterpret_cast<EmulatedPalette *>(pal);
	return DD_OK;
}

HRESULT SurfaceV1_Restore(IDirectDrawSurface *)
{
	return DD_OK;
}

IDirectDrawSurfaceVtbl g_s1Vtbl;

// ================= IDirectDrawSurface2 thunks =================
HRESULT SurfaceV2_QueryInterface(IDirectDrawSurface2 *p, REFIID i, LPVOID *o)
{
	return Surface_QueryInterface(surfaceFromV2Interface(p), i, o);
}

ULONG SurfaceV2_AddRef(IDirectDrawSurface2 *p)
{
	return ++surfaceFromV2Interface(p)->refs;
}

ULONG SurfaceV2_Release(IDirectDrawSurface2 *p)
{
	return Surface_Release(surfaceFromV2Interface(p));
}

HRESULT SurfaceV2_AddAttachedSurface(IDirectDrawSurface2 *, LPDIRECTDRAWSURFACE2)
{
	return DD_OK;
}

HRESULT SurfaceV2_Blt(IDirectDrawSurface2 *p, LPRECT dr, LPDIRECTDRAWSURFACE2 s, LPRECT sr, DWORD f, LPDDBLTFX fx)
{
	return Surface_Blt(surfaceFromV2Interface(p), dr, s ? surfaceFromV2Interface(s) : nullptr, sr, f, fx);
}

HRESULT SurfaceV2_BltFast(IDirectDrawSurface2 *p, DWORD x, DWORD y, LPDIRECTDRAWSURFACE2 s, LPRECT sr, DWORD f)
{
	return Surface_BltFast(surfaceFromV2Interface(p), x, y, surfaceFromV2Interface(s), sr, f);
}

HRESULT SurfaceV2_DeleteAttachedSurface(IDirectDrawSurface2 *, DWORD, LPDIRECTDRAWSURFACE2)
{
	return DD_OK;
}

HRESULT SurfaceV2_Flip(IDirectDrawSurface2 *p, LPDIRECTDRAWSURFACE2, DWORD)
{
	return Surface_Flip(surfaceFromV2Interface(p));
}

HRESULT SurfaceV2_GetAttachedSurface(IDirectDrawSurface2 *p, LPDDSCAPS caps, LPDIRECTDRAWSURFACE2 *out)
{
	EmulatedSurface *s = surfaceFromV2Interface(p);
	if ((caps->dwCaps & DDSCAPS_BACKBUFFER) && s->back)
	{
		++s->back->refs;
		*out = v2InterfaceOfSurface(s->back);
		return DD_OK;
	}
	*out = nullptr;
	return DDERR_NOTFOUND;
}

HRESULT SurfaceV2_GetCaps(IDirectDrawSurface2 *p, LPDDSCAPS c)
{
	c->dwCaps = surfaceFromV2Interface(p)->caps;
	return DD_OK;
}

HRESULT SurfaceV2_GetColorKey(IDirectDrawSurface2 *p, DWORD, LPDDCOLORKEY k)
{
	EmulatedSurface *s = surfaceFromV2Interface(p);
	if (!s->hasCK)
		return DDERR_NOCOLORKEY;
	*k = s->ck;
	return DD_OK;
}

// GDI text (WinFont) is stubbed
HRESULT SurfaceV2_GetDC(IDirectDrawSurface2 *, HDC *)
{
	return E_NOTIMPL;
}

HRESULT SurfaceV2_ReleaseDC(IDirectDrawSurface2 *, HDC)
{
	return E_NOTIMPL;
}

HRESULT SurfaceV2_GetPalette(IDirectDrawSurface2 *p, LPDIRECTDRAWPALETTE *out)
{
	EmulatedSurface *s = surfaceFromV2Interface(p);
	if (!s->pal)
	{
		*out = nullptr;
		return DDERR_NOPALETTEATTACHED;
	}
	Palette_AddRef(reinterpret_cast<IDirectDrawPalette *>(s->pal));
	*out = reinterpret_cast<IDirectDrawPalette *>(s->pal);
	return DD_OK;
}

HRESULT SurfaceV2_GetSurfaceDesc(IDirectDrawSurface2 *p, LPDDSURFACEDESC d)
{
	fillSurfaceDescription(surfaceFromV2Interface(p), d, nullptr);
	return DD_OK;
}

HRESULT SurfaceV2_Lock(IDirectDrawSurface2 *p, LPRECT r, LPDDSURFACEDESC d, DWORD f, HANDLE h)
{
	return Surface_Lock(surfaceFromV2Interface(p), r, d, f, h);
}

HRESULT SurfaceV2_Unlock(IDirectDrawSurface2 *p, LPVOID)
{
	return Surface_Unlock(surfaceFromV2Interface(p));
}

HRESULT SurfaceV2_Restore(IDirectDrawSurface2 *)
{
	return DD_OK;
}

HRESULT SurfaceV2_IsLost(IDirectDrawSurface2 *)
{
	return DD_OK;
}

HRESULT SurfaceV2_SetClipper(IDirectDrawSurface2 *, LPDIRECTDRAWCLIPPER)
{
	return DD_OK;
}

HRESULT SurfaceV2_SetColorKey(IDirectDrawSurface2 *p, DWORD, LPDDCOLORKEY k)
{
	EmulatedSurface *s = surfaceFromV2Interface(p);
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

HRESULT SurfaceV2_SetPalette(IDirectDrawSurface2 *p, LPDIRECTDRAWPALETTE pal)
{
	return SurfaceV1_SetPalette(reinterpret_cast<IDirectDrawSurface *>(surfaceFromV2Interface(p)), pal);
}

HRESULT SurfaceV2_GetDDInterface(IDirectDrawSurface2 *p, LPVOID *out)
{
	*out = &surfaceFromV2Interface(p)->dd->v1;
	++surfaceFromV2Interface(p)->dd->refs;
	return DD_OK;
}

IDirectDrawSurface2Vtbl g_s2Vtbl;

// ================= IDirectDraw / 2 =================
EmulatedDirectDraw *directDrawFromV1Interface(IDirectDraw *p)
{
	return reinterpret_cast<EmulatedDirectDraw *>(p);
}

EmulatedDirectDraw *directDrawFromV2Interface(IDirectDraw2 *p)
{
	return reinterpret_cast<EmulatedDirectDraw *>(reinterpret_cast<char *>(p) - offsetof(EmulatedDirectDraw, v2));
}

HRESULT DirectDraw_QueryInterface(EmulatedDirectDraw *d, REFIID iid, LPVOID *out)
{
	if (isSameGuid(iid, IID_IDirectDraw))
	{
		++d->refs;
		*out = &d->v1;
		return DD_OK;
	}
	if (isSameGuid(iid, IID_IDirectDraw2))
	{
		++d->refs;
		*out = &d->v2;
		return DD_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

ULONG DirectDraw_Release(EmulatedDirectDraw *d)
{
	if (--d->refs)
		return d->refs;
	delete d;
	return 0;
}

HRESULT DirectDraw_CreatePalette(DWORD, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *out)
{
	auto *p = new EmulatedPalette;
	p->lpVtbl = &g_palVtbl;
	memset(p->e, 0, sizeof p->e);
	if (e)
		memcpy(p->e, e, sizeof p->e);
	*out = reinterpret_cast<IDirectDrawPalette *>(p);
	return DD_OK;
}

HRESULT DirectDraw_CreateClipper(LPDIRECTDRAWCLIPPER *out)
{
	auto *c = new EmulatedClipper;
	c->lpVtbl = &g_clipVtbl;
	*out = reinterpret_cast<IDirectDrawClipper *>(c);
	return DD_OK;
}

EmulatedSurface *createSurfaceObject(EmulatedDirectDraw *dd, int w, int h, int bpp, DWORD caps)
{
	auto *s = new EmulatedSurface;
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

HRESULT DirectDraw_CreateSurface(EmulatedDirectDraw *dd, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *out)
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

		EmulatedSurface *s = createSurfaceObject(dd, w, h, 16, d->ddsCaps.dwCaps);
		s->primary = true;
		if (d->dwFlags & DDSD_BACKBUFFERCOUNT && d->dwBackBufferCount > 0)
		{
			s->back = createSurfaceObject(dd, w, h, 16, DDSCAPS_BACKBUFFER);
			s->back->front = s;
		}
		g_primary = s;
		*out = &s->v1;
		return DD_OK;
	}

	if (!(d->dwFlags & DDSD_WIDTH) || !(d->dwFlags & DDSD_HEIGHT))
		return DDERR_INVALIDPARAMS;
	*out = &createSurfaceObject(dd, (int)d->dwWidth, (int)d->dwHeight, bpp, d->ddsCaps.dwCaps)->v1;
	return DD_OK;
}

// IDirectDraw (v1) thunks
HRESULT DirectDrawV1_QueryInterface(IDirectDraw *p, REFIID i, LPVOID *o)
{
	return DirectDraw_QueryInterface(directDrawFromV1Interface(p), i, o);
}

ULONG DirectDrawV1_AddRef(IDirectDraw *p)
{
	return ++directDrawFromV1Interface(p)->refs;
}

ULONG DirectDrawV1_Release(IDirectDraw *p)
{
	return DirectDraw_Release(directDrawFromV1Interface(p));
}

HRESULT DirectDrawV1_CreatePalette(IDirectDraw *, DWORD f, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *o, IUnknown *)
{
	return DirectDraw_CreatePalette(f, e, o);
}

HRESULT DirectDrawV1_CreateSurface(IDirectDraw *p, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *o, IUnknown *)
{
	return DirectDraw_CreateSurface(directDrawFromV1Interface(p), d, o);
}

HRESULT DirectDrawV1_SetCooperativeLevel(IDirectDraw *, HWND, DWORD)
{
	return DD_OK;
}

IDirectDrawVtbl g_d1Vtbl;

// IDirectDraw2 thunks
HRESULT DirectDrawV2_QueryInterface(IDirectDraw2 *p, REFIID i, LPVOID *o)
{
	return DirectDraw_QueryInterface(directDrawFromV2Interface(p), i, o);
}

ULONG DirectDrawV2_AddRef(IDirectDraw2 *p)
{
	return ++directDrawFromV2Interface(p)->refs;
}

ULONG DirectDrawV2_Release(IDirectDraw2 *p)
{
	return DirectDraw_Release(directDrawFromV2Interface(p));
}

HRESULT DirectDrawV2_CreateClipper(IDirectDraw2 *, DWORD, LPDIRECTDRAWCLIPPER *o, IUnknown *)
{
	return DirectDraw_CreateClipper(o);
}

HRESULT DirectDrawV2_CreatePalette(IDirectDraw2 *, DWORD f, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *o, IUnknown *)
{
	return DirectDraw_CreatePalette(f, e, o);
}

HRESULT DirectDrawV2_CreateSurface(IDirectDraw2 *p, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *o, IUnknown *)
{
	return DirectDraw_CreateSurface(directDrawFromV2Interface(p), d, o);
}

HRESULT DirectDrawV2_SetCooperativeLevel(IDirectDraw2 *, HWND, DWORD)
{
	return DD_OK;
}

HRESULT DirectDrawV2_SetDisplayMode(IDirectDraw2 *p, DWORD w, DWORD h, DWORD, DWORD, DWORD)
{
	directDrawFromV2Interface(p)->dispW = (int)w;
	directDrawFromV2Interface(p)->dispH = (int)h;
	return DD_OK;
}

HRESULT DirectDrawV2_RestoreDisplayMode(IDirectDraw2 *)
{
	return DD_OK;
}

IDirectDraw2Vtbl g_d2Vtbl;

// ================= vtables =================
template <class V> void fillVTableWithNotImplemented(V &v)
{
	void **s = reinterpret_cast<void **>(&v);
	for (size_t i = 0; i < sizeof(V) / sizeof(void *); ++i)
		s[i] = reinterpret_cast<void *>(&notImplemented);
}

bool g_init = false;

void initializeVTables()
{
	if (g_init)
		return;
	g_init = true;

	fillVTableWithNotImplemented(g_palVtbl);
	g_palVtbl.QueryInterface = Palette_QueryInterface;
	g_palVtbl.AddRef = Palette_AddRef;
	g_palVtbl.Release = Palette_Release;
	g_palVtbl.GetEntries = Palette_GetEntries;
	g_palVtbl.SetEntries = Palette_SetEntries;

	fillVTableWithNotImplemented(g_clipVtbl);
	g_clipVtbl.QueryInterface = Clipper_QueryInterface;
	g_clipVtbl.AddRef = Clipper_AddRef;
	g_clipVtbl.Release = Clipper_Release;
	g_clipVtbl.SetHWnd = Clipper_SetHWnd;
	g_clipVtbl.SetClipList = Clipper_SetClipList;

	fillVTableWithNotImplemented(g_s1Vtbl);
	g_s1Vtbl.QueryInterface = SurfaceV1_QueryInterface;
	g_s1Vtbl.AddRef = SurfaceV1_AddRef;
	g_s1Vtbl.Release = SurfaceV1_Release;
	g_s1Vtbl.Blt = SurfaceV1_Blt;
	g_s1Vtbl.Flip = SurfaceV1_Flip;
	g_s1Vtbl.SetClipper = SurfaceV1_SetClipper;
	g_s1Vtbl.SetPalette = SurfaceV1_SetPalette;
	g_s1Vtbl.Restore = SurfaceV1_Restore;

	fillVTableWithNotImplemented(g_s2Vtbl);
	g_s2Vtbl.QueryInterface = SurfaceV2_QueryInterface;
	g_s2Vtbl.AddRef = SurfaceV2_AddRef;
	g_s2Vtbl.Release = SurfaceV2_Release;
	g_s2Vtbl.AddAttachedSurface = SurfaceV2_AddAttachedSurface;
	g_s2Vtbl.Blt = SurfaceV2_Blt;
	g_s2Vtbl.BltFast = SurfaceV2_BltFast;
	g_s2Vtbl.DeleteAttachedSurface = SurfaceV2_DeleteAttachedSurface;
	g_s2Vtbl.Flip = SurfaceV2_Flip;
	g_s2Vtbl.GetAttachedSurface = SurfaceV2_GetAttachedSurface;
	g_s2Vtbl.GetCaps = SurfaceV2_GetCaps;
	g_s2Vtbl.GetColorKey = SurfaceV2_GetColorKey;
	g_s2Vtbl.GetDC = SurfaceV2_GetDC;
	g_s2Vtbl.ReleaseDC = SurfaceV2_ReleaseDC;
	g_s2Vtbl.GetPalette = SurfaceV2_GetPalette;
	g_s2Vtbl.GetSurfaceDesc = SurfaceV2_GetSurfaceDesc;
	g_s2Vtbl.IsLost = SurfaceV2_IsLost;
	g_s2Vtbl.Lock = SurfaceV2_Lock;
	g_s2Vtbl.Restore = SurfaceV2_Restore;
	g_s2Vtbl.SetClipper = SurfaceV2_SetClipper;
	g_s2Vtbl.SetColorKey = SurfaceV2_SetColorKey;
	g_s2Vtbl.SetPalette = SurfaceV2_SetPalette;
	g_s2Vtbl.Unlock = SurfaceV2_Unlock;
	g_s2Vtbl.GetDDInterface = SurfaceV2_GetDDInterface;

	fillVTableWithNotImplemented(g_d1Vtbl);
	g_d1Vtbl.QueryInterface = DirectDrawV1_QueryInterface;
	g_d1Vtbl.AddRef = DirectDrawV1_AddRef;
	g_d1Vtbl.Release = DirectDrawV1_Release;
	g_d1Vtbl.CreatePalette = DirectDrawV1_CreatePalette;
	g_d1Vtbl.CreateSurface = DirectDrawV1_CreateSurface;
	g_d1Vtbl.SetCooperativeLevel = DirectDrawV1_SetCooperativeLevel;

	fillVTableWithNotImplemented(g_d2Vtbl);
	g_d2Vtbl.QueryInterface = DirectDrawV2_QueryInterface;
	g_d2Vtbl.AddRef = DirectDrawV2_AddRef;
	g_d2Vtbl.Release = DirectDrawV2_Release;
	g_d2Vtbl.CreateClipper = DirectDrawV2_CreateClipper;
	g_d2Vtbl.CreatePalette = DirectDrawV2_CreatePalette;
	g_d2Vtbl.CreateSurface = DirectDrawV2_CreateSurface;
	g_d2Vtbl.SetCooperativeLevel = DirectDrawV2_SetCooperativeLevel;
	g_d2Vtbl.SetDisplayMode = DirectDrawV2_SetDisplayMode;
	g_d2Vtbl.RestoreDisplayMode = DirectDrawV2_RestoreDisplayMode;
}
}

// ================= entry points =================
extern "C++" void ja2_PresentIfDirty()
{
	presentPrimarySurface(false);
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
	initializeVTables();
	auto *d = new EmulatedDirectDraw;
	d->v1.lpVtbl = &g_d1Vtbl;
	d->v2.lpVtbl = &g_d2Vtbl;
	*out = &d->v1;
	return DD_OK;
}

HRESULT WINAPI DirectDrawCreateClipper(DWORD, LPDIRECTDRAWCLIPPER *out, IUnknown *)
{
	initializeVTables();
	return DirectDraw_CreateClipper(out);
}
#endif
