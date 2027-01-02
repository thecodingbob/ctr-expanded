#include <shared/ctr_test_disc.h>
#include <platform/native_external_file.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <platform/music/xa/native_track_xa.h>
#include <platform/music/seq/sony_seq.h>
#include <platform/music/native_music_catalog.h>
#include <platform/native_bytes.h>
#include <platform/native_disc_image.c>
#include <platform/native_rom_catalog.c>
#include <platform/rom/rom_music.h>

#include <platform/music/music_job.c>
#include <platform/music/native_music_library.c>
static unsigned s_tracksGeneration;
unsigned NativeTrackLibrary_Generation(void) { return s_tracksGeneration; }
static const char *s_howlOverride;
int NativeAssets_ResolvePath(const char *file, char *out, size_t size)
{
	if (s_howlOverride && !SDL_strcmp(file, s_howlFile)) { return SDL_strlcpy(out, s_howlOverride, size) < size; }
	return 0;
}
void NativeAssets_FreeBytes(struct NativeAssetsByteBuffer *bytes) { free(bytes->data); }
static const char *s_musicDirectory;

int NativeAssets_BuildPath(const char *relativePath, char *dst, size_t size)
{
	return !strcmp(relativePath, "music") && SDL_strlcpy(dst, s_musicDirectory, size) < size;
}

static enum MusicJobResult TestPoll(bool cancel, struct MusicCatalog *catalog)
{
	enum MusicJobResult result;
	do
	{
		result = MusicJob_Poll(cancel, catalog);
		if (result == MUSIC_WORKING) { SDL_Delay(1); }
	} while (result == MUSIC_WORKING);
	return result;
}

static enum MusicJobResult TestReview(const char *path, const struct MusicCatalog *catalog, const struct MusicCatalog **review)
{
	if (!MusicJob_Start(path)) { return MUSIC_FAILED; }
	enum MusicJobResult result;
	do
	{
		result = MusicJob_PollReview(false, catalog, review);
		if (result == MUSIC_WORKING) { SDL_Delay(1); }
	} while (result == MUSIC_WORKING);
	return result;
}

static void TestExport(struct ConvertedSong *song)
{
	char root[1024], folder[1100], first[1200], second[1200], third[1200], index[1200];
	CtrTestScratch_Open(root, sizeof(root), "music-export", NULL);
	struct MusicInputs inputs = {0};
	SDL_strlcpy(inputs.directory, root, sizeof(inputs.directory));
	SDL_snprintf(folder, sizeof(folder), "%s/%s", root, g_crash2.folder);
	SDL_snprintf(first, sizeof(first), "%s/first.sca", folder);
	SDL_snprintf(second, sizeof(second), "%s/second.sca", folder);
	SDL_snprintf(third, sizeof(third), "%s/third.sca", folder);
	SDL_snprintf(index, sizeof(index), "%s/sources.ini", folder);
	if (!SDL_CreateDirectory(folder) || !SonySeq_SaveSca(first, song)) { CtrTest_Bail("write converted SCA"); }
	CTR_TEST_CHECK(!SonySeq_SaveSca(first, song), "do not replace an existing song");
	size_t size = 0;
	unsigned char *bytes = SDL_LoadFile(first, &size);
	struct NativeSca sca;
	if (!bytes || !NativeSca_Parse(bytes, size, &sca)) { CtrTest_Bail("read converted SCA"); }
	CTR_TEST_CHECK(sca.count == 1 && sca.units == 2 && !memcmp(sca.bank + CUSTOM_SCA_SECTOR, song->samples, 16),
	               "standalone bank contains the original ADPCM sample");
	unsigned slot = NativeBytes_ReadLE16(sca.bank + 2);
	CTR_TEST_CHECK(slot && slot == NativeBytes_ReadLE16(sca.song + 14) && NativeBytes_ReadLE16(song->bytes + 14) == 0,
	               "SCA relocation leaves source unchanged");
	SDL_free(bytes);
	song->bytes[43]--; /* First note velocity. */
	CTR_TEST_CHECK(SonySeq_SaveSca(second, song), "second sequence using same bank");
	song->bytes[9]++;
	CTR_TEST_CHECK(SonySeq_SaveSca(third, song), "mask theme with another bank");
	const char aliases[] = "02-00000001-1 = first.sca 0 240\n03-00000002-1 = first.sca 0 240\n"
	                       "02-00000001-2 = second.sca 10 240\n03-00000002-2 = third.sca 10 240\n";
	CTR_TEST_CHECK(SDL_SaveFile(index, aliases, sizeof(aliases) - 1), "write source metadata");
	s_musicDirectory = root;
	struct NativeRomFile rom = {.id = g_crash2.id, .status = NATIVE_ROM_VERIFIED};
	SDL_strlcpy(rom.path, first, sizeof(rom.path));
	CTR_TEST_CHECK(MusicJob_ImportDisc(&rom, MUSIC_ON_STARTUP) == MUSIC_DUPLICATE &&
	               MusicJob_ImportDisc(&rom, MUSIC_ON_INSTALL) == MUSIC_DUPLICATE, "skip an installed catalog");
	CTR_TEST_CHECK(MusicJob_ImportDisc(&rom, MUSIC_REIMPORT) == MUSIC_WORKING && TestPoll(false, NULL) == MUSIC_FAILED &&
	               SDL_GetPathInfo(index, NULL) && SDL_GetPathInfo(first, NULL), "failed regeneration preserves catalog");
	rom.status = NATIVE_ROM_MISMATCH;
	CTR_TEST_CHECK(MusicJob_ImportDisc(&rom, MUSIC_REIMPORT) == MUSIC_CANCELLED, "ignore unverified discs");
	struct MusicCatalog catalog = {0};
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 2 &&
	               catalog.bankCount == 1 && !catalog.rejected, "one separately indexed bank for two songs");
	for (size_t i = 0; i < catalog.count; i++)
	{
		const struct MusicEntry *item = &catalog.songs[i];
		CTR_TEST_CHECK(item->format == MUSIC_CSEQ && item->sources->origin == MUSIC_DISC, "disc CSEQ");
		CTR_TEST_CHECK(item->category == MUSIC_INVINCIBILITY ? item->sources->loopStart == 10 : item->sources->next != NULL,
		               "invincibility loop and level aliases");
	}
	struct MusicSource other = {.origin = MUSIC_TRACK, .name = "Other", .path = second};
	struct MusicSource shared = {.origin = MUSIC_TRACK, .name = "Shared", .path = first, .next = &other};
	if (!LoadInputs(&catalog, &shared, &inputs) || catalog.count != 2) { CtrTest_Bail("shared track songs"); }
	for (size_t i = 0; i < catalog.count; i++)
	{
		const struct MusicSource *src = catalog.songs[i].sources;
		CTR_TEST_CHECK(src->origin == MUSIC_TRACK && src->next && src->next->origin == MUSIC_DISC &&
		               !strcmp(src->path, catalog.songs[i].category == MUSIC_INVINCIBILITY ? second : first), "each custom track matches only its own ROM song");
	}
	SDL_strlcpy(inputs.base, "missing-ctr.bin", sizeof(inputs.base));
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 2 && catalog.rejected == 1 &&
	               catalog.songs[0].sources->origin == MUSIC_DISC, "missing CTR image leaves extracted ROMs available");
	inputs.base[0] = 0;
	char damaged[512];
	SDL_snprintf(damaged, sizeof(damaged), "%0200d\n%s", 1, aliases);
	CTR_TEST_CHECK(SDL_SaveFile(index, damaged, strlen(damaged)) &&
	               LoadInputs(&catalog, NULL, &inputs) && catalog.count == 2 && catalog.bankCount == 1,
	               "ignore oversized origin and keep subsequent ROM entries");
	SDL_RemovePath(third);
	SDL_RemovePath(index);
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 2 &&
	               catalog.bankCount == 1 && !catalog.rejected, "SCA files independent of source metadata");
	MusicCatalog_Clear(&catalog);
	SDL_RemovePath(first);
	SDL_RemovePath(second);
	SDL_RemovePath(folder);
	CtrTestScratch_Remove("music-export", NULL);
}

static void TestInitialPrograms(void)
{
	unsigned char vab[3104 + 512 + 16] = {0};
	memcpy(vab, "pBAV", 4);
	NativeBytes_WriteLE32(vab + 12, sizeof(vab));
	vab[18] = vab[20] = 2;
	vab[22] = vab[32] = vab[48] = 1;
	unsigned char *tone = vab + 2080;
	tone[4] = 60;
	tone[7] = 60;
	tone[22] = 1;
	memcpy(tone + 512, tone, 32);
	tone[512 + 7] = 127;
	vab[2594 + 512] = 2;
	unsigned char seq[] = {0,0,1,224,7,161,32,4,2,0,0,0,0,
		0,0x91,61,90, 0,60,80, 0,0xc1,1, 0,0xc1,0, 0,0x91,60,70, 96,255,47,0};
	seq[12] = sizeof(seq) - 13;
	struct ConvertedSong *song = SDL_malloc(sizeof(*song));
	if (!song) { CtrTest_Bail("CSEQ allocation"); }
	const unsigned char attacks[] = {0,9,1, 0,7,0, 0,5,61,180, 0,5,60,160, 0,9,0, 0,7,0, 0,5,60,140};
	CTR_TEST_CHECK(SonySeq_Convert(seq, sizeof(seq), vab, sizeof(vab), song) &&
	               !memcmp(song->bytes + 46, attacks, sizeof(attacks)),
	               "first program restores both opening notes, later changes stay ordered");
	unsigned char standalone[sizeof(seq) + 2] = {'p','Q','E','S',0,0,0,1};
	memcpy(standalone + 8, seq + 2, 7);
	memcpy(standalone + 15, seq + 13, sizeof(seq) - 13);
	CTR_TEST_CHECK(SonySeq_Convert(standalone, sizeof(standalone), vab, sizeof(vab), song) &&
	               !memcmp(song->bytes + 46, attacks, sizeof(attacks)), "standalone SEQ shares initial program handling");
	seq[20] = 1;
	CTR_TEST_CHECK(SonySeq_Convert(seq, sizeof(seq), vab, sizeof(vab), song) &&
	               song->bytes[48] == 0 && song->bytes[54] == 60, "positive source delta ends initial setup");
	seq[20] = 0;
	seq[21] = 0xc2;
	CTR_TEST_CHECK(SonySeq_Convert(seq, sizeof(seq), vab, sizeof(vab), song) &&
	               song->bytes[48] == 0 && song->bytes[54] == 60, "initial programs are channel-local");
	SDL_free(song);
}

static void TestSequence(void)
{
	unsigned char vab[3104 + 16] = {0};
	memcpy(vab, "pBAV", 4);
	NativeBytes_WriteLE32(vab + 12, sizeof(vab));
	vab[18] = vab[22] = vab[32] = 1;
	vab[20] = 1;
	unsigned char *tone = vab + 2080;
	tone[4] = 60;
	tone[7] = 127;
	tone[12] = tone[13] = 2;
	tone[22] = 1;
	vab[2594] = 2;
	unsigned char seq[] = {0,0,1,224,7,161,32,4,2,0,0,0,0,
		0,0x90,108,90, 0,0xe0,0,96, 0x83,96,0x90,108,0, 0,255,47,0};
	seq[12] = sizeof(seq) - 13;
	struct ConvertedSong *song = SDL_malloc(sizeof(*song));
	if (!song) { CtrTest_Bail("CSEQ allocation"); }
	CTR_TEST_CHECK(SonySeq_Convert(seq, sizeof(seq), vab, sizeof(vab), song), "convert one quarter note");
	CTR_TEST_CHECK(song->loopEnd == 240 && song->size == NativeBytes_ReadLE32(song->bytes), "tempo and size");
	const unsigned char expected[] = {0,9,0, 0,7,0, 0,5,108,180, 0,10,192, 0x81,112,1,108, 0,3};
	CTR_TEST_CHECK(!memcmp(song->bytes + 34, expected, sizeof(expected)), "high note, bend and key release");
	unsigned char standalone[sizeof(seq) + 2] = {'p','Q','E','S',0,0,0,1};
	memcpy(standalone + 8, seq + 2, 7);
	memcpy(standalone + 15, seq + 13, sizeof(seq) - 13);
	CTR_TEST_CHECK(SonySeq_Convert(standalone, sizeof(standalone), vab, sizeof(vab), song) &&
	               song->loopEnd == 240 && !memcmp(song->bytes + 34, expected, sizeof(expected)),
	               "standalone SEQ preserves timing and events");
	TestExport(song);
	tone[12] = 0;
	tone[13] = 5;
	CTR_TEST_CHECK(SonySeq_Convert(standalone, sizeof(standalone), vab, sizeof(vab), song) &&
	               song->bytes[10] == 0x80 && song->bytes[11] == 0x85 &&
	               !memcmp(song->bytes + 34, expected, sizeof(expected)), "store per-tone ranges without scaling the wheel");
	tone[12] = tone[13] = 2;
	standalone[7] = 2;
	CTR_TEST_CHECK(!SonySeq_Convert(standalone, sizeof(standalone), vab, sizeof(vab), song), "unsupported SEQ version");
	CTR_TEST_CHECK(!SonySeq_Convert(seq, sizeof(seq) - 1, vab, sizeof(vab), song), "truncated end");
	vab[20] = vab[32] = 2;
	memcpy(tone + 32, tone, 32);
	tone[7] = 60;
	tone[32 + 6] = 61;
	unsigned char split[] = {0,0,1,224,7,161,32,4,2,0,0,0,0,
		0,0x90,60,90, 0x83,96,0xb0,99,20, 0,0xff,81,15,66,64,
		0,0x90,61,80, 0x83,96,0xb0,99,30, 1,0xb0,99,20, 0,255,47,0};
	split[12] = sizeof(split) - 13;
	CTR_TEST_CHECK(SonySeq_Convert(split, sizeof(split), vab, sizeof(vab), song), "two key zones");
	CTR_TEST_CHECK_EQ(song->bytes[4], 2, "tone count");
	CTR_TEST_CHECK_EQ(song->bytes[48], 0, "lower zone");
	CTR_TEST_CHECK_EQ(song->bytes[59], 1, "upper zone");
	CTR_TEST_CHECK(song->loopStart == 240 && song->loopEnd == 720, "ignore a trailing loop start after a complete loop and tempo change");
	tone[22] = 2;
	CTR_TEST_CHECK(!SonySeq_Convert(seq, sizeof(seq), vab, sizeof(vab), song), "invalid sample");
	SDL_free(song);
}

static void TestImport(void)
{
	char root[1024], path[1200], directory[1200], installed[1300];
	CtrTestScratch_Open(root, sizeof(root), "music-catalog", NULL);
	SDL_snprintf(path, sizeof(path), "%s/song.xa", root);
	SDL_snprintf(directory, sizeof(directory), "%s/music", root);
	struct MusicInputs inputs = {0};
	SDL_strlcpy(inputs.directory, directory, sizeof(inputs.directory));
	SDL_snprintf(installed, sizeof(installed), "%s/song.xa", directory);
	NativeExternalFile_RemoveTree(directory);
	unsigned char sector[TRACK_XA_SECTOR] = {0,0,0x64,1,0,0,0x64,1};
	if (!SDL_SaveFile(path, sector, sizeof(sector))) { CtrTest_Bail("XA fixture"); }
	struct MusicCatalog catalog = {0};
	SDL_AtomicInt cancel = {0};
	SDL_SetAtomicInt(&cancel, 1);
	CTR_TEST_CHECK(!MusicImport_Prepare(directory, path, &cancel), "cancel before copy");
	struct MusicImport *job = MusicImport_Prepare(directory, path, NULL);
	if (!job) { CtrTest_Bail("XA preparation"); }
	CTR_TEST_CHECK(MusicImport_Review(job)->count == 1 && !SDL_GetPathInfo(installed, NULL), "review before publish");
	MusicImport_Discard(job);
	CTR_TEST_CHECK(!SDL_GetPathInfo(installed, NULL), "discard unpublished import");
	s_musicDirectory = directory;
	CTR_TEST_CHECK(MusicJob_Start(path) && !MusicJob_Start(path) && TestPoll(true, &catalog) == MUSIC_CANCELLED &&
	               !catalog.count && !SDL_GetPathInfo(installed, NULL), "cancel an exclusive worker before publication");
	const struct MusicCatalog *review = NULL;
	CTR_TEST_CHECK(TestReview(path, &catalog, &review) == MUSIC_REVIEW && !catalog.count &&
	               SDL_GetPathInfo(review->songs[0].sources->path, NULL) && !SDL_GetPathInfo(installed, NULL),
	               "preview reads a staged copy before publication");
	struct MusicImport *pending = MusicJob_TakeReview();
	const struct MusicCatalog *second = NULL;
	CTR_TEST_CHECK(TestReview(path, &catalog, &second) == MUSIC_REVIEW && second != review &&
	               SDL_GetPathInfo(review->songs[0].sources->path, NULL), "prepare a second file without releasing the first");
	MusicJob_Shutdown();
	CTR_TEST_CHECK(SDL_GetPathInfo(review->songs[0].sources->path, NULL), "the batch owns each detached review");
	MusicImport_Discard(pending);
	char metadata[1400];
	SDL_snprintf(metadata, sizeof(metadata), "%s.music.ini", installed);
	CTR_TEST_CHECK(SDL_SaveFile(metadata, "reserved", 8) && TestReview(path, &catalog, &review) == MUSIC_REVIEW &&
	               !MusicFile_Import(MusicJob_TakeReview(), &catalog, (struct MusicFileMetadata){"Song", "Artist", 0, {0}}) &&
	               !catalog.count && !SDL_GetPathInfo(installed, NULL) && SDL_GetPathInfo(metadata, NULL),
	               "metadata collision leaves the library and existing file untouched");
	SDL_RemovePath(metadata);
	if (!MusicLibrary_Get(NULL) || MusicLibrary_Take(&catalog, NULL) != MUSIC_READY) { CtrTest_Bail("open catalog"); }
	CTR_TEST_CHECK(!SDL_GetPathInfo(installed, NULL) && TestReview(path, &catalog, &review) == MUSIC_REVIEW &&
	               MusicFile_Import(MusicJob_TakeReview(), &catalog, (struct MusicFileMetadata){"Song", "Artist", 3, {0}}) && catalog.count == 1 &&
	               catalog.songs[0].sources->gainDb == 3 && !strcmp(catalog.songs[0].sources->path, installed),
	               "cancel discards staging and confirming the next import publishes its final path");
	MusicLibrary_Return(&catalog);
	if (MusicLibrary_Take(&catalog, NULL) != MUSIC_READY || catalog.count != 1)
	{
		CtrTest_Bail("imported menu snapshot should be reusable without a scan");
	}
	CTR_TEST_CHECK(TestReview(path, &catalog, &review) == MUSIC_DUPLICATE && !MusicJob_Start(path),
	               "an identical file is reported before publishing");
	MusicJob_Shutdown();
	CTR_TEST_CHECK(MusicJob_Start(path) && TestPoll(false, &catalog) == MUSIC_IMPORTED && catalog.count == 1,
	               "reimport from the picker keeps one library row");
	if (catalog.count != 1) { CtrTest_Bail("committed snapshot"); }
	uint64_t id = catalog.songs[0].id;
	CTR_TEST_CHECK(id && !catalog.bankCount, "stream has an ID and no instrument bank");
	CTR_TEST_CHECK(MusicImport_Commit(MusicImport_Prepare(directory, path, NULL), &catalog) &&
	               catalog.count == 1 && !catalog.songs[0].sources->next, "idempotent import");
	sector[100]++;
	SDL_SaveFile(path, sector, sizeof(sector));
	CTR_TEST_CHECK(!MusicImport_Commit(MusicImport_Prepare(directory, path, NULL), &catalog), "never overwrite a different file");
	char extra[1200];
	SDL_snprintf(extra, sizeof(extra), "%s/extra.xa", root);
	if (!SDL_SaveFile(extra, sector, sizeof(sector)) ||
	    !MusicFile_Save(catalog.songs[0].sources, (struct MusicFileMetadata){"Edited", "Artist", -6, {0}}) ||
	    !MusicJob_Start(extra) || TestPoll(false, &catalog) != MUSIC_IMPORTED || catalog.count != 2)
	{
		CtrTest_Bail("import after a metadata change");
	}
	uint64_t extraId = catalog.songs[1].id;
	MusicLibrary_Return(&catalog);
	CTR_TEST_CHECK(MusicLibrary_Take(&catalog, NULL) == MUSIC_READY, "merge keeps edited metadata without a rescan");
	struct MusicCatalog *refreshed = MusicLibrary_Get(NULL);
	if (!refreshed || !MusicCatalog_Song(refreshed, extraId) || !MusicCatalog_Song(refreshed, id))
	{
		CtrTest_Bail("reload after merge");
	}
	struct MusicSource *edited = MusicCatalog_Song(refreshed, id)->sources;
	CTR_TEST_CHECK(!strcmp(edited->name, "Edited") && edited->gainDb == -6, "merged snapshot retains the earlier edit");
	CTR_TEST_CHECK(!MusicFile_Save(edited, (struct MusicFileMetadata){"Song", "Artist", MUSIC_GAIN_DB_LIMIT + 1, {0}}) && edited->gainDb == -6,
	               "reject out-of-range gain without changing the catalog");
	CTR_TEST_CHECK(MusicFile_Save(edited, (struct MusicFileMetadata){"Song", "Artist", 4, {100, 400}}) &&
	               MusicFile_Delete(MusicCatalog_Song(refreshed, extraId)->sources), "restore single-song fixture");
	MusicLibrary_Return(&catalog);
	SDL_RemovePath(extra);
	MusicLibrary_Shutdown();
	struct NativeTrackRegistry *tracks = NativeTrackRegistry_Create();
	struct NativeTrackMetadata track = {.identity = "test", .title = "Title", .levPath = "track.lev",
	                                    .vrmPath = "track.vrm", .musicPath = installed, .finalLapPath = path};
	if (!NativeTrackRegistry_Add(tracks, &track, NULL)) { CtrTest_Bail("track fixture"); }
	struct MusicSource *sources = NULL;
	CTR_TEST_CHECK(MusicCatalog_TrackSources(tracks, &sources) && LoadInputs(&catalog, sources, &inputs) &&
	               catalog.count == 2, "paired XA and standalone XA");
	struct MusicCatalog menu = {0};
	CTR_TEST_CHECK(MusicLibrary_Take(&menu, tracks) == MUSIC_SCANNING && !menu.count, "menu returns before publication");
	NativeTrackRegistry_Destroy(tracks);
	enum MusicScanResult state;
	do
	{
		SDL_Delay(1);
		state = MusicLibrary_Take(&menu, NULL);
	} while (state == MUSIC_SCANNING);
	CTR_TEST_CHECK(state == MUSIC_READY && menu.count == 2, "scan owns the track paths after registry release");
	struct MusicEntry *songs = menu.songs;
	CTR_TEST_CHECK(MusicLibrary_Get(NULL) == &menu, "playback borrows the open editor catalog");
	MusicLibrary_Return(&menu);
	CTR_TEST_CHECK(!menu.count && MusicLibrary_Get(NULL)->songs == songs && MusicLibrary_Take(&menu, NULL) == MUSIC_READY && menu.songs == songs,
	               "second menu reuses the same snapshot immediately");
	MusicLibrary_Return(&menu);
	s_tracksGeneration++;
	CTR_TEST_CHECK(MusicLibrary_Take(&menu, NULL) == MUSIC_SCANNING, "track refresh invalidates the menu snapshot");
	const struct MusicCatalog *shared = MusicLibrary_Get(NULL);
	CTR_TEST_CHECK(shared && shared->count == 1 && MusicLibrary_Get(NULL)->songs == shared->songs,
	               "runtime joins the pending scan without the removed track");
	CTR_TEST_CHECK(shared->songs[0].sources->gainDb == 4 && shared->songs[0].sources->loop.start == 100 &&
	               shared->songs[0].sources->loop.end == 400 && MusicFile_Save(shared->songs[0].sources, (struct MusicFileMetadata){"Song", "Artist", 0, {0}}), "edit installed metadata");
	CTR_TEST_CHECK(MusicLibrary_Take(&menu, NULL) == MUSIC_READY, "metadata edits reuse the shared snapshot");
	MusicLibrary_Return(&menu);
	MusicLibrary_Shutdown();
	shared = MusicLibrary_Get(NULL);
	CTR_TEST_CHECK(shared && MusicLibrary_Take(&menu, NULL) == MUSIC_READY && menu.count == 1,
	               "runtime can populate the cache before the editor");
	MusicLibrary_Return(&menu);
	MusicLibrary_Shutdown();
	CTR_TEST_CHECK(catalog.count == 2 && !strcmp(catalog.songs[1].sources->name, "Title"), "snapshot owns metadata");
	SDL_strlcpy(inputs.base, path, sizeof(inputs.base));
	CTR_TEST_CHECK(LoadInputs(&catalog, sources, &inputs) &&
	               catalog.count == 2 && catalog.rejected == 1, "invalid disc leaves local files and tracks available");
	MusicCatalog_FreeSources(sources);
	inputs.base[0] = 0;
	SDL_RemovePath(path);
	CTR_TEST_CHECK(!MusicFile_Delete(catalog.songs[1].sources) && !MusicFile_Save(catalog.songs[0].sources, (struct MusicFileMetadata){"", "Artist", 0, {0}}),
	               "protect track resources and reject blank titles");
	CTR_TEST_CHECK(!strcmp(catalog.songs[0].sources->name, "Song") && !strcmp(catalog.songs[0].sources->author, "Artist"),
	               "imported metadata survives refresh");
	CTR_TEST_CHECK(MusicFile_Save(catalog.songs[0].sources, (struct MusicFileMetadata){"New / Title", "New artist", 0, {0}}) &&
	               LoadInputs(&catalog, NULL, &inputs) && catalog.count == 1 && catalog.songs[0].id == id &&
	               !strcmp(catalog.songs[0].sources->name, "New / Title") && !strcmp(catalog.songs[0].sources->author, "New artist") &&
	               SDL_GetPathInfo(installed, NULL), "metadata edits preserve path and content identity");
	CTR_TEST_CHECK(MusicFile_Delete(catalog.songs[0].sources) && !SDL_GetPathInfo(metadata, NULL),
	               "remove the managed file and its metadata");
	SDL_SaveFile(path, sector, sizeof(sector) - 1);
	CTR_TEST_CHECK(!MusicImport_Prepare(directory, path, NULL), "reject partial sector");
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) &&
	               !catalog.count && !catalog.rejected, "removed files and cancelled jobs leave nothing indexed");
	MusicCatalog_Clear(&catalog);
	SDL_RemovePath(directory);
	CtrTestScratch_Remove("music-catalog", "song.xa");
}

static void TestFileChecks(void)
{
	char root[1024], path[1200];
	CtrTestScratch_Open(root, sizeof(root), "music-files", NULL);
	struct MusicInputs inputs = {0};
	SDL_strlcpy(inputs.directory, root, sizeof(inputs.directory));
	struct MusicCatalog catalog = {0};
	/* One sample, one instrument, one sequence ending after one tick. */
	unsigned char sca[12 + 2048 + 16 + 12 + 8 + 40] = {0};
	memcpy(sca, "SCA\1BANK", 8);
	NativeBytes_WriteLE32(sca + 8, 2048 + 16);
	sca[12] = sca[14] = 1;
	unsigned char *sizes = sca + 12 + 2048 + 16;
	memcpy(sizes, "SIZE", 4);
	sizes[4] = sizes[8] = 2;
	memcpy(sizes + 12, "CSEQ", 4);
	sizes[16] = 40;
	unsigned char *song = sizes + 20;
	song[0] = 40;
	song[4] = song[6] = song[8] = song[14] = 1;
	song[25] = 1;
	song[26] = 120;
	song[28] = 96;
	song[34] = 1;
	song[35] = 3;
	SDL_snprintf(path, sizeof(path), "%s/first.sca", root);
	if (!SDL_SaveFile(path, sca, sizeof(sca))) { CtrTest_Bail("SCA fixture"); }
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) &&
	               catalog.count == 1 && catalog.bankCount == 1, "standalone SCA without tracks");
	if (catalog.count)
	{
		CTR_TEST_CHECK(catalog.songs[0].format == MUSIC_CSEQ && catalog.songs[0].sources->origin == MUSIC_FILE,
		               "custom container carries CSEQ");
	}
	song[30] = 255;
	SDL_SaveFile(path, sca, sizeof(sca));
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) &&
	               catalog.count == 0 && catalog.rejected == 1, "bad channel offset");
	SDL_RemovePath(path);
	SDL_snprintf(path, sizeof(path), "%s/truncated.sca", root);
	SDL_SaveFile(path, "SCA\1", 4);
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) &&
	               catalog.count == 0 && catalog.rejected == 1, "truncated SCA publishes no entries");
	SDL_RemovePath(path);
	SDL_snprintf(path, sizeof(path), "%s/sample.wav", root);
	unsigned char wave[46] = {0};
	memcpy(wave, "RIFF", 4);
	wave[4] = sizeof(wave) - 8;
	memcpy(wave + 8, "WAVEfmt ", 8);
	wave[16] = wave[34] = 16;
	wave[20] = wave[22] = 1;
	NativeBytes_WriteLE32(wave + 24, 44100);
	NativeBytes_WriteLE32(wave + 28, 88200);
	wave[32] = 2;
	memcpy(wave + 36, "data", 4);
	wave[40] = 2;
	SDL_SaveFile(path, wave, sizeof(wave));
	struct MusicImport *valid = MusicImport_Prepare(root, path, NULL);
	CTR_TEST_CHECK(valid != NULL, "mono WAV passes decoder validation");
	MusicImport_Discard(valid);
	unsigned char sampler[sizeof(wave) + 68] = {0};
	memcpy(sampler, wave, sizeof(wave));
	NativeBytes_WriteLE32(sampler + 4, sizeof(sampler) - 8);
	unsigned char *chunk = sampler + sizeof(wave);
	memcpy(chunk, "smpl", 4);
	NativeBytes_WriteLE32(chunk + 4, 60);
	NativeBytes_WriteLE32(chunk + 8 + 28, 1);
	SDL_SaveFile(path, sampler, sizeof(sampler));
	valid = MusicImport_Prepare(root, path, NULL);
	CTR_TEST_CHECK(valid && MusicImport_Review(valid)->songs[0].sources->loop.end == 1,
	               "import converts WAV smpl inclusive end to the first excluded frame");
	MusicImport_Discard(valid);
	wave[22] = 6;
	SDL_SaveFile(path, wave, sizeof(wave));
	CTR_TEST_CHECK(!MusicImport_Prepare(root, path, NULL), "reject surround WAV before review");
	wave[22] = 1;
	SDL_SaveFile(path, wave, sizeof(wave));
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 1 &&
	               catalog.songs[0].format == MUSIC_WAV && !catalog.bankCount, "WAV stream has no soundfont");
	uint64_t wavId = catalog.songs[0].id;
	struct MusicHashCache hashes = {0};
	MusicHashCache_Open(&hashes, root);
	CTR_TEST_CHECK(hashes.previous == 1 && hashes.old[0].id == wavId, "persist recording identity across scans");
	MusicHashCache_Close(&hashes, false);
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 1 && catalog.songs[0].id == wavId,
	               "reuse unchanged recording identity");
	SDL_SaveFile(path, wave, sizeof(wave) - 1);
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && !catalog.count && catalog.rejected == 1,
	               "a changed size invalidates the cached recording");
	SDL_RemovePath(path);
	SDL_snprintf(path, sizeof(path), "%s/sample.mp3", root);
	unsigned char mp3[427] = {'I','D','3',4,0,0,0,0,0,0,0xff,0xfb,0x90,0};
	SDL_SaveFile(path, mp3, sizeof(mp3));
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 1 &&
	               catalog.songs[0].format == MUSIC_MP3 && !catalog.bankCount, "MP3 frame after ID3 tag");
	uint64_t frames = catalog.count ? catalog.songs[0].sources->mp3Frames : 0;
	CTR_TEST_CHECK(frames && LoadInputs(&catalog, NULL, &inputs) && catalog.count == 1 &&
	               catalog.songs[0].sources->mp3Frames == frames && catalog.songs[0].sources->mp3Index,
	               "cached MP3 duration survives catalog refresh with a fresh index owner");
	mp3[10] = 0;
	SDL_SaveFile(path, mp3, sizeof(mp3));
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.rejected == 1, "ID3 without frame");
	SDL_RemovePath(path);
	SDL_snprintf(path, sizeof(path), "%s/sample.ogg", root);
	unsigned char ogg[58] = {0};
	memcpy(ogg, "OggS", 4);
	ogg[26] = 1;
	ogg[27] = 30;
	memcpy(ogg + 28, "\1vorbis", 7);
	SDL_SaveFile(path, ogg, sizeof(ogg));
	CTR_TEST_CHECK(LoadInputs(&catalog, NULL, &inputs) && catalog.count == 1 &&
	               catalog.songs[0].format == MUSIC_OGG && !catalog.bankCount, "Vorbis identification header");
	MusicCatalog_Clear(&catalog);
	CtrTestScratch_Remove("music-files", "sample.ogg");
}

static void TestMusicNames(void)
{
	CTR_TEST_SECTION("music metadata resources");
	struct MusicCatalog catalog = {0}, disc = {0};
	struct MusicSource source = {.name = "HOWL", .path = "test", .game = "CTR", .origin = MUSIC_DISC};
	if (!MusicCatalog_Add(&catalog, MUSIC_CSEQ, MUSIC_LEVEL, UINT64_C(0x3e682dd31cd80ab1),
	                      UINT64_C(0xa2c9f0a30272d1cc), &source)) { CtrTest_Bail("boss entry"); }
	MusicCatalog_ApplyNames(&catalog, "CTR", "ctr.toml");
	CTR_TEST_CHECK(catalog.songs[0].category == MUSIC_BOSS && catalog.banks[0].category == MUSIC_BOSS &&
	               !strcmp(catalog.songs[0].sources->name, "Boss Race"),
	               "retail song labels use the catalog ID");
	source.game = "Crash 2";
	source.name = "NSF";
	if (!MusicCatalog_Add(&disc, MUSIC_CSEQ, MUSIC_LEVEL, UINT64_C(0x47d8ce11cfcb24d9),
	                      UINT64_C(0xf6a40032bbd2be99), &source)) { CtrTest_Bail("bonus entry"); }
	MusicCatalog_ApplyNames(&disc, "Crash 2", "crash2.toml");
	if (!MusicCatalog_Reserve(&catalog, disc.count)) { CtrTest_Bail("merge metadata"); }
	MusicCatalog_Merge(&catalog, &disc);
	CTR_TEST_CHECK(catalog.songs[1].category == MUSIC_BONUS && !strcmp(catalog.songs[1].sources->name, "Snow - Bonus") &&
	               catalog.banks[1].category == MUSIC_LEVEL && catalog.banks[1].name && !strcmp(catalog.banks[1].name, "Snow"),
	               "independent song and bank names survive parser release and import");
	source.game = "Crash 1";
	if (!MusicCatalog_Add(&catalog, MUSIC_CSEQ, MUSIC_LEVEL, UINT64_C(0x5010cabf41fb8032),
	                      UINT64_C(0x29fe86b56cfa28ec), &source)) { CtrTest_Bail("Crash 1 entry"); }
	MusicCatalog_ApplyNames(&catalog, g_crash1.name, g_crash1.metadata);
	CTR_TEST_CHECK(catalog.songs[2].category == MUSIC_INVINCIBILITY && catalog.banks[2].name &&
	               !strcmp(catalog.banks[2].name, "Cortex Power") && catalog.banks[2].category == MUSIC_LEVEL,
	               "Crash 1 mask shares a level bank");
	source.game = g_crash3.name;
	if (!MusicCatalog_Add(&catalog, MUSIC_CSEQ, MUSIC_LEVEL, UINT64_C(0xf0862869225d5d9d),
	                      UINT64_C(0xde21c564838a4a41), &source)) { CtrTest_Bail("Warped entry"); }
	MusicCatalog_ApplyNames(&catalog, g_crash3.name, g_crash3.metadata);
	CTR_TEST_CHECK(RomMusic_Folder(g_crash3.folder) == RomMusic_Game(NATIVE_DISC_IMAGE_CRASH3_US) &&
	               catalog.songs[3].category == MUSIC_MENU && catalog.banks[3].name &&
	               !strcmp(catalog.banks[3].name, "Title Screen"), "Warped title and bank metadata");
	source.game = g_crashBash.name;
	if (!MusicCatalog_Add(&catalog, MUSIC_CSEQ, MUSIC_LEVEL, UINT64_C(0x5e4e7c116d932fb7),
	                      UINT64_C(0x74185fe439978eca), &source)) { CtrTest_Bail("Crash Bash entry"); }
	MusicCatalog_ApplyNames(&catalog, g_crashBash.name, g_crashBash.metadata);
	CTR_TEST_CHECK(RomMusic_Folder(g_crashBash.folder) == RomMusic_Game(NATIVE_DISC_IMAGE_CRASHBASH_US) &&
	               catalog.songs[4].category == MUSIC_MENU && catalog.banks[4].category == MUSIC_MENU &&
	               catalog.banks[4].name && !strcmp(catalog.banks[4].name, "Title Screen"), "Crash Bash metadata");
	MusicCatalog_Clear(&catalog);
}

static void TestRaceResults(void)
{
	char root[1024];
	CtrTestScratch_Open(root, sizeof(root), "music-results", "ENG.XNF");
	struct MusicInputs inputs = {0};
	SDL_snprintf(inputs.xnf, sizeof(inputs.xnf), "%s/ENG.XNF", root);
	enum { HEADER = 68, TRACKS = MUSIC_XA_FINAL_LAP + 1 };
	unsigned char xnf[HEADER + TRACKS * 4] = "XINF";
	xnf[4] = 102;
	xnf[8] = NATIVE_XA_CATEGORIES;
	xnf[16] = xnf[44] = TRACKS;
	for (unsigned i = 0; i < TRACKS; i++) { xnf[HEADER + i * 4 + 2] = 3; }
	struct MusicCatalog catalog = {0};
	static const unsigned indices[] = {MUSIC_XA_VICTORY, MUSIC_XA_DEFEAT, MUSIC_XA_START_RACE, MUSIC_XA_FINAL_LAP};
	static const char *const names[] = {"Victory", "Defeat", "Start Race", "Final Lap Jingle"};
	if (!SDL_SaveFile(inputs.xnf, xnf, sizeof(xnf)) || !LoadInputs(&catalog, NULL, &inputs) || catalog.count != SDL_arraysize(indices))
	{
		CtrTest_Bail("retail XA results");
	}
	for (unsigned i = 0; i < SDL_arraysize(indices); i++)
	{
		const struct MusicEntry *song = &catalog.songs[i];
		const struct MusicSource *source = song->sources;
		CTR_TEST_CHECK(song->format == MUSIC_XA && song->category == MUSIC_SCENE && !song->bankId &&
		               source->origin == MUSIC_DISC && source->song == indices[i] &&
		               !strcmp(source->name, names[i]), "retail result name and XA index");
	}
	CTR_TEST_CHECK(SDL_SaveFile(inputs.xnf, xnf, HEADER) && LoadInputs(&catalog, NULL, &inputs) &&
	               !catalog.count, "truncated XNF contributes no recordings");
	MusicCatalog_Clear(&catalog);
	CtrTestScratch_Remove("music-results", "ENG.XNF");
}

static void TestRetailThemes(void)
{
	CTR_TEST_SECTION("retail boss and hub music");
	enum { BANKS = 38, SONGS = 33, BOSS = 25, HUB = 26, SECTOR = 2048 };
	// Share a single bank and give the boss and hub packs distinct event data.
	unsigned char bytes[6 * SECTOR] = {0};
	memcpy(bytes, "HOWL", 4);
	NativeBytes_WriteLE32(bytes + 16, 1);
	NativeBytes_WriteLE32(bytes + 28, BANKS);
	NativeBytes_WriteLE32(bytes + 32, SONGS);
	NativeBytes_WriteLE16(bytes + 42, 2);
	NativeBytes_WriteLE16(bytes + SECTOR, 1);
	for (int i = 0; i < BANKS; i++) { NativeBytes_WriteLE16(bytes + 44 + 2 * i, 1); }
	for (int i = 0; i < SONGS; i++) { NativeBytes_WriteLE16(bytes + 44 + 2 * (BANKS + i), i == HUB ? 4 : i == BOSS ? 5 : 3); }
	for (int i = 3; i <= 5; i++)
	{
		unsigned char *pack = bytes + i * SECTOR;
		NativeBytes_WriteLE32(pack, 32);
		pack[4] = pack[6] = 1;
		pack[24] = (unsigned char)i;
	}
	struct MusicCatalog catalog = {0};
	unsigned char *race = bytes + 3 * SECTOR;
	race[6] = 3;
	NativeBytes_WriteLE32(race, 64);
	NativeBytes_WriteLE16(race + 22, 12);
	NativeBytes_WriteLE16(race + 24, 24);
	char root[1024 - sizeof("ctr.bin")], path[1024];
	CtrTestScratch_Open(root, sizeof(root), "music-howl", NULL);
	TestDisc_Create(root, "ctr.bin", 18, 0, NULL);
	SDL_snprintf(path, sizeof(path), "%sctr.bin", root);
	FILE *disc = fopen(path, "r+b");
	if (!disc) { CtrTest_Bail("open synthetic disc"); }
	u8 dir[SECTOR] = {0};
	dir[0] = 40;
	dir[25] = 2;
	dir[32] = 6;
	memcpy(dir + 33, "SOUNDS", 6);
	TestDisc_WriteLE32(dir + 2, 18);
	TestDisc_WriteLE32(dir + 10, SECTOR);
	TestDisc_Sector(disc, 17, dir);
	memset(dir, 0, sizeof(dir));
	dir[0] = 44;
	dir[32] = 10;
	memcpy(dir + 33, "KART.HWL;1", 10);
	TestDisc_WriteLE32(dir + 2, 19);
	TestDisc_WriteLE32(dir + 10, sizeof(bytes));
	TestDisc_Sector(disc, 18, dir);
	for (int i = 0; i < 6; i++) { TestDisc_Sector(disc, 19 + i, bytes + i * SECTOR); }
	fclose(disc);
	if (!NativeDiscImage_Mount(NATIVE_DISC_IMAGE_BASE, path)) { CtrTest_Bail("mount synthetic disc"); }
	char override[1100];
	SDL_snprintf(override, sizeof(override), "%sKART.HWL", root);
	bytes[3 * SECTOR + 24]++;
	if (!SDL_SaveFile(override, bytes, sizeof(bytes))) { CtrTest_Bail("write modified HOWL"); }
	bytes[3 * SECTOR + 24]--;
	s_howlOverride = override;
	s_musicDirectory = root;
	struct MusicInputs inputs = {0};
	if (!CaptureInputs(&inputs) || !LoadInputs(&catalog, NULL, &inputs)) { CtrTest_Bail("load retail catalog"); }
	CTR_TEST_CHECK(catalog.howlSize == sizeof(bytes) && !memcmp(catalog.howl, bytes, sizeof(bytes)),
	               "retail banks use the original disc despite a valid modified override");
	s_howlOverride = NULL;
	s_musicDirectory = NULL;
	NativeDiscImage_Mount(NATIVE_DISC_IMAGE_BASE, NULL);
	SDL_RemovePath(path);
	SDL_RemovePath(override);
	SDL_RemovePath(root);
	unsigned hubs = 0, bosses = 0, levels = 0, masks = 0;
	for (size_t i = 0; i < catalog.count; i++)
	{
		struct MusicEntry *song = &catalog.songs[i];
		CTR_TEST_CHECK(song->bankIndex < catalog.bankCount && catalog.banks[song->bankIndex].id == song->bankId,
		               "retail song points at its shared bank");
		if (song->category == MUSIC_LEVEL)
		{
			for (const struct MusicSource *source = song->sources; source; source = source->next)
			{
				if (source->song < BOSS) { levels++; }
			}
		}
		if (song->category == MUSIC_INVINCIBILITY)
		{
			masks++;
			CTR_TEST_CHECK(!song->sources->next && !song->sources->song && song->sources->section == masks,
			               "each mask selects its own section of the first pack");
		}
		if (song->category == MUSIC_BOSS)
		{
			bosses++;
			CTR_TEST_CHECK(!song->sources->next && !strncmp(song->sources->name, "HOWL ", 5), "unmapped boss keeps a technical label");
		}
		if (song->category != MUSIC_HUB) { continue; }
		CTR_TEST_CHECK(!song->sources->next && song->sources->hubMask == (1u << hubs),
		               "one distinct mix per hub in level order");
		hubs++;
	}
	CTR_TEST_CHECK(masks == 2, "one Aku Aku and one Uka Uka across all race packs");
	CTR_TEST_CHECK(levels == BOSS, "all 18 race tracks and 7 battle arenas share the level category");
	CTR_TEST_CHECK(bosses == 1, "one catalog entry for all boss races");
	CTR_TEST_CHECK(hubs == 5 && catalog.bankCount == 1, "five selectable hub themes share the same soundfont");
	MusicCatalog_Clear(&catalog);
}

int main(void)
{
	TestMusicNames();
	TestRaceResults();
	TestRetailThemes();
	TestInitialPrograms();
	TestSequence();
	TestImport();
	TestFileChecks();
	return CtrTest_Summary();
}
