#include <platform/music/native_music_catalog.h>
#include <shared/ctr_test.h>
#include <common.h>
#include <platform/music/music_sequence.h>
#include <platform/native_audio.h>
#include <platform/native_spu_memory.h>

struct MusicRecording { int unused; };
struct sData sdata_static;
struct Data data;
static int s_freed, s_started, s_loading, s_bound;
static int s_hubMask;
static int s_rekeyed;
static const u8 *s_samples;
static size_t s_sampleBytes;

void NativeAudio_SetMusicSamples(u32 base, const u8 *samples, size_t size)
{
	if (base == CTR_MUSIC_RETAIL_BASE) { return; }
	s_samples = samples;
	s_sampleBytes = size;
}

struct MusicPlayback *MusicPlayback_PreviewFile(uint64_t id, enum MusicFormat format, struct MusicSource source)
{ (void)id; (void)format; (void)source; return NULL; }

void howl_UnPauseChannel(struct ChannelStats *stats)
{
	(void)stats;
	s_rekeyed++;
}

#include <platform/music/xa/native_music_xa.h>
#include <platform/custom-tracks/native_track_library.h>
#include <game/adventure-rules/AdventureSession.h>
static void MusicRetail_Shutdown(void) {}
#include <game/HOWL/MusicCheckpoint.h>
static void MusicRetail_Capture(struct MusicCheckpoint *state) { (void)state; }
static void MusicRetail_Restore(const struct MusicCheckpoint *state) { (void)state; }
static void Music_ApplyAssignment(bool resume);
#include <game/HOWL/HOWL_MusicPreview.c>
#include <game/HOWL/HOWL_Assignments.c>

static int s_resumed, s_draws;
static struct MusicTarget s_target;
static struct MusicPlayback *s_choice, *s_temporary, *s_shuffle;
static struct MusicCatalog s_catalog;
static struct MusicSelection s_prepared, s_rule;
static int s_tempo, s_prepares;
static struct MusicPlayback *s_bankPlayback;
struct MusicCatalog *MusicLibrary_Get(const struct NativeTrackRegistry *tracks)
{
	(void)tracks;
	return &s_catalog;
}
struct MusicPlayback *MusicPlayback_Prepare(const struct MusicCatalog *catalog, const struct MusicSelection *selection)
{
	s_prepares++;
	s_prepared = *selection;
	if (s_bankPlayback && selection->bank) { return selection->bank == 99 ? NULL : s_bankPlayback; }
	if (catalog && selection->song == 77) { return s_shuffle; }
	return catalog && selection->song == 42 ? s_temporary : NULL;
}
static struct NativeTrackRegistry *s_tracks;

const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return s_tracks; }
int NativeTrackLibrary_Music(const struct NativeTrackMetadata *track) { (void)track; return -1; }
int AdventureSession_BossIdentity(int id) { return id + 1; }
bool NativeMusicXa_Load(const char *id, int volume) { (void)id; (void)volume; return true; }
struct MusicRule MusicAssignments_Get(struct MusicTarget target)
{
	(void)target;
	return (struct MusicRule){.items = &s_rule, .count = s_choice ? 1 : 0};
}
struct MusicPlayback *MusicAssignments_Prepare(struct MusicTarget target, const struct NativeTrackRegistry *tracks,
                                               bool resume)
{
	(void)tracks;
	s_target = target;
	if (resume) { s_resumed++; }
	else { s_draws++; }
	return s_choice;
}

void MusicPlayback_Free(struct MusicPlayback *p) { s_freed += p != NULL; }
int MusicRecording_Attach(struct MusicRecording *r, int volume) { (void)volume; s_bound += r != NULL; return MUSIC_GAIN_UNITY; }
void UpdateChannelVol_Music_All(void) {}
void Smart_EnterCriticalSection(void) {}
void Smart_ExitCriticalSection(void) {}
void Music_LoadBanks(void) { s_loading = 1; }
u32 Music_AsyncParseBanks(void) { return !s_loading; }
void Music_Stop(void) {}
void CseqMusic_StopAll(void) {}
static int s_stops;
void CseqMusic_Stop(u16 id) { (void)id; s_stops++; }
static int s_recordingTrim;
bool NativeMusicXa_Control(enum NativeMusicXaCommand command, int value)
{
	if (command == MUSIC_XA_TRIM) { s_recordingTrim = value; }
	return command == MUSIC_XA_START;
}
bool NativeAudio_SyncMusic(void (*tick)(void)) { (void)tick; return true; }
void Music_Adjust(u32 song, int tempo, struct SongSet *set, u32 bits)
{
	(void)song; s_tempo = tempo;
	s_hubMask = set == &sdata->advHubSongSet ? (int)bits : 0;
	s_started++;
}

static int s_hubLayerChanges;
void CseqMusic_AdvHubSwap(u16 song, struct SongSet *set, int bits)
{
	CTR_TEST_CHECK(song == 0 && set == &sdata->advHubSongSet && bits != 0, "change the resident hub layers");
	s_hubLayerChanges++;
}

static void FinishLoad(void)
{
	s_loading = 0;
	MusicPreview_Update();
}

int main(void)
{
	static struct GameTracker tracker;
	sdata->gGT = &tracker;
	tracker.levelID = MAIN_MENU_LEVEL;
	u8 sample[16] = {0};
	struct MusicSequence seq = {.samples = sample, .sampleBytes = sizeof(sample)};
	struct MusicPlayback first = {.sequence = &seq}, next = {.sequence = &seq};
	struct MusicRecording recording = {0};
	struct MusicPlayback stream = {.recording = &recording};
	CTR_TEST_CHECK(!MusicPreview_Play(&first) && !MusicPreview_Busy() && !s_freed, "disabled audio retains caller ownership");
	sdata->boolAudioEnabled = 1;
	CTR_TEST_CHECK(MusicPreview_Play(&first) && MusicPreview_Play(&next) && s_freed == 1, "replace pending selection");
	MusicPreview_Update();
	CTR_TEST_CHECK(MusicPreview_Level(CRASH_COVE) == MAIN_MENU_LEVEL && s_loading, "load preview with menu FX");
	MusicPreview_Play(&stream);
	MusicPreview_SetGain(-6);
	MusicPreview_Update();
	CTR_TEST_CHECK(!s_bound && !s_started, "no early publication");
	FinishLoad();
	CTR_TEST_CHECK(s_loading && s_freed == 2 && !s_started, "superseded load never starts");
	FinishLoad();
	CTR_TEST_CHECK(s_started == 1 && s_bound == 1 && !stream.recording, "transfer recording once");
	MusicPreview_Update();
	CTR_TEST_CHECK(s_started == 1, "idle update does not restart");
	CTR_TEST_CHECK(s_recordingTrim == 128, "pending gain applies after the recording attaches");
	MusicPreview_SetGain(6);
	CTR_TEST_CHECK(s_recordingTrim == 511 && s_started == 1 && s_bound == 1, "recording gain uses the normalized baseline in place");
	MusicPreview_SetGain(0);
	seq.trim = 200;
	MusicPreview_Play(&first);
	MusicPreview_Update();
	FinishLoad();
	CTR_TEST_CHECK(s_levelSequence == &seq && s_samples == sample && s_started == 2, "private sequence attached");
	MusicPreview_SetGain(-6);
	CTR_TEST_CHECK(seq.trim == 100, "sequence gain follows normalization");
	MusicPreview_SetGain(0);
	CTR_TEST_CHECK(seq.trim == 200 && s_started == 2, "reset restores normalized gain without a restart");
	MusicPreview_Play(&next);
	MusicPreview_Update();
	MusicPreview_Restore();
	FinishLoad();
	CTR_TEST_CHECK(s_loading && !s_levelSequence && s_started == 2, "exit during loading skips stale song");
	FinishLoad();
	CTR_TEST_CHECK(!MusicPreview_Busy() && s_started == 3 && s_freed == 5 && s_resumed == 1, "menu restored and selections released");
	CTR_TEST_CHECK(!s_samples, "release the borrowed bank before freeing playback");
	MusicPreview_Play(&next);
	MusicPreview_Shutdown();
	CTR_TEST_CHECK(!MusicPreview_Busy() && s_freed == 6, "shutdown releases queued selection");
	CTR_TEST_SECTION("selection boundaries");
	Music_OnHubChange(MusicBinding_HubMask(GEM_STONE_VALLEY));
	CTR_TEST_CHECK(s_hubLayerChanges == 1 && !s_draws, "unconfigured hubs keep vanilla layer changes");
	tracker.levelID = N_SANITY_BEACH;
	s_choice = &first;
	Music_OnHubChange(MusicBinding_HubMask(tracker.levelID));
	CTR_TEST_CHECK(s_hubMask == MusicBinding_HubMask(tracker.levelID) && s_target.level == N_SANITY_BEACH && s_levelSequence == &seq,
	               "direct hub crossing selects one assignment");
	s_choice = NULL;
	tracker.levelID = GEM_STONE_VALLEY;
	Music_OnHubChange(MusicBinding_HubMask(tracker.levelID));
	CTR_TEST_CHECK(s_hubMask == MusicBinding_HubMask(tracker.levelID) && !s_levelSequence, "return to unassigned hub releases music");
	tracker.levelID = CRASH_COVE;
	tracker.bossID = 2;
	tracker.gameMode1 = (s32)ADVENTURE_BOSS;
	s_choice = &next;
	Music_OnRaceRestart();
	CTR_TEST_CHECK(s_target.boss == 3 && s_draws == 3, "retry uses resolved boss identity once");
	tracker.gameMode1 = 0;
	struct NativeTrackMetadata track = {.identity = "music-test", .title = "Track", .levPath = "a", .vrmPath = "b", .musicPath = "track.sca"};
	s_tracks = NativeTrackRegistry_Create();
	int level;
	if (!NativeTrackRegistry_Add(s_tracks, &track, &level)) { CtrTest_Bail("custom registry"); }
	tracker.levelID = level;
	Music_OnRaceRestart();
	CTR_TEST_CHECK(s_target.boss == -1 && s_target.track && !strcmp(s_target.track, track.identity) && s_draws == 4,
	               "custom restart uses stable identity");
	struct MusicSource localSource = {.origin = MUSIC_TRACK, .path = "track.sca"};
	struct MusicEntry localSong = {.id = 42, .sources = &localSource};
	s_catalog = (struct MusicCatalog){.songs = &localSong, .count = 1};
	s_choice = NULL;
	s_temporary = &first;
	Music_OnRaceRestart();
	CTR_TEST_CHECK(s_activeMusic == &first && s_samples == sample, "unassigned track uses its SCA as a private soundfont");
	s_catalog = (struct MusicCatalog){0};
	MusicPreview_Shutdown();
	NativeTrackRegistry_Destroy(s_tracks);
	s_tracks = NULL;

	CTR_TEST_SECTION("live menu assignments");
	struct MusicTarget menu = {.level = MAIN_MENU_LEVEL, .boss = -1};
	tracker.levelID = CRASH_COVE;
	Music_OnAssignmentSaved(menu);
	CTR_TEST_CHECK(!MusicPreview_Busy(), "saving menu music in pause leaves the race alone");
	tracker.levelID = MAIN_MENU_LEVEL;
	Music_OnAssignmentSaved((struct MusicTarget){.level = CRASH_COVE, .boss = -1});
	CTR_TEST_CHECK(!MusicPreview_Busy(), "editing another destination leaves menu music alone");
	int draws = s_draws, starts = s_started, resumes = s_resumed;
	s_choice = &first;
	Music_OnAssignmentSaved(menu);
	MusicPreview_Update();
	FinishLoad();
	CTR_TEST_CHECK(!MusicPreview_Busy() && s_activeMusic == &first && s_draws == draws + 1 &&
	               s_started == starts + 1 && s_resumed == resumes, "save draws once without a preview");
	MusicPreview_Play(&first);
	MusicPreview_Update();
	s_choice = &next;
	Music_OnAssignmentSaved(menu);
	FinishLoad();
	FinishLoad();
	CTR_TEST_CHECK(!MusicPreview_Busy() && s_activeMusic == &next && s_draws == draws + 2 &&
	               s_started == starts + 2, "save during preview loading skips superseded audio");
	MusicPreview_Restore();
	MusicPreview_Update();
	CTR_TEST_CHECK(s_started == starts + 2, "closing the editor does not draw again");
	MusicPreview_Play(&first);
	MusicPreview_Update();
	FinishLoad();
	s_choice = NULL;
	Music_OnAssignmentSaved(menu);
	MusicPreview_Update();
	FinishLoad();
	CTR_TEST_CHECK(!MusicPreview_Busy() && !s_activeMusic && !s_levelSequence && s_started == starts + 4,
	               "reset from a playing preview starts the original menu song");
	MusicPreview_Shutdown();
	CTR_TEST_SECTION("live soundfont changes");
	u8 original[32] = {[4] = 1, [9] = 90}, replacement[32] = {[4] = 1, [9] = 120};
	u8 newSamples[32] = {0};
	first.songId = 42;
	seq.song = original;
	seq.loops[0].resume = original + 21;
	struct MusicSequence bank = {.song = replacement, .samples = newSamples, .sampleBytes = sizeof(newSamples)};
	struct MusicPlayback change = {.songId = 42, .sequence = &bank};
	MusicPreview_Play(&first);
	MusicPreview_Update();
	FinishLoad();
	starts = s_started;
	struct ChannelStats voice = {.type = HOWL_CHANNEL_TYPE_OTHER_FX};
	struct ChannelStats note = {.type = HOWL_CHANNEL_TYPE_MUSIC};
	note.link.links.next = &voice;
	sdata->channelTaken.first = (struct Item *)&note;
	sdata->songPool[0].id = CSEQ_SONG_LEVEL;
	sdata->songSeq[0].currNote = original + 24;
	sdata->songSeq[0].NoteLength = 17;
	CTR_TEST_CHECK(MusicPreview_Play(&change), "accept new soundfont");
	MusicPreview_Update();
	CTR_TEST_CHECK(!s_loading && starts == s_started && seq.song == original && original[9] == 120 &&
	               seq.samples == newSamples && seq.loops[0].resume == original + 21 &&
	               sdata->songSeq[0].currNote == original + 24 && sdata->songSeq[0].NoteLength == 17,
	               "replace instruments without restarting or moving the cursor");
	CTR_TEST_CHECK(s_rekeyed == 1 && s_samples == newSamples && s_sampleBytes == sizeof(newSamples),
	               "stop old sample tails and resume only the music channel");
	sdata->channelTaken.first = NULL;
	MusicPreview_Shutdown();
	for (int level = GEM_STONE_VALLEY; level <= CITADEL_CITY; level++)
	{
		MusicPreview_Request(level, NULL);
		MusicPreview_Update();
		FinishLoad();
		CTR_TEST_CHECK(s_hubMask == 1 << (level - GEM_STONE_VALLEY), "original hub preview selects its retail mix");
	}
	MusicPreview_Shutdown();
	CTR_TEST_SECTION("mask and result assignments");
	tracker.levelID = CRASH_COVE;
	s_choice = &first;
	Music_OnRaceRestart();
	draws = s_draws;
	resumes = s_resumed;
	s_choice = &next;
	Music_AdjustMask(CSEQ_SONG_AKU, 0);
	Music_AdjustMask(CSEQ_SONG_AKU, 20);
	CTR_TEST_CHECK(s_target.event == MUSIC_EVENT_AKU && s_activeMusic == &next && s_draws == draws + 1,
	               "one draw per mask activation even when tempo changes");
	Music_AdjustMask(CSEQ_SONG_UKA, 0);
	CTR_TEST_CHECK(s_target.event == MUSIC_EVENT_UKA && s_draws == draws + 2, "switch mask directly");
	s_choice = &first;
	Music_AdjustMask(CSEQ_SONG_LEVEL, 0);
	CTR_TEST_CHECK(!s_musicEvent && s_activeMusic == &first && s_resumed == resumes + 1,
	               "restore race selection without redrawing");
	s_choice = NULL;
	CTR_TEST_CHECK(!Music_PlayResult(MUSIC_XA_DEFEAT) && s_activeMusic == &first, "unassigned result keeps retail XA");
	CTR_TEST_CHECK(!Music_PlayRaceCue(MUSIC_EVENT_START_RACE) && s_activeMusic == &first, "unassigned intro keeps retail rotation");
	sdata->desiredXA_RaceIntroIndex = MUSIC_XA_START_RACE;
	for (unsigned i = 0; i <= MUSIC_XA_START_RACE_COUNT; i++)
	{
		CTR_TEST_CHECK(Music_NextRaceIntro() == i % MUSIC_XA_START_RACE_COUNT, "retail intro rotation wraps");
	}
	for (enum MusicEvent cue = MUSIC_EVENT_START_RACE; cue <= MUSIC_EVENT_FINAL_LAP_JINGLE; cue++)
	{
		s_choice = &next;
		resumes = s_resumed;
		CTR_TEST_CHECK(Music_PlayRaceCue(cue) && s_target.event == cue, "assigned race jingle");
		Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
		CTR_TEST_CHECK(s_musicEvent == cue && s_activeMusic == &next, "mask update preserves jingle");
		s_choice = &first;
		Music_EndRaceJingle();
		CTR_TEST_CHECK(!s_musicEvent && s_activeMusic == &first && s_resumed == resumes + 1, "resume race selection after jingle");
	}
	s_choice = &next;
	CTR_TEST_CHECK(!Music_PlayResult(0x43) && s_activeMusic == &first, "keep Tropy voice");
	CTR_TEST_CHECK(Music_PlayResult(MUSIC_XA_VICTORY) && s_target.event == MUSIC_EVENT_VICTORY, "victory cue");
	Music_AdjustMask(CSEQ_SONG_LEVEL, 0);
	CTR_TEST_CHECK(s_activeMusic == &next && s_musicEvent == MUSIC_EVENT_VICTORY, "result survives idle XA tick");
	s_choice = &first;
	Music_OnRaceRestart();
	CTR_TEST_CHECK(!s_musicEvent && s_activeMusic == &first, "restart clears result");
	CTR_TEST_CHECK(Music_PlayResult(MUSIC_XA_DEFEAT) && s_target.event == MUSIC_EVENT_DEFEAT, "defeat cue");
	MusicPreview_Shutdown();
	CTR_TEST_SECTION("final lap uses the current pool entry");
	struct MusicSelection final = {.song = 42, .bank = 12};
	s_rule.finalLap = &final;
	first.finalLapItem = 1;
	s_choice = &first;
	s_temporary = &next;
	Music_OnRaceRestart();
	draws = s_draws;
	int prepares = s_prepares;
	Music_AdjustMask(CSEQ_SONG_LEVEL, 0);
	CTR_TEST_CHECK(s_activeMusic == &first && s_prepares == prepares, "wait for the final lap tempo cue");
	Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
	Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
	CTR_TEST_CHECK(s_activeMusic == &next && s_prepared.bank == 12 && !s_tempo &&
	               s_draws == draws && s_prepares == prepares + 1, "switch once without speeding up or redrawing");
	Music_OnRaceRestart();
	final.song = 0;
	final.bank = 0;
	Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
	CTR_TEST_CHECK(s_activeMusic == &first && !s_tempo && s_prepares == prepares + 1, "unchanged keeps the initial song and tempo");
	Music_OnRaceRestart();
	final.song = 99;
	Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
	Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
	CTR_TEST_CHECK(s_activeMusic == &first && s_tempo == 20 && s_prepares == prepares + 2,
	               "unavailable variant falls back to automatic once");
	Music_OnRaceRestart();
	final.song = 77;
	stream.recording = &recording;
	s_shuffle = &stream;
	int attached = s_bound;
	Music_AdjustMask(CSEQ_SONG_LEVEL, 20);
	CTR_TEST_CHECK(s_activeMusic == &stream && s_bound == attached + 1 && !s_tempo,
	               "a recording can replace the race sequence at normal speed");
	s_shuffle = NULL;
	s_rule.finalLap = NULL;
	first.finalLapItem = 0;
	MusicPreview_Shutdown();
	CTR_TEST_SECTION("temporary race music");
	tracker.levelID = CRASH_COVE;
	s_choice = &first;
	Music_OnRaceRestart();
	draws = s_draws;
	resumes = s_resumed;
	starts = s_started;
	s_temporary = &next;
	Music_PlayTemporary(99);
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &first && s_started == starts && s_resumed == resumes, "failed requests leave music playing");
	Music_PlayTemporary(42);
	CTR_TEST_CHECK(s_activeMusic == &next && s_started == starts + 1, "temporary song starts");
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &first && s_draws == draws && s_resumed == resumes + 1, "restore without redrawing");
	Music_PlayTemporary(42);
	Music_OnRaceRestart();
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &first && s_draws == draws + 1 && s_resumed == resumes + 1, "restart supersedes temporary playback");
	MusicPreview_Shutdown();
	s_choice = NULL;
	Music_PlayTemporary(42);
	Music_RestoreAssignment();
	CTR_TEST_CHECK(!s_activeMusic && !s_levelSequence, "return to original music");
	CTR_TEST_SECTION("shuffle persists until a new race selection");
	struct MusicEntry songs[] = {{.id = 42}, {.id = 77}, {.id = 99}};
	s_catalog = (struct MusicCatalog){.songs = songs, .count = 2};
	next.songId = 77;
	s_shuffle = &next;
	s_choice = s_temporary = &first;
	Music_OnRaceRestart();
	draws = s_draws;
	Music_Shuffle(MUSIC_SHUFFLE_SONG, 0);
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &next && s_draws == draws, "exclude current track without changing the pool");
	Music_PlayTemporary(42);
	CTR_TEST_CHECK(s_activeMusic == &first, "temporary song after shuffle");
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &next, "restore shuffled song after temporary override");
	Music_Shuffle(MUSIC_SHUFFLE_SONG, 1);
	CTR_TEST_CHECK(s_activeMusic == &first, "another shuffle skips previous song");
	s_catalog.count = 1;
	starts = s_started;
	Music_Shuffle(MUSIC_SHUFFLE_SONG, 0);
	CTR_TEST_CHECK(s_started == starts, "only the current song is available");
	s_catalog.count = 3;
	Music_Shuffle(MUSIC_SHUFFLE_SONG, 1);
	CTR_TEST_CHECK(s_activeMusic == &next, "skip an unavailable song and wrap past the current one");
	Music_OnRaceRestart();
	CTR_TEST_CHECK(s_activeMusic == &first && s_draws == draws + 1, "restart follows assignments");

	CTR_TEST_SECTION("race override owns the complete selection");
	struct MusicCorrection correction = {.from.index = 3, .to.index = 9};
	struct MusicSelection selection = {.song = 77, .bank = 15, .corrections = &correction, .count = 1};
	CTR_TEST_CHECK(Music_SetOverride(&selection), "install a specific bank and mapping");
	starts = s_started;
	const int previousLevel = tracker.levelID;
	tracker.levelID = N_SANITY_BEACH;
	Music_OnHubChange(MusicBinding_HubMask(tracker.levelID));
	CTR_TEST_CHECK(s_activeMusic == &next && s_started == starts && s_hubLayerChanges == 1,
	               "a hub crossing neither restarts the override nor changes its layers");
	tracker.levelID = previousLevel;
	correction.to.index = 10;
	selection.bank = 16;
	CTR_TEST_CHECK(!Music_SetOverride(&(struct MusicSelection){.song = 99}) && s_activeMusic == &next,
	               "unavailable selection leaves current override intact");
	Music_PlayTemporary(42);
	CTR_TEST_CHECK(!Music_SetOverride(&selection) && s_activeMusic == &first, "temporary music takes priority");
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &next && s_prepared.song == 77 && s_prepared.bank == 15 &&
	               s_prepared.count == 1 && s_prepared.corrections && s_prepared.corrections->to.index == 9,
	               "restore the original mapping after caller edits");
	seq.bankId = 24;
	CTR_TEST_CHECK(Music_SetOverride(&(struct MusicSelection){.song = 77, .bank = MUSIC_BANK_RANDOM}), "use a random bank");
	Music_PlayTemporary(42);
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_prepared.bank == 24 && !s_prepared.count, "keep the resolved bank and discard old corrections");
	Music_OnRaceRestart();
	Music_PlayTemporary(42);
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &first, "restart clears the override even after a later temporary song");
	CTR_TEST_CHECK(Music_SetOverride(&selection), "install another override");
	MusicPreview_Shutdown();
	Music_PlayTemporary(42);
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_activeMusic == &first, "releasing level bindings clears the override");
	MusicPreview_Shutdown();
	CTR_TEST_SECTION("live race soundfont changes");
	struct MusicBank banks[] = {{.id = 15}, {.id = 24}, {.id = 99}};
	struct MusicSource retail = {.howl = true};
	struct CseqHeader resident = {.numLongSamples = 1};
	u16 offsets[] = {17};
	sdata->ptrCseqHeader = &resident;
	sdata->howl_songOffsets = offsets;
	sdata->songSectorOffset = 17;
	sdata->cseqBoolPlay = true;
	sdata->cseqHighestIndex = CSEQ_SONG_LEVEL;
	s_catalog.banks = banks;
	s_catalog.bankCount = 1;
	songs[0].sources = &retail;
	songs[0].bankId = 15;
	Music_PreloadCatalog();
	CTR_TEST_CHECK(!Music_CanChangeBank(), "one bank cannot be replaced");
	s_catalog.bankCount = 2;
	Music_PreloadCatalog();
	CTR_TEST_CHECK(Music_CanChangeBank(), "retail song with another bank");
	sdata->cseqHighestIndex = CSEQ_SONG_UKA;
	CTR_TEST_CHECK(!Music_CanChangeBank(), "mask takes priority");
	sdata->cseqHighestIndex = CSEQ_SONG_LEVEL;
	sdata->channelTaken.first = (struct Item *)&note;
	sdata->songSeq[0].currNote = original + 24;
	sdata->songSeq[0].NoteLength = 17;
	starts = s_started;
	int rekeys = s_rekeyed;
	bank.bankId = 24;
	s_bankPlayback = &change;
	Music_Shuffle(MUSIC_SHUFFLE_BANK, 0);
	CTR_TEST_CHECK(s_prepared.song == 42 && s_prepared.bank == 24 && !s_levelSequence && s_levelBank == &bank &&
	               s_started == starts && s_rekeyed == rekeys + 1 && sdata->songSeq[0].currNote == original + 24 &&
	               sdata->songSeq[0].NoteLength == 17, "change only the native bank and keep the resident cursor");
	seq.bankId = 15;
	s_bankPlayback = &first;
	s_catalog.bankCount = 3;
	Music_Shuffle(MUSIC_SHUFFLE_BANK, 1);
	CTR_TEST_CHECK(s_prepared.bank == 15 && bank.bankId == 15 && s_started == starts &&
	               s_rekeyed == rekeys + 2 && !s_levelSequence, "skip an unavailable bank and wrap without restarting");
	sdata->channelTaken.first = NULL;
	MusicPreview_Shutdown();
	s_choice = &first;
	Music_OnRaceRestart();
	starts = s_started;
	bank.bankId = 24;
	s_bankPlayback = &change;
	Music_Shuffle(MUSIC_SHUFFLE_BANK, 1);
	CTR_TEST_CHECK(s_levelSequence == &seq && seq.bankId == 24 && s_started == starts &&
	               seq.loops[0].resume == original + 21 && sdata->songSeq[0].currNote == original + 24,
	               "assigned sequence, loop and playback position survive");
	s_bankPlayback = NULL;
	Music_PlayTemporary(42);
	CTR_TEST_CHECK(!Music_CanChangeBank(), "temporary song takes priority");
	Music_RestoreAssignment();
	CTR_TEST_CHECK(s_prepared.bank == 24, "temporary song restores the selected bank");
	stream.recording = &recording;
	s_choice = &stream;
	Music_OnRaceRestart();
	CTR_TEST_CHECK(!Music_CanChangeBank(), "assigned recordings have no bank");
	MusicPreview_Shutdown();
	seq.songBytes = sizeof(original);
	seq.song = original;
	s_activeMusic = &first;
	s_levelSequence = s_levelBank = &seq;
	sdata->songPool[0] = (struct Song){.flags = 1, .id = CSEQ_SONG_LEVEL, .numSequences = 1, .CseqSequences = {sdata->songSeq}};
	sdata->songSeq[0].firstNote = original + 20;
	sdata->songSeq[0].currNote = original + 24;
	struct MusicCheckpoint saved;
	MusicCheckpoint_Capture(&saved);
	MusicPreview_Shutdown();
	s_bankPlayback = &change;
	bank.songBytes = sizeof(original);
	bank.song = replacement;
	MusicCheckpoint_Restore(&saved);
	CTR_TEST_CHECK(s_levelSequence == &bank && s_samples == bank.samples && sdata->songSeq[0].currNote == replacement + 24 &&
	               sdata->songSeq[0].firstNote == replacement + 20, "restore heap cursors relative to the reopened sequence");
	MusicPreview_Shutdown();
	saved.bank = 99;
	MusicCheckpoint_Restore(&saved);
	CTR_TEST_CHECK(s_stops == 1 && !s_levelSequence, "missing bank stops stale cursors");
	MusicCheckpoint_Restore(&(struct MusicCheckpoint){0});
	CTR_TEST_CHECK(s_stops == 2, "restore stops a resident song when its bank is missing");
	stream.songId = 77;
	stream.recording = &recording;
	s_shuffle = &stream;
	int before = s_bound;
	MusicCheckpoint_Restore(&(struct MusicCheckpoint){.song = 77});
	CTR_TEST_CHECK(s_bound == before + 1 && s_activeMusic == &stream, "reopen checkpoint recording");
	MusicPreview_Shutdown();
	return CtrTest_Summary();
}
