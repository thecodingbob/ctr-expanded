#ifndef CTR_NATIVE_XA_VOICE_H
#define CTR_NATIVE_XA_VOICE_H

#include <stdbool.h>
#include <platform/native_bytes.h>
#include <xa_timing.h>

enum
{
	XA_VOICE_FRAMES_PER_SECTOR = CDSYS_XA_SPU_RATE / CDSYS_XA_SECTOR_RATE,
	XA_VOICE_FADE_STEPS = ((255 << CDSYS_XA_VOLUME_SHIFT) + CDSYS_XA_FADE_VOLUME_STEP - 1) / CDSYS_XA_FADE_VOLUME_STEP,
	XA_VOICE_FADE_SECTORS = (XA_VOICE_FADE_STEPS * CDSYS_SPU_DECODED_HALF_SAMPLES + XA_VOICE_FRAMES_PER_SECTOR - 1) /
	                       XA_VOICE_FRAMES_PER_SECTOR,
	// Longest XA interleave at double speed (4-bit mono, 18.9 kHz).
	XA_VOICE_INTERLEAVE = 32,
	XA_AUDIO_FILE = 1,
	XA_CHANNEL_RATE_MASK = 0x0f,
	XA_BITS_PER_SAMPLE_MASK = 0x30,
	XA_VOICE_AUDIO = 4,
	XA_VOICE_EOF = 0x80
};

struct NativeXaVoiceTiming
{
	int limit;
	int ready;
	int first;
};

struct NativeXaVoiceScan
{
	struct NativeXaVoiceTiming timing;
	unsigned char format;
	bool started;
	bool channelEnded;
};

enum NativeXaVoiceAction { XA_VOICE_SKIP, XA_VOICE_COPY, XA_VOICE_STOP };

static inline int NativeXaVoice_ScanLimit(int limit)
{
	return limit + XA_VOICE_INTERLEAVE + XA_VOICE_FADE_SECTORS;
}

static inline bool NativeXA_IsAudioSector(const unsigned char *header, int channel)
{
	return header[0] == XA_AUDIO_FILE && header[1] == channel && (header[2] & XA_VOICE_AUDIO) &&
	       !(header[3] & XA_BITS_PER_SAMPLE_MASK);
}

// CdReady only sees data sectors. With no marker in a full interleave,
// use the first position past XNF rather than consuming an unrelated stream.
static inline enum NativeXaVoiceAction NativeXaVoice_Observe(struct NativeXaVoiceScan *scan, int sector,
                                                         const unsigned char *header, int channel)
{
	struct NativeXaVoiceTiming *timing = &scan->timing;
	unsigned char mode = header[2];
	if (!timing->ready && sector > timing->limit)
	{
		if (!(mode & XA_VOICE_AUDIO)) { timing->ready = sector; }
		else if (sector == timing->limit + XA_VOICE_INTERLEAVE) { timing->ready = timing->limit + 1; }
	}
	// EOF ends the selected audio channel. The drive can still deliver CdReady.
	if (scan->channelEnded) { return timing->ready ? XA_VOICE_STOP : XA_VOICE_SKIP; }
	if (timing->ready && sector >= timing->ready + XA_VOICE_FADE_SECTORS) { return XA_VOICE_STOP; }
	if (!NativeXA_IsAudioSector(header, channel)) { return XA_VOICE_SKIP; }
	unsigned char format = header[3] & XA_CHANNEL_RATE_MASK;
	if (!scan->started)
	{
		if (sector >= timing->limit) { return XA_VOICE_STOP; }
		timing->first = sector;
		scan->format = format;
		scan->started = true;
	}
	else if (format != scan->format)
	{
		// One decoder format per clip. Keep looking for CdReady across the boundary.
		scan->channelEnded = true;
		return timing->ready ? XA_VOICE_STOP : XA_VOICE_SKIP;
	}
	scan->channelEnded = (mode & XA_VOICE_EOF) != 0;
	return XA_VOICE_COPY;
}

static inline int NativeXaVoice_FadeFrame(struct NativeXaVoiceTiming timing)
{
	int ready = timing.ready ? timing.ready : timing.limit + 1;
	int frames = (ready - timing.first) * XA_VOICE_FRAMES_PER_SECTOR;
	// The first decrement occurs on the next decoded half-buffer IRQ.
	return (frames / CDSYS_SPU_DECODED_HALF_SAMPLES + 1) * CDSYS_SPU_DECODED_HALF_SAMPLES;
}

// Channel extraction removes the data sectors. Keep their timing in the
// unused 20 bytes following the 18 ADPCM groups of the first raw XA sector.
enum { XA_VOICE_TAG_OFFSET = 24 + 18 * 128, XA_VOICE_TAG = 0x31565443 }; // CTV1

static inline void NativeXaVoice_WriteTiming(unsigned char *sector, struct NativeXaVoiceTiming timing)
{
	unsigned char *tag = sector + XA_VOICE_TAG_OFFSET;
	NativeBytes_WriteLE32(tag, XA_VOICE_TAG);
	NativeBytes_WriteLE16(tag + 4, timing.limit);
	NativeBytes_WriteLE16(tag + 6, timing.ready);
	NativeBytes_WriteLE16(tag + 8, timing.first);
}

static inline bool NativeXaVoice_ReadTiming(const unsigned char *sector, struct NativeXaVoiceTiming *timing)
{
	const unsigned char *tag = sector + XA_VOICE_TAG_OFFSET;
	if (NativeBytes_ReadLE32(tag) != XA_VOICE_TAG) { return false; }
	*timing = (struct NativeXaVoiceTiming){NativeBytes_ReadLE16(tag + 4), NativeBytes_ReadLE16(tag + 6), NativeBytes_ReadLE16(tag + 8)};
	return timing->limit > 0 && timing->limit <= INT16_MAX && timing->first < timing->limit &&
	       (!timing->ready || (timing->ready > timing->limit && timing->ready <= timing->limit + XA_VOICE_INTERLEAVE));
}

#endif
