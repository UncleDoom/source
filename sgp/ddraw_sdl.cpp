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

extern "C++" SDL_Window *ja2_GetSDLWindow();   // sgp/platform_sdl/window.cpp

namespace {
struct EmulatedDirectDraw;
struct EmulatedSurface;

struct EmulatedPalette
{
	const IDirectDrawPaletteVtbl *lpVtbl;
	int referenceCount = 1;
	PALETTEENTRY entries[256];
};

struct EmulatedClipper
{
	const IDirectDrawClipperVtbl *lpVtbl;
	int referenceCount = 1;
};

struct EmulatedSurface
{
	IDirectDrawSurface interfaceV1;     // must stay first two members: pointers to either view are handed out
	IDirectDrawSurface2 interfaceV2;
	int referenceCount = 1;
	int width = 0, height = 0, bitsPerPixel = 16, pitchBytes = 0;
	std::vector<uint8_t> pixels;
	bool isPrimary = false;
	EmulatedSurface *backBuffer = nullptr;     // for a flip-chain primary
	EmulatedSurface *frontBuffer = nullptr;    // for the back buffer
	DDCOLORKEY colorKey = {0, 0};
	bool hasColorKey = false;
	EmulatedPalette *palette = nullptr;
	DWORD capabilities = 0;
	EmulatedDirectDraw *directDraw = nullptr;
	bool isLocked = false;
};

struct EmulatedDirectDraw
{
	IDirectDraw interfaceV1;
	IDirectDraw2 interfaceV2;
	int referenceCount = 1;
	int displayWidth = 0, displayHeight = 0;
};

// ================= presentation =================
SDL_Renderer *g_renderer = nullptr;
SDL_Texture *g_texture = nullptr;
int g_textureWidth = 0, g_textureHeight = 0;
EmulatedSurface *g_primarySurface = nullptr;
bool g_primaryNeedsPresent = false;
Uint32 g_lastPresentTicks = 0;

void ensureRendererAndTexture(int width, int height)
{
	SDL_Window *window = ja2_GetSDLWindow();
	if (!window)
		return;

	if (!g_renderer)
	{
		g_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
		if (!g_renderer)
			g_renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
	}
	if (!g_renderer)
		return;

	if (!g_texture || g_textureWidth != width || g_textureHeight != height)
	{
		if (g_texture)
			SDL_DestroyTexture(g_texture);
		g_texture = SDL_CreateTexture(g_renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, width, height);
		g_textureWidth = width;
		g_textureHeight = height;
		SDL_RenderSetLogicalSize(g_renderer, width, height);
	}
}

// Debug aid: JA2_SCREENSHOT=<path.bmp> writes the presented frame there (24-bit BMP) about once per second;
// a %d in the path numbers the frames.
void writeScreenshotIfRequested(const EmulatedSurface *surface)
{
	static const char *screenshotPath = getenv("JA2_SCREENSHOT");
	if (!screenshotPath)
		return;

	static Uint32 lastWriteTicks = 0;
	Uint32 nowTicks = SDL_GetTicks();
	if (nowTicks - lastWriteTicks < 1000)
		return;
	lastWriteTicks = nowTicks;

	static int frameNumber = 0;
	char fileName[1024];
	snprintf(fileName, sizeof fileName, screenshotPath, frameNumber++);   // the path may contain %d for numbered frames
	FILE *file = fopen(fileName, "wb");
	if (!file)
		return;

	const int width = surface->width, height = surface->height;
	const int rowBytes = (width * 3 + 3) & ~3;   // BMP rows are padded to 4 bytes
	const uint32_t fileSize = 54 + (uint32_t)rowBytes * height;

	uint8_t header[54] = {'B', 'M'};
	auto putUint32 = [&](int offset, uint32_t value) { memcpy(header + offset, &value, 4); };
	putUint32(2, fileSize);
	putUint32(10, 54);                          // offset of the pixels
	putUint32(14, 40);                          // BITMAPINFOHEADER size
	putUint32(18, (uint32_t)width);
	putUint32(22, (uint32_t)height);
	header[26] = 1;                             // planes
	header[28] = 24;                            // bits per pixel
	putUint32(34, (uint32_t)rowBytes * height); // image size
	fwrite(header, 1, 54, file);

	// BMP stores rows bottom-up; convert RGB565 to BGR888
	std::vector<uint8_t> rowBuffer(rowBytes, 0);
	for (int y = height - 1; y >= 0; --y)
	{
		const uint16_t *sourceRow = reinterpret_cast<const uint16_t *>(&surface->pixels[(size_t)y * surface->pitchBytes]);
		for (int x = 0; x < width; ++x)
		{
			uint16_t pixel = sourceRow[x];
			rowBuffer[x * 3 + 0] = (uint8_t)((pixel & 0x1F) << 3);
			rowBuffer[x * 3 + 1] = (uint8_t)(((pixel >> 5) & 0x3F) << 2);
			rowBuffer[x * 3 + 2] = (uint8_t)((pixel >> 11) << 3);
		}
		fwrite(rowBuffer.data(), 1, rowBytes, file);
	}
	fclose(file);
}

void presentPrimarySurface(bool force)
{
	if (!g_primarySurface || !g_primaryNeedsPresent)
		return;
	if (!pthread_main_np())
		return;   // SDL rendering (Metal) is main-thread only; the main loop (PeekMessage/GetMessage) presents

	Uint32 nowTicks = SDL_GetTicks();
	if (!force && nowTicks - g_lastPresentTicks < 8)
		return;

	ensureRendererAndTexture(g_primarySurface->width, g_primarySurface->height);
	if (!g_texture)
		return;

	if (getenv("JA2_TRACE_VIDEO"))
		fprintf(stderr, "present %dx%d pitch=%d mem=%zu tex=%dx%d\n", g_primarySurface->width, g_primarySurface->height, g_primarySurface->pitchBytes, g_primarySurface->pixels.size(), g_textureWidth, g_textureHeight);
	writeScreenshotIfRequested(g_primarySurface);

	SDL_UpdateTexture(g_texture, nullptr, g_primarySurface->pixels.data(), g_primarySurface->pitchBytes);
	SDL_RenderClear(g_renderer);
	SDL_RenderCopy(g_renderer, g_texture, nullptr, nullptr);
	SDL_RenderPresent(g_renderer);
	g_primaryNeedsPresent = false;
	g_lastPresentTicks = nowTicks;
}

// ================= helpers =================
// An EmulatedSurface is handed out as a pointer to its interfaceV1 or its interfaceV2 member; these convert back.
EmulatedSurface *surfaceFromV1Interface(IDirectDrawSurface *self)
{
	return reinterpret_cast<EmulatedSurface *>(self);
}

EmulatedSurface *surfaceFromV2Interface(IDirectDrawSurface2 *self)
{
	return reinterpret_cast<EmulatedSurface *>(reinterpret_cast<char *>(self) - offsetof(EmulatedSurface, interfaceV2));
}

IDirectDrawSurface2 *v2InterfaceOfSurface(EmulatedSurface *surface)
{
	return &surface->interfaceV2;
}

void fillPixelFormat(EmulatedSurface *surface, DDPIXELFORMAT *format)
{
	memset(format, 0, sizeof *format);
	format->dwSize = sizeof *format;
	format->dwRGBBitCount = surface->bitsPerPixel;

	if (surface->bitsPerPixel == 8)
	{
		format->dwFlags = DDPF_RGB | DDPF_PALETTEINDEXED8;
	}
	else
	{
		format->dwFlags = DDPF_RGB;
		if (surface->bitsPerPixel == 16)
		{
			format->dwRBitMask = 0xF800;
			format->dwGBitMask = 0x07E0;
			format->dwBBitMask = 0x001F;
		}
		else
		{
			format->dwRBitMask = 0xFF0000;
			format->dwGBitMask = 0xFF00;
			format->dwBBitMask = 0xFF;
		}
	}
}

void fillSurfaceDescription(EmulatedSurface *surface, DDSURFACEDESC *description, uint8_t *pixels)
{
	DWORD callerSize = description->dwSize;
	memset(description, 0, sizeof *description);
	description->dwSize = callerSize ? callerSize : sizeof *description;
	description->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT;
	description->dwWidth = surface->width;
	description->dwHeight = surface->height;
	description->lPitch = surface->pitchBytes;
	description->lpSurface = pixels;
	description->ddsCaps.dwCaps = surface->capabilities;
	fillPixelFormat(surface, &description->ddpfPixelFormat);
}

RECT wholeSurfaceRect(EmulatedSurface *surface)
{
	RECT rect;
	rect.left = 0;
	rect.top = 0;
	rect.right = surface->width;
	rect.bottom = surface->height;
	return rect;
}

// Blt/BltFast: copy sourceRect of source to destinationRect of destination (scaling if the sizes differ),
// or fill destinationRect with fillColor.
HRESULT blitOrFill(EmulatedSurface *destination, RECT destinationRect, EmulatedSurface *source, RECT sourceRect, bool useColorKey, bool colorFill, DWORD fillColor)
{
	// clip the destination, and shrink the source rectangle by the same amounts
	if (destinationRect.left < 0 || destinationRect.top < 0 || destinationRect.right > destination->width || destinationRect.bottom > destination->height)
	{
		RECT clipped = destinationRect;
		clipped.left = std::max<LONG>(0, clipped.left);
		clipped.top = std::max<LONG>(0, clipped.top);
		clipped.right = std::min<LONG>(destination->width, clipped.right);
		clipped.bottom = std::min<LONG>(destination->height, clipped.bottom);
		if (source)
		{
			sourceRect.left += clipped.left - destinationRect.left;
			sourceRect.top += clipped.top - destinationRect.top;
			sourceRect.right -= destinationRect.right - clipped.right;
			sourceRect.bottom -= destinationRect.bottom - clipped.bottom;
		}
		destinationRect = clipped;
	}
	if (destinationRect.right <= destinationRect.left || destinationRect.bottom <= destinationRect.top)
		return DD_OK;

	const int bytesPerPixel = destination->bitsPerPixel / 8;
	const int destinationWidth = destinationRect.right - destinationRect.left;
	const int destinationHeight = destinationRect.bottom - destinationRect.top;

	if (colorFill)
	{
		for (int y = 0; y < destinationHeight; ++y)
		{
			uint8_t *destinationRow = &destination->pixels[(size_t)(destinationRect.top + y) * destination->pitchBytes + (size_t)destinationRect.left * bytesPerPixel];
			if (bytesPerPixel == 2)
			{
				uint16_t fillValue = (uint16_t)fillColor;
				for (int x = 0; x < destinationWidth; ++x)
					((uint16_t *)destinationRow)[x] = fillValue;
			}
			else if (bytesPerPixel == 1)
			{
				memset(destinationRow, (int)fillColor, destinationWidth);
			}
			else
			{
				for (int x = 0; x < destinationWidth; ++x)
					((uint32_t *)destinationRow)[x] = fillColor;
			}
		}
		if (destination->isPrimary)
			g_primaryNeedsPresent = true;
		return DD_OK;
	}

	if (!source || source->bitsPerPixel != destination->bitsPerPixel)
		return DDERR_UNSUPPORTED;

	int sourceWidth = sourceRect.right - sourceRect.left, sourceHeight = sourceRect.bottom - sourceRect.top;
	if (sourceWidth <= 0 || sourceHeight <= 0)
		return DD_OK;
	if (sourceRect.left < 0 || sourceRect.top < 0 || sourceRect.right > source->width || sourceRect.bottom > source->height)
		return DD_OK;

	const uint32_t colorKeyLow = source->colorKey.dwColorSpaceLowValue, colorKeyHigh = source->colorKey.dwColorSpaceHighValue;
	const bool applyColorKey = useColorKey && source->hasColorKey;

	// a blit within one surface reads from a copy, so overlapping rectangles work
	const bool sameSurface = (source == destination);
	std::vector<uint8_t> sourceCopy;
	const uint8_t *sourcePixels = source->pixels.data();
	if (sameSurface)
	{
		sourceCopy = source->pixels;
		sourcePixels = sourceCopy.data();
	}

	for (int y = 0; y < destinationHeight; ++y)
	{
		int sourceY = sourceRect.top + (sourceHeight == destinationHeight ? y : y * sourceHeight / destinationHeight);
		const uint8_t *sourceRow = sourcePixels + (size_t)sourceY * source->pitchBytes;
		uint8_t *destinationRow = &destination->pixels[(size_t)(destinationRect.top + y) * destination->pitchBytes + (size_t)destinationRect.left * bytesPerPixel];

		if (sourceWidth == destinationWidth && !applyColorKey)
		{
			// same width, no colour key: plain row copy
			memmove(destinationRow, sourceRow + (size_t)sourceRect.left * bytesPerPixel, (size_t)destinationWidth * bytesPerPixel);
			continue;
		}

		for (int x = 0; x < destinationWidth; ++x)
		{
			int sourceX = sourceRect.left + (sourceWidth == destinationWidth ? x : x * sourceWidth / destinationWidth);
			uint32_t pixel = bytesPerPixel == 2 ? ((const uint16_t *)sourceRow)[sourceX] : bytesPerPixel == 1 ? sourceRow[sourceX] : ((const uint32_t *)sourceRow)[sourceX];
			if (applyColorKey && pixel >= colorKeyLow && pixel <= colorKeyHigh)
				continue;

			if (bytesPerPixel == 2)
				((uint16_t *)destinationRow)[x] = (uint16_t)pixel;
			else if (bytesPerPixel == 1)
				destinationRow[x] = (uint8_t)pixel;
			else
				((uint32_t *)destinationRow)[x] = pixel;
		}
	}

	if (destination->isPrimary)
	{
		g_primaryNeedsPresent = true;
		presentPrimarySurface(false);
	}
	return DD_OK;
}

// ================= IDirectDrawPalette =================
HRESULT Palette_QueryInterface(IDirectDrawPalette *, REFIID, LPVOID *)
{
	return E_NOINTERFACE;
}

ULONG Palette_AddRef(IDirectDrawPalette *self)
{
	return ++reinterpret_cast<EmulatedPalette *>(self)->referenceCount;
}

ULONG Palette_Release(IDirectDrawPalette *self)
{
	auto *palette = reinterpret_cast<EmulatedPalette *>(self);
	if (--palette->referenceCount)
		return palette->referenceCount;
	delete palette;
	return 0;
}

HRESULT Palette_GetEntries(IDirectDrawPalette *self, DWORD, DWORD start, DWORD count, LPPALETTEENTRY out)
{
	auto *palette = reinterpret_cast<EmulatedPalette *>(self);
	for (DWORD i = 0; i < count && start + i < 256; ++i)
		out[i] = palette->entries[start + i];
	return DD_OK;
}

HRESULT Palette_SetEntries(IDirectDrawPalette *self, DWORD, DWORD start, DWORD count, LPPALETTEENTRY in)
{
	auto *palette = reinterpret_cast<EmulatedPalette *>(self);
	for (DWORD i = 0; i < count && start + i < 256; ++i)
		palette->entries[start + i] = in[i];
	return DD_OK;
}

// fills every vtable slot that has no implementation
HRESULT notImplemented()
{
	return E_NOTIMPL;
}

IDirectDrawPaletteVtbl g_paletteVTable;

// ================= IDirectDrawClipper =================
HRESULT Clipper_QueryInterface(IDirectDrawClipper *, REFIID, LPVOID *)
{
	return E_NOINTERFACE;
}

ULONG Clipper_AddRef(IDirectDrawClipper *self)
{
	return ++reinterpret_cast<EmulatedClipper *>(self)->referenceCount;
}

ULONG Clipper_Release(IDirectDrawClipper *self)
{
	auto *clipper = reinterpret_cast<EmulatedClipper *>(self);
	if (--clipper->referenceCount)
		return clipper->referenceCount;
	delete clipper;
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

IDirectDrawClipperVtbl g_clipperVTable;

// ================= IDirectDrawSurface / 2: shared implementation =================
bool isSameGuid(REFIID iid, const GUID &guid)
{
	return !memcmp(&iid, &guid, sizeof(GUID));
}

HRESULT Surface_QueryInterface(EmulatedSurface *surface, REFIID iid, LPVOID *out)
{
	if (isSameGuid(iid, IID_IDirectDrawSurface))
	{
		++surface->referenceCount;
		*out = &surface->interfaceV1;
		return DD_OK;
	}
	if (isSameGuid(iid, IID_IDirectDrawSurface2))
	{
		++surface->referenceCount;
		*out = &surface->interfaceV2;
		return DD_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

ULONG Surface_Release(EmulatedSurface *surface)
{
	if (--surface->referenceCount)
		return surface->referenceCount;

	if (surface == g_primarySurface)
		g_primarySurface = nullptr;
	if (surface->backBuffer)
	{
		surface->backBuffer->frontBuffer = nullptr;
		delete surface->backBuffer;
	}
	if (surface->palette)
		Palette_Release(reinterpret_cast<IDirectDrawPalette *>(surface->palette));
	delete surface;
	return 0;
}

HRESULT Surface_Blt(EmulatedSurface *destination, LPRECT destinationRect, EmulatedSurface *source, LPRECT sourceRect, DWORD flags, LPDDBLTFX effects)
{
	RECT destinationArea = destinationRect ? *destinationRect : wholeSurfaceRect(destination);
	RECT sourceArea = source ? (sourceRect ? *sourceRect : wholeSurfaceRect(source)) : RECT{0, 0, 0, 0};
	bool isColorFill = (flags & DDBLT_COLORFILL) && effects;
	return blitOrFill(destination, destinationArea, source, sourceArea, (flags & DDBLT_KEYSRC) != 0, isColorFill, isColorFill ? effects->dwFillColor : 0);
}

HRESULT Surface_BltFast(EmulatedSurface *destination, DWORD destinationX, DWORD destinationY, EmulatedSurface *source, LPRECT sourceRect, DWORD flags)
{
	RECT sourceArea = sourceRect ? *sourceRect : wholeSurfaceRect(source);
	RECT destinationArea;
	destinationArea.left = (LONG)destinationX;
	destinationArea.top = (LONG)destinationY;
	destinationArea.right = (LONG)destinationX + (sourceArea.right - sourceArea.left);
	destinationArea.bottom = (LONG)destinationY + (sourceArea.bottom - sourceArea.top);
	return blitOrFill(destination, destinationArea, source, sourceArea, (flags & DDBLTFAST_SRCCOLORKEY) != 0, false, 0);
}

HRESULT Surface_Flip(EmulatedSurface *surface)
{
	if (surface->backBuffer && surface->isPrimary)
	{
		memcpy(surface->pixels.data(), surface->backBuffer->pixels.data(), surface->pixels.size());
		g_primaryNeedsPresent = true;
		presentPrimarySurface(true);
	}
	return DD_OK;
}

HRESULT Surface_Lock(EmulatedSurface *surface, LPRECT rect, LPDDSURFACEDESC description, DWORD, HANDLE)
{
	uint8_t *pixels = surface->pixels.data();
	if (rect)
		pixels += (size_t)rect->top * surface->pitchBytes + (size_t)rect->left * (surface->bitsPerPixel / 8);
	fillSurfaceDescription(surface, description, pixels);
	surface->isLocked = true;
	return DD_OK;
}

HRESULT Surface_Unlock(EmulatedSurface *surface)
{
	surface->isLocked = false;
	if (surface->isPrimary)
	{
		g_primaryNeedsPresent = true;
		presentPrimarySurface(false);
	}
	return DD_OK;
}

// ================= IDirectDrawSurface (v1) thunks =================
HRESULT SurfaceV1_QueryInterface(IDirectDrawSurface *self, REFIID iid, LPVOID *out)
{
	return Surface_QueryInterface(surfaceFromV1Interface(self), iid, out);
}

ULONG SurfaceV1_AddRef(IDirectDrawSurface *self)
{
	return ++surfaceFromV1Interface(self)->referenceCount;
}

ULONG SurfaceV1_Release(IDirectDrawSurface *self)
{
	return Surface_Release(surfaceFromV1Interface(self));
}

HRESULT SurfaceV1_Blt(IDirectDrawSurface *self, LPRECT destinationRect, LPDIRECTDRAWSURFACE source, LPRECT sourceRect, DWORD flags, LPDDBLTFX effects)
{
	return Surface_Blt(surfaceFromV1Interface(self), destinationRect, source ? surfaceFromV1Interface(source) : nullptr, sourceRect, flags, effects);
}

HRESULT SurfaceV1_Flip(IDirectDrawSurface *self, LPDIRECTDRAWSURFACE, DWORD)
{
	return Surface_Flip(surfaceFromV1Interface(self));
}

HRESULT SurfaceV1_SetClipper(IDirectDrawSurface *, LPDIRECTDRAWCLIPPER)
{
	return DD_OK;
}

HRESULT SurfaceV1_SetPalette(IDirectDrawSurface *self, LPDIRECTDRAWPALETTE palette)
{
	EmulatedSurface *surface = surfaceFromV1Interface(self);
	if (palette)
		Palette_AddRef(palette);
	if (surface->palette)
		Palette_Release(reinterpret_cast<IDirectDrawPalette *>(surface->palette));
	surface->palette = reinterpret_cast<EmulatedPalette *>(palette);
	return DD_OK;
}

HRESULT SurfaceV1_Restore(IDirectDrawSurface *)
{
	return DD_OK;
}

IDirectDrawSurfaceVtbl g_surfaceV1VTable;

// ================= IDirectDrawSurface2 thunks =================
HRESULT SurfaceV2_QueryInterface(IDirectDrawSurface2 *self, REFIID iid, LPVOID *out)
{
	return Surface_QueryInterface(surfaceFromV2Interface(self), iid, out);
}

ULONG SurfaceV2_AddRef(IDirectDrawSurface2 *self)
{
	return ++surfaceFromV2Interface(self)->referenceCount;
}

ULONG SurfaceV2_Release(IDirectDrawSurface2 *self)
{
	return Surface_Release(surfaceFromV2Interface(self));
}

HRESULT SurfaceV2_AddAttachedSurface(IDirectDrawSurface2 *, LPDIRECTDRAWSURFACE2)
{
	return DD_OK;
}

HRESULT SurfaceV2_Blt(IDirectDrawSurface2 *self, LPRECT destinationRect, LPDIRECTDRAWSURFACE2 source, LPRECT sourceRect, DWORD flags, LPDDBLTFX effects)
{
	return Surface_Blt(surfaceFromV2Interface(self), destinationRect, source ? surfaceFromV2Interface(source) : nullptr, sourceRect, flags, effects);
}

HRESULT SurfaceV2_BltFast(IDirectDrawSurface2 *self, DWORD destinationX, DWORD destinationY, LPDIRECTDRAWSURFACE2 source, LPRECT sourceRect, DWORD flags)
{
	return Surface_BltFast(surfaceFromV2Interface(self), destinationX, destinationY, surfaceFromV2Interface(source), sourceRect, flags);
}

HRESULT SurfaceV2_DeleteAttachedSurface(IDirectDrawSurface2 *, DWORD, LPDIRECTDRAWSURFACE2)
{
	return DD_OK;
}

HRESULT SurfaceV2_Flip(IDirectDrawSurface2 *self, LPDIRECTDRAWSURFACE2, DWORD)
{
	return Surface_Flip(surfaceFromV2Interface(self));
}

HRESULT SurfaceV2_GetAttachedSurface(IDirectDrawSurface2 *self, LPDDSCAPS caps, LPDIRECTDRAWSURFACE2 *out)
{
	EmulatedSurface *surface = surfaceFromV2Interface(self);
	if ((caps->dwCaps & DDSCAPS_BACKBUFFER) && surface->backBuffer)
	{
		++surface->backBuffer->referenceCount;
		*out = v2InterfaceOfSurface(surface->backBuffer);
		return DD_OK;
	}
	*out = nullptr;
	return DDERR_NOTFOUND;
}

HRESULT SurfaceV2_GetCaps(IDirectDrawSurface2 *self, LPDDSCAPS caps)
{
	caps->dwCaps = surfaceFromV2Interface(self)->capabilities;
	return DD_OK;
}

HRESULT SurfaceV2_GetColorKey(IDirectDrawSurface2 *self, DWORD, LPDDCOLORKEY colorKey)
{
	EmulatedSurface *surface = surfaceFromV2Interface(self);
	if (!surface->hasColorKey)
		return DDERR_NOCOLORKEY;
	*colorKey = surface->colorKey;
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

HRESULT SurfaceV2_GetPalette(IDirectDrawSurface2 *self, LPDIRECTDRAWPALETTE *out)
{
	EmulatedSurface *surface = surfaceFromV2Interface(self);
	if (!surface->palette)
	{
		*out = nullptr;
		return DDERR_NOPALETTEATTACHED;
	}
	Palette_AddRef(reinterpret_cast<IDirectDrawPalette *>(surface->palette));
	*out = reinterpret_cast<IDirectDrawPalette *>(surface->palette);
	return DD_OK;
}

HRESULT SurfaceV2_GetSurfaceDesc(IDirectDrawSurface2 *self, LPDDSURFACEDESC description)
{
	fillSurfaceDescription(surfaceFromV2Interface(self), description, nullptr);
	return DD_OK;
}

HRESULT SurfaceV2_Lock(IDirectDrawSurface2 *self, LPRECT rect, LPDDSURFACEDESC description, DWORD flags, HANDLE event)
{
	return Surface_Lock(surfaceFromV2Interface(self), rect, description, flags, event);
}

HRESULT SurfaceV2_Unlock(IDirectDrawSurface2 *self, LPVOID)
{
	return Surface_Unlock(surfaceFromV2Interface(self));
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

HRESULT SurfaceV2_SetColorKey(IDirectDrawSurface2 *self, DWORD, LPDDCOLORKEY colorKey)
{
	EmulatedSurface *surface = surfaceFromV2Interface(self);
	if (!colorKey)
	{
		surface->hasColorKey = false;
		return DD_OK;
	}
	surface->colorKey = *colorKey;
	if (!surface->colorKey.dwColorSpaceHighValue)
		surface->colorKey.dwColorSpaceHighValue = surface->colorKey.dwColorSpaceLowValue;   // a single colour, not a range
	surface->hasColorKey = true;
	return DD_OK;
}

HRESULT SurfaceV2_SetPalette(IDirectDrawSurface2 *self, LPDIRECTDRAWPALETTE palette)
{
	return SurfaceV1_SetPalette(reinterpret_cast<IDirectDrawSurface *>(surfaceFromV2Interface(self)), palette);
}

HRESULT SurfaceV2_GetDDInterface(IDirectDrawSurface2 *self, LPVOID *out)
{
	*out = &surfaceFromV2Interface(self)->directDraw->interfaceV1;
	++surfaceFromV2Interface(self)->directDraw->referenceCount;
	return DD_OK;
}

IDirectDrawSurface2Vtbl g_surfaceV2VTable;

// ================= IDirectDraw / 2 =================
EmulatedDirectDraw *directDrawFromV1Interface(IDirectDraw *self)
{
	return reinterpret_cast<EmulatedDirectDraw *>(self);
}

EmulatedDirectDraw *directDrawFromV2Interface(IDirectDraw2 *self)
{
	return reinterpret_cast<EmulatedDirectDraw *>(reinterpret_cast<char *>(self) - offsetof(EmulatedDirectDraw, interfaceV2));
}

HRESULT DirectDraw_QueryInterface(EmulatedDirectDraw *directDraw, REFIID iid, LPVOID *out)
{
	if (isSameGuid(iid, IID_IDirectDraw))
	{
		++directDraw->referenceCount;
		*out = &directDraw->interfaceV1;
		return DD_OK;
	}
	if (isSameGuid(iid, IID_IDirectDraw2))
	{
		++directDraw->referenceCount;
		*out = &directDraw->interfaceV2;
		return DD_OK;
	}
	*out = nullptr;
	return E_NOINTERFACE;
}

ULONG DirectDraw_Release(EmulatedDirectDraw *directDraw)
{
	if (--directDraw->referenceCount)
		return directDraw->referenceCount;
	delete directDraw;
	return 0;
}

HRESULT DirectDraw_CreatePalette(DWORD, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *out)
{
	auto *palette = new EmulatedPalette;
	palette->lpVtbl = &g_paletteVTable;
	memset(palette->entries, 0, sizeof palette->entries);
	if (entries)
		memcpy(palette->entries, entries, sizeof palette->entries);
	*out = reinterpret_cast<IDirectDrawPalette *>(palette);
	return DD_OK;
}

HRESULT DirectDraw_CreateClipper(LPDIRECTDRAWCLIPPER *out)
{
	auto *clipper = new EmulatedClipper;
	clipper->lpVtbl = &g_clipperVTable;
	*out = reinterpret_cast<IDirectDrawClipper *>(clipper);
	return DD_OK;
}

EmulatedSurface *createSurfaceObject(EmulatedDirectDraw *directDraw, int width, int height, int bitsPerPixel, DWORD capabilities)
{
	auto *surface = new EmulatedSurface;
	surface->interfaceV1.lpVtbl = &g_surfaceV1VTable;
	surface->interfaceV2.lpVtbl = &g_surfaceV2VTable;
	surface->directDraw = directDraw;
	surface->width = width;
	surface->height = height;
	surface->bitsPerPixel = bitsPerPixel;
	surface->capabilities = capabilities;
	surface->pitchBytes = width * (bitsPerPixel / 8);
	surface->pixels.assign((size_t)surface->pitchBytes * height, 0);
	return surface;
}

HRESULT DirectDraw_CreateSurface(EmulatedDirectDraw *directDraw, LPDDSURFACEDESC description, LPDIRECTDRAWSURFACE *out)
{
	int bitsPerPixel = 16;
	if ((description->dwFlags & DDSD_PIXELFORMAT) && description->ddpfPixelFormat.dwRGBBitCount)
		bitsPerPixel = (int)description->ddpfPixelFormat.dwRGBBitCount;
	if ((description->dwFlags & DDSD_ZBUFFERBITDEPTH) && description->dwZBufferBitDepth)
		bitsPerPixel = (int)description->dwZBufferBitDepth;

	if (description->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE)
	{
		// the primary surface has the display mode's size (or the window's, before a mode is set)
		int width = directDraw->displayWidth, height = directDraw->displayHeight;
		if (!width)
		{
			if (SDL_Window *window = ja2_GetSDLWindow())
				SDL_GetWindowSize(window, &width, &height);
		}

		EmulatedSurface *surface = createSurfaceObject(directDraw, width, height, 16, description->ddsCaps.dwCaps);
		surface->isPrimary = true;
		if (description->dwFlags & DDSD_BACKBUFFERCOUNT && description->dwBackBufferCount > 0)
		{
			surface->backBuffer = createSurfaceObject(directDraw, width, height, 16, DDSCAPS_BACKBUFFER);
			surface->backBuffer->frontBuffer = surface;
		}
		g_primarySurface = surface;
		*out = &surface->interfaceV1;
		return DD_OK;
	}

	if (!(description->dwFlags & DDSD_WIDTH) || !(description->dwFlags & DDSD_HEIGHT))
		return DDERR_INVALIDPARAMS;
	*out = &createSurfaceObject(directDraw, (int)description->dwWidth, (int)description->dwHeight, bitsPerPixel, description->ddsCaps.dwCaps)->interfaceV1;
	return DD_OK;
}

// IDirectDraw (v1) thunks
HRESULT DirectDrawV1_QueryInterface(IDirectDraw *self, REFIID iid, LPVOID *out)
{
	return DirectDraw_QueryInterface(directDrawFromV1Interface(self), iid, out);
}

ULONG DirectDrawV1_AddRef(IDirectDraw *self)
{
	return ++directDrawFromV1Interface(self)->referenceCount;
}

ULONG DirectDrawV1_Release(IDirectDraw *self)
{
	return DirectDraw_Release(directDrawFromV1Interface(self));
}

HRESULT DirectDrawV1_CreatePalette(IDirectDraw *, DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *out, IUnknown *)
{
	return DirectDraw_CreatePalette(flags, entries, out);
}

HRESULT DirectDrawV1_CreateSurface(IDirectDraw *self, LPDDSURFACEDESC description, LPDIRECTDRAWSURFACE *out, IUnknown *)
{
	return DirectDraw_CreateSurface(directDrawFromV1Interface(self), description, out);
}

HRESULT DirectDrawV1_SetCooperativeLevel(IDirectDraw *, HWND, DWORD)
{
	return DD_OK;
}

IDirectDrawVtbl g_directDrawV1VTable;

// IDirectDraw2 thunks
HRESULT DirectDrawV2_QueryInterface(IDirectDraw2 *self, REFIID iid, LPVOID *out)
{
	return DirectDraw_QueryInterface(directDrawFromV2Interface(self), iid, out);
}

ULONG DirectDrawV2_AddRef(IDirectDraw2 *self)
{
	return ++directDrawFromV2Interface(self)->referenceCount;
}

ULONG DirectDrawV2_Release(IDirectDraw2 *self)
{
	return DirectDraw_Release(directDrawFromV2Interface(self));
}

HRESULT DirectDrawV2_CreateClipper(IDirectDraw2 *, DWORD, LPDIRECTDRAWCLIPPER *out, IUnknown *)
{
	return DirectDraw_CreateClipper(out);
}

HRESULT DirectDrawV2_CreatePalette(IDirectDraw2 *, DWORD flags, LPPALETTEENTRY entries, LPDIRECTDRAWPALETTE *out, IUnknown *)
{
	return DirectDraw_CreatePalette(flags, entries, out);
}

HRESULT DirectDrawV2_CreateSurface(IDirectDraw2 *self, LPDDSURFACEDESC description, LPDIRECTDRAWSURFACE *out, IUnknown *)
{
	return DirectDraw_CreateSurface(directDrawFromV2Interface(self), description, out);
}

HRESULT DirectDrawV2_SetCooperativeLevel(IDirectDraw2 *, HWND, DWORD)
{
	return DD_OK;
}

HRESULT DirectDrawV2_SetDisplayMode(IDirectDraw2 *self, DWORD width, DWORD height, DWORD, DWORD, DWORD)
{
	directDrawFromV2Interface(self)->displayWidth = (int)width;
	directDrawFromV2Interface(self)->displayHeight = (int)height;
	return DD_OK;
}

HRESULT DirectDrawV2_RestoreDisplayMode(IDirectDraw2 *)
{
	return DD_OK;
}

IDirectDraw2Vtbl g_directDrawV2VTable;

// ================= vtables =================
template <class VTable> void fillVTableWithNotImplemented(VTable &vtable)
{
	void **slots = reinterpret_cast<void **>(&vtable);
	for (size_t i = 0; i < sizeof(VTable) / sizeof(void *); ++i)
		slots[i] = reinterpret_cast<void *>(&notImplemented);
}

bool g_vtablesInitialized = false;

void initializeVTables()
{
	if (g_vtablesInitialized)
		return;
	g_vtablesInitialized = true;

	fillVTableWithNotImplemented(g_paletteVTable);
	g_paletteVTable.QueryInterface = Palette_QueryInterface;
	g_paletteVTable.AddRef = Palette_AddRef;
	g_paletteVTable.Release = Palette_Release;
	g_paletteVTable.GetEntries = Palette_GetEntries;
	g_paletteVTable.SetEntries = Palette_SetEntries;

	fillVTableWithNotImplemented(g_clipperVTable);
	g_clipperVTable.QueryInterface = Clipper_QueryInterface;
	g_clipperVTable.AddRef = Clipper_AddRef;
	g_clipperVTable.Release = Clipper_Release;
	g_clipperVTable.SetHWnd = Clipper_SetHWnd;
	g_clipperVTable.SetClipList = Clipper_SetClipList;

	fillVTableWithNotImplemented(g_surfaceV1VTable);
	g_surfaceV1VTable.QueryInterface = SurfaceV1_QueryInterface;
	g_surfaceV1VTable.AddRef = SurfaceV1_AddRef;
	g_surfaceV1VTable.Release = SurfaceV1_Release;
	g_surfaceV1VTable.Blt = SurfaceV1_Blt;
	g_surfaceV1VTable.Flip = SurfaceV1_Flip;
	g_surfaceV1VTable.SetClipper = SurfaceV1_SetClipper;
	g_surfaceV1VTable.SetPalette = SurfaceV1_SetPalette;
	g_surfaceV1VTable.Restore = SurfaceV1_Restore;

	fillVTableWithNotImplemented(g_surfaceV2VTable);
	g_surfaceV2VTable.QueryInterface = SurfaceV2_QueryInterface;
	g_surfaceV2VTable.AddRef = SurfaceV2_AddRef;
	g_surfaceV2VTable.Release = SurfaceV2_Release;
	g_surfaceV2VTable.AddAttachedSurface = SurfaceV2_AddAttachedSurface;
	g_surfaceV2VTable.Blt = SurfaceV2_Blt;
	g_surfaceV2VTable.BltFast = SurfaceV2_BltFast;
	g_surfaceV2VTable.DeleteAttachedSurface = SurfaceV2_DeleteAttachedSurface;
	g_surfaceV2VTable.Flip = SurfaceV2_Flip;
	g_surfaceV2VTable.GetAttachedSurface = SurfaceV2_GetAttachedSurface;
	g_surfaceV2VTable.GetCaps = SurfaceV2_GetCaps;
	g_surfaceV2VTable.GetColorKey = SurfaceV2_GetColorKey;
	g_surfaceV2VTable.GetDC = SurfaceV2_GetDC;
	g_surfaceV2VTable.ReleaseDC = SurfaceV2_ReleaseDC;
	g_surfaceV2VTable.GetPalette = SurfaceV2_GetPalette;
	g_surfaceV2VTable.GetSurfaceDesc = SurfaceV2_GetSurfaceDesc;
	g_surfaceV2VTable.IsLost = SurfaceV2_IsLost;
	g_surfaceV2VTable.Lock = SurfaceV2_Lock;
	g_surfaceV2VTable.Restore = SurfaceV2_Restore;
	g_surfaceV2VTable.SetClipper = SurfaceV2_SetClipper;
	g_surfaceV2VTable.SetColorKey = SurfaceV2_SetColorKey;
	g_surfaceV2VTable.SetPalette = SurfaceV2_SetPalette;
	g_surfaceV2VTable.Unlock = SurfaceV2_Unlock;
	g_surfaceV2VTable.GetDDInterface = SurfaceV2_GetDDInterface;

	fillVTableWithNotImplemented(g_directDrawV1VTable);
	g_directDrawV1VTable.QueryInterface = DirectDrawV1_QueryInterface;
	g_directDrawV1VTable.AddRef = DirectDrawV1_AddRef;
	g_directDrawV1VTable.Release = DirectDrawV1_Release;
	g_directDrawV1VTable.CreatePalette = DirectDrawV1_CreatePalette;
	g_directDrawV1VTable.CreateSurface = DirectDrawV1_CreateSurface;
	g_directDrawV1VTable.SetCooperativeLevel = DirectDrawV1_SetCooperativeLevel;

	fillVTableWithNotImplemented(g_directDrawV2VTable);
	g_directDrawV2VTable.QueryInterface = DirectDrawV2_QueryInterface;
	g_directDrawV2VTable.AddRef = DirectDrawV2_AddRef;
	g_directDrawV2VTable.Release = DirectDrawV2_Release;
	g_directDrawV2VTable.CreateClipper = DirectDrawV2_CreateClipper;
	g_directDrawV2VTable.CreatePalette = DirectDrawV2_CreatePalette;
	g_directDrawV2VTable.CreateSurface = DirectDrawV2_CreateSurface;
	g_directDrawV2VTable.SetCooperativeLevel = DirectDrawV2_SetCooperativeLevel;
	g_directDrawV2VTable.SetDisplayMode = DirectDrawV2_SetDisplayMode;
	g_directDrawV2VTable.RestoreDisplayMode = DirectDrawV2_RestoreDisplayMode;
}
}

// ================= entry points =================
extern "C++" void ja2_PresentIfDirty()
{
	presentPrimarySurface(false);
}

// game (logical) coordinates -> SDL window coordinates; the renderer scales the 1366x768-style frame to the window size
extern "C++" void ja2_LogicalToWindow(int logicalX, int logicalY, int *windowX, int *windowY)
{
	if (!g_renderer)
	{
		*windowX = logicalX;
		*windowY = logicalY;
		return;
	}
	SDL_RenderLogicalToWindow(g_renderer, (float)logicalX, (float)logicalY, windowX, windowY);
}

HRESULT WINAPI DirectDrawCreate(GUID *, LPDIRECTDRAW *out, IUnknown *)
{
	initializeVTables();
	auto *directDraw = new EmulatedDirectDraw;
	directDraw->interfaceV1.lpVtbl = &g_directDrawV1VTable;
	directDraw->interfaceV2.lpVtbl = &g_directDrawV2VTable;
	*out = &directDraw->interfaceV1;
	return DD_OK;
}

HRESULT WINAPI DirectDrawCreateClipper(DWORD, LPDIRECTDRAWCLIPPER *out, IUnknown *)
{
	initializeVTables();
	return DirectDraw_CreateClipper(out);
}
#endif
