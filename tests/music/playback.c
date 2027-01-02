/* Included by test_xa_cache.c to exercise the real mixer with no device.
 * Fixtures are 80 ms of a 440 Hz test signal at 22050 Hz, mono. */
#include <platform/music/seq/sony_seq.h>

static void TestMusicLoopFrames(void)
{
	struct MusicSource source = {.path = MUSIC_FIXTURES "/tone.wav"};
	int trim;
	struct MusicStream *original = MusicStream_Open(MUSIC_WAV, &source, 22050, &trim);
	source.loop = (struct MusicLoopPoints){100, 400};
	struct MusicStream *looped = MusicStream_Open(MUSIC_WAV, &source, 22050, &trim);
	if (!original || !looped) { CtrTest_Bail("open loop fixture"); }
	Sint16 reference[400][2], frame[2];
	bool matches = true;
	for (int i = 0; i < 400 && matches; i++)
	{
		matches = MusicStream_Frame(original, reference[i]);
	}
	for (int i = 0; i < 1000 && matches; i++)
	{
		matches = MusicStream_Frame(looped, frame) && !memcmp(frame, reference[100 + i % 300], sizeof(frame));
	}
	CTR_TEST_CHECK(matches, "start at the first loop frame and repeat with exclusive loop end");
	MusicStream_Start(looped);
	MusicStream_Start(looped);
	struct MusicStreamInfo info;
	MusicStream_GetInfo(looped, &info);
	CTR_TEST_CHECK(info.position == 100, "restart at loop start");
	MusicStream_Seek(looped, 400, source.loop);
	MusicStream_GetInfo(looped, &info);
	CTR_TEST_CHECK(info.position == 100, "seek to exclusive end returns to loop start");
	MusicStream_Seek(looped, 50, source.loop);
	MusicStream_GetInfo(looped, &info);
	CTR_TEST_CHECK(info.position == 100, "seek before loop returns to loop start");
	MusicStream_Seek(looped, 50, (struct MusicLoopPoints){100, UINT64_MAX});
	MusicStream_GetInfo(looped, &info);
	CTR_TEST_CHECK(!info.loop.end && info.position == 50, "invalid loop allows full-file scrubbing");
	MusicStream_Close(looped);
	MusicStream_Close(original);
}

static void TestMusicStreams(void)
{
	TestMusicLoopFrames();
	CTR_TEST_SECTION("catalog streams and mixer commands");
	struct MusicPower silent = {0};
	CTR_TEST_CHECK(MusicPower_Trim(&silent) == MUSIC_GAIN_UNITY, "silence stays at unity");
	Sint16 quiet[] = {100, -100};
	MusicPower_Add(&silent, quiet, 2);
	CTR_TEST_CHECK(MusicPower_Trim(&silent) == MUSIC_GAIN_MAX, "quiet recordings get a bounded boost");
	struct MusicPower peaks = {.energy = 32768u * 32768u, .count = 1000, .peak = 32768};
	CTR_TEST_CHECK(MusicPower_Trim(&peaks) == MUSIC_GAIN_UNITY, "full-scale peaks prevent boosts");
	const struct { enum MusicFormat format; const char *path; } files[] = {
		{MUSIC_WAV, MUSIC_FIXTURES "/tone.wav"},
		{MUSIC_MP3, MUSIC_FIXTURES "/tone.mp3"},
		{MUSIC_OGG, MUSIC_FIXTURES "/tone.ogg"}
	};
	s_audio.masterVolumeLeft = s_audio.masterVolumeRight = 0x3fff;
	for (size_t i = 0; i < SDL_arraysize(files); i++)
	{
		struct MusicSource source = {.path = (char *)files[i].path, .gainDb = -3, .loop = {100, 400}};
		if (files[i].format == MUSIC_MP3)
		{
			if (!MusicStream_IndexMp3(&source)) { CtrTest_Bail("MP3 index"); }
			struct MusicPlayback *preview = MusicPlayback_PreviewFile(1, MUSIC_MP3, source);
			CTR_TEST_CHECK(source.mp3Frames && preview && preview->recording, "MP3 preview uses catalog duration and seek table");
			MusicPlayback_Free(preview);
		}
		struct MusicEntry entry = {.id = 1, .format = files[i].format, .sources = &source};
		struct MusicCatalog catalog = {.songs = &entry, .count = 1};
		struct MusicSelection selection = {.song = 1, .bank = 2};
		CTR_TEST_CHECK(!MusicPlayback_Prepare(&catalog, &selection), "recordings reject soundfonts");
		selection.bank = MUSIC_BANK_RANDOM;
		CTR_TEST_CHECK(!MusicPlayback_Prepare(&catalog, &selection), "recordings reject random banks");
		selection.bank = 0;
		struct MusicPlayback *p = MusicPlayback_Prepare(&catalog, &selection);
		if (!p || !p->recording) { CtrTest_Bail(files[i].path); }
		MusicStream_ReleaseIndex(source.mp3Index);
		source.mp3Index = NULL;
		CTR_TEST_CHECK(p->gainDb == -3, "prepared recordings retain custom gain");
		MusicRecording_Attach(p->recording, 255);
		p->recording = NULL;
		MusicPlayback_Free(p);
		struct MusicStreamInfo info;
		CTR_TEST_CHECK(NativeMusicXa_Control(MUSIC_XA_START, 0) && MusicPreview_StreamInfo(&info) &&
		               info.position == 100 && TestXaPeak(512) > 0, "catalog playback starts at the saved loop point");
		if (!MusicPreview_StreamInfo(&info) || info.frames < 500) { CtrTest_Bail("stream length"); }
		MusicPreview_StreamSeek(390, (struct MusicLoopPoints){100, 400});
		Uint64 timeout = SDL_GetTicks() + 2000;
		int mixed = 0;
		while (mixed < 512 && SDL_GetTicks() < timeout)
		{
			if (TestXaPeak(128)) { mixed += 128; }
			else { SDL_Delay(1); }
		}
		CTR_TEST_CHECK(mixed == 512 && MusicPreview_StreamInfo(&info) && info.position >= 100 &&
		               info.position < 400 && info.loop.end == 400, "live seek and loop in decoded source frames");
		int trim = s_musicXa.trim;
		NativeMusicXa_Control(MUSIC_XA_TRIM, trim / 2);
		CTR_TEST_CHECK(s_musicXa.trim == trim / 2 && s_musicXa.active, "change trim on a playing stream");
		NativeMusicXa_Control(MUSIC_XA_TRIM, trim);
		NativeMusicXa_Control(MUSIC_XA_PAUSE, 0);
		CTR_TEST_CHECK(TestXaPeak(1024) == 0, "pause silences music");
		NativeMusicXa_Control(MUSIC_XA_RESUME, 0);
		NativeMusicXa_Control(MUSIC_XA_TEMPO, 15);
		CTR_TEST_CHECK(!s_musicXa.fast && TestXaPeak(256) > 0, "no final variant keeps normal stream");
		NativeMusicXa_Control(MUSIC_XA_MASTER, 0);
		CTR_TEST_CHECK(!TestXaPeak(128), "master gain applies to streams");
		NativeMusicXa_Control(MUSIC_XA_MASTER, 255);
		MusicPreview_StreamSeek(0, (struct MusicLoopPoints){0});
		int audible = 0;
		Uint64 deadline = SDL_GetTicks() + 2000;
		while (audible < 24 && SDL_GetTicks() < deadline)
		{
			if (TestXaPeak(512)) { audible++; }
			else { SDL_Delay(1); }
		}
		CTR_TEST_CHECK(audible == 24, "decoder loops beyond the file and ring capacity");
		NativeMusicXa_Control(MUSIC_XA_STOP, 0);
		CTR_TEST_CHECK(!TestXaPeak(128), "stop is immediate");
		NativeMusicXa_Control(MUSIC_XA_START, 0);
		deadline = SDL_GetTicks() + 2000;
		while (!TestXaPeak(128) && SDL_GetTicks() < deadline) { SDL_Delay(1); }
		CTR_TEST_CHECK(SDL_GetTicks() < deadline, "restart refills the ring");
		NativeMusicXa_Control(MUSIC_XA_FADE_OUT, 255);
		CTR_TEST_CHECK(NativeMusicXa_TickFade() && !TestXaPeak(128), "fade completes");
		NativeMusicXa_Control(MUSIC_XA_START_ONCE, 0);
		deadline = SDL_GetTicks() + 2000;
		while (MusicPreview_StreamInfo(&info) && SDL_GetTicks() < deadline)
		{
			if (!TestXaPeak(512)) { SDL_Delay(1); }
		}
		CTR_TEST_CHECK(!MusicPreview_StreamInfo(&info), "one-shot recording stops at the end");
	}
	NativeMusicXa_Load(NULL, 0);
	CTR_TEST_CHECK(!s_recording && !NativeMusicXa_Control(MUSIC_XA_START, 0), "release decoder on detach");
}

static void TestMusicBanks(void)
{
	CTR_TEST_SECTION("retired music samples");
	u8 block[16] = {0, ADPCM_LOOP_START | ADPCM_LOOP_END | ADPCM_REPEAT, 0x11};
	NativeAudio_SetMusicSamples(CTR_SPU_BYTES, block, sizeof(block));
	struct NativeAudioVoice *voice = &s_audio.voices[1];
	s_audio.voices[0].active = voice->active = 1;
	voice->attr.addr = CTR_SPU_BYTES;
	NativeAudio_VoiceStreamKeyOn(voice);
	CTR_TEST_CHECK(voice->stream.decoded[0] == 4096 && NativeAudio_VoiceStreamAdvanceBlock(voice) &&
	               voice->stream.currentAddr == CTR_SPU_BYTES, "decode and loop from borrowed samples");
	voice->attr.pitch = 4096;
	voice->adsrPhase = NATIVE_AUDIO_ADSR_ATTACK;
	NativeAudio_PauseMusicSamples(true);
	u32 cursor = voice->stream.pitchCounter;
	s16 left, right;
	NativeAudio_MixFrame(&left, &right);
	CTR_TEST_CHECK(voice->stream.pitchCounter == cursor, "pause holds an active looping SCA voice");
	NativeAudio_PauseMusicSamples(false);
	NativeAudio_MixFrame(&left, &right);
	CTR_TEST_CHECK(voice->stream.pitchCounter != cursor, "resume advances the same SCA voice");
	struct NativeAudioVoiceState saved;
	NativeAudio_CopyVoiceToState(&saved, voice);
	NativeAudio_SetMusicSamples(CTR_SPU_BYTES, NULL, 0);
	CTR_TEST_CHECK(NativeAudio_ValidateVoiceSnapshot(&saved), "bank-relative cursors survive snapshot validation");
	CTR_TEST_CHECK(s_audio.voices[0].active && !voice->active, "detach music without stopping SPU voices");
	s_audio.voices[0].active = 0;
	CTR_TEST_SECTION("native retail samples and local replacements");
	u8 residentSong[20] = {[4] = 1, [9] = 99, [14] = 1};
	u8 replacement[16] = {0, ADPCM_LOOP_END, 0x22};
	struct MusicWave waves[] = {{block, sizeof(block)}, {replacement, sizeof(replacement)}};
	CTR_TEST_CHECK(!MusicPlayback_Retail(residentSong, sizeof(residentSong), waves, 1),
	               "a missing retail sample prevents binding an incomplete soundfont");
	struct MusicPlayback *retail = MusicPlayback_Retail(residentSong, sizeof(residentSong), waves, SDL_arraysize(waves));
	if (!retail) { CtrTest_Bail("resident music"); }
	CTR_TEST_CHECK(retail->sequence->song[9] == 99 && retail->sequence->song[14] == 0 && residentSong[14] == 1,
	               "remap only the private instrument table");
	replacement[2] = 0;
	NativeAudio_SetMusicSamples(CTR_MUSIC_RETAIL_BASE, retail->sequence->samples, retail->sequence->sampleBytes);
	NativeAudio_SetMusicSamples(CTR_SPU_BYTES, block, sizeof(block));
	voice->attr.addr = CTR_MUSIC_RETAIL_BASE;
	NativeAudio_VoiceStreamKeyOn(voice);
	voice->active = 1;
	NativeAudio_SetMusicSamples(CTR_SPU_BYTES, NULL, 0);
	CTR_TEST_CHECK(voice->active && voice->stream.decoded[0] == 8192, "resident override survives assignment release");
	NativeAudio_SetMusicSamples(CTR_MUSIC_RETAIL_BASE, NULL, 0);
	CTR_TEST_CHECK(!voice->active, "resident release stops its own voices");
	MusicPlayback_Free(retail);
	CTR_TEST_SECTION("owned soundfont selections");
	char dir[900], a[1024], b[1024];
	CtrTestScratch_Open(dir, sizeof(dir), "test-music-banks", "a.sca");
	CtrTestScratch_Remove("test-music-banks", "b.sca");
	SDL_CreateDirectory(dir);
	snprintf(a, sizeof(a), "%sa.sca", dir);
	snprintf(b, sizeof(b), "%sb.sca", dir);
	unsigned char samples[32] = {1, 1, 0x11, [16] = 2, [17] = 1}, sizes[] = {2,0,2,0};
	struct ConvertedSong song = {.samples = samples, .sizes = sizes, .sampleBytes = 32, .waves = 2};
	const unsigned char notes[] = {0,1,120,0,60,0,0,0, 0,0, 0,9,0, 0,5,60,90, 60,1,60, 60,3};
	for (int i = 1; i <= 2; i++)
	{
		size_t header = 12 + i * 12;
		song.size = header + 24;
		memset(song.bytes, 0, song.size);
		NativeBytes_WriteLE32(song.bytes, (unsigned)song.size);
		song.bytes[4] = (u8)i;
		song.bytes[6] = 1;
		for (int j = 0; j < i; j++)
		{
			u8 *tone = song.bytes + 8 + j * 12;
			tone[0] = 1;
			tone[1] = 90 + j;
			tone[5] = 16 + j;
			tone[6] = j;
			tone[8] = 20 + j;
		}
		memcpy(song.bytes + header, notes, sizeof(notes));
		if (!SonySeq_SaveSca(i == 1 ? a : b, &song)) { CtrTest_Bail("synthetic SCA"); }
	}
	struct MusicSource first = {.path = a, .section = 1, .loopStart = 20, .loopEnd = 100}, second = {.path = b};
	struct MusicEntry entries[] = {{.id = 1, .bankId = 3, .sources = &first}, {.id = 2, .bankId = 4, .sources = &second}};
	struct MusicCatalog catalog = {.songs = entries, .count = 2};
	struct MusicBank banks[] = {{3, 0, NULL, MUSIC_LEVEL}, {4, 1, NULL, MUSIC_LEVEL}};
	catalog.banks = banks;
	struct MusicSelection randomBank = {.song = 2, .bank = MUSIC_BANK_RANDOM};
	CTR_TEST_CHECK(!MusicPlayback_Prepare(&catalog, &randomBank), "random requires available banks");
	catalog.bankCount = 1;
	struct MusicPlayback *draw = MusicPlayback_Prepare(&catalog, &randomBank);
	CTR_TEST_CHECK(draw && draw->sequence->bankId == 3 && draw->sequence->sampleBytes == 16 &&
	               randomBank.bank == MUSIC_BANK_RANDOM, "resolve an alternate bank without changing the saved rule");
	MusicPlayback_Free(draw);
	catalog.bankCount = 2;
	struct MusicSelection selection = {.song = 2, .bank = 3};
	second.loop = (struct MusicLoopPoints){20, 60};
	second.gainDb = 3;
	struct MusicSource alias = {.path = b, .origin = MUSIC_TRACK, .next = &second};
	entries[1].sources = &alias;
	struct MusicPlayback *p = MusicPlayback_Prepare(&catalog, &selection);
	CTR_TEST_CHECK(p && p->gainDb == 3 && p->sequence->ticks == 120 && p->sequence->range.start == 20 &&
	               p->sequence->loops[0].resume == p->sequence->loops[0].end && p->sequence->loops[0].delay == 40,
	               "SCA custom range starts mid-delay and excludes the event at its end");
	struct MusicLoop partial[MUSIC_CHANNELS];
	CTR_TEST_CHECK(p && MusicSequence_Cursors(p->sequence, (struct MusicLoopPoints){30, 60}, partial) &&
	               partial[0].delay == 30 && p->sequence->loops[0].delay == 40,
	               "a partial first pass preserves the full repeat delay");
	struct MusicSource draft = second;
	draft.loop.start = 30;
	draft.next = &alias;
	struct MusicPlayback *preview = MusicPlayback_PreviewFile(2, MUSIC_CSEQ, draft);
	CTR_TEST_CHECK(preview && preview->sequence->range.start == 30 && preview->gainDb == 3 &&
	               second.loop.start == 20, "preview uses unsaved file settings without editing the library");
	MusicPlayback_Free(preview);
	entries[1].sources = &second;
	second.gainDb = 0;
	second.loop = (struct MusicLoopPoints){0};
	size_t count;
	const struct MusicMapping *map = MusicPlayback_Mapping(p, &count);
	CTR_TEST_CHECK(count == 2 && map[1].uncertain && !map[1].pair.to.index && p->sequence->sampleBytes == 16,
	               "two instruments can share one target sample");
	MusicPlayback_Free(p);
	struct MusicCorrection correction = {.to = {.index = 2}};
	selection = (struct MusicSelection){1, 4, &correction, 1, NULL};
	CTR_TEST_CHECK(!MusicPlayback_Prepare(&catalog, &selection), "out of range correction rejected");
	correction.to.index = 1;
	p = MusicPlayback_Prepare(&catalog, &selection);
	/* Full velocity and a constant 20480 sample give a known note RMS.
	 * The unused quiet instrument must receive the very same trim. */
	samples[0] = 0;
	memset(samples + 2, 0x55, 14);
	song.bytes[9] = 204;
	song.bytes[21] = 102;
	song.bytes[12 + 2 * 12 + 16] = 255;
	SDL_RemovePath(b);
	if (!SonySeq_SaveSca(b, &song)) { CtrTest_Bail("loud SCA"); }
	struct MusicSelection loud = {.song = 2};
	struct MusicPlayback *normalized = MusicPlayback_Prepare(&catalog, &loud);
	CTR_TEST_CHECK(normalized && normalized->sequence->trim == MUSIC_GAIN_MIN &&
	               normalized->sequence->song[9] == 204 && normalized->sequence->song[21] == 102,
	               "one attenuation for the entire soundfont");
	MusicPlayback_Free(normalized);
	loud.bank = 3;
	normalized = MusicPlayback_Prepare(&catalog, &loud);
	CTR_TEST_CHECK(normalized && normalized->sequence->song[9] == 90 && normalized->sequence->trim == MUSIC_GAIN_MAX,
	               "quiet replacement bank receives a bounded boost");
	MusicPlayback_Free(normalized);
	SDL_RemovePath(a);
	SDL_RemovePath(b);
	CTR_TEST_CHECK(!MusicPlayback_Prepare(&catalog, &selection), "removed song is unavailable");
	map = MusicPlayback_Mapping(p, &count);
	CTR_TEST_CHECK(count == 1 && map->manual && p->sequence->samples[0] == 2 && p->sequence->song[9] == 91 &&
	               p->sequence->song[13] == 17 && p->sequence->song[16] == 21, "owned sample, volume, tuning and envelope");
	CTR_TEST_CHECK(p && p->sequence->loops[0].delay == 40 && p->sequence->loops[0].lastDelay == 40,
	               "loop points split delays between events");
	MusicPlayback_Free(p);
	CTR_TEST_SECTION("SCA soundfont beyond SPU capacity");
	enum { WAVE_BYTES = 384 * 1024, WAVES = 4, HEADER = 12 + WAVES * 12 };
	u8 lengths[2 * WAVES];
	song.waves = WAVES;
	song.sizes = lengths;
	song.sampleBytes = WAVES * WAVE_BYTES;
	u8 *large = SDL_calloc(1, song.sampleBytes);
	song.samples = large;
	if (!song.samples) { CtrTest_Bail("allocate test soundfont"); }
	song.size = HEADER + 24;
	memset(song.bytes, 0, song.size);
	NativeBytes_WriteLE32(song.bytes, (unsigned)song.size);
	song.bytes[4] = WAVES;
	song.bytes[6] = 1;
	memcpy(song.bytes + HEADER, notes, sizeof(notes));
	for (int i = 0; i < WAVES; i++)
	{
		NativeBytes_WriteLE16(lengths + 2 * i, WAVE_BYTES / 8);
		song.bytes[8 + 12 * i + 6] = (u8)i;
		large[i * WAVE_BYTES + 1] = ADPCM_LOOP_END;
		large[i * WAVE_BYTES + 2] = (u8)i;
	}
	if (!SonySeq_SaveSca(a, &song)) { CtrTest_Bail("large SCA"); }
	SDL_free(large);
	p = MusicPlayback_PreviewFile(0, MUSIC_CSEQ, (struct MusicSource){.path = a, .origin = MUSIC_TRACK});
	if (!p || p->sequence->sampleBytes != WAVES * WAVE_BYTES) { CtrTest_Bail("load large track bank"); }
	unsigned slot = NativeBytes_ReadLE16(p->sequence->song + 8 + 12 * 3 + 6);
	CTR_TEST_CHECK(slot == 3 && p->sequence->sampleOffsets[slot] == 3 * WAVE_BYTES, "keep full sample offset");
	NativeAudio_SetMusicSamples(CTR_SPU_BYTES, p->sequence->samples, p->sequence->sampleBytes);
	b32 initialized = s_audio.init;
	s_audio.init = 1;
	SpuVoiceAttr attr = {.voice = SPU_VOICECH(1), .mask = SPU_VOICE_WDSA, .addr = CTR_SPU_BYTES + 3 * WAVE_BYTES};
	NativeAudio_SpuSetVoiceAttr(&attr);
	NativeAudio_SpuSetKey(1, attr.voice);
	CTR_TEST_CHECK(voice->active && voice->stream.decoded[0] == 12288, "key on beyond 16-bit SPU units");
	attr.addr = CTR_SPU_BYTES + song.sampleBytes;
	NativeAudio_SpuSetVoiceAttr(&attr);
	NativeAudio_SpuSetKey(1, attr.voice);
	CTR_TEST_CHECK(!voice->active, "out-of-bank addresses never wrap into resident samples");
	s_audio.init = initialized;
	NativeAudio_SetMusicSamples(CTR_SPU_BYTES, NULL, 0);
	MusicPlayback_Free(p);
	CtrTestScratch_Remove("test-music-banks", "a.sca");
	CtrTestScratch_Remove("test-music-banks", NULL);
}
