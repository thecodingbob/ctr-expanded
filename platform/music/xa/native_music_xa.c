/* Included by native_audio.c. Music and dialogue have independent XA
 * decoder histories, so voice cues never replace the backing track. */
#include <platform/music/xa/native_music_xa.h>
#include <platform/music/music_gain.h>
#include <platform/music/xa/native_track_xa.h>

static NativeMusicXaResolver s_musicResolver;
static uint64_t s_oneShotFrames;

void NativeMusicXa_SetResolver(NativeMusicXaResolver resolver)
{
	s_musicResolver = resolver;
}

/* Match the level of sequenced music before applying the user's volume.
 * Measure the normal mix once outside the audio lock. Keep the same trim
 * for the last lap. */
static int NativeMusicXa_Trim(const u8 *src, u32 count)
{
	enum { PROBE_SECONDS = 10,
	       PROBE_SECTORS = PROBE_SECONDS * XA_SAMPLE_RATE_37800 * 2 / XA_SECTOR_MAX_SAMPLES };
	struct NativeAudioXaDecodeState decoder = {0};
	s16 samples[XA_SECTOR_MAX_SAMPLES];
	struct MusicPower power = {0};
	count = SDL_min(count, PROBE_SECTORS);
	for (u32 i = 0; i < count; i++)
	{
		struct NativeAudioPcmBuffer out = {.samples = samples, .capacity = XA_SECTOR_MAX_SAMPLES};
		if (!NativeAudio_DecodeXASectorStereo(src + i * TRACK_XA_SECTOR, 0, &decoder, &out)) { return 0; }
		MusicPower_Add(&power, samples, out.count);
	}
	return MusicPower_Trim(&power);
}

static bool NativeMusicXa_Valid(const u8 *data, size_t size)
{
	if (!data || !size || size > TRACK_XA_LIMIT || size % TRACK_XA_SECTOR) { return false; }
	for (size_t i = 0; i < size; i += TRACK_XA_SECTOR)
	{
		if (!TrackXa_StereoSector(data + i)) { return false; }
	}
	return true;
}

enum { MUSIC_XA_FRAMES = XA_SECTOR_MAX_SAMPLES / 2 };
static struct MusicLoopPoints s_xaLoop;
static u32 s_xaCyclePhase;

static void NativeMusicXa_ClearStreams(void)
{
	s_xaLoop = (struct MusicLoopPoints){0};
	s_xaCyclePhase = 0;
	for (int i = 0; i < 2; i++)
	{
		free(s_musicStream[i]);
		s_musicStream[i] = NULL;
		s_musicCount[i] = 0;
	}
}

struct MusicRecording
{
	struct MusicStream *stream;
	struct MusicLoopPoints loop;
	u8 *xa[2];
	u32 counts[2];
	int trim;
};

void MusicRecording_Close(struct MusicRecording *r)
{
	if (!r) { return; }
	MusicStream_Close(r->stream);
	free(r->xa[0]);
	free(r->xa[1]);
	free(r);
}

static bool NativeMusicXa_Retail(struct MusicRecording *recording, unsigned track)
{
	struct NativeAudioXaTrackInfo info;
	struct NativeAudioXaSource source;
	struct NativeAudioXaPreparedStream stream;
	if (!NativeAudio_ResolveRetailXATrack(NATIVE_XA_MUSIC, track, &info, &source, false)) { return false; }
	bool ok = NativeAudio_PrepareXAStream(&source, info.channelFilter, info.numSectors, &stream);
	NativeAudio_XaSourceClose(&source);
	if (!ok) { return false; }
	if (stream.numChannels != 2 || stream.sampleRate != XA_SAMPLE_RATE_37800 ||
	    stream.sectorCount > TRACK_XA_MAX_SECTORS || stream.sectorSize - stream.sectorBase != TRACK_XA_SECTOR)
	{
		NativeAudio_XaPreparedStreamClose(&stream);
		return false;
	}
	// Extracted 2352-byte sectors include a sync header. The music mixer expects Form 2.
	if (stream.sectorBase)
	{
		for (int i = 0; i < stream.sectorCount; i++)
		{
			memmove(stream.sectors + i * TRACK_XA_SECTOR,
			        stream.sectors + i * stream.sectorSize + stream.sectorBase, TRACK_XA_SECTOR);
		}
	}
	recording->xa[0] = stream.sectors;
	recording->counts[0] = stream.sectorCount;
	return true;
}

static bool NativeMusicXa_Files(struct MusicRecording *r, const struct MusicSource *source)
{
	for (int i = 0; i < (source->companion ? 2 : 1); i++)
	{
		SDL_IOStream *file = SDL_IOFromFile(i ? source->companion : source->path, "rb");
		Sint64 size = file ? SDL_GetIOSize(file) : 0;
		if (size > 0 && size <= TRACK_XA_LIMIT) { r->xa[i] = malloc((size_t)size); }
		bool ok = r->xa[i] && SDL_ReadIO(file, r->xa[i], (size_t)size) == (size_t)size &&
		          NativeMusicXa_Valid(r->xa[i], (size_t)size);
		if (file) { SDL_CloseIO(file); }
		if (!ok) { return false; }
		r->counts[i] = (u32)size / TRACK_XA_SECTOR;
	}
	return true;
}

struct MusicRecording *MusicRecording_Open(enum MusicFormat format, const struct MusicSource *source)
{
	if (!source || !source->path) { return NULL; }
	struct MusicRecording *r = calloc(1, sizeof(*r));
	if (!r) { return NULL; }
	if (format != MUSIC_XA)
	{
		r->stream = MusicStream_Open(format, source, NATIVE_AUDIO_SAMPLE_RATE, &r->trim);
		if (!r->stream) { MusicRecording_Close(r); return NULL; }
		return r;
	}
	bool ok = source->origin == MUSIC_DISC ? NativeMusicXa_Retail(r, source->song) : NativeMusicXa_Files(r, source);
	if (!ok) { MusicRecording_Close(r); return NULL; }
	r->loop = MusicLoop_Validate(source->loop, (uint64_t)r->counts[0] * MUSIC_XA_FRAMES);
	r->trim = NativeMusicXa_Trim(r->xa[0], r->counts[0]);
	if (!r->trim) { MusicRecording_Close(r); return NULL; }
	return r;
}

int MusicRecording_Attach(struct MusicRecording *r, int volume)
{
	int trim = r->trim;
	NativeAudio_LockOutput();
	struct MusicStream *old = s_recording;
	NativeMusicXa_ClearStreams();
	s_recording = r->stream;
	s_xaLoop = r->loop;
	memcpy(s_musicStream, r->xa, sizeof(r->xa));
	memcpy(s_musicCount, r->counts, sizeof(r->counts));
	s_musicXa = (struct NativeMusicXaState){.master = volume, .trim = r->trim};
	NativeAudio_UnlockOutput();
	MusicStream_Close(old);
	free(r);
	return trim;
}

static bool NativeMusicXa_Open(const char *identity, int volume, const struct NativeMusicXaState *restore)
{
	u8 *streams[2] = {NULL, NULL};
	size_t sizes[2] = {0};
	int trim = 0;
	u32 fingerprint = 0;
	if (identity)
	{
		bool valid = *identity && strlen(identity) < sizeof(s_musicXa.identity) && s_musicResolver &&
		             s_musicResolver(identity, streams, sizes);
		for (int i = 0; valid && i < 2; i++)
		{
			valid = NativeMusicXa_Valid(streams[i], sizes[i]);
			if (valid) { fingerprint = SDL_crc32(fingerprint, streams[i], sizes[i]); }
		}
		if (valid && restore)
		{
			valid = restore->fingerprint == fingerprint && restore->sector <= sizes[restore->fast] / TRACK_XA_SECTOR;
		}
		if (valid) { trim = restore ? restore->trim : NativeMusicXa_Trim(streams[0], sizes[0] / TRACK_XA_SECTOR); }
		if (!trim)
		{
			free(streams[0]);
			free(streams[1]);
			return false;
		}
	}
	NativeAudio_LockOutput();
	struct MusicStream *old = s_recording;
	s_recording = NULL;
	NativeMusicXa_ClearStreams();
	memset(&s_musicXa, 0, sizeof(s_musicXa));
	if (identity)
	{
		SDL_strlcpy(s_musicXa.identity, identity, sizeof(s_musicXa.identity));
		s_musicXa.fingerprint = fingerprint;
		for (int i = 0; i < 2; i++)
		{
			s_musicStream[i] = streams[i];
			s_musicCount[i] = sizes[i] / TRACK_XA_SECTOR;
		}
		s_musicXa.master = volume;
		s_musicXa.trim = trim;
	}
	NativeAudio_UnlockOutput();
	MusicStream_Close(old);
	return true;
}

bool NativeMusicXa_Load(const char *identity, int volume)
{
	return NativeMusicXa_Open(identity, volume, NULL);
}

static bool NativeMusicXa_PrepareRestore(const struct NativeMusicXaState *state)
{
	if (!memchr(state->identity, 0, sizeof(state->identity)) || state->fast > 1 || state->paused > 1 ||
	    state->active > 1 || state->phase >= XA_SECTOR_MAX_SAMPLES / 2 * NATIVE_AUDIO_SAMPLE_RATE + XA_SAMPLE_RATE_37800 ||
	    (unsigned)state->volume > 255 || (unsigned)state->master > 255 || (unsigned)state->fadeStep > 255 ||
	    (unsigned)state->trim > MUSIC_GAIN_MAX) { return false; }
	if (!state->identity[0]) { return !state->active; }
	for (int i = 0; i < 2; i++)
	{
		if (state->decoder.old[i] != (s16)state->decoder.old[i] ||
		    state->decoder.older[i] != (s16)state->decoder.older[i]) { return false; }
	}
	if (strcmp(state->identity, s_musicXa.identity))
	{
		return NativeMusicXa_Open(state->identity, state->master, state);
	}
	return state->sector <= s_musicCount[state->fast] && state->fingerprint == s_musicXa.fingerprint;
}

static uint64_t NativeMusicXa_Position(void)
{
	if (s_xaCyclePhase) { return s_xaLoop.start + s_musicXa.phase / NATIVE_AUDIO_SAMPLE_RATE; }
	return s_musicXa.sector ? (uint64_t)(s_musicXa.sector - 1) * MUSIC_XA_FRAMES + s_musicXa.phase / NATIVE_AUDIO_SAMPLE_RATE : 0;
}

static bool NativeMusicXa_Decode(u32 index, s16 *pcm)
{
	struct NativeAudioPcmBuffer out = {.samples = pcm, .capacity = XA_SECTOR_MAX_SAMPLES};
	const u8 *src = s_musicStream[s_musicXa.fast] + index * TRACK_XA_SECTOR;
	return NativeAudio_DecodeXASectorStereo(src, 0, &s_musicXa.decoder, &out);
}

static void NativeMusicXa_Seek(uint64_t position)
{
	u32 index = (u32)(position / MUSIC_XA_FRAMES);
	s_musicXa.phase = (u32)(position % MUSIC_XA_FRAMES) * NATIVE_AUDIO_SAMPLE_RATE;
	if (s_musicXa.sector == index + 1) { return; }
	s_musicXa.decoder = (struct NativeAudioXaDecodeState){0};
	s_musicXa.sector = index + 1;
	// Prime the ADPCM predictor before jumping into a sector.
	if ((index && !NativeMusicXa_Decode(index - 1, s_musicXa.samples)) || !NativeMusicXa_Decode(index, s_musicXa.samples))
	{
		s_musicXa.active = false;
	}
}

// A short range crossing a sector boundary fits in the existing PCM buffer.
// Decode it once on start/seek, never on every wrap in the mixer.
static void NativeMusicXa_StartAt(uint64_t position)
{
	s_xaCyclePhase = 0;
	s_musicXa.sector = 0;
	if (!s_xaLoop.end || s_musicXa.fast)
	{
		if (position) { NativeMusicXa_Seek(position); }
		return;
	}
	u32 length = (u32)(s_xaLoop.end - s_xaLoop.start);
	u32 tail = MUSIC_XA_FRAMES - (u32)(s_xaLoop.start % MUSIC_XA_FRAMES);
	if (length > MUSIC_XA_FRAMES || length <= tail) { NativeMusicXa_Seek(position); return; }

	NativeMusicXa_Seek(s_xaLoop.start);
	if (!s_musicXa.active) { return; }
	s16 next[XA_SECTOR_MAX_SAMPLES];
	if (!NativeMusicXa_Decode(s_musicXa.sector, next)) { s_musicXa.active = false; return; }
	s16 *pcm = s_musicXa.samples;
	memmove(pcm, pcm + XA_SECTOR_MAX_SAMPLES - 2 * tail, 2 * tail * sizeof(*pcm));
	memcpy(pcm + 2 * tail, next, 2 * (length - tail) * sizeof(*pcm));
	s_musicXa.phase = (u32)(position - s_xaLoop.start) * NATIVE_AUDIO_SAMPLE_RATE;
	s_xaCyclePhase = length * NATIVE_AUDIO_SAMPLE_RATE;
}

bool MusicPreview_StreamInfo(struct MusicStreamInfo *info)
{
	NativeAudio_LockOutput();
	bool ready = (s_recording || s_musicStream[0]) && s_musicXa.active;
	if (ready)
	{
		if (s_recording) { MusicStream_GetInfo(s_recording, info); }
		else
		{
			*info = (struct MusicStreamInfo){.frames = (uint64_t)s_musicCount[s_musicXa.fast] * MUSIC_XA_FRAMES,
			    .position = NativeMusicXa_Position(), .rate = XA_SAMPLE_RATE_37800, .loop = s_xaLoop};
			if (info->position >= (info->loop.end ? info->loop.end : info->frames)) { info->position = info->loop.start; }
		}
		info->paused = s_musicXa.paused;
	}
	NativeAudio_UnlockOutput();
	return ready && info->frames;
}

void MusicPreview_StreamSeek(uint64_t position, struct MusicLoopPoints loop)
{
	NativeAudio_LockOutput();
	if (s_recording) { MusicStream_Seek(s_recording, position, loop); }
	else if (s_musicStream[0])
	{
		uint64_t length = (uint64_t)s_musicCount[s_musicXa.fast] * MUSIC_XA_FRAMES;
		position = MusicLoop_Seek(&loop, length, position);
		s_xaLoop = loop;
		NativeMusicXa_StartAt(position);
	}
	NativeAudio_UnlockOutput();
}

bool NativeMusicXa_Control(enum NativeMusicXaCommand command, int value)
{
	struct NativeMusicXaState *music = &s_musicXa;
	NativeAudio_LockOutput();
	bool loaded = s_recording || s_musicStream[0];
	if (loaded)
	{
		switch (command)
		{
		case MUSIC_XA_START_ONCE:
		case MUSIC_XA_START:
			s_oneShotFrames = 0;
			if (command == MUSIC_XA_START_ONCE)
			{
				struct MusicStreamInfo info = {.frames = (uint64_t)s_musicCount[0] * MUSIC_XA_FRAMES,
				    .rate = XA_SAMPLE_RATE_37800, .loop = s_xaLoop};
				if (s_recording) { MusicStream_GetInfo(s_recording, &info); }
				uint64_t length = info.loop.end ? info.loop.end - info.loop.start : info.frames;
				s_oneShotFrames = length * NATIVE_AUDIO_SAMPLE_RATE / info.rate;
			}
			if (s_recording) { MusicStream_Start(s_recording); }
			music->fadeStep = 0;
			music->active = true;
			music->paused = false;
			music->volume = MUSIC_XA_LEVEL_VOLUME;
			music->fast = s_musicStream[1] && value > 0;
			NativeMusicXa_StartAt(music->fast ? 0 : s_xaLoop.start);
			break;
		case MUSIC_XA_STOP: music->active = false; break;
		case MUSIC_XA_PAUSE: music->paused = true; break;
		case MUSIC_XA_RESUME: music->paused = false; break;
		case MUSIC_XA_FADE_OUT: music->fadeStep = SDL_max(1, value & 255); break;
		case MUSIC_XA_TEMPO:
			if (s_musicStream[1] && music->fast != (value > 0))
			{
				music->fast = value > 0;
				NativeMusicXa_StartAt(music->fast ? 0 : s_xaLoop.start);
			}
			break;
		case MUSIC_XA_VOLUME: music->volume = value & 255; break;
		case MUSIC_XA_MASTER: music->master = value & 255; break;
		case MUSIC_XA_TRIM: music->trim = value; break;
		}
	}
	NativeAudio_UnlockOutput();
	return loaded;
}

bool NativeMusicXa_TickFade(void)
{
	if (!s_musicXa.active || s_musicXa.paused || !s_musicXa.fadeStep) { return false; }
	s_musicXa.volume = SDL_max(0, s_musicXa.volume - s_musicXa.fadeStep);
	if (s_musicXa.volume) { return false; }
	s_musicXa.active = false;
	s_musicXa.fadeStep = 0;
	return true;
}

internal void NativeMusicXa_Mix(int *left, int *right, int fade)
{
	enum { SECTOR_PHASE = XA_SECTOR_MAX_SAMPLES / 2 * NATIVE_AUDIO_SAMPLE_RATE };
	struct NativeMusicXaState *music = &s_musicXa;
	if (!music->active || music->paused) { return; }
	int frame = 0;
	if (s_recording)
	{
		if (!MusicStream_Frame(s_recording, music->samples)) { return; }
	}
	else
	{
		if (s_xaCyclePhase)
		{
			if (music->phase >= s_xaCyclePhase) { music->phase -= s_xaCyclePhase; }
		}
		else if (s_xaLoop.end && !music->fast && NativeMusicXa_Position() >= s_xaLoop.end)
		{
			u32 remainder = music->phase % NATIVE_AUDIO_SAMPLE_RATE;
			NativeMusicXa_Seek(s_xaLoop.start);
			music->phase += remainder;
		}
		else if (!music->sector || music->phase >= SECTOR_PHASE)
		{
			if (!music->sector || music->sector == s_musicCount[music->fast]) { NativeMusicXa_Seek(0); }
			else
			{
				music->phase -= SECTOR_PHASE;
				if (!NativeMusicXa_Decode(music->sector++, music->samples)) { music->active = false; }
			}
		}
		if (!music->active) { return; }
		frame = music->phase / NATIVE_AUDIO_SAMPLE_RATE;
		music->phase += XA_SAMPLE_RATE_37800;
	}
	if (s_oneShotFrames && !--s_oneShotFrames) { music->active = false; }
	int gain = music->volume * music->master / 2;
	gain = gain * fade / NATIVE_AUDIO_SPU_FADE_FRAMES;
	*left += NativeAudio_ApplyVolume(music->samples[frame * 2] * music->trim / MUSIC_GAIN_UNITY, gain, s_audio.masterVolumeLeft);
	*right += NativeAudio_ApplyVolume(music->samples[frame * 2 + 1] * music->trim / MUSIC_GAIN_UNITY, gain, s_audio.masterVolumeRight);
}
