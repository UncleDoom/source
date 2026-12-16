// FMOD 3.75 compatibility layer for the macOS build: implements the FSOUND_* subset used by sgp/soundman.cpp
// on top of an SDL2 audio callback + software mixer. Streams are fully decoded to 16-bit PCM when opened
// (WAV via a small parser, Ogg Vorbis via stb_vorbis). No 3D / EAX / DSP / samples API (soundman only streams).
#ifdef JA2_MACOS
#include "types.h"
#include "fmod.h"
#include <SDL.h>
#include <string.h>
#include <stdlib.h>
#include <vector>
#include <string>
extern "C" {
#define STB_VORBIS_HEADER_ONLY
#include "stb_vorbis.c"
}

struct FSOUND_STREAM {
	std::vector<int16_t> pcm;   // interleaved, `channels` per frame
	int channels = 2;
	int rate = 44100;
	int loopCount = 0;          // 0 = play once, -1 = loop forever, n = n extra repeats
};

namespace {
const int MAX_CH = 256;
struct Channel { FSOUND_STREAM *st = nullptr; double pos = 0; int vol = 255; int pan = 128; bool paused = true; int loopsLeft = 0; };
Channel g_ch[MAX_CH];
SDL_AudioDeviceID g_dev = 0;
int g_rate = 44100, g_err = FMOD_ERR_NONE, g_numCh = 64, g_masterVol = 255;
FSOUND_OPENCALLBACK g_open = nullptr; FSOUND_CLOSECALLBACK g_close = nullptr; FSOUND_READCALLBACK g_read = nullptr;
FSOUND_SEEKCALLBACK g_seek = nullptr; FSOUND_TELLCALLBACK g_tell = nullptr;
char g_driverName[] = "SDL2 audio";
char g_failReason[96] = "";   // why the last FSOUND_Stream_Open failed (see FSOUND_MacGetLastFailure)

void mix(void *, Uint8 *out, int bytes) {
	int16_t *o = (int16_t *)out; int frames = bytes / 4;
	std::vector<int> acc((size_t)frames * 2, 0);
	for (int c = 0; c < g_numCh && c < MAX_CH; ++c) {
		Channel &ch = g_ch[c]; if (!ch.st || ch.paused || ch.st->pcm.empty()) continue;
		FSOUND_STREAM *s = ch.st; const int nch = s->channels; const size_t total = s->pcm.size() / nch;
		const double step = (double)s->rate / g_rate;
		int lg = ch.vol, rg = ch.vol;
		if (nch == 1 && ch.pan >= 0) { lg = ch.vol * (255 - ch.pan) / 128; rg = ch.vol * ch.pan / 128; if (lg > ch.vol) lg = ch.vol; if (rg > ch.vol) rg = ch.vol; }
		for (int i = 0; i < frames; ++i) {
			size_t idx = (size_t)ch.pos;
			if (idx >= total) {
				if (ch.loopsLeft != 0) { if (ch.loopsLeft > 0) --ch.loopsLeft; ch.pos = 0; idx = 0; }
				else { ch.st = nullptr; break; }
			}
			int l = s->pcm[idx * nch], r = s->pcm[idx * nch + (nch > 1 ? 1 : 0)];
			acc[i * 2] += l * lg / 255; acc[i * 2 + 1] += r * rg / 255;
			ch.pos += step;
		}
	}
	for (int i = 0; i < frames * 2; ++i) { int v = acc[i] * g_masterVol / 255; o[i] = (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v); }
}

bool readAll(const char *name, std::vector<unsigned char> &out) {
	if (!g_open) return false;
	void *h = g_open((const STR8)name); if (!h || h == (void *)-1) return false;
	unsigned char buf[16384]; int n;
	while ((n = g_read(buf, sizeof buf, h)) > 0) out.insert(out.end(), buf, buf + n);
	if (g_close) g_close(h);
	return !out.empty();
}
uint32_t rd32(const unsigned char *p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }
uint16_t rd16(const unsigned char *p) { return (uint16_t)(p[0] | (p[1] << 8)); }

// Microsoft IMA ADPCM (WAVE format 0x11), as used by the original game's speech and many sounds.
// Each block: per channel a 4-byte header (int16 first sample, uint8 step index, pad), then 4-byte
// groups of 8 nibbles per channel in turn (low nibble first).
bool decodeImaAdpcm(const unsigned char *data, size_t dlen, int ch, size_t blockAlign, std::vector<int16_t> &out) {
	static const int steps[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,
		130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,
		1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,
		13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
	static const int idxAdj[8] = { -1,-1,-1,-1,2,4,6,8 };
	if (blockAlign <= (size_t)(4 * ch)) return false;
	for (size_t b = 0; b + 4 * ch <= dlen; b += blockAlign) {
		size_t blen = dlen - b < blockAlign ? dlen - b : blockAlign;
		const unsigned char *blk = data + b;
		int pred[2], idx[2];
		for (int c = 0; c < ch; ++c) {
			pred[c] = (int16_t)rd16(blk + 4 * c); idx[c] = blk[4 * c + 2]; if (idx[c] > 88) idx[c] = 88;
			out.push_back((int16_t)pred[c]);
		}
		size_t groups = (blen - 4 * ch) / (4 * ch);   // each group: 8 samples per channel
		size_t base = out.size();
		out.resize(base + groups * 8 * ch);
		const unsigned char *p = blk + 4 * ch;
		for (size_t g = 0; g < groups; ++g)
			for (int c = 0; c < ch; ++c)
				for (int k = 0; k < 8; ++k) {
					int nib = (p[k >> 1] >> ((k & 1) * 4)) & 15;
					int step = steps[idx[c]], diff = step >> 3;
					if (nib & 1) diff += step >> 2;
					if (nib & 2) diff += step >> 1;
					if (nib & 4) diff += step;
					pred[c] += (nib & 8) ? -diff : diff;
					pred[c] = pred[c] > 32767 ? 32767 : pred[c] < -32768 ? -32768 : pred[c];
					idx[c] += idxAdj[nib & 7]; idx[c] = idx[c] < 0 ? 0 : idx[c] > 88 ? 88 : idx[c];
					out[base + (g * 8 + k) * ch + c] = (int16_t)pred[c];
					if (k == 7) p += 4;
				}
	}
	return !out.empty();
}

bool decode(const unsigned char *d, size_t n, FSOUND_STREAM *s) {
	if (n > 3 && (!memcmp(d, "ID3", 3) || (d[0] == 0xFF && (d[1] & 0xE0) == 0xE0))) {
		snprintf(g_failReason, sizeof g_failReason, "MP3 is not supported by the macOS sound backend yet (TODO: add a decoder)");
		return false;
	}
	if (n > 12 && !memcmp(d, "RIFF", 4) && !memcmp(d + 8, "WAVE", 4)) {
		size_t p = 12; int fmt = 0, ch = 0, bits = 0, rate = 0, blockAlign = 0; const unsigned char *data = nullptr; size_t dlen = 0;
		while (p + 8 <= n) {
			uint32_t len = rd32(d + p + 4); const unsigned char *body = d + p + 8; if (p + 8 + len > n) len = (uint32_t)(n - p - 8);
			if (!memcmp(d + p, "fmt ", 4) && len >= 16) { fmt = rd16(body); ch = rd16(body + 2); rate = (int)rd32(body + 4); blockAlign = rd16(body + 12); bits = rd16(body + 14); }
			else if (!memcmp(d + p, "data", 4)) { data = body; dlen = len; break; }
			p += 8 + len + (len & 1);
		}
		if (!data || ch < 1 || ch > 2) return false;
		s->channels = ch; s->rate = rate;
		if (fmt == 0x11) return decodeImaAdpcm(data, dlen, ch, (size_t)blockAlign, s->pcm);
		if (fmt != 1 && fmt != 3) { snprintf(g_failReason, sizeof g_failReason, "unsupported WAV format 0x%x", fmt); return false; }   // e.g. MS ADPCM 0x02
		if (fmt == 1 && bits == 16) { s->pcm.resize(dlen / 2); memcpy(s->pcm.data(), data, s->pcm.size() * 2); }
		else if (fmt == 1 && bits == 8) { s->pcm.resize(dlen); for (size_t i = 0; i < dlen; ++i) s->pcm[i] = (int16_t)((data[i] - 128) << 8); }
		else if (fmt == 3 && bits == 32) { s->pcm.resize(dlen / 4); for (size_t i = 0; i < s->pcm.size(); ++i) { float f; memcpy(&f, data + i * 4, 4); f = f > 1 ? 1 : f < -1 ? -1 : f; s->pcm[i] = (int16_t)(f * 32767); } }
		else { snprintf(g_failReason, sizeof g_failReason, "unsupported WAV format 0x%x / %d bits", fmt, bits); return false; }
		return true;
	}
	if (n > 4 && !memcmp(d, "OggS", 4)) {
		int err = 0; stb_vorbis *v = stb_vorbis_open_memory(d, (int)n, &err, nullptr); if (!v) return false;
		stb_vorbis_info info = stb_vorbis_get_info(v); s->channels = info.channels > 2 ? 2 : info.channels; s->rate = (int)info.sample_rate;
		std::vector<int16_t> tmp(4096 * info.channels); int got;
		while ((got = stb_vorbis_get_samples_short_interleaved(v, info.channels, tmp.data(), (int)tmp.size())) > 0)
			for (int f = 0; f < got; ++f) for (int c = 0; c < s->channels; ++c) s->pcm.push_back(tmp[f * info.channels + c]);
		stb_vorbis_close(v); return !s->pcm.empty();
	}
	return false;
}
}

signed char F_API FSOUND_SetOutput(int) { return TRUE; }
signed char F_API FSOUND_SetBufferSize(int) { return TRUE; }
int F_API FSOUND_GetDriver() { return 0; }
const STR8 F_API FSOUND_GetDriverName(int) { return g_driverName; }
signed char F_API FSOUND_GetDriverCaps(int, unsigned int *caps) { if (caps) *caps = 0; return TRUE; }
void *F_API FSOUND_GetOutputHandle() { return nullptr; }
int F_API FSOUND_GetOutputRate() { return g_rate; }
int F_API FSOUND_GetError() { return g_err; }
void F_API FSOUND_File_SetCallbacks(FSOUND_OPENCALLBACK o, FSOUND_CLOSECALLBACK c, FSOUND_READCALLBACK r, FSOUND_SEEKCALLBACK s, FSOUND_TELLCALLBACK t) { g_open = o; g_close = c; g_read = r; g_seek = s; g_tell = t; }

signed char F_API FSOUND_Init(int mixrate, int maxch, unsigned int) {
	if (g_dev) { g_err = FMOD_ERR_BUSY; return FALSE; }
	if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) { g_err = FMOD_ERR_INIT; return FALSE; }
	SDL_AudioSpec want = {}, have = {}; want.freq = mixrate; want.format = AUDIO_S16SYS; want.channels = 2; want.samples = 1024; want.callback = mix;
	g_dev = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
	if (!g_dev) { g_err = FMOD_ERR_INIT; return FALSE; }
	g_rate = have.freq; g_numCh = maxch > MAX_CH ? MAX_CH : maxch; SDL_PauseAudioDevice(g_dev, 0); g_err = FMOD_ERR_NONE; return TRUE;
}
void F_API FSOUND_Close() { if (g_dev) { SDL_CloseAudioDevice(g_dev); g_dev = 0; } for (auto &c : g_ch) c = Channel(); }

const char *FSOUND_MacGetLastFailure() { return g_failReason; }

FSOUND_STREAM *F_API FSOUND_Stream_Open(const STR8 name_or_data, unsigned int mode, int, int length) {
	snprintf(g_failReason, sizeof g_failReason, "unknown or damaged sound file");
	std::vector<unsigned char> file; const unsigned char *d; size_t n;
	if (mode & FSOUND_LOADMEMORY) { d = (const unsigned char *)name_or_data; n = (size_t)length; }
	else { if (!readAll(name_or_data, file)) { snprintf(g_failReason, sizeof g_failReason, "file not found"); g_err = FMOD_ERR_FILE_NOTFOUND; return nullptr; } d = file.data(); n = file.size(); }
	FSOUND_STREAM *s = new FSOUND_STREAM;
	if (!decode(d, n, s)) { delete s; g_err = FMOD_ERR_FILE_FORMAT; return nullptr; }
	s->loopCount = (mode & FSOUND_LOOP_NORMAL) ? -1 : 0; g_err = FMOD_ERR_NONE; return s;
}
signed char F_API FSOUND_Stream_Close(FSOUND_STREAM *s) {
	if (!s) return FALSE; if (g_dev) SDL_LockAudioDevice(g_dev);
	for (auto &c : g_ch) if (c.st == s) c = Channel();
	if (g_dev) SDL_UnlockAudioDevice(g_dev);
	delete s; return TRUE;
}
signed char F_API FSOUND_Stream_SetBufferSize(int) { return TRUE; }
signed char F_API FSOUND_Stream_SetLoopCount(FSOUND_STREAM *s, int count) { if (s) s->loopCount = count; return TRUE; }
int F_API FSOUND_Stream_PlayEx(int channel, FSOUND_STREAM *s, FSOUND_DSPUNIT *, signed char startpaused) {
	if (!s || !g_dev) { g_err = FMOD_ERR_UNINITIALIZED; return -1; }
	SDL_LockAudioDevice(g_dev);
	if (channel < 0 || channel >= g_numCh) { channel = -1; for (int i = 0; i < g_numCh; ++i) if (!g_ch[i].st) { channel = i; break; } }
	if (channel >= 0) { Channel &c = g_ch[channel]; c.st = s; c.pos = 0; c.vol = 255; c.pan = 128; c.paused = startpaused != 0; c.loopsLeft = s->loopCount; }
	SDL_UnlockAudioDevice(g_dev);
	if (channel < 0) g_err = FMOD_ERR_CHANNEL_ALLOC; return channel;
}
signed char F_API FSOUND_Stream_Stop(FSOUND_STREAM *s) {
	if (!s || !g_dev) return FALSE; SDL_LockAudioDevice(g_dev); for (auto &c : g_ch) if (c.st == s) c = Channel(); SDL_UnlockAudioDevice(g_dev); return TRUE; }

static Channel *chan(int c) { return (c >= 0 && c < MAX_CH) ? &g_ch[c] : nullptr; }
signed char F_API FSOUND_SetVolume(int c, int v) { if (auto *ch = chan(c)) { ch->vol = v < 0 ? 0 : v > 255 ? 255 : v; return TRUE; } return FALSE; }
int F_API FSOUND_GetVolume(int c) { auto *ch = chan(c); return ch ? ch->vol : 0; }
signed char F_API FSOUND_SetPan(int c, int p) { if (auto *ch = chan(c)) { ch->pan = p; return TRUE; } return FALSE; }
signed char F_API FSOUND_SetPaused(int c, signed char p) { if (auto *ch = chan(c)) { ch->paused = p != 0; return TRUE; } return FALSE; }
signed char F_API FSOUND_IsPlaying(int c) { auto *ch = chan(c); return ch && ch->st && !ch->paused; }
#endif
