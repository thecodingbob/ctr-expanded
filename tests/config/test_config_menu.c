#include <platform/music/native_music_catalog.h>
#include <platform/music/music_stream.h>
#include <platform/music/xa/native_music_xa.h>
#include <shared/ctr_test.h>
#include <common.h>
#include <platform/custom-tracks/native_track_minimap.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <platform/text/native_text_edit.h>
#include <custom-content/content_import_view.h>
#include <platform/config/native_profile.h>

struct sData sdata_static;
struct Data data;
struct OverlayDATA_232 D232;
static int s_promptDraws, s_cursorDraws;
static char s_lastPrompt[512];
static bool s_missingGray, s_mismatchRed, s_restartRequired;
static int s_drawOrder, s_promptOrder, s_promptBoxOrder, s_frameOrder, s_promptY;
static RECT s_promptRect;
s32 DecalFont_DrawMultiLine(char *text, s16 x, s16 y, s16 width, s16 font, s16 flags)
{
	(void)text; (void)x; (void)width; (void)font; (void)flags;
	SDL_strlcpy(s_lastPrompt, text, sizeof(s_lastPrompt));
	s_promptY = y;
	s_promptOrder = ++s_drawOrder;
	s_promptDraws++;
	return 8;
}
#include <platform/config/native_config_ini.c>
#include <platform/config/native_config.c>

static struct GameTracker s_tracker;
static struct DB s_buffer;
static int s_configSaves;
static int s_controlsSaves;
static int s_languageApplied;
static int s_textCatalogReloaded;
static int s_voiceRefreshed;
static int s_textExportCalls;
static int s_europeTextAvailable = 1;
static bool s_recordLanguageDraw;
static int s_languageDrawSequence;
static int s_languagePopupDraw;
static int s_languageUnderlyingDraw;
static bool s_capturing;
static bool s_pickerOpen;
static NativeConfig s_initialConfig;
static struct RectMenu s_caller;
static const char *s_observedLabel;
static bool s_observingRow;
static bool s_valueDrawn;
static int s_valueFlags;
static char s_valueText[64];
static bool s_sliderDrawn;
static RECT s_sliderMarker;
static s16 s_sliderTriangle[6];
static int s_sliderBoxCount;
static s16 s_centerX;
static int s_frameDrawStyle;
static int s_volumes[GAME_OPTIONS_VOLUME_COUNT];
static int s_stereo;
static int s_previewRow;
static bool s_previewPlaying;
static char *s_strings[LNG_STEREO + 1];
static bool s_hubLoaded;
static int s_hubDestroys;
static int s_hubUpdates;
static int s_unpauses;
static int s_layoutChecks;
static int s_layoutRefreshes;
static int s_cameraCuts;
static bool s_layoutChanged;
static int s_backgroundDeactivations;
static int s_trackImportOpened;
static int s_trackRefreshCalls;
static int s_trackRefreshSuccess = 1;
static int s_characterRefreshCalls;
static int s_characterIconRefreshes;
static NativeProfileStartupStatus s_profileStatus = PROFILE_STARTUP_READY;
static ConfigLoadResult s_profileConfigResult = CONFIG_LOAD_OK;
static ConfigLoadResult s_profileSelectResult = CONFIG_LOAD_OK;
static ConfigProfile s_selectedProfile;
static bool s_profileApplied;
static int s_profileSelectCalls;
static bool s_profileChangeTextPriority;
static bool s_profileEnableDeveloper;
static bool s_recordProfileLabels;
static int s_profileVanillaLabels, s_profileCancelLabels;
static ConfigLoadResult s_savedProfileResult = CONFIG_LOAD_NOT_FOUND;
static ConfigProfile s_savedProfile;
static bool s_recordProfileMarker;
static int s_profileMarkers;

ConfigLoadResult NativeConfig_LoadProfile(ConfigProfile *profile)
{
	if (s_savedProfileResult == CONFIG_LOAD_OK) { *profile = s_savedProfile; }
	return s_savedProfileResult;
}

NativeProfileStartupStatus NativeProfile_GetStartupStatus(void) { return s_profileStatus; }
ConfigLoadResult NativeProfile_GetStartupConfigResult(void) { return s_profileConfigResult; }
ConfigLoadResult NativeProfile_Select(ConfigProfile profile, bool apply)
{
	s_selectedProfile = profile;
	s_profileApplied = apply;
	s_profileSelectCalls++;
	if (s_profileSelectResult == CONFIG_LOAD_OK && apply && s_profileChangeTextPriority)
	{
		g_config.retailTextPriority = RETAIL_TEXT_PRIORITY_ISO_EU;
	}
	if (s_profileSelectResult == CONFIG_LOAD_OK && apply && s_profileEnableDeveloper)
	{
		g_config.developerHacksEnabled = true;
	}
	return s_profileSelectResult;
}

static int s_musicStatus;
const char *LANG_GetString(s32 index)
{
	if (index == LNG_LOADING || index == LNG_EXPANDED_CONTENT_READING_FILES || index == LNG_EXPANDED_ROM_WORKING ||
	    index == LNG_EXPANDED_CONTENT_INSTALLING || index == LNG_EXPANDED_TRACKS_DELETE_PROMPT) { s_musicStatus = index; }
	if (s_recordProfileLabels && index == LNG_EXPANDED_CONFIG_VANILLA) { s_profileVanillaLabels++; }
	if (s_recordProfileLabels && index == LNG_CANCEL) { s_profileCancelLabels++; }
	switch (index)
	{
	case LNG_EXPANDED_CHARACTERS_ROTATE_HINT: return "Rotate";
	case LNG_CANCEL: return "Cancel";
	case LNG_EXPANDED_ROM_MISSING: return "Missing";
	case LNG_EXPANDED_TRACKS_REFRESH_SUMMARY: return "TRACKS: {tracks}  REJECTED: {rejected}";
	case LNG_EXPANDED_CONTENT_IMPORT: return "Import";
	case LNG_EXPANDED_CONTENT_CHARACTERS: return "Characters";
	case LNG_EXPANDED_TRACKS_AUTHOR: return "Author";
	case LNG_EXPANDED_TRACKS_MODES: return "Modes";
	case LNG_EXPANDED_TRACKS_UNKNOWN: return "Unknown";
	case LNG_EXPANDED_TRACKS_NONE_IMPORTED: return "No tracks imported";
	case LNG_EXPANDED_TRACKS_REFRESH_FAILED: return "Refresh failed";
	default: break;
	}
	static char values[LNG_EXPANDED_STRING_COUNT][48];
	if (index < LNG_EXPANDED_STRING_BASE || index >= LNG_EXPANDED_STRING_END)
	{
		return "";
	}
	char *value = values[index - LNG_EXPANDED_STRING_BASE];
	snprintf(value, sizeof(values[0]), "TEXT ID %d", (int)index);
	return value;
}
static int s_lastMenuSound = -1;
static int s_sectionFont = -1;
static int s_trackFixtureCount;
static int s_trackFixtureEnabled = 1;
static bool s_trackToggleFails;
static int s_trackDeleteSuccess;
static struct NativeTrackMetadata s_trackFixture = {.identity = "test:track", .title = "Test Track", .author = "Test Author", .detectedModes = NATIVE_TRACK_DETECTED_TIME_TRIAL, .detectionKnown = 1};
static enum NativeTextEditResult s_editResult;
static const char *s_editValue;
static char s_savedTitle[256], s_savedAuthor[256];
static int s_libraryPreviews;
static uint64_t s_preparedSong, s_preparedBank;
static int s_savedMusic = -1, s_musicPreviewRequests, s_musicPreviewRestores;
static int s_previewRetail;
static const struct NativeTrackMetadata *s_previewTrack;
static size_t s_editCharacterLimit;
static int s_trackNumberDraws;
static int s_trackDetailRows[2];
static int s_allModesY;
static int s_unknownModesY;
static int s_emptyTracksY;
static int s_importRowColor;
static int s_charactersRowColor;
static struct RectMenu *s_chaosCaller;

// Count menu persistence calls without touching any real configuration file.
static void ConfigMenuTest_Save(void);
#define NativeConfig_Save ConfigMenuTest_Save
#include <game/230/music/MM_Jukebox.c>

int NativeContentImport_ReviewIncluded(const char *id) { (void)id; return 1; }
int NativeContentImport_ReviewCommitStart(void) { return 1; }
static bool s_delayScan, s_musicFixture, s_previewBusy;
static int s_musicCommits, s_musicNext, s_musicDeletes, s_musicRenames;
static struct MusicSource s_fileSources[] = {
	{.name = "sample.wav", .path = "sample.wav", .origin = MUSIC_FILE},
	{.name = "disc", .origin = MUSIC_DISC}, {.name = "track", .origin = MUSIC_TRACK}
};
static struct MusicEntry s_fileSongs[] = {
	{.id = 41, .format = MUSIC_WAV, .sources = &s_fileSources[0]},
	{.id = 42, .sources = &s_fileSources[1]}, {.id = 43, .sources = &s_fileSources[2]}
};
static struct MusicCatalog s_reviewFixture = {.songs = s_fileSongs, .count = 1};
enum MusicScanResult MusicLibrary_Take(struct MusicCatalog *out, const struct NativeTrackRegistry *tracks)
{
	if (s_musicFixture) { *out = (struct MusicCatalog){.songs = s_fileSongs, .count = len(s_fileSongs)}; }
	(void)tracks;
	return s_delayScan ? MUSIC_SCANNING : MUSIC_READY;
}
void MusicLibrary_Return(struct MusicCatalog *catalog) { *catalog = (struct MusicCatalog){0}; }
void MusicJob_Shutdown(void) {}
int NativeFileDialog_Next(void) { if (!s_musicNext) { return 0; } s_musicNext--; return 1; }
static bool s_delayPreview, s_failSave;
bool MusicPreview_StreamReady(void) { return !s_delayPreview; }
int MusicPreview_Busy(void) { return s_previewBusy; }
bool MusicAssignments_Uses(uint64_t song, uint64_t bank) { (void)song; (void)bank; return true; }
bool MusicFile_Save(struct MusicSource *source, struct MusicFileMetadata fields)
{
	(void)source;
	if (s_failSave) { return false; }
	s_musicRenames++;
	return fields.loop.start == 49900 && fields.gainDb == -1 && !strcmp(fields.name, "Renamed song") && !strcmp(fields.author, "Composer");
}
bool MusicFile_Delete(const struct MusicSource *source) { s_musicDeletes++; return source == &s_fileSources[0]; }
struct MusicImport *MusicJob_TakeReview(void) { return NULL; }
void MusicImport_Discard(struct MusicImport *job) { (void)job; }
bool MusicFile_Import(struct MusicImport *job, struct MusicCatalog *c, struct MusicFileMetadata fields)
{
	(void)job;
	*c = s_reviewFixture;
	s_musicCommits++;
	return *fields.name && (s_musicCommits != 1 || (fields.gainDb == 1 && !strcmp(fields.author, "Artist")));
}
enum MusicJobResult MusicJob_PollReview(bool cancel, const struct MusicCatalog *catalog, const struct MusicCatalog **review)
{
	static struct MusicEntry first = {.id = 40, .format = MUSIC_WAV, .sources = &s_fileSources[0]};
	static struct MusicCatalog other = {.songs = &first, .count = 1};
	(void)catalog;
	*review = s_musicNext ? &other : &s_reviewFixture;
	return cancel ? MUSIC_CANCELLED : MUSIC_REVIEW;
}
bool MusicJob_SupportsDisc(enum NativeDiscImageId id)
{
	return id == NATIVE_DISC_IMAGE_CRASH1_US || id == NATIVE_DISC_IMAGE_CRASH2_US ||
	       id == NATIVE_DISC_IMAGE_CRASH3_US || id == NATIVE_DISC_IMAGE_CRASHBASH_US;
}
bool MusicJob_Start(const char *path) { (void)path; return true; }
enum MusicJobResult MusicJob_Poll(bool cancel, struct MusicCatalog *c)
{ (void)c; return cancel ? MUSIC_CANCELLED : MUSIC_IMPORTED; }
int NativeFileDialog_OpenMusic(void) { return 1; }
struct MusicCatalog *MusicLibrary_Get(const struct NativeTrackRegistry *r)
{
	static struct MusicCatalog catalog;
	(void)r;
	return &catalog;
}
void MusicCatalog_Clear(struct MusicCatalog *c) { *c = (struct MusicCatalog){0}; }
static struct MusicRule s_menuRule;
struct MusicRule MusicAssignments_Get(struct MusicTarget t)
{
	return t.level == MAIN_MENU_LEVEL && t.boss < 0 && !t.track ? s_menuRule : (struct MusicRule){0};
}
static int s_jukeSaves, s_jukeRefreshes;
void Music_OnAssignmentSaved(struct MusicTarget target)
{
	if (target.level == MAIN_MENU_LEVEL) { s_jukeRefreshes++; }
}
static struct MusicPlayback s_testPlay;
static struct MusicMapping s_testMapping;
bool MusicAssignments_Save(struct MusicTarget t, const struct MusicRule *r)
{
	(void)t;
	s_jukeSaves++;
	return r->count == 1 && r->items[0].song == 1 && r->items[0].bank == 12 &&
	       r->items[0].count == 1 && r->items[0].corrections[0].to.index == 1;
}
struct MusicPlayback *MusicPlayback_Prepare(const struct MusicCatalog *c, const struct MusicSelection *item)
{
	(void)c;
	s_preparedSong = item->song;
	s_preparedBank = item->bank;
	s_testMapping = (struct MusicMapping){.uncertain = true};
	if (item->count) { s_testMapping.manual = true; s_testMapping.pair = item->corrections[0]; }
	return &s_testPlay;
}
const struct MusicMapping *MusicPlayback_Mapping(const struct MusicPlayback *p, size_t *n)
{ (void)p; *n = 1; return &s_testMapping; }
unsigned MusicPlayback_Tones(const struct MusicPlayback *p, bool drum) { (void)p; (void)drum; return 2; }
struct MusicPlayback *MusicPlayback_PreviewFile(uint64_t id, enum MusicFormat format, struct MusicSource source)
{
	(void)format;
	s_preparedSong = id;
	s_testPlay.gainDb = source.gainDb;
	return &s_testPlay;
}
static struct MusicStreamInfo s_streamInfo;
bool MusicPreview_LoopInfo(struct MusicStreamInfo *info) { *info = s_streamInfo; return info->frames != 0; }
void MusicPreview_LoopSeek(uint64_t position, struct MusicLoopPoints loop)
{
	s_streamInfo.position = position;
	s_streamInfo.loop = loop;
}
void MusicPreview_LoopPause(bool paused) { s_streamInfo.paused = paused; }
static int s_previewGain;
void MusicPreview_SetGain(int gainDb) { s_previewGain = gainDb; }
bool MusicPreview_Play(struct MusicPlayback *p) { s_previewGain = p->gainDb; s_libraryPreviews++; return true; }
void MusicPlayback_Free(struct MusicPlayback *p) { (void)p; }
#include <game/230/custom-content/MM_CustomContent.c>

int NativeFileDialog_OpenImage(void) { return 0; }
bool NativeTrackPreview_StartCapture(const struct NativeTrackMetadata *track) { (void)track; return false; }
enum NativeTrackPreviewCapture NativeTrackPreview_PollCapture(void) { return NATIVE_TRACK_PREVIEW_CAPTURE_IDLE; }
void NativeTrackPreview_CancelCapture(void) {}
bool NativeTrackPreview_StartAcquire(const struct NativeTrackMetadata *track) { (void)track; return false; }
int NativeTrackPreview_Exists(const struct NativeTrackMetadata *track) { (void)track; return 1; }
#include <platform/native_rom_library.h>

static enum NativeFolderDialogResult s_dialogResult = NATIVE_FOLDER_DIALOG_CANCELLED;
static enum NativeRomImportResult s_importResult;
static struct NativeRomFile s_romFiles[NATIVE_DISC_IMAGE_COUNT];
enum NativeFolderDialogResult NativeFolderDialog_Result(void) { return s_dialogResult; }
int NativeFileDialog_OpenRom(void) { return 1; }
const char *NativeRom_Title(enum NativeDiscImageId id)
{
	if (id == NATIVE_DISC_IMAGE_BASE) { return "BASE"; }
	return id == NATIVE_DISC_IMAGE_EUROPE ? "PAL" : "Crash 2";
}
const char *NativeRom_Filename(const struct NativeRomFile *file) { return file->path; }
bool NativeRom_Scan(struct NativeRomCatalog *catalog, const char *assets)
{
	(void)assets;
	*catalog = (struct NativeRomCatalog){0};
	return true;
}
const struct NativeRomFile *NativeRomLibrary_Get(enum NativeDiscImageId id) { return &s_romFiles[id]; }
static enum NativeDiscImageId s_installedId = NATIVE_DISC_IMAGE_EUROPE;
static enum MusicDiscImport s_importMode;
enum NativeDiscImageId NativeRomImport_InstalledId(void) { return s_installedId; }
enum MusicJobResult MusicJob_ImportDisc(const struct NativeRomFile *rom, enum MusicDiscImport mode)
{
	s_importMode = mode;
	return rom == &s_romFiles[NATIVE_DISC_IMAGE_CRASH2_US] ? MUSIC_WORKING : MUSIC_CANCELLED;
}
bool NativeRomLibrary_RestartRequired(void) { return s_restartRequired; }
enum NativeRomImportResult NativeRomLibrary_Poll(void)
{
	if (s_importResult == ROM_IMPORT_ADDED && s_installedId == NATIVE_DISC_IMAGE_EUROPE) { s_europeTextAvailable = true; }
	return s_importResult;
}
bool NativeRomImport_Begin(const char *assets, const char *path, enum NativeRomImportScope scope)
{
	(void)assets;
	(void)path;
	return scope == ROM_IMPORT_ANY;
}
void NativeRomImport_Confirm(void) { s_importResult = ROM_IMPORT_ADDED; }
void NativeRomImport_Cancel(void) { s_importResult = ROM_IMPORT_CANCELLED; }
const char *NativeFolderDialog_Path(void) { return ""; }
int NativeTrackPreview_Import(const struct NativeTrackMetadata *track, const char *source)
{
	(void)track;
	(void)source;
	return 0;
}
static int s_minimapGenerations, s_minimapChoice = -1;
void MM_TrackMinimap_LoadWindow(const struct NativeTrackMetadata *track) { (void)track; }
void MM_TrackMinimap_DrawWindow(const RECT *window) { (void)window; }
bool VehPhysForce_IsSlowTerrainType(u32 terrainType) { (void)terrainType; return false; }
bool NativeTrackMinimap_GenerateTrack(const struct NativeTrackMetadata *track, NativeTrackMinimapSlowTerrain isSlow)
{
	(void)track; (void)isSlow;
	s_minimapGenerations++;
	return true;
}
bool NativeTrackMinimap_Load(const struct NativeTrackMetadata *track, enum NativeTrackMapChoice choice, struct NativeTrackMap *map)
{
	(void)track; (void)choice; (void)map;
	return false;
}
int NativeTrackLibrary_SetMinimap(const struct NativeTrackMetadata *track, int choice)
{
	(void)track;
	s_minimapChoice = choice;
	return 1;
}
static int s_previewWindowLoads;
void MM_TrackPreview_LoadWindow(const struct NativeTrackMetadata *track) { (void)track; s_previewWindowLoads++; }
void MM_TrackPreview_DrawWindow(const RECT *window)
{
	(void)window;
}
#include <game/230/custom-characters/MM_CustomCharacters.c>
#include <game/230/config/MM_ProfileMenu.c>
#include <game/230/config/MM_ConfigMenu.c>
#include <game/230/MM_AudioConfig.c>
#undef NativeConfig_Save
#include <game/UI/UI_VolumeSlider.c>
#include <game/RaceConfig.c>
int AdventureSession_CupHub(void) { return GEM_STONE_VALLEY; }
#include <game/MAIN/MainFreeze.c>

// The menu has no public page/scroll accessor; inspect those internals only to
// distinguish staying at the section list from accidentally reopening a page.

static void ConfigMenuTest_Save(void) { s_configSaves++; }
void LANG_Refresh(int slot) { s_textCatalogReloaded = slot; }
const char *NativeAssets_GetBaseDir(void)
{
	CtrTest_Bail("menu tests must not access configuration files");
	return NULL;
}
const char *NativeAssets_GetAssetDir(void) { return "fixture-assets"; }
int NativeTrackLibrary_Music(const struct NativeTrackMetadata *track) { (void)track; return s_savedMusic; }
int NativeTrackLibrary_AllowsDetectedMode(const struct NativeTrackMetadata *track, unsigned int mode)
{ return track != NULL && track->detectionKnown && (track->detectedModes & mode) != 0; }
unsigned int NativeTrackLibrary_RelicTime(const struct NativeTrackMetadata *track, int tier) { (void)track; return 12000 + tier * 3000; }
void NativeTrackLibrary_FormatRelicTime(unsigned int time, char *text, size_t size) { snprintf(text, size, "%u:%02u:%02u", time / 6000 % 100, time / 100 % 60, time % 100); }
int NativeTrackLibrary_ParseRelicTime(const char *text, unsigned int *time) { (void)text; (void)time; return 1; }
int NativeTrackLibrary_SetRelicTime(const struct NativeTrackMetadata *track, int tier, const char *text) { (void)track; (void)tier; (void)text; return 1; }
int NativeTrackLibrary_SetDetails(const struct NativeTrackMetadata *track, const char *title, const char *author)
{ (void)track; snprintf(s_savedTitle, sizeof(s_savedTitle), "%s", title); snprintf(s_savedAuthor, sizeof(s_savedAuthor), "%s", author); return 1; }
int NativeTrackLibrary_SetMusic(const struct NativeTrackMetadata *track, int retail, int custom)
{ (void)track; (void)custom; s_savedMusic = retail; return 1; }
int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track)
{ return track != NULL && (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_ON || (track->trackRomLodOverride == NATIVE_TRACK_ROM_LOD_AUTO && track->trackRomLodDetected)); }
int NativeTrackLibrary_SetTrackRomLod(const struct NativeTrackMetadata *track, int mode)
{ (void)track; (void)mode; return 1; }
int NativeTrackRegistry_Find(const struct NativeTrackRegistry *registry, const char *identity, int *level)
{ (void)registry; (void)identity; if (level != NULL) { *level = NATIVE_TRACK_CUSTOM_ID_BASE; } return 1; }
int NativeTextEdit_BeginForGame(const char *initial, size_t maxBytes) { (void)initial; (void)maxBytes; s_editResult = NATIVE_TEXT_EDIT_ACTIVE; return 1; }
void NativeTextEdit_LimitCharacters(size_t maxCharacters) { s_editCharacterLimit = maxCharacters; }
enum NativeTextEditResult NativeTextEdit_Result(void) { return s_editResult; }
const char *NativeTextEdit_Value(void) { return s_editValue; }
void NativeTextEdit_Close(void) {}
void MusicPreview_Request(int retail, const struct NativeTrackMetadata *track) { s_previewRetail = retail; s_previewTrack = track; s_musicPreviewRequests++; }
void MusicPreview_Restore(void) { s_musicPreviewRestores++; }
int NativeTrackLibrary_Delete(const struct NativeTrackMetadata *track, const char *directory)
{
	(void)track; (void)directory;
	return s_trackDeleteSuccess;
}
int NativeTrackLibrary_Refresh(const char *directory, struct NativeTrackScanResult *result)
{
	if (strcmp(directory, "fixture-assets/tracks") != 0) { CtrTest_Bail("unexpected track refresh path"); }
	s_trackRefreshCalls++;
	if (s_trackRefreshSuccess && result != NULL)
	{
		result->installed = 2;
		result->rejected = 1;
		s_trackFixtureCount = 2;
	}
	return s_trackRefreshSuccess;
}
int NativeTrackLibrary_Reload(struct NativeTrackRegistry *registry, const struct NativeTrackMetadata *track) { (void)registry; (void)track; return 1; }
void NativeControls_Save(void) { s_controlsSaves++; }
int NativeLanguageDisc_HasText(int slot) { return s_europeTextAvailable && slot == 5; }
int NativeLanguageDisc_HasAnyText(void) { return s_europeTextAvailable; }
enum NativeTextExportResult NativeTextExport_Active(int slot, NativeTextExport_GetString getString)
{ (void)slot; (void)getString; s_textExportCalls++; return NATIVE_TEXT_EXPORT_OK; }
static bool s_customLanguageAvailable;
int NativeTextRuntime_HasText(int slot) { return s_customLanguageAvailable && slot == NATIVE_TEXT_CUSTOM_FIRST; }
int NativeTextRuntime_LanguageCount(void) { return s_customLanguageAvailable ? 7 : 6; }
int NativeTextRuntime_LanguageAt(int index)
{
	static const int slots[] = {1, 3, 4, 5, 6, 7, NATIVE_TEXT_CUSTOM_FIRST};
	return index >= 0 && index < NativeTextRuntime_LanguageCount() ? slots[index] : -1;
}
const char *NativeTextRuntime_LanguageId(int slot)
{
	switch (slot)
	{
	case 1: return "en";
	case 3: return "fr";
	case 4: return "de";
	case 5: return "it";
	case 6: return "es";
	case 7: return "nl";
	case NATIVE_TEXT_CUSTOM_FIRST: return "pt";
	default: return NULL;
	}
}
int NativeTextRuntime_LanguageSlot(const char *id)
{
	for (int i = 0; i < NativeTextRuntime_LanguageCount(); i++)
	{
		int slot = NativeTextRuntime_LanguageAt(i);
		if (strcmp(id, NativeTextRuntime_LanguageId(slot)) == 0) { return slot; }
	}
	return -1;
}
const char *NativeTextRuntime_LanguageSelfName(int slot)
{
	if (slot == NATIVE_LANGUAGE_FRENCH) { return "FRANCAIS"; }
	return slot == NATIVE_TEXT_CUSTOM_FIRST ? "PORTUGUES" : NULL;
}
int NativeLanguageDisc_HasVoice(int slot) { return s_europeTextAvailable && slot == 4; }
const char *LOAD_LanguageSelfName(int slot)
{
	switch (slot)
	{
	case NATIVE_LANGUAGE_ENGLISH: return "English";
	case NATIVE_LANGUAGE_FRENCH: return "DISC FRENCH";
	case NATIVE_LANGUAGE_GERMAN: return "DISC GERMAN";
	case NATIVE_LANGUAGE_ITALIAN: return "DISC ITALIAN";
	default: return NULL;
	}
}
int LOAD_ApplyLanguage(int slot) { s_languageApplied = slot; return 1; }
void NativeAudio_RefreshVoiceLanguage(void) { s_voiceRefreshed++; }
void GhostTape_Destroy(void) {}
void MainRaceTrack_RequestLoad(s16 level) { (void)level; }
b32 RaceFlag_IsFullyOnScreen(void) { return false; }
b32 RaceFlag_IsFullyOffScreen(void) { return true; }
void RaceFlag_BeginTransition(s32 direction) { (void)direction; }
void ElimBG_Activate(struct GameTracker *tracker) { (void)tracker; }
void ElimBG_Deactivate(struct GameTracker *tracker) { (void)tracker; s_backgroundDeactivations++; }
void MainFrame_TogglePauseAudio(b32 paused) { s_unpauses += !paused; }
bool PushBuffer_RefreshSplitScreen(struct GameTracker *game)
{
	CTR_TEST_CHECK(!(game->gameMode1 & PAUSE_ALL), "layout is checked after unpausing");
	s_layoutChecks++;
	return s_layoutChanged;
}
void UI_INSTANCE_RefreshSplitScreen(struct GameTracker *game)
{
	CTR_TEST_CHECK(game == &s_tracker, "refresh the resumed game's HUD");
	s_layoutRefreshes++;
}
void RenderHistory_CameraCut(void) { s_cameraCuts++; }
void RECTMENU_Show(struct RectMenu *menu) { sdata->ptrDesiredMenu = menu; }
void RECTMENU_Hide(struct RectMenu *menu) { (void)menu; }
b32 LOAD_IsOpen_AdvHub(void) { return s_hubLoaded; }
void AH_Pause_Destroy(void) { s_hubDestroys++; }
void AH_Pause_Update(void) { s_hubUpdates++; }
b32 VehPickupItem_MaskBoolGoodGuy(struct Driver *driver) { (void)driver; return true; }
void MM_ChaosConfig_OpenReadOnly(struct RectMenu *menu) { s_chaosCaller = menu; }
void NativeControls_CancelCapture(void) { s_capturing = false; }
s32 howl_VolumeGet(s32 type) { return s_volumes[type]; }
void howl_VolumeSet(s32 type, u8 volume) { s_volumes[type] = volume; }
s32 howl_ModeGet(void) { return s_stereo; }
void howl_ModeSet(s32 mode) { s_stereo = mode; }
void OptionsMenu_TestSound(s32 row, b32 playing)
{
	s_previewRow = row;
	s_previewPlaying = playing;
}
void MM_MenuProc_Controls(struct RectMenu *menu) { (void)menu; }
static enum ContentImportSource s_importSource;
void MM_ContentImport_Open(enum ContentImportSource source) { s_trackImportOpened++; s_importSource = source; }
static int s_adventuresOpened;
struct RectMenu *MM_AdventureLibrary_Manage(struct RectMenu *returnMenu) { s_adventuresOpened++; return returnMenu; }
void MM_ContentImport_Reset(void) {}
static struct NativeCharacterMetadata s_characterFixture;
static struct NativeCharacterMetadata s_characterChild;
static bool s_characterInstalled;
static bool s_characterChildInstalled;
static int s_characterIconDraws;
static u32 *s_characterIconOT;
static int s_characterFrameDraws;
static size_t s_modelChoices;
static int s_modelPrepares;
const char *UI_EngineStats_ClassName(int engine) { (void)engine; return "ENGINE"; }
size_t NativeCharacterLibrary_Count(void) { return (s_characterInstalled ? 1 : 0) + (s_characterChildInstalled ? 1 : 0); }
const struct NativeCharacterMetadata *NativeCharacterLibrary_Get(size_t index)
{
	if (s_characterInstalled && index-- == 0) { return &s_characterFixture; }
	return s_characterChildInstalled && index == 0 ? &s_characterChild : NULL;
}
const struct NativeCharacterMetadata *NativeCharacterLibrary_Find(const char *identity)
{
	if (identity == NULL) { return NULL; }
	if (s_characterInstalled && strcmp(identity, s_characterFixture.identity) == 0) { return &s_characterFixture; }
	return s_characterChildInstalled && strcmp(identity, s_characterChild.identity) == 0 ? &s_characterChild : NULL;
}
size_t NativeCharacterLibrary_IndexOf(const struct NativeCharacterMetadata *entry) { (void)entry; return 0; }
void NativeCharacterLibrary_PrepareActive(int (*resolveBase)(const char *)) { (void)resolveBase; }
bool NativeCharacterLibrary_SkinParent(const struct NativeCharacterMetadata *entry, int *retailID, const struct NativeCharacterMetadata **parent)
{
	(void)entry; (void)retailID; (void)parent;
	return false;
}
size_t NativeCharacterLibrary_ActiveCount(void) { return s_characterInstalled && s_characterFixture.active ? 1 : 0; }
const struct NativeCharacterMetadata *NativeCharacterLibrary_GetActive(size_t index) { return NativeCharacterLibrary_Get(index); }
int NativeCharacterLibrary_SetActive(const struct NativeCharacterMetadata *entry, bool active) { (void)entry; s_characterFixture.active = active; return 1; }
int NativeCharacterLibrary_Save(const struct NativeCharacterMetadata *entry) { s_characterFixture = *entry; return 1; }
int NativeCharacterLibrary_SetModel(const struct NativeCharacterMetadata *entry, int detail, const char *relative) { (void)entry; (void)detail; (void)relative; return 1; }
int NativeCharacterLibrary_SetAnimation(const struct NativeCharacterMetadata *entry, int animation, int source) { (void)entry; (void)animation; (void)source; return 1; }
int NativeCharacterLibrary_SetVoices(const struct NativeCharacterMetadata *entry, int source, bool muteMissing) { (void)entry; (void)source; (void)muteMissing; return 1; }
const char *NativeCharacterLibrary_GetVoicePath(const char *directory, int index, int xa) { (void)directory; (void)index; (void)xa; return NULL; }
const char *NativeCharacterLibrary_VoicePath(const struct NativeCharacterMetadata *entry, int index, bool xa)
{
	const char *path = xa ? entry->xaVoices[index] : entry->shortVoices[index];
	return path[0] != '\0' ? path : NULL;
}
void CDSYS_XAPauseForce(void) {}
int CDSYS_XAPlay(int category, int voice) { (void)category; (void)voice; return 1; }
const char *NativeCharacterLibrary_ModelPath(const struct NativeCharacterMetadata *entry, int detail)
{
	return detail >= 0 && detail < NATIVE_CHARACTER_MODEL_DETAILS && entry->models[detail][0] != '\0' ? entry->models[detail] : NULL;
}
struct NativeCharacterModels *NativeCharacterLibrary_ScanModels(const struct NativeCharacterMetadata *entry) { return (struct NativeCharacterModels *)entry; }
size_t NativeCharacterModels_Count(const struct NativeCharacterModels *models) { (void)models; return s_modelChoices; }
const char *NativeCharacterModels_Get(const struct NativeCharacterModels *models, size_t index) { (void)models; return index < s_modelChoices ? (index == 0 ? "models/hi.ctr" : "models/med.ctr") : NULL; }
bool NativeCharacterModels_IsPodium(const struct NativeCharacterModels *models, size_t index) { (void)models; (void)index; return false; }
void NativeCharacterModels_Free(struct NativeCharacterModels *models) { (void)models; }
int NativeCharacterLibrary_Delete(const struct NativeCharacterMetadata *entry) { (void)entry; s_characterInstalled = false; return 1; }
void LOAD_PrepareCharacterIcons(void) {}
int NativeCharacterLibrary_RefreshAssets(void) { s_characterRefreshCalls++; return 1; }
void LOAD_RefreshCharacterIcons(void) { s_characterIconRefreshes++; }
struct Icon *LOAD_GetCharacterIcon(struct CharacterReference reference) { (void)reference; static struct Icon icon; return &icon; }
struct Model *LOAD_GetCharacterModelCandidate(int baseID, const char *path, const unsigned char *animations)
{
	(void)baseID; (void)path; (void)animations; s_modelPrepares++; return NULL;
}
int NativeCharacterModel_AnimationCount(const char *path) { (void)path; return 0; }
void LOAD_ReleaseCharacterModelCandidate(void) {}
void MM_Characters_ClosePreview(void) {}
static int s_previewOutlets, s_previewOutlet, s_previewFlames, s_previewFlame;
void VehTurbo_ClearPreview(struct Turbo *preview)
{
	(void)preview;
	s_previewFlames = 0;
}
void VehTurbo_PreviewFlames(struct Turbo *preview, struct Driver *driver, const struct VehExhaustLayout *layout, int cameraID, int outlet)
{
	(void)preview;
	CTR_TEST_CHECK(cameraID == MM_CHARACTER_PREVIEW_PLAYER && driver == s_tracker.drivers[cameraID], "flames target the preview");
	s_previewFlame = outlet;
	s_previewFlames = outlet == VEH_EXHAUST_ALL ? VehExhaust_Count(layout) : 1;
}
void VehEmitter_PreviewExhaust(struct Driver *driver, const struct VehExhaustLayout *layout, int cameraID, int outlet)
{
	CTR_TEST_CHECK(cameraID == MM_CHARACTER_PREVIEW_PLAYER && driver == s_tracker.drivers[cameraID], "smoke targets only the model preview");
	s_previewOutlet = outlet;
	s_previewOutlets = outlet == VEH_EXHAUST_ALL ? VehExhaust_Count(layout) : 1;
}
void Particle_ClearLocal(const struct Instance *owner, int cameraID)
{
	(void)owner; (void)cameraID;
	s_previewOutlets = 0;
}
static int s_previewRotation;
void MM_Characters_DrawPreview(const RECT *window, struct Model *model, bool wheels, int animation, int rotation)
{
	(void)window; (void)model; (void)wheels; (void)animation;
	s_previewRotation = rotation;
}
void RECTMENU_DrawPolyGT4(struct Icon *icon, s32 x, s32 y, struct PrimMem *prims, u32 *ot,
                         Color a, Color b, Color c, Color d, u8 blend, s16 scale)
{
	(void)icon; (void)x; (void)y; (void)prims; (void)ot; (void)a; (void)b; (void)c; (void)d; (void)blend; (void)scale;
	s_characterIconDraws++;
	s_characterIconOT = ot;
}
int MM_TrackImport_GetReview(struct TrackImportReviewView *view) { (void)view; return 0; }
int MM_ContentImport_GetCharacterReview(struct CharacterImportReviewView *view) { (void)view; return 0; }
int MM_ContentImport_Update(u32 buttons) { (void)buttons; return 0; }
const char *MM_ContentImport_Message(void) { return ""; }
const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
size_t NativeTrackRegistry_Count(const struct NativeTrackRegistry *registry) { (void)registry; return (size_t)s_trackFixtureCount; }
const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID)
{
	(void)registry; return s_trackFixtureCount && levelID == NATIVE_TRACK_CUSTOM_ID_BASE ? &s_trackFixture : NULL;
}
int NativeTrackLibrary_IsEnabled(const struct NativeTrackMetadata *track) { (void)track; return s_trackFixtureEnabled; }
int NativeTrackLibrary_SetEnabled(const struct NativeTrackMetadata *track, int enabled)
{
	(void)track;
	if (s_trackToggleFails) { return 0; }
	s_trackFixtureEnabled = enabled;
	return 1;
}
b32 MM_Controls_IsPickerOpen(void) { return s_pickerOpen; }
u32 MM_Controls_MenuTapped(void) { return (u32)sdata->gGamepads->gamepad[0].buttonsTapped; }
void MM_Controls_ResetNavigation(void)
{
	s_pickerOpen = false;
	NativeControls_CancelCapture();
}

void RECTMENU_ClearInput(void)
{
	sdata->AnyPlayerTap = 0;
	sdata->AnyPlayerHold = 0;
	memset(sdata->buttonTapPerPlayer, 0, sizeof(sdata->buttonTapPerPlayer));
	memset(sdata->buttonHeldPerPlayer, 0, sizeof(sdata->buttonHeldPerPlayer));
}

int OtherFX_Play(u32 id, int flags) { s_lastMenuSound = (int)id; (void)flags; return 0; }
s32 DecalFont_GetLineWidth(char *text, s16 font) { (void)font; return (s32)strlen(text) * 8; }
void DecalFont_DrawLineOT(char *text, s16 x, s16 y, s16 font, s16 flags, u32 *ot)
{
	(void)y; (void)font; (void)ot;
	if (strcmp(text, "Missing") == 0 && flags == GRAY) { s_missingGray = true; }
	if (strcmp(text, "pal?01.bin") == 0 && flags == RED) { s_mismatchRed = true; }
	if (s_recordProfileMarker && strcmp(text, "-") == 0) { s_profileMarkers++; }
	if (strcmp(text, "_") == 0) { s_cursorDraws++; }
	if (strcmp(text, "1 / 1") == 0) { s_trackNumberDraws++; }
	if (s_recordLanguageDraw && strcmp(text, "English") == 0 && s_languagePopupDraw == 0)
	{
		s_languagePopupDraw = ++s_languageDrawSequence;
	}
	if (s_recordLanguageDraw && strcmp(text, LANG_GetString(LNG_EXPANDED_CONFIG_AUDIO)) == 0 && s_languageUnderlyingDraw == 0)
	{
		s_languageUnderlyingDraw = ++s_languageDrawSequence;
	}
	if (strcmp(text, LANG_GetString(LNG_EXPANDED_CONFIG_SYSTEM)) == 0)
	{
		s_sectionFont = font;
	}
	if (strcmp(text, "Import") == 0 && x == FULLSCREEN_MENU_LABEL_X)
	{
		s_importRowColor = flags;
	}
	if (strcmp(text, "Characters") == 0 && x == FULLSCREEN_MENU_LABEL_X)
	{
		s_charactersRowColor = flags;
	}
	if (strcmp(text, "Modes: Unknown") == 0 && x == FULLSCREEN_MENU_LABEL_X + 12)
	{
		s_unknownModesY = y;
	}
	if (strcmp(text, "No tracks imported") == 0 && x == FULLSCREEN_MENU_LABEL_X)
	{
		s_emptyTracksY = y;
	}
	if (strcmp(text, "Modes: TT, ARC, VS, CTR, REL, CRY") == 0 && x == FULLSCREEN_MENU_LABEL_X + 12)
	{
		s_allModesY = y;
	}
	const char *details[] = {"Author: Test Author", "Modes: TT"};
	for (int i = 0; i < 2; i++)
	{
		if (strcmp(text, details[i]) == 0 && x == FULLSCREEN_MENU_LABEL_X + 12)
		{
			s_trackDetailRows[i] = y;
		}
	}
	if ((flags & JUSTIFY_CENTER) != 0)
	{
		s_centerX = x;
	}
	if (x == FULLSCREEN_MENU_LABEL_X)
	{
		s_observingRow = s_observedLabel != NULL && strcmp(text, s_observedLabel) == 0;
		s_sliderBoxCount = 0;
	}
	else if (x == FULLSCREEN_MENU_VALUE_X && s_observingRow)
	{
		s_valueDrawn = true;
		s_valueFlags = flags;
		snprintf(s_valueText, sizeof(s_valueText), "%s", text);
	}
}

void DecalFont_DrawLineScaledOT(char *text, s16 x, s16 y, s16 font, s16 flags, s32 scale, u32 *ot)
{
	(void)scale;
	DecalFont_DrawLineOT(text, x, y, font, flags, ot);
}
void RECTMENU_DrawInnerRect(RECT *rect, int inset, u32 *ot)
{
	s_promptRect = *rect;
	s_promptBoxOrder = ++s_drawOrder;
	(void)inset; (void)ot;
}
void RECTMENU_DrawOuterRect_Edge(RECT *rect, const Color *color, u32 flags, u32 *ot)
{
	(void)rect; (void)color; (void)flags; (void)ot;
}
void CTR_Box_DrawClearBox(const RECT *rect, const Color *color, s32 transparency, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)color; (void)transparency; (void)ot; (void)prims;
}
void RECTMENU_DrawFullRect(struct RectMenu *menu, RECT *rect)
{
	s_characterFrameDraws++;
	s_frameOrder = ++s_drawOrder;
	s_frameDrawStyle = menu->drawStyle;
	(void)rect;
}

void CTR_Box_DrawGradientBox(RECT *rect, const Color *top, const Color *bottom, u32 *ot, struct PrimMem *prims)
{
	(void)rect; (void)top; (void)bottom; (void)ot; (void)prims;
}

void CTR_Box_DrawSolidBox(RECT *rect, const Color *color, u32 *ot, struct PrimMem *prims)
{
	(void)color; (void)ot; (void)prims;
	if (s_observingRow && s_sliderBoxCount++ == 0)
	{
		s_sliderMarker = *rect;
	}
}

void RECTMENU_DrawRwdTriangle(s16 *position, char *color, u32 *ot, struct PrimMem *prims)
{
	(void)color; (void)ot; (void)prims;
	if (s_observingRow)
	{
		s_sliderDrawn = true;
		memcpy(s_sliderTriangle, position, sizeof(s_sliderTriangle));
	}
}

static void SetInput(int tapped, int held)
{
	sdata->gGamepads->gamepad[0].buttonsTapped = tapped;
	sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame = held;
}

void RECTMENU_ClearInputAndTaps(void)
{
	RECTMENU_ClearInput();
	for (size_t i = 0; i < len(sdata->gGamepads->gamepad); i++)
	{
		sdata->gGamepads->gamepad[i].buttonsTapped = 0;
	}
}

static void ActivateProfileTransition(void)
{
	if (sdata->ptrDesiredMenu == &s_profileMenu ||
	    (sdata->ptrActiveMenu == &s_profileMenu && sdata->ptrDesiredMenu == &g_configMenu))
	{
		sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
		sdata->ptrDesiredMenu = NULL;
	}
}

static void UpdateMenu(void)
{
	sdata->frameCounter++;
	ActivateProfileTransition();
	struct RectMenu *menu = sdata->ptrActiveMenu;
	menu->funcPtr(menu);
}

// A button held from a released frame through the repeat delay, so its repeat is due once.
static void HoldThroughDelay(int button)
{
	SetInput(0, 0);
	UpdateMenu();
	for (int frame = 0; frame <= FULLSCREEN_MENU_HOLD_DELAY_FRAMES; frame++)
	{
		SetInput(0, button);
		UpdateMenu();
	}
}

static int NavigationRow(const char *name)
{
	const ConfigEntry *entries[CONFIG_MAX_SECTIONS];
	int count = Config_NavigationEntries(entries);
	for (int i = 0; i < count; i++)
	{
		if (strcmp(entries[i]->key, name) == 0) { return i; }
	}
	return -1;
}

static void SelectNavigation(const char *name)
{
	// A menu just opened has drawn nothing yet, so no row of it can be refused.
	s_selectedRowDisabled = false;
	ActivateProfileTransition();
	int row = NavigationRow(name);
	if (row < 0) { CtrTest_Bail("navigation entry not found"); }
	sdata->ptrActiveMenu->rowSelected = (s16)row;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
}

static void TestProfileMenu(void)
{
	CTR_TEST_SECTION("profile selection and startup errors");
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_NO_PROFILE;
	s_profileConfigResult = CONFIG_LOAD_OK;
	s_profileSelectResult = CONFIG_LOAD_OK;
	s_profileSelectCalls = 0;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller), "missing profile opens startup selection");
	CTR_TEST_CHECK(s_profileActiveRow == -1, "initial selection has no active profile marker");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_profileMenu, "startup uses the dedicated profile menu");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	s_recordProfileLabels = true;
	s_profileVanillaLabels = 0;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profileVanillaLabels > 0, "profile choice reuses the localized Vanilla label");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_ACTION && s_profileSelectCalls == 0,
	               "existing configuration prompts before applying a preset");
	s_profileCancelLabels = 0;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profileCancelLabels > 0, "profile actions reuse the localized Cancel label");
	s_recordProfileLabels = false;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profileSelectCalls == 1 && s_selectedProfile == CONFIG_PROFILE_VANILLA && !s_profileApplied,
	               "missing-values choice selects Vanilla without applying it");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_caller, "startup selection returns to the main menu");
	s_profileStartupSeen = false;
	s_profileConfigResult = CONFIG_LOAD_NOT_FOUND;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller), "fresh install opens startup selection");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_selectedProfile == CONFIG_PROFILE_EXPANDED && s_profileApplied,
	               "cancelling fresh selection applies Expanded fallback");
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_INVALID_PROFILE;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller) && s_profilePage == PROFILE_MENU_ERROR,
	               "invalid profile first shows an error");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CHOOSE, "invalid profile error offers a new selection");
	s_profileSelectResult = CONFIG_LOAD_NOT_FOUND;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_ERROR && s_profileAfterError == PROFILE_MENU_CLOSED,
	               "unavailable fallback shows an error and allows continuing");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_caller, "fallback error returns to the main menu");
	s_profileSelectResult = CONFIG_LOAD_OK;
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_PRESET_ERROR;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller) && s_profilePage == PROFILE_MENU_ERROR,
	               "startup preset failure shows an error");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_caller && !MM_ProfileMenu_OpenStartup(&s_caller),
	               "startup preset error can be dismissed without repeating");
	s_profileStartupSeen = false;
	s_profileStatus = PROFILE_STARTUP_NO_PROFILE;
	s_profileConfigResult = CONFIG_LOAD_OK;
	CTR_TEST_CHECK(MM_ProfileMenu_OpenStartup(&s_caller), "existing config opens profile choice");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	int beforeFallbackSave = s_configSaves;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_selectedProfile == CONFIG_PROFILE_EXPANDED && !s_profileApplied && s_configSaves == beforeFallbackSave,
	               "cancelling with existing config selects Expanded without overwriting settings");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_PAUSE);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	CTR_TEST_CHECK(NavigationRow("Profile") < 0, "profile selection is unavailable while paused");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SelectNavigation("Profile");
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CHOOSE, "profile selection opens from main options");
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &s_profileMenu, "manual selection opens the dedicated profile menu");
	CTR_TEST_CHECK(sdata->gGamepads->gamepad[0].buttonsTapped == 0 && sdata->AnyPlayerTap == 0,
	               "opening profile selection consumes the confirmation input");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CLOSED && sdata->ptrDesiredMenu == &g_configMenu,
	               "manual selection can be cancelled without leaving options");
	SelectNavigation("Profile");
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	s_profileChangeTextPriority = true;
	s_europeTextAvailable = true;
	s_profileEnableDeveloper = true;
	s_languageApplied = 0;
	s_voiceRefreshed = 0;
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_selectedProfile == CONFIG_PROFILE_EXPANDED && s_profileApplied,
	               "manual confirmation applies the selected preset");
	CTR_TEST_CHECK(g_config.retailTextPriority == RETAIL_TEXT_PRIORITY_ISO_EU && s_textCatalogReloaded == g_config.textLanguage,
	               "applying a preset refreshes the text priority");
	// A preset can change the visibility of the developer section.
	bool developerSectionFound = false;
	for (int i = 0; i < s_numSections; i++)
	{
		if (Config_IsSection(i, CONFIG_SECTION_DEVELOPER_HACKS)) { developerSectionFound = true; }
	}
	CTR_TEST_CHECK(developerSectionFound, "applying a preset rebuilds the config section map");
	s_profileEnableDeveloper = false;
	g_config.developerHacksEnabled = false;
	SelectNavigation("Profile");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_profileSelectResult = CONFIG_LOAD_INVALID;
	int saves = s_configSaves;
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_ERROR && s_configSaves == saves,
	               "invalid preset shows an error without saving configuration");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_profilePage == PROFILE_MENU_CHOOSE, "preset error returns to profile selection");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	s_profileSelectResult = CONFIG_LOAD_OK;
	s_profileChangeTextPriority = false;
	s_savedProfileResult = CONFIG_LOAD_OK;
	s_savedProfile = CONFIG_PROFILE_EXPANDED;
	MM_ProfileMenu_Open(&s_caller, NULL);
	CTR_TEST_CHECK(s_profileRow == 1 && s_profileActiveRow == 1, "manual selection starts on the saved profile");
	s_recordProfileMarker = true;
	s_profileMarkers = 0;
	SetInput(0, 0);
	MM_ProfileMenu_Update(&s_profileMenu);
	CTR_TEST_CHECK(s_profileMarkers == 1, "the saved profile has one dash marker");
	s_recordProfileMarker = false;
	s_savedProfileResult = CONFIG_LOAD_NOT_FOUND;
	ProfileMenu_Close();
	g_config = s_initialConfig;
	s_configSaves = 0;
}

static void TestNavigation(void)
{
	CTR_TEST_SECTION("section hierarchy");
	g_config.developerHacksEnabled = false;
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	const ConfigEntry *entries[CONFIG_MAX_SECTIONS];
	const char *roots[] = {"System", "Game", "Modifiers", CONFIG_SECTION_CUSTOM_TRACKS, CONFIG_SECTION_ROMS, "Profile"};
	int count = Config_NavigationEntries(entries);
	CTR_TEST_CHECK(count == (int)len(roots), "the main-menu root includes profile selection");
	for (int i = 0; i < count; i++)
	{
		CTR_TEST_CHECK(strcmp(entries[i]->key, roots[i]) == 0, "root sections follow the requested order");
	}
	CTR_TEST_CHECK(Config_EntryLabel(entries[0]) == LANG_GetString(LNG_EXPANDED_CONFIG_SYSTEM),
	               "the System navigation label resolves through the catalog");
	CTR_TEST_CHECK(Config_SectionLabel(CONFIG_SECTION_AUDIO) == LANG_GetString(LNG_EXPANDED_CONFIG_AUDIO),
	               "the Audio section title uses the same catalog entry as its navigation row");
	CTR_TEST_CHECK(strcmp(Config_SectionLabel("Unmigrated"), "Unmigrated") == 0,
	               "an unmigrated section retains its existing label");
	const char *groups[][8] = {
		{"System", "Video", "Graphics", "Audio", "Controls", "Language"},
		{"Game", "General", "Interface", "Race", "Multiplayer", "Adventure", "Unlocks"},
		{"Modifiers", "Vehicle", "Weapons", "Masks"},
	};
	for (size_t group = 0; group < len(groups); group++)
	{
		SelectNavigation(groups[group][0]);
		count = Config_NavigationEntries(entries);
		int expected = 0;
		while (groups[group][expected + 1] != NULL) { expected++; }
		CTR_TEST_CHECK(count == expected, "each group exposes its expected subsections");
		for (int i = 0; i < count; i++)
		{
			CTR_TEST_CHECK(strcmp(entries[i]->key, groups[group][i + 1]) == 0, "subsections follow the requested order");
		}
		SetInput(BTN_TRIANGLE, 0);
		UpdateMenu();
	}
	g_config.developerHacksEnabled = true;
	SetInput(0, 0);
	UpdateMenu();
	count = Config_NavigationEntries(entries);
	CTR_TEST_CHECK(count == 7 && strcmp(entries[6]->key, CONFIG_SECTION_DEVELOPER_HACKS) == 0,
	               "developer hacks appear at the end only when enabled");

	int section = 0;
	for (size_t i = 0; i < len(s_configNavigation); i++)
	{
		const ConfigEntry *entry = &s_configNavigation[i];
		if (entry->type == CFG_SUBSECTION || strcmp(entry->key, CONFIG_SECTION_ROMS) == 0 || strcmp(entry->key, CONFIG_SECTION_PROFILE) == 0)
		{
			continue;
		}
		CTR_TEST_CHECK(Config_IsSection(section, entry->key), "configuration sections follow menu order");
		section++;
	}
	CTR_TEST_CHECK(section == s_numSections, "each section occupies one contiguous range");
	g_config = s_initialConfig;
}

static void CheckRomLanguages(int expected)
{
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		const ConfigEntry *entry = &g_configEntries[i];
		if (Config_IsLanguageEntry(entry))
		{
			Config_OpenLanguageMenu(entry);
			CTR_TEST_CHECK_EQ(s_languageChoiceCount, expected, "language list reflects current PAL resources");
			s_languageMenuOpen = false;
		}
	}
}

static void RomMenuTest_Tick(int buttons)
{
	SetInput(buttons, 0);
	UpdateMenu();
}

static void TestRomMenu(void)
{
	CTR_TEST_SECTION("ROM manager");
	s_europeTextAvailable = false;
	s_romFiles[NATIVE_DISC_IMAGE_BASE].status = NATIVE_ROM_VERIFIED;
	strcpy(s_romFiles[NATIVE_DISC_IMAGE_BASE].path, "Base.bin");
	s_restartRequired = true;
	s_missingGray = false;
	s_lastPrompt[0] = 0;
	CheckRomLanguages(1);
	int text = g_config.textLanguage;
	int voice = g_config.voiceLanguage;
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SelectNavigation(CONFIG_SECTION_ROMS);
	CTR_TEST_CHECK(s_romMenu.page == ROM_LIST && s_romMenu.row == NATIVE_DISC_IMAGE_BASE, "base comes first");
	CTR_TEST_CHECK(s_missingGray && !strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_RESTART)),
	               "missing PAL is gray and the selected replacement base shows the restart notice");
	s_romFiles[NATIVE_DISC_IMAGE_BASE].status = NATIVE_ROM_MISMATCH;
	int prompts = s_promptDraws;
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(s_promptDraws == prompts + 2 && !strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_RESTART)),
	               "a pending modified base shows both warnings");
	s_romFiles[NATIVE_DISC_IMAGE_BASE].status = NATIVE_ROM_VERIFIED;
	s_restartRequired = false;
	s_romFiles[NATIVE_DISC_IMAGE_EUROPE].status = NATIVE_ROM_VERIFIED;
	s_romMenu.row = NATIVE_DISC_IMAGE_EUROPE;
	RomMenuTest_Tick(BTN_CROSS);
	CTR_TEST_CHECK(s_romMenu.page == ROM_LIST && !s_romMenu.message && !RomMenu_CanExtractMusic(NATIVE_DISC_IMAGE_EUROPE),
	               "PAL remains available for localization only");
	s_romFiles[NATIVE_DISC_IMAGE_EUROPE].status = NATIVE_ROM_MISSING;
	s_romFiles[NATIVE_DISC_IMAGE_CRASH1_US].status = NATIVE_ROM_MISMATCH;
	CTR_TEST_CHECK(!RomMenu_CanExtractMusic(NATIVE_DISC_IMAGE_CRASH1_US), "reject unverified Crash 1");
	s_romFiles[NATIVE_DISC_IMAGE_CRASH1_US].status = NATIVE_ROM_VERIFIED;
	CTR_TEST_CHECK(RomMenu_CanExtractMusic(NATIVE_DISC_IMAGE_CRASH1_US), "verified Crash 1 allows music extraction");
	s_romFiles[NATIVE_DISC_IMAGE_CRASH3_US].status = NATIVE_ROM_VERIFIED;
	CTR_TEST_CHECK(RomMenu_CanExtractMusic(NATIVE_DISC_IMAGE_CRASH3_US), "verified Warped allows music extraction");
	s_romFiles[NATIVE_DISC_IMAGE_CRASHBASH_US].status = NATIVE_ROM_VERIFIED;
	CTR_TEST_CHECK(RomMenu_CanExtractMusic(NATIVE_DISC_IMAGE_CRASHBASH_US), "verified Crash Bash allows music extraction");
	s_romFiles[NATIVE_DISC_IMAGE_CRASH2_US].status = NATIVE_ROM_VERIFIED;
	s_romMenu.row = NATIVE_DISC_IMAGE_CRASH2_US;
	RomMenuTest_Tick(BTN_CROSS);
	CTR_TEST_CHECK(s_romMenu.page == ROM_MUSIC && s_importMode == MUSIC_REIMPORT, "manual extraction rebuilds the catalog");
	RomMenuTest_Tick(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_romMenu.page == ROM_LIST && s_romMenu.row == NATIVE_DISC_IMAGE_CRASH2_US &&
	               !s_romMenu.message, "cancel extraction without leaving the ROM list");
	RomMenuTest_Tick(BTN_CROSS);
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(s_romMenu.message == LNG_EXPANDED_JB_DONE, "finished extraction returns to the same disc");
	s_installedId = NATIVE_DISC_IMAGE_CRASH2_US;
	s_importResult = ROM_IMPORT_ADDED;
	s_romMenu.page = ROM_WORKING;
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(s_romMenu.page == ROM_MUSIC && s_importMode == MUSIC_ON_INSTALL, "disc installation starts music import");
	RomMenuTest_Tick(0);
	s_installedId = NATIVE_DISC_IMAGE_EUROPE;
	s_romMenu.row = NATIVE_DISC_IMAGE_BASE;
	RomMenuTest_Tick(BTN_UP | BTN_CROSS);
	CTR_TEST_CHECK(s_romMenu.page == ROM_PICKER, "Add opens from main options");
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(s_romMenu.page == ROM_LIST && s_romMenu.row == ROM_ADD_ROW, "canceling the picker preserves focus");
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	RomMenuTest_Tick(BTN_CROSS);
	RomMenuTest_Tick(0);
	s_importResult = ROM_IMPORT_UNKNOWN;
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_UNKNOWN)), "unknown BIN shows an error");
	RomMenuTest_Tick(BTN_CROSS);
	RomMenuTest_Tick(0);
	s_importResult = ROM_IMPORT_CONFIRM_MISMATCH;
	RomMenuTest_Tick(0);
	RomMenuTest_Tick(BTN_CROSS);
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(s_importResult == ROM_IMPORT_CANCELLED && s_romMenu.page == ROM_LIST && !s_europeTextAvailable,
	               "default choice cancels the import without exposing languages");
	RomMenuTest_Tick(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_romMenu.page == ROM_CLOSED, "back closes only the ROM list");

	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_PAUSE);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SelectNavigation(CONFIG_SECTION_ROMS);
	RomMenuTest_Tick(BTN_UP | BTN_CROSS);
	CTR_TEST_CHECK(s_romMenu.page == ROM_PICKER, "Add at the end opens the picker from pause");
	RomMenuTest_Tick(0);
	s_restartRequired = true;
	s_importResult = ROM_IMPORT_RESTART_REQUIRED;
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_RESTART)), "new preferred base announces restart on Add");
	RomMenuTest_Tick(BTN_CROSS);
	RomMenuTest_Tick(0);
	s_importResult = ROM_IMPORT_CONFIRM_MISMATCH;
	UpdateMenu();
	CTR_TEST_CHECK(s_romMenu.page == ROM_CONFIRM && !s_romMenu.choice, "modified ROM requires opt-in");
	RomMenuTest_Tick(BTN_DOWN | BTN_CROSS);
	s_romFiles[NATIVE_DISC_IMAGE_EUROPE].status = NATIVE_ROM_MISMATCH;
	strcpy(s_romFiles[NATIVE_DISC_IMAGE_EUROPE].path, "pal~01.bin");
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(s_romMenu.message == LNG_EXPANDED_ROM_ADDED && !strcmp(s_romMenu.names[NATIVE_DISC_IMAGE_EUROPE], "pal?01.bin"),
	               "confirmed import refreshes the filename without interpreting font commands");
	CTR_TEST_CHECK(g_config.textLanguage == text && g_config.voiceLanguage == voice, "adding PAL preserves language choices");
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_ADDED)), "pending restart does not mask PAL success");
	RomMenuTest_Tick(BTN_CROSS);
	RomMenuTest_Tick(0);
	s_importResult = ROM_IMPORT_ALREADY_PRESENT;
	RomMenuTest_Tick(0);
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_EXISTS)), "pending restart does not mask duplicates");
	s_lastPrompt[0] = 0;
	s_mismatchRed = false;
	for (int row = ROM_ADD_ROW; row > NATIVE_DISC_IMAGE_EUROPE; row--)
	{
		RomMenuTest_Tick(BTN_UP);
		CTR_TEST_CHECK(s_romMenu.row == row - 1, "each registered ROM has a selectable row");
	}
	CTR_TEST_CHECK(s_mismatchRed && !strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_MISMATCH)),
	               "selected modified image has a red filename and a checksum explanation");
	RomMenuTest_Tick(BTN_UP);
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_ROM_RESTART)), "restart notice stays on the base row");
	s_restartRequired = false;
	RomMenuTest_Tick(BTN_TRIANGLE);
	CheckRomLanguages(2);
	s_dialogResult = NATIVE_FOLDER_DIALOG_CANCELLED;
}

static void MusicMenu_Tick(u32 buttons)
{
	SetInput(buttons, 0);
	UpdateMenu();
}

static void TestMusicFiles(void)
{
	struct RectMenu *menu = sdata->ptrActiveMenu;
	menu->rowSelected = CUSTOM_CONTENT_IMPORT_MUSIC_ROW;
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	s_musicNext = 1;
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicStatus == LNG_LOADING, "generic loading message while selecting music");
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicStatus == LNG_EXPANDED_CONTENT_READING_FILES, "read music files before review");
	MusicMenu_Tick(0);
	MusicMenu_Tick(0);
	MusicMenu_Tick(BTN_TRIANGLE);
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(!MusicFiles_Active() && !s_musicCommits, "back cancels the entire music review");
	int plays = s_libraryPreviews;
	s_musicNext = 1;
	MusicMenu_Tick(BTN_CROSS);
	for (int i = 0; i < 4; i++) { MusicMenu_Tick(0); }
	CTR_TEST_CHECK(s_musicFiles.page == FILES_REVIEW && s_musicFiles.count == 2 && !s_musicCommits, "stage entire selection");
	CTR_TEST_CHECK(s_libraryPreviews == plays + 1 && s_preparedSong == 40, "preview first candidate on entry");
	MusicMenu_Tick(BTN_DOWN);
	MusicMenu_Tick(BTN_DOWN);
	MusicMenu_Tick(BTN_DOWN | BTN_CROSS);
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	s_editValue = "Artist";
	MusicMenu_Tick(0);
	MusicMenu_Tick(BTN_DOWN | BTN_RIGHT);
	CTR_TEST_CHECK(s_previewGain == 1 && s_libraryPreviews == plays + 1, "live gain in review without restarting");
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP | BTN_RIGHT);
	MusicMenu_Tick(BTN_DOWN | BTN_RIGHT);
	CTR_TEST_CHECK(s_musicFiles.index == 1 && !MusicFiles_Edit()->included, "exclude second file");
	CTR_TEST_CHECK(s_libraryPreviews == plays + 2 && s_preparedSong == 41, "only changing the song restarts preview");
	MusicMenu_Tick(BTN_UP | BTN_LEFT);
	CTR_TEST_CHECK(!strcmp(MusicFiles_Edit()->author, "Artist") && !s_musicCommits, "retain author across candidates");
	CTR_TEST_CHECK(s_libraryPreviews == plays + 3 && s_preparedSong == 40 && s_previewGain == 1, "restore previous candidate gain");
	s_previewBusy = true;
	MusicMenu_Tick(BTN_UP | BTN_CROSS);
	CTR_TEST_CHECK(s_musicStatus == LNG_EXPANDED_CONTENT_INSTALLING, "confirmation uses shared installation message");
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_RELEASE && !s_musicCommits, "wait for preview to release the file");
	s_previewBusy = false;
	MusicMenu_Tick(0);
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_RESULT && s_musicCommits == 1, "publish only included songs");
	MusicMenu_Tick(BTN_CROSS);
	CTR_TEST_CHECK(!MusicFiles_Active() && s_musicCommits == 1 && menu->rowSelected == CUSTOM_CONTENT_IMPORT_MUSIC_ROW,
	               "skip the second file and return to Import");
	MusicMenu_Tick(BTN_TRIANGLE);
	menu->rowSelected = 0;
	MusicMenu_Tick(BTN_CROSS);
	menu->rowSelected = CUSTOM_CONTENT_MANAGE_MUSIC;
	s_musicFixture = true;
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_LIST && s_musicFiles.count == 1, "only standalone music files are manageable");
	plays = s_libraryPreviews;
	MusicMenu_Tick(BTN_CROSS);
	CTR_TEST_CHECK(s_libraryPreviews == plays + 1 && s_preparedSong == 41, "preview installed song on opening details");
	MusicMenu_Tick(BTN_CROSS);
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	s_editValue = "Renamed song";
	MusicMenu_Tick(0);
	MusicMenu_Tick(BTN_DOWN | BTN_CROSS);
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	s_editValue = "Composer";
	MusicMenu_Tick(0);
	MusicMenu_Tick(BTN_DOWN | BTN_LEFT);
	CTR_TEST_CHECK(s_previewGain == -1 && s_libraryPreviews == plays + 1, "adjust installed music in place");
	s_streamInfo = (struct MusicStreamInfo){.frames = 100000, .position = 20000, .rate = 10000};
	MusicMenu_Tick(BTN_DOWN);
	MusicMenu_Tick(BTN_DOWN);
	s_delayPreview = true;
	MusicMenu_Tick(BTN_CROSS);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_LOOP_WAIT, "wait for the selected preview");
	s_delayPreview = false;
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_LOOP_EDITOR, "open loop editor for WAV");
	MusicMenu_Tick(BTN_SQUARE);
	MusicMenu_Tick(BTN_DOWN | BTN_CROSS);
	MusicMenu_Tick(BTN_R2);
	MusicMenu_Tick(BTN_DOWN | BTN_LEFT);
	CTR_TEST_CHECK(s_streamInfo.paused && s_musicFiles.points.start == 20001 && s_musicFiles.points.end == 99900,
	               "capture paused position and nudge endpoints");
	MusicMenu_Tick(BTN_DOWN);
	MusicMenu_Tick(BTN_DOWN | BTN_CROSS);
	CTR_TEST_CHECK(!s_streamInfo.paused && s_streamInfo.position == 49900 && s_streamInfo.loop.start == 20001,
	               "test plays through the seam from five seconds before the end");
	MusicMenu_Tick(BTN_TRIANGLE);
	CTR_TEST_CHECK(!MusicFiles_Edit()->loop.end && !s_streamInfo.loop.end, "cancel restores the prior loop");
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(BTN_DOWN | BTN_CROSS);
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP | BTN_CROSS);
	CTR_TEST_CHECK(MusicFiles_Edit()->loop.start == 49900 && s_streamInfo.loop.end == 100000, "confirm stages the custom range");
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_SQUARE);
	CTR_TEST_CHECK(s_previewGain == 0, "reset gain to unity");
	MusicMenu_Tick(BTN_LEFT);
	MusicMenu_Tick(BTN_UP);
	CTR_TEST_CHECK(!s_musicRenames, "edits remain pending until Save");
	s_failSave = true;
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP | BTN_CROSS);
	MusicMenu_Tick(0);
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_DETAIL && s_musicFiles.preview && s_libraryPreviews == plays + 2,
	               "failed save restores preview without losing pending edits");
	s_failSave = false;
	plays++;
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(0);
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicRenames == 1 && s_musicFiles.page == FILES_LIST, "save name and author together");
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(BTN_UP);
	MusicMenu_Tick(BTN_UP | BTN_CROSS);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_DELETE && s_musicFiles.used && s_musicStatus == LNG_EXPANDED_TRACKS_DELETE_PROMPT,
	               "warn about assignments with the shared delete confirmation");
	MusicMenu_Tick(BTN_TRIANGLE);
	CTR_TEST_CHECK(!s_musicDeletes && s_musicFiles.page == FILES_DETAIL && s_libraryPreviews == plays + 2,
	               "back keeps the song and its preview");
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(BTN_CROSS);
	MusicMenu_Tick(0);
	s_musicFixture = false;
	MusicMenu_Tick(0);
	CTR_TEST_CHECK(s_musicDeletes == 1 && !s_musicFiles.count, "confirmed deletion refreshes the list");
	MusicMenu_Tick(BTN_TRIANGLE);
	MusicMenu_Tick(BTN_TRIANGLE);
	menu->rowSelected = 1;
	MusicMenu_Tick(BTN_CROSS);
	s_dialogResult = NATIVE_FOLDER_DIALOG_CANCELLED;
}

static void TestTrackImportMenu(void)
{
	CTR_TEST_SECTION("track import entry");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	int customTracksSection = NavigationRow(CONFIG_SECTION_CUSTOM_TRACKS);
	CTR_TEST_CHECK(customTracksSection >= 0, "Custom Content is registered in the section table");
	sdata->ptrActiveMenu->rowSelected = (s16)customTracksSection;
	s_trackImportOpened = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && s_trackImportOpened == 0 && s_currentSection == -1,
	               "the Options entry opens the custom content manager");
	s_trackFixtureCount = 1;
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 0,
	               "Manage opens the content type submenu with Tracks selected");
	sdata->ptrActiveMenu->rowSelected = 1;
	s_lastMenuSound = -1;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_charactersRowColor == ORANGE, "Characters is an enabled Manage row");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_CHARACTERS && s_customCharactersPage == CUSTOM_CHARACTERS_LIST && s_customCharactersEditable &&
	               s_lastMenuSound == 1,
	               "Characters opens character management with editing allowed from the main menu");
	MM_CustomCharacters_ResetNavigation();
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 1,
	               "closing character management returns to its Manage row");
	sdata->ptrActiveMenu->rowSelected = CUSTOM_CONTENT_MANAGE_ADVENTURES;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_adventuresOpened == 1 && s_customContentPage == CUSTOM_CONTENT_MANAGE, "Adventures opens the library, which comes back here");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && sdata->ptrActiveMenu->rowSelected == 0,
	               "back from Manage restores the root Manage row");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 0,
	               "reopening Manage selects Tracks first");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE, "Tracks opens the installed track list");
	CTR_TEST_CHECK(s_lastMenuSound == 1, "opening the list plays the confirm sound");
	memset(s_trackDetailRows, 0, sizeof(s_trackDetailRows));
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackDetailRows[0] > 0 && s_trackDetailRows[1] > s_trackDetailRows[0] && s_trackDetailRows[1] < SCREEN_HEIGHT,
	               "the mode summary appears on one row below the author");
	s_trackFixture.detectionKnown = 0;
	UpdateMenu();
	CTR_TEST_CHECK(s_unknownModesY == s_trackDetailRows[1], "unrecognized track modes are shown as Unknown on the same row");
	s_trackFixture.detectionKnown = 1;
	s_trackFixture.detectedModes = NATIVE_TRACK_DETECTED_TIME_TRIAL | NATIVE_TRACK_DETECTED_VS | NATIVE_TRACK_DETECTED_ARCADE |
	                               NATIVE_TRACK_DETECTED_RELIC | NATIVE_TRACK_DETECTED_CTR | NATIVE_TRACK_DETECTED_CRYSTAL;
	s_allModesY = 0;
	UpdateMenu();
	CTR_TEST_CHECK(s_allModesY == s_trackDetailRows[1], "all detected modes fit on the same visible row");
	s_trackFixture.detectedModes = NATIVE_TRACK_DETECTED_TIME_TRIAL;
	s_trackToggleFails = true;
	s_lastPrompt[0] = 0;
	SetInput(BTN_RIGHT, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackFixtureEnabled && !strcmp(s_lastPrompt, LANG_GetString(LNG_EXPANDED_TRACKS_STATUS_FAILED)),
	               "a failed toggle leaves the track enabled and shows the error in the list");
	s_trackToggleFails = false;
	int promptsBeforeRetry = s_promptDraws;
	SetInput(BTN_RIGHT, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE && !s_trackFixtureEnabled && s_promptDraws == promptsBeforeRetry,
	               "Right disables the highlighted track and clears the error after retry");
	SetInput(0, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(!s_trackFixtureEnabled, "holding Right does not toggle the track again");
	SetInput(BTN_LEFT, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE && s_trackFixtureEnabled,
	               "Left on the track list enables the highlighted track again");
	s_trackFixture.musicPath = "fixture.sca";
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS | BTN_RIGHT, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_DETAIL && s_trackFixtureEnabled, "confirm takes priority over Right without changing the track");
	CTR_TEST_CHECK(s_lastMenuSound == 1, "opening track details uses the shared confirmation sound");
	CTR_TEST_CHECK(s_musicPreviewRequests == 1 && s_previewRetail == -1 && s_previewTrack == &s_trackFixture,
	               "opening track details previews the selected custom music");
	s_trackFixture.musicPath = NULL;
	s_trackNumberDraws = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!s_trackFixtureEnabled, "confirm disables the selected track");
	CTR_TEST_CHECK(s_trackNumberDraws == 0, "installed track details omit the track counter");
	SetInput(BTN_CIRCLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackFixtureEnabled, "confirm re-enables the selected track");
	sdata->ptrActiveMenu->rowSelected = TRACK_REVIEW_TITLE;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customTracksEditing, "confirm opens the track name editor");
	CTR_TEST_CHECK(s_editCharacterLimit == CONTENT_METADATA_TEXT_CHARACTERS, "installed track names are limited to 30 characters");
	s_editValue = "Renamed";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	SetInput(0, 0);
	int previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(!s_customTracksEditing && strcmp(s_savedTitle, "Renamed") == 0 && strcmp(s_savedAuthor, "Test Author") == 0,
	               "accepting the name saves it without changing the author");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "the details menu is drawn when editing finishes");
	sdata->ptrActiveMenu->rowSelected = TRACK_REVIEW_AUTHOR;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_editValue = "New Author";
	s_editResult = NATIVE_TEXT_EDIT_ACCEPTED;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(strcmp(s_savedTitle, "Test Track") == 0 && strcmp(s_savedAuthor, "New Author") == 0,
	               "accepting the author saves it without changing the name");
	sdata->ptrActiveMenu->rowSelected = TRACK_REVIEW_MUSIC_TRACK;
	SetInput(BTN_RIGHT, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_savedMusic >= 0 && s_musicPreviewRequests == 2 && s_previewRetail == s_savedMusic && s_previewTrack == NULL,
	               "changing retail music saves and previews the choice");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "the details menu is drawn when music changes");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(Juke_InEditor() && s_juke.target.track == s_trackFixture.identity && !s_juke.review,
	               "confirm the music row to assign any catalog song by stable identity");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!Juke_InEditor() && s_customContentPage == CUSTOM_TRACKS_DETAIL && s_musicPreviewRequests == 3,
	               "cancel restores the track preview without closing details");
	sdata->ptrActiveMenu->rowSelected = TRACK_DETAIL_DELETE;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_DELETE && s_musicPreviewRestores == 0,
	               "opening delete confirmation keeps the music preview playing");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_DETAIL && s_musicPreviewRestores == 0,
	               "cancelling deletion leaves the preview playing");
	s_trackRefreshCalls = 0;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE, "back returns to the track list");
	CTR_TEST_CHECK(s_musicPreviewRestores == 1, "leaving track details restores menu music");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_musicPreviewRequests == 4 && s_previewRetail == s_savedMusic && s_previewTrack == NULL,
	               "reopening track details previews the saved retail music");
	sdata->ptrActiveMenu->rowSelected = TRACK_DETAIL_DELETE;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_trackDeleteSuccess = 1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE && s_musicPreviewRestores == 2,
	               "confirming deletion restores menu music");
	s_trackDeleteSuccess = 0;
	s_lastMenuSound = -1;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE && sdata->ptrActiveMenu->rowSelected == 0,
	               "back returns from the track list to the Tracks row in Manage");
	CTR_TEST_CHECK(s_lastMenuSound == 2, "leaving the list plays the back sound");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	sdata->ptrActiveMenu->rowSelected = 2;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackRefreshCalls == 1 && s_customContentPage == CUSTOM_CONTENT_REFRESH_RESULT && s_trackFixtureCount == 2 &&
	               strcmp(s_customContentRefreshMessage, "TRACKS: 2  REJECTED: 1") == 0,
	               "refresh scans the track directory and displays its result");
	CTR_TEST_CHECK(s_characterRefreshCalls == 1 && s_characterIconRefreshes == 1,
	               "refresh rescans the characters and reloads their portraits");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && sdata->ptrActiveMenu->rowSelected == 2,
	               "closing the refresh result returns to the refresh row");
	s_trackRefreshSuccess = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackRefreshCalls == 2 && strcmp(s_customContentRefreshMessage, "Refresh failed") == 0,
	               "a failed refresh reports the failure");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	s_trackRefreshSuccess = 1;
	s_customContentEditingEnabled = false;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackRefreshCalls == 2 && s_customContentPage == CUSTOM_CONTENT_ROOT,
	               "refresh is unavailable during a paused game");
	s_customContentEditingEnabled = true;
	sdata->ptrActiveMenu->rowSelected = 0;
	s_trackFixtureCount = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_emptyTracksY == FullScreenMenu_RowY(0, 1), "an empty library uses a normal content row");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	sdata->ptrActiveMenu->rowSelected = 1;
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_IMPORT && s_trackImportOpened == 0,
	               "Import opens the local source selection");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "opening import keeps a menu frame visible");
	CTR_TEST_CHECK(s_lastMenuSound == 1, "opening import plays the confirm sound");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_IMPORT_FOLDER && s_trackImportOpened == 0,
	               "Folder asks whether to import tracks or characters");
	SetInput(BTN_CROSS, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 1 && s_importSource == CONTENT_IMPORT_TRACK_FOLDER, "Tracks opens the track folder importer");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "opening the folder dialog keeps a menu frame visible");
	sdata->ptrActiveMenu->rowSelected = 1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 2 && s_importSource == CONTENT_IMPORT_CHARACTER_FOLDER, "Characters opens the character folder importer");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_IMPORT && sdata->ptrActiveMenu->rowSelected == 0,
	               "back from the folder choice restores the Folder row");
	sdata->ptrActiveMenu->rowSelected = 1;
	SetInput(BTN_CROSS, 0);
	previousFrame = s_frameOrder;
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 3 && s_importSource == CONTENT_IMPORT_PATCH, "Xdelta patch opens the patch importer");
	CTR_TEST_CHECK(s_frameOrder > previousFrame, "opening the patch dialog keeps a menu frame visible");
	sdata->ptrActiveMenu->rowSelected = 2;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_trackImportOpened == 4 && s_importSource == CONTENT_IMPORT_ADVENTURE_FILE, "Adventure TOML opens the adventure importer");
	TestMusicFiles();
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && sdata->ptrActiveMenu->rowSelected == 1,
	               "back restores the manager's Import row");
	s_lastMenuSound = -1;
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_CLOSED && s_lastMenuSound == 2, "leaving the manager plays the back sound");
	CTR_TEST_CHECK(sdata->ptrActiveMenu->rowSelected == customTracksSection, "leaving the manager restores the Options entry");
	MM_ConfigMenu_Open(&s_caller, CONFIG_MENU_PAUSE);
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_CLOSED, "opening Options resets custom track navigation");
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	sdata->ptrActiveMenu->rowSelected = (s16)customTracksSection;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT, "custom tracks can be opened from pause options");
	sdata->ptrActiveMenu->rowSelected = 1;
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_importRowColor == GRAY, "Import remains visible and gray during a race");
	s_lastMenuSound = -1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	SetInput(BTN_CIRCLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_ROOT && s_trackImportOpened == 4 && s_lastMenuSound == MENU_SFX_LOCKED,
	               "neither confirm button opens import during a race, and both play the locked sound");
	sdata->ptrActiveMenu->rowSelected = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_CONTENT_MANAGE, "Manage remains accessible from pause options");
	sdata->ptrActiveMenu->rowSelected = CUSTOM_CONTENT_MANAGE_ADVENTURES;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK_EQ(s_adventuresOpened, 1, "but Adventures is locked during a race");
	sdata->ptrActiveMenu->rowSelected = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_customContentPage == CUSTOM_TRACKS_AVAILABLE, "installed tracks remain accessible from pause options");
}

static void TestSession(enum ConfigMenuContext context, int mode)
{
	struct RectMenu caller = {.rowSelected = 5};
	s_tracker.gameMode1 = mode;
	s_capturing = true;
	s_pickerOpen = true;
	SetInput(BTN_CROSS, BTN_RIGHT);
	MM_ConfigMenu_Open(&caller, context);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	sdata->ptrDesiredMenu = NULL;
	CTR_TEST_CHECK(!s_capturing && !s_pickerOpen, "opening clears stale capture and picker state");
	CTR_TEST_CHECK(sdata->ptrActiveMenu->rowSelected == 0, "opening selects the first section");
	UpdateMenu();
	CTR_TEST_CHECK(s_currentSection == -1, "opening confirm does not also enter a section");
	CTR_TEST_CHECK(s_sectionFont == FONT_BIG, "section entries use the large font");
	CTR_TEST_CHECK(s_tracker.gameMode1 == mode, "opening preserves the caller's game and pause flags");
	CTR_TEST_CHECK(s_centerX == (context == CONFIG_MENU_MAIN ? FULLSCREEN_MENU_MAIN_X : FULLSCREEN_MENU_TITLE_X),
	               "the section list follows the caller's menu position");
	const int expectedStyle = (context == CONFIG_MENU_MAIN) ? FULLSCREEN_MENU_DRAW_STYLE_SHADED
	                                                       : FULLSCREEN_MENU_DRAW_STYLE_FLAT;
	CTR_TEST_CHECK(s_frameDrawStyle == expectedStyle, "the box matches the calling menu's shading");

	SelectNavigation("Game");
	CTR_TEST_CHECK(s_configGroup != NULL && strcmp(s_configGroup->key, "Game") == 0, "Game opens its subsection list");
	SetInput(0, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_centerX == (context == CONFIG_MENU_MAIN ? FULLSCREEN_MENU_MAIN_X : FULLSCREEN_MENU_TITLE_X),
	               "the subsection list follows the caller's menu position");
	int generalSection = -1;
	for (int section = 0; section < s_numSections; section++)
	{
		if (strcmp(g_configEntries[s_sectionToEntry[section]].section, "General") == 0)
		{
			generalSection = section;
		}
	}
	CTR_TEST_CHECK(generalSection >= 0, "the General section is present");
	SelectNavigation("General");
	CTR_TEST_CHECK(s_currentSection == generalSection, "confirm enters the selected section");
	// Back and confirm together must not reopen the section or edit an option.
	SetInput(BTN_TRIANGLE | BTN_CROSS, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_currentSection == -1, "back consumes simultaneous confirm when leaving a section");
	CTR_TEST_CHECK(!g_config.skipIntro, "leaving a section does not edit its option");
	CTR_TEST_CHECK(s_configSaves == 0 && s_controlsSaves == 0, "leaving a section does not close the session");

	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_configGroup == NULL && sdata->ptrActiveMenu->rowSelected == 1, "back restores the parent section row");
	s_capturing = true;
	SetInput(BTN_START | BTN_CROSS, BTN_DOWN);
	UpdateMenu();
	CTR_TEST_CHECK(sdata->ptrDesiredMenu == &caller, "closing returns to the actual caller");
	CTR_TEST_CHECK(caller.rowSelected == 5, "closing preserves the caller's selected row");
	CTR_TEST_CHECK(s_tracker.gameMode1 == mode, "closing preserves pause until the caller resumes");
	CTR_TEST_CHECK(s_configSaves == 1 && s_controlsSaves == 1, "closing saves config and controls once");
	CTR_TEST_CHECK(!s_capturing, "closing cancels capture");
	CTR_TEST_CHECK(sdata->gGamepads->gamepad[0].buttonsTapped == 0 &&
	               sdata->AnyPlayerTap == 0 && sdata->AnyPlayerHold == 0,
	               "closing consumes menu input before returning");
	CTR_TEST_CHECK(sdata->gGamepads->gamepad[0].buttonsHeldCurrFrame == BTN_DOWN,
	               "closing preserves physical held state to avoid a synthetic tap next frame");
	s_configSaves = 0;
	s_controlsSaves = 0;
}

static int EntryValue(const ConfigEntry *entry)
{
	return entry->type == CFG_BOOL ? *(bool *)entry->valuePtr : *(int *)entry->valuePtr;
}

static void OpenEntry(int index, enum ConfigMenuContext context)
{
	MM_ConfigMenu_Open(&s_caller, context);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	sdata->ptrDesiredMenu = NULL;
	const char *target = g_configEntries[index].section;
	for (size_t i = 0; i < len(s_configNavigation); i++)
	{
		if (strcmp(s_configNavigation[i].key, target) == 0 && s_configNavigation[i].section[0] != '\0')
		{
			SelectNavigation(s_configNavigation[i].section);
			break;
		}
	}
	for (int section = 0; section < s_numSections; section++)
	{
		const int first = s_sectionToEntry[section];
		if (index >= first && index < first + s_sectionCount[section])
		{
			SelectNavigation(target);
			sdata->ptrActiveMenu->rowSelected = (s16)(index - first);
			return;
		}
	}
	CtrTest_Bail("every configured option must remain reachable");
}

static void TestAvailability(void)
{
	bool foundSort = false;
	bool foundVerticalSplit = false;
	const char *const allowedKeys[] = {
		"audio", "fx_volume", "music_volume", "voice_volume", "stereo", "text", "retail_priority", "export_active_language", "controls", "custom_tracks", "skip_intro", "remember_camera", "skip_podium_ceremonies", "loading_screen", "rank_list", "show_reserves_meter",
		"skip_hints", "boss_cutscenes", "increase_draw_distance", "live_pause_background", "dithering",
		"fullscreen", "vsync", "frame_rate", "aspect_ratio", "render_scale", "smooth_scaling",
		"fxaa", "texture_filtering", "anisotropic_filtering", "renderer",
		"allow_oxide_station", "allow_race_tracks_in_battle",
		"extended", "vertical_split_screen_2p", "bot_selection_mode", "mode",
		"expanded_options", "autosave", "save_anywhere", "all_characters", "nitros_oxide", "cup_difficulties", "turbo_track", "all_battle_arenas",
		"disable_split_screen_lod",
	};
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		const ConfigEntry *entry = &g_configEntries[i];
		CTR_TEST_CHECK(entry->lngKey >= LNG_EXPANDED_STRING_BASE && entry->lngKey < LNG_EXPANDED_STRING_END,
		               "every configuration entry has a catalog label");
		if (!strcmp(entry->key, "character_sort_order"))
		{
			foundSort = true;
			CTR_TEST_CHECK(!strcmp(entry->section, CONFIG_SECTION_INTERFACE) &&
			               entry->valuePtr == &g_config.characterSortOrder && entry->numEnumValues == CHARACTER_SORT_COUNT,
			               "character sort is the shared Interface option");
			int value = CHARACTER_SORT_DEFAULT;
			NativeConfig_ParseValue(entry, "999", &value, CONFIG_PARSE_COMPATIBLE, NULL);
			CTR_TEST_CHECK(value == CHARACTER_SORT_DEFAULT, "invalid sort cannot index beyond menu choices");
			for (int order = 0; order < CHARACTER_SORT_COUNT; order++)
			{
				const char *name = NativeConfig_EnumName(entry, order);
				CTR_TEST_CHECK(name && NativeConfig_ParseValue(entry, name, &value, CONFIG_PARSE_STRICT, NULL) &&
				               value == order, "character order round trips through its stable INI name");
			}
		}
		if (!strcmp(entry->key, "vertical_split_screen_2p"))
		{
			foundVerticalSplit = !strcmp(entry->section, CONFIG_SECTION_MULTIPLAYER) &&
			                     entry->type == CFG_BOOL && entry->valuePtr == &g_config.verticalSplitScreen2P;
		}
		bool allowed = strcmp(entry->section, CONFIG_SECTION_DEVELOPER_HACKS) == 0;
		for (int k = 0; k < (int)len(allowedKeys); k++)
		{
			allowed |= strcmp(entry->key, allowedKeys[k]) == 0;
		}
		CTR_TEST_CHECK(entry->availableDuringPause == allowed, entry->key);
	}
	CTR_TEST_CHECK(foundSort, "character sorting is available in Config");
	CTR_TEST_CHECK(foundVerticalSplit, "vertical 2P is a Multiplayer toggle");
}

static void TestEditing(enum ConfigMenuContext context)
{
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		const ConfigEntry *entry = &g_configEntries[i];
		if (entry->type == CFG_ACTION || entry->valuePtr == &g_config.developerHacksEnabled || strcmp(entry->section, CONFIG_SECTION_LANGUAGE) == 0 ||
		    strcmp(entry->section, CONFIG_SECTION_AUDIO) == 0)
		{
			continue;
		}
		g_config = s_initialConfig;
		g_config.developerHacksEnabled = true;
		g_config.characterSelectionTools = true;
		// Non-default values prove disabled rows display the current value, not a placeholder.
		char expectedBuffer[64];
		const char *expectedText;
		if (entry->type == CFG_BOOL)
		{
			*(bool *)entry->valuePtr = true;
			expectedText = LANG_GetString(LNG_EXPANDED_ON);
		}
		else if (entry->type == CFG_ENUM)
		{
			*(int *)entry->valuePtr = entry->enumValues[1].value;
			const ConfigEnumValue *choice = &entry->enumValues[1];
			expectedText = choice->lngKey >= LNG_EXPANDED_STRING_BASE ? LANG_GetString(choice->lngKey) : choice->name;
		}
		else
		{
			*(int *)entry->valuePtr = entry->min + entry->step;
			snprintf(expectedBuffer, sizeof(expectedBuffer), "%d%s", EntryValue(entry),
			         entry->intSuffix != NULL ? entry->intSuffix : "%");
			expectedText = expectedBuffer;
		}
		const int before = EntryValue(entry);
		const bool editable = context == CONFIG_MENU_MAIN || entry->availableDuringPause;
		OpenEntry(i, context);
		s_observedLabel = LANG_GetString(entry->lngKey);
		s_valueDrawn = false;
		SetInput(0, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_valueDrawn && strcmp(s_valueText, expectedText) == 0, entry->key);
		CTR_TEST_CHECK(s_valueFlags == (JUSTIFY_RIGHT | (editable ? WHITE : GRAY)),
		               "the value's color matches its editability");
		const int buttons[] = {BTN_CROSS, BTN_CIRCLE};
		for (int b = 0; b < (int)len(buttons); b++)
		{
			const int previous = EntryValue(entry);
			SetInput(buttons[b], 0);
			UpdateMenu();
			const bool shouldChange = editable && entry->type != CFG_INT;
			CTR_TEST_CHECK((EntryValue(entry) != previous) == shouldChange,
			               "confirm edits only enabled bool and enum values");
		}
		if (entry->type == CFG_INT)
		{
			SetInput(0, 0);
			UpdateMenu();
			SetInput(BTN_RIGHT, BTN_RIGHT);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) == before + (editable ? entry->step : 0), "a tapped arrow steps a slider at once");
			SetInput(BTN_LEFT, BTN_LEFT);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) == before, "a tapped left arrow steps it back");
		}
		if (editable && (entry->type == CFG_BOOL || (entry->type == CFG_ENUM && !Config_IsLanguageEntry(entry) && entry->numEnumValues > 1)))
		{
			const int current = EntryValue(entry);
			SetInput(BTN_RIGHT, 0);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) != current, "a tapped right arrow picks the next choice");
			SetInput(BTN_LEFT, 0);
			UpdateMenu();
			CTR_TEST_CHECK(EntryValue(entry) == current, "a tapped left arrow picks the previous choice");
		}
		// Held through the delay, the arrow repeats once for every numeric row.
		HoldThroughDelay(BTN_RIGHT);
		if (entry->type == CFG_INT)
		{
			CTR_TEST_CHECK(EntryValue(entry) == before + (editable ? entry->step : 0),
			               "right edits only enabled sliders");
			HoldThroughDelay(BTN_LEFT);
			CTR_TEST_CHECK(EntryValue(entry) == before, "left edits only enabled sliders");
		}
		else if (!editable)
		{
			CTR_TEST_CHECK(EntryValue(entry) == before, "disabled values ignore all editing input");
		}
	}
	s_observedLabel = NULL;
}

static void TestLanguagePicker(void)
{
	CTR_TEST_SECTION("independent language menus");
	CTR_TEST_CHECK(strcmp(Config_LanguageLabel(NATIVE_LANGUAGE_FRENCH, "fallback"), "FRANCAIS") == 0,
	               "language metadata takes precedence over the disc name");
	CTR_TEST_CHECK(strcmp(Config_LanguageLabel(NATIVE_LANGUAGE_SPANISH, "fallback"), "fallback") == 0,
	               "missing metadata and disc names fall back to the configured label");
	for (int row = 0; row < 2; row++)
	{
		int index = -1;
		for (int i = 0; i < g_numConfigEntries; i++)
		{
			if (g_configEntries[i].valuePtr == (row == 0 ? (void *)&g_config.voiceLanguage : (void *)&g_config.textLanguage))
			{
				index = i;
				break;
			}
		}
		if (index < 0) { CtrTest_Bail("language row missing"); }
		g_config = s_initialConfig;
		s_languageApplied = 0;
		s_textCatalogReloaded = 0;
		s_voiceRefreshed = 0;
		OpenEntry(index, CONFIG_MENU_MAIN);
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languagePopupDraw != 0 && s_languageUnderlyingDraw == 0,
		               "opening draws the language menu in the same frame");
		CTR_TEST_CHECK(s_languageMenuOpen && s_languageChoiceCount == 2, "menu includes only English and available resources");
		CTR_TEST_CHECK(strcmp(Config_LanguageChoiceLabel(&g_configEntries[index], 1), row == 0 ? "DISC GERMAN" : "DISC ITALIAN") == 0,
		               "menu displays the name supplied by the language resource");
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		SetInput(0, 0);
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languagePopupDraw != 0 && s_languageUnderlyingDraw == 0,
		               "language menu is drawn without the underlying settings");
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		SetInput(BTN_TRIANGLE, 0);
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languageUnderlyingDraw != 0,
		               "cancelling draws the settings in the same frame");
		CTR_TEST_CHECK(!s_languageMenuOpen && s_languageApplied == 0 && s_voiceRefreshed == 0,
		               "back closes the language menu without applying");
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		SetInput(BTN_DOWN, 0);
		UpdateMenu();
		SetInput(BTN_CROSS, 0);
		s_lastMenuSound = -1;
		s_recordLanguageDraw = true;
		s_languageDrawSequence = s_languagePopupDraw = s_languageUnderlyingDraw = 0;
		UpdateMenu();
		s_recordLanguageDraw = false;
		CTR_TEST_CHECK(s_languageUnderlyingDraw != 0,
		               "confirming draws the settings in the same frame");
		CTR_TEST_CHECK(!s_languageMenuOpen, "confirm closes the language menu");
		CTR_TEST_CHECK(s_lastMenuSound == 1, "confirming a language plays the confirmation sound");
		if (row == 0)
		{
			CTR_TEST_CHECK(g_config.voiceLanguage == 4 && g_config.textLanguage == 1 && s_voiceRefreshed == 1,
			               "voice selection applies independently of text");
			CTR_TEST_CHECK(s_textCatalogReloaded == 0, "voice changes do not reload text catalogs");
		}
		else
		{
			CTR_TEST_CHECK(g_config.textLanguage == 5 && g_config.voiceLanguage == 1 && s_languageApplied == 5,
			               "text selection applies independently of voices");
			CTR_TEST_CHECK(s_textCatalogReloaded == 5, "text confirmation reloads the selected catalog");
		}
	}
	s_customLanguageAvailable = true;
	const ConfigEntry *textEntry = NULL;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].valuePtr == &g_config.textLanguage) { textEntry = &g_configEntries[i]; break; }
	}
	if (textEntry == NULL) { CtrTest_Bail("text language row missing"); }
	g_config = s_initialConfig;
	Config_OpenLanguageMenu(textEntry);
	CTR_TEST_CHECK(s_languageChoiceCount == 3 && strcmp(Config_LanguageChoiceLabel(textEntry, 2), "PORTUGUES") == 0,
	               "the text menu offers a discovered custom language by its native name");
	CTR_TEST_CHECK(Config_ApplyLanguageChoice(textEntry, 2) && g_config.textLanguage == NATIVE_TEXT_CUSTOM_FIRST &&
	               s_languageApplied == NATIVE_TEXT_CUSTOM_FIRST && s_textCatalogReloaded == NATIVE_TEXT_CUSTOM_FIRST,
	               "selecting a custom text language applies and reloads it");
	s_customLanguageAvailable = false;
	g_config = s_initialConfig;
}

static void TestRetailDiscPreference(void)
{
	CTR_TEST_SECTION("retail disc preference availability");
	int index = -1;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].valuePtr == &g_config.retailTextPriority) { index = i; break; }
	}
	if (index < 0) { CtrTest_Bail("retail disc preference must exist"); }
	g_config = s_initialConfig;
	s_europeTextAvailable = 0;
	OpenEntry(index, CONFIG_MENU_MAIN);
	g_config.retailTextPriority = RETAIL_TEXT_PRIORITY_ISO_EU;
	s_textCatalogReloaded = 0;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(g_config.retailTextPriority == RETAIL_TEXT_PRIORITY_EXPANDED && !Config_CanEdit(&g_configEntries[index]),
	               "without European text the preference is forced off and cannot be edited");
	CTR_TEST_CHECK(s_textCatalogReloaded == g_config.textLanguage, "forcing off refreshes the active text");
	s_europeTextAvailable = 1;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(g_config.retailTextPriority == RETAIL_TEXT_PRIORITY_ISO_EU && Config_CanEdit(&g_configEntries[index]),
	               "the preference becomes editable when European text is available");
	g_config = s_initialConfig;
}

static void TestExportActiveLanguage(void)
{
	CTR_TEST_SECTION("export active language action");
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (strcmp(g_configEntries[i].key, "export_active_language") != 0) { continue; }
		OpenEntry(i, CONFIG_MENU_MAIN);
		s_textExportCalls = 0;
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_textExportCalls == 1 && s_textExportStatus == LNG_EXPANDED_EXPORT_DONE,
		               "confirm exports the active language and displays the result");
		return;
	}
	CtrTest_Bail("export action must be present");
}

static void TestCharacterSelectionTools(void)
{
	g_config = s_initialConfig;
	CTR_TEST_CHECK(!g_config.characterSelectionTools, "character tools default to off");
	for (int i = 1; i < g_numConfigEntries; i++)
	{
		const ConfigEntry *order = &g_configEntries[i];
		if (order->valuePtr != &g_config.characterSortOrder) { continue; }
		CTR_TEST_CHECK(g_configEntries[i - 1].valuePtr == &g_config.characterSelectionTools &&
		               !strcmp(g_configEntries[i - 1].section, CONFIG_SECTION_INTERFACE),
		               "the tools toggle immediately precedes the Interface sort order");
		g_config.characterSortOrder = CHARACTER_SORT_CUSTOM;
		OpenEntry(i, CONFIG_MENU_MAIN);
		s_observedLabel = LANG_GetString(order->lngKey);
		s_valueDrawn = false;
		SetInput(BTN_RIGHT, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_valueDrawn && s_valueFlags == (JUSTIFY_RIGHT | GRAY) &&
		               g_config.characterSortOrder == CHARACTER_SORT_CUSTOM, "disabled order stays visible and ignores edits");
		SetInput(BTN_UP, 0);
		UpdateMenu();
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		CTR_TEST_CHECK(g_config.characterSelectionTools && Config_CanEdit(order) &&
		               g_config.characterSortOrder == CHARACTER_SORT_CUSTOM, "enabling tools restores the previous order");
		SetInput(BTN_CROSS, 0);
		UpdateMenu();
		CTR_TEST_CHECK(!Config_CanEdit(order) && g_config.characterSortOrder == CHARACTER_SORT_CUSTOM,
		               "turning tools off again preserves the order");
		s_observedLabel = NULL;
		g_config = s_initialConfig;
		return;
	}
	CtrTest_Bail("missing Character Sort Order");
}

static void TestDeveloperGate(void)
{
	g_config = s_initialConfig;
	g_config.developerHacksEnabled = true;
	g_config.oneLapRaces = true;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].valuePtr == &g_config.developerHacksEnabled)
		{
			OpenEntry(i, CONFIG_MENU_PAUSE);
			SetInput(BTN_CROSS, 0);
			UpdateMenu();
			CTR_TEST_CHECK(!g_config.developerHacksEnabled && !g_config.oneLapRaces,
			               "the developer gate can reset its options while paused");
			CTR_TEST_CHECK(s_currentSection == -1 && g_configMenu.rowSelected < s_numSections,
			               "hiding Developer Hacks returns to a valid section selection");
			SetInput(0, 0);
			UpdateMenu();
			for (int section = 0; section < s_numSections; section++)
			{
				CTR_TEST_CHECK(strcmp(g_configEntries[s_sectionToEntry[section]].section,
				                      CONFIG_SECTION_DEVELOPER_HACKS) != 0,
				               "the disabled developer section is hidden");
			}
			return;
		}
	}
	CtrTest_Bail("the developer gate must exist");
}

static void TestJukeBrowser(void)
{
	struct MusicSource retail = {.name = "Retail", .game = "CTR", .origin = MUSIC_DISC};
	struct MusicSource file = {.name = "File", .author = "Composer", .origin = MUSIC_FILE};
	struct MusicEntry songs[FULLSCREEN_MENU_MAX_VISIBLE_ROWS + 3];
	struct MusicBank banks[] = {{11, 0, NULL, MUSIC_LEVEL}, {12, 1, NULL, MUSIC_LEVEL}};
	for (size_t i = 0; i < len(songs); i++)
	{
		songs[i] = (struct MusicEntry){i + 1, i ? 12 : 11, MUSIC_CSEQ, MUSIC_LEVEL, &retail, i != 0};
	}
	songs[1].category = MUSIC_INVINCIBILITY;
	songs[len(songs) - 1] = (struct MusicEntry){99, 0, MUSIC_MP3, MUSIC_CUSTOM, &file, 0};
	Juke_Open(false, NULL, false);
	s_juke.catalog = (struct MusicCatalog){.songs = songs, .count = len(songs), .banks = banks, .bankCount = len(banks)};
	Juke_Filter(JB_SONGS);
	int plays = s_libraryPreviews;
	s_juke.lists[JB_SONGS].row = Juke_FirstSong() - 1;
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.preferredBank == 11 && *s_juke.bankName && s_libraryPreviews == plays,
	               "select a soundfont before choosing a song");
	Juke_Update(BTN_LEFT);
	struct JukeList *list = &s_juke.lists[JB_SONGS];
	list->row = Juke_FirstSong();
	Juke_Update(0);
	Juke_Update(BTN_DOWN);
	CTR_TEST_CHECK(s_libraryPreviews == plays && s_juke.pending == 2, "rapid browsing postpones playback");
	s_juke.previewAt = 0;
	Juke_Update(0);
	Juke_Update(0);
	CTR_TEST_CHECK(s_libraryPreviews == plays + 1 && s_preparedSong == 2 && s_juke.page == JB_SONGS,
	               "settled song plays once without opening details");
	list->row = Juke_FirstSong() - 1;
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.selection.bank == 11 && s_juke.preferredBank == 11, "cycle soundfonts directly");
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_BANKS && s_juke.count == 2, "shared banks appear once");
	CTR_TEST_CHECK(Juke_Browser()->categoryCount == 2 && Juke_Browser()->categories[1] == MUSIC_LEVEL + 1 &&
	               s_juke.browsers[0].categoryCount == 3, "mask songs do not add a category to shared level banks");
	struct MusicSource snow = {.name = "Snow - Bonus", .game = "Crash 2", .origin = MUSIC_DISC, .next = &retail};
	struct MusicSource track = {.name = "Dingo pass", .origin = MUSIC_TRACK, .next = &snow};
	songs[0].sources = &track;
	banks[0].name = "Snow";
	Juke_Roms();
	Juke_Browser()->source = JB_TRACKS;
	Juke_Filter(JB_BANKS);
	CTR_TEST_CHECK(s_juke.count == 1 && !strcmp(s_juke.visible[0].name, "Dingo pass"), "shared soundfont uses the track title");
	s_juke.lists[JB_BANKS].row = Juke_FirstSong();
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(!strcmp(s_juke.bankName, "Dingo pass"), "confirm keeps the selected source label");
	Juke_Filter(JB_BANKS);
	Juke_Browser()->source = JB_EXTRA;
	Juke_Filter(JB_BANKS);
	CTR_TEST_CHECK(s_juke.count == 1 && !strcmp(s_juke.visible[0].name, "Snow"), "ROM retains its soundfont name");
	songs[0].sources = &retail;
	banks[0].name = NULL;
	Juke_Browser()->source = JB_RETAIL;
	Juke_Filter(JB_BANKS);
	int bankPlays = s_libraryPreviews;
	s_juke.lists[JB_BANKS].row = Juke_FirstSong() - 1;
	Juke_Update(0);
	Juke_Update(BTN_DOWN);
	CTR_TEST_CHECK(!s_juke.pending && s_libraryPreviews == bankPlays, "skip the random bank during rapid browsing");
	Juke_Update(BTN_DOWN);
	s_juke.previewAt = 0;
	Juke_Update(0);
	Juke_Update(0);
	CTR_TEST_CHECK(s_preparedBank == 12 && s_juke.selection.bank == 11 && s_juke.preferredBank == 11 &&
	               s_libraryPreviews == bankPlays + 1, "audition the highlighted bank once without committing");
	s_juke.lists[JB_BANKS].row = Juke_Browser()->headers + JB_BANK_RANDOM;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.selection.bank == MUSIC_BANK_RANDOM && !s_juke.toneCount && s_preparedBank == MUSIC_BANK_RANDOM,
	               "random soundfont has no fixed instrument overrides");
	Juke_Update(BTN_RIGHT);
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.selection.bank == 11, "cycle from random through original to the first bank");
	Juke_Update(BTN_CROSS);
	s_juke.lists[JB_BANKS].row = Juke_Browser()->headers + JB_BANK_ORIGINAL;
	Juke_Update(0);
	s_juke.previewAt = 0;
	Juke_Update(0);
	CTR_TEST_CHECK(!s_preparedBank && s_preparedSong == 2, "audition original soundfont");
	Juke_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_preparedBank == 11 && !s_juke.pending, "cancel restores the selected soundfont");
	Juke_Update(BTN_SQUARE);
	CTR_TEST_CHECK(s_juke.page == JB_MAP, "quick access to mapping");
	Juke_Update(BTN_TRIANGLE);
	list->row = Juke_Rows() - 1;
	Juke_Update(0);
	CTR_TEST_CHECK(list->scroll.offset > 0, "scroll a long music list");
	int last = list->row;
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_RIGHT);
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(Juke_Browser()->source == JB_LIBRARY && Juke_FirstSong() == 2 && s_juke.count == 1, "library shows only files");
	list->row = Juke_FirstSong();
	Juke_Update(0);
	s_juke.previewAt = 0;
	Juke_Update(0);
	CTR_TEST_CHECK(!s_juke.selection.bank && s_juke.preferredBank == 11 && strstr(s_juke.credit, "Composer"),
	               "recordings suspend the bank and show author credit");
	list->row = 0;
	Juke_Update(BTN_LEFT);
	Juke_Update(BTN_LEFT);
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_DOWN);
	CTR_TEST_CHECK(list->row == last && list->scroll.offset > 0, "restore last song for this source");
	s_juke.previewAt = 0;
	Juke_Update(0);
	CTR_TEST_CHECK(s_juke.selection.bank == 11, "resume preferred bank on a sequence");
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(!s_juke.preview, "confirm stops playback");
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.preview, "confirm restarts playback");
	s_juke.catalog = (struct MusicCatalog){0};
	Juke_Close();
}

static void TestAssignmentSummaries(void)
{
	struct MusicSelection entries[] = {{.song = 41}, {.song = 42, .bank = 12}};
	s_musicFixture = true;
	for (size_t count = 0; count <= len(entries); count++)
	{
		s_menuRule = (struct MusicRule){entries, count};
		Juke_Open(true, NULL, false);
		const char *summary = s_juke.summaries[1].value;
		if (!count)
		{
			CTR_TEST_CHECK(!strcmp(summary, LANG_GetString(LNG_EXPANDED_CONFIG_ORIGINAL)), "original menu summary");
			int requests = s_musicPreviewRequests;
			Juke_Update(BTN_RIGHT);
			Juke_Update(BTN_DOWN);
			Juke_Update(BTN_DOWN);
			CTR_TEST_CHECK(s_musicPreviewRequests == requests, "rapid navigation skips original songs");
			s_juke.previewAt = 0;
			Juke_Update(0);
			Juke_Update(0);
			CTR_TEST_CHECK(s_musicPreviewRequests == requests + 1 && s_previewRetail == DRAGON_MINES,
			               "preview the original song of the settled destination once");
		}
		else if (count == 1) { CTR_TEST_CHECK(!strcmp(summary, "sample.wav"), "single song summary"); }
		else
		{
			CTR_TEST_CHECK(strstr(summary, "(2)") != NULL, "pool size summary");
			int plays = s_libraryPreviews;
			uint64_t start = SDL_GetTicks();
			Juke_Update(BTN_DOWN);
			CTR_TEST_CHECK(s_libraryPreviews == plays && s_juke.previewAt >= start + 200 && s_juke.previewAt <= SDL_GetTicks() + 200,
			               "assignment preview uses the 200 ms delay");
			s_juke.previewAt = 0;
			Juke_Update(0);
			Juke_Update(0);
			CTR_TEST_CHECK(s_libraryPreviews == plays + 1 && s_preparedSong == 41, "preview the first pool song once");
			Juke_Update(BTN_CROSS);
			CTR_TEST_CHECK(s_juke.draft.count == 2, "load existing pool in editor");
			Juke_Update(BTN_DOWN);
			Juke_Update(BTN_DOWN);
			s_juke.previewAt = 0;
			Juke_Update(0);
			Juke_Update(0);
			CTR_TEST_CHECK(s_libraryPreviews == plays + 2 && s_preparedSong == 42 && s_preparedBank == 12,
			               "preview assigned song with its bank after scrolling");
			Juke_Update(BTN_CROSS);
			CTR_TEST_CHECK(s_juke.page == JB_DETAIL && s_libraryPreviews == plays + 2, "details keep the assigned preview playing");
			Juke_Update(BTN_TRIANGLE);
			Juke_Update(BTN_UP);
			Juke_Update(BTN_UP);
			s_juke.previewAt = 0;
			Juke_Update(0);
			CTR_TEST_CHECK(s_libraryPreviews == plays + 2, "Add Song cancels a pending preview");
			s_juke.lists[JB_EDIT].row = Juke_Rows() - 2;
			Juke_Update(BTN_CROSS);
			int refreshes = s_jukeRefreshes;
			CTR_TEST_CHECK(!Juke_Save() && s_jukeRefreshes == refreshes, "failed save does not restart playback");
			Juke_Update(BTN_TRIANGLE);
			CTR_TEST_CHECK(strstr(s_juke.summaries[1].value, "(2)") != NULL, "discarding reset preserves saved pool");
		}
		Juke_Close();
	}
	s_menuRule = (struct MusicRule){0};
	s_musicFixture = false;
}

static void TestJukePool(void)
{
	struct MusicSource a = {.name = "A~@[^* VERY LONG SONG NAME WITH LOTS OF TEXT TO FILL THE AVAILABLE SPACE ON THE SCREEN",
	                        .game = "CTR", .origin = MUSIC_DISC};
	struct MusicSource b = {.name = "Second", .game = "Crash 2", .origin = MUSIC_DISC};
	struct MusicEntry songs[] = {{1, 11, MUSIC_CSEQ, MUSIC_LEVEL, &a, 0}, {2, 12, MUSIC_CSEQ, MUSIC_LEVEL, &b, 1}};
	struct MusicBank banks[] = {{11, 0, NULL, MUSIC_LEVEL}, {12, 1, NULL, MUSIC_LEVEL}};
	s_juke.catalog = (struct MusicCatalog){.songs = songs, .count = 2, .banks = banks, .bankCount = 2};
	Juke_Roms();
	int saves = s_jukeSaves;
	int refreshes = s_jukeRefreshes;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_SONGS && s_juke.count == 1 && Juke_FirstSong() == 2, "picker omits bank row");
	Juke_Update(BTN_DOWN | BTN_CIRCLE);
	CTR_TEST_CHECK(Juke_Browser()->positions[JB_RETAIL].category == MUSIC_LEVEL + 1 &&
	               s_juke.visible[0].source == &a, "confirm filters by available retail category");
	Juke_Update(BTN_LEFT);
	Juke_Update(BTN_UP | BTN_LEFT);
	CTR_TEST_CHECK(Juke_Browser()->source == JB_EXTRA && Juke_FirstSong() == 3 && s_juke.visible[0].source == &b &&
	               Juke_Browser()->categories[1] == MUSIC_LEVEL + 1, "extra ROM has its own categories and selector");
	Juke_Update(BTN_RIGHT);
	int plays = s_libraryPreviews;
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_DOWN);
	CTR_TEST_CHECK(s_libraryPreviews == plays, "wait on a new assignment candidate");
	s_juke.previewAt = 0;
	Juke_Update(0);
	CTR_TEST_CHECK(s_libraryPreviews == plays + 1 && s_preparedSong == 1 && !s_juke.draft.count,
	               "candidate preview does not edit the draft");
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_libraryPreviews == plays + 1, "opening details keeps candidate playing");
	CTR_TEST_CHECK(s_juke.selection.song == 1 && !strpbrk(s_juke.songName, "~@[^*") &&
	               DecalFont_GetLineWidth(s_juke.songName, FONT_SMALL) <= FULLSCREEN_MENU_CONTENT_W,
	               "clip long song titles and neutralize font commands");
	CTR_TEST_CHECK(s_juke.page == JB_DETAIL && !s_juke.draft.count, "confirm opens summary before modifying draft");
	CTR_TEST_CHECK(!Juke_HasFinalLap(), "menu assignments omit final lap settings");
	Juke_Update(BTN_CROSS);
	Juke_Update(BTN_LEFT);
	CTR_TEST_CHECK(s_juke.page == JB_BANKS && Juke_Browser()->source == JB_EXTRA, "soundfonts use independent filters");
	s_juke.lists[JB_BANKS].row = Juke_FirstSong();
	Juke_Update(0);
	s_juke.previewAt = 0;
	Juke_Update(0);
	CTR_TEST_CHECK(s_preparedBank == 12 && !s_juke.selection.bank, "audition before editing an assignment");
	plays = s_libraryPreviews;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(plays == s_libraryPreviews, "confirm keeps the preview playing");
	CTR_TEST_CHECK(s_juke.selection.bank == 12 && s_juke.selection.song == 1, "preview the other game's soundfont");
	s_juke.lists[JB_DETAIL].row = JB_MAPPING;
	Juke_Update(BTN_CROSS);
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.selection.count == 1 && s_testMapping.manual && !s_testMapping.pair.to.drum &&
	               s_testMapping.pair.to.index < 2, "randomize and audition a fixed mapping");
	Juke_Update(BTN_SQUARE);
	CTR_TEST_CHECK(!s_juke.selection.count, "reset all randomized instruments");
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.selection.count == 1 && s_juke.corrections[0].to.index == 1, "change instrument");
	Juke_Update(BTN_SQUARE);
	CTR_TEST_CHECK(!s_juke.selection.count, "restore automatic mapping");
	Juke_Update(BTN_RIGHT);
	Juke_Update(BTN_TRIANGLE);
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_DOWN | BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_EDIT && s_juke.draft.count == 1 && s_jukeSaves == saves, "use adds a private draft");
	CTR_TEST_CHECK(!strcmp(s_juke.summaries[1].value, "Second"), "draft displays alternate bank");
	s_juke.corrections[0].to.index = 0;
	CTR_TEST_CHECK(s_juke.draft.items[0].corrections[0].to.index == 1, "draft owns the mapping");
	Juke_Update(BTN_CROSS);
	s_juke.lists[JB_SONGS].row = Juke_FirstSong();
	Juke_Update(BTN_CROSS);
	s_juke.lists[JB_DETAIL].row = JB_USE;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.draft.count == 2, "adding a second entry creates a pool");
	s_juke.lists[JB_EDIT].row = 2;
	Juke_Update(BTN_CROSS);
	s_juke.lists[JB_DETAIL].row = JB_CHANGE;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_SONGS && s_juke.item == 1, "change song replaces the selected pool entry");
	s_juke.lists[JB_SONGS].row = 0;
	Juke_Update(BTN_LEFT);
	s_juke.lists[JB_SONGS].row = Juke_FirstSong();
	Juke_Update(BTN_CROSS);
	s_juke.lists[JB_DETAIL].row = JB_USE;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.draft.count == 2 && s_juke.draft.items[1].song == 2, "replacement preserves pool length");
	CTR_TEST_CHECK(!strcmp(s_juke.summaries[2].origin, "Crash 2"), "pool shows the replacement song's origin");
	for (int i = 2; i < 8; i++)
	{
		Juke_SetItem(&s_juke.draft, i, (struct MusicSelection){.song = 2});
	}
	s_juke.lists[JB_EDIT].row = Juke_Rows() - 1;
	Juke_Update(0);
	CTR_TEST_CHECK(s_juke.lists[JB_EDIT].scroll.offset == 4 && s_juke.summaries[8].row == 8,
	               "four double-height songs fit alongside Add, Reset and Save");
	s_juke.lists[JB_EDIT].row = 2;
	Juke_Update(0);
	CTR_TEST_CHECK(s_juke.lists[JB_EDIT].scroll.offset == 1 && s_juke.lists[JB_EDIT].scroll.visibleRows == 6,
	               "scrolling back shows five songs below Add");
	s_juke.draft.count = 2;
	Juke_Update(BTN_SQUARE);
	CTR_TEST_CHECK(s_juke.draft.count == 1 && s_jukeSaves == saves, "removal returns to a fixed song without saving");
	s_juke.lists[JB_EDIT].row = Juke_Rows() - 1;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_TARGETS && s_jukeSaves == saves + 1, "save owns an independent mapping");
	CTR_TEST_CHECK(s_jukeRefreshes == refreshes + 1, "saving the active menu notifies playback immediately");
	s_juke.catalog = (struct MusicCatalog){0};
	s_juke.lists[JB_BANKS] = (struct JukeList){0};
	s_juke.lists[JB_SONGS] = (struct JukeList){0};
}

static void TestAudio(enum ConfigMenuContext context, int gameMode)
{
	s_tracker.gameMode1 = gameMode;
	s_volumes[HOWL_VOLUME_TYPE_FX] = 128;
	s_volumes[HOWL_VOLUME_TYPE_MUSIC] = 64;
	s_volumes[HOWL_VOLUME_TYPE_VOICE] = 192;
	s_stereo = true;
	int audioEntry = -1;
	for (int i = 0; i < g_numConfigEntries; i++)
	{
		if (g_configEntries[i].type == CFG_ACTION && strcmp(g_configEntries[i].section, CONFIG_SECTION_AUDIO) == 0)
		{
			audioEntry = i;
		}
	}
	CTR_TEST_CHECK(audioEntry >= 0, "Audio is available in Options");
	OpenEntry(audioEntry, context);
	const char *const labels[] = {"FX", "MUSIC", "VOICE"};
	for (int row = 0; row < GAME_OPTIONS_VOLUME_COUNT; row++)
	{
		s_observedLabel = labels[row];
		s_sliderDrawn = false;
		SetInput(row == 0 ? 0 : BTN_DOWN, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_sliderDrawn, "each colon-free audio label is paired with an original-style slider");
		CTR_TEST_CHECK(s_sliderTriangle[0] == AUDIO_CONFIG_SLIDER_X &&
		               s_sliderTriangle[2] == FULLSCREEN_MENU_VALUE_X,
		               "the original slider shape fits inside Audio's value column");
		const int markerTravel = FULLSCREEN_MENU_VALUE_X - AUDIO_CONFIG_SLIDER_X - 5;
		CTR_TEST_CHECK(s_sliderMarker.x == AUDIO_CONFIG_SLIDER_X + s_volumes[row] * markerTravel / 256 + 1,
		               "the original slider marker displays the live channel volume");
		if (row == HOWL_VOLUME_TYPE_MUSIC && context == CONFIG_MENU_MAIN)
		{
			CTR_TEST_CHECK(!s_previewPlaying, "the main menu's own music supplies feedback without an extra preview");
		}
		else
		{
			CTR_TEST_CHECK(s_previewPlaying && s_previewRow == row, "other volume rows select their original preview");
		}
		int before[GAME_OPTIONS_VOLUME_COUNT];
		memcpy(before, s_volumes, sizeof(before));
		SetInput(0, BTN_RIGHT);
		UpdateMenu();
		for (int channel = 0; channel < GAME_OPTIONS_VOLUME_COUNT; channel++)
		{
			CTR_TEST_CHECK(s_volumes[channel] == before[channel] + (channel == row ? 4 : 0),
			               "a held direction edits only the selected audio channel");
		}
		SetInput(BTN_CROSS | BTN_CIRCLE, 0);
		UpdateMenu();
		CTR_TEST_CHECK(s_volumes[row] == before[row] + 4, "confirm does not edit volume sliders");
	}
	s_volumes[HOWL_VOLUME_TYPE_VOICE] = 254;
	SetInput(0, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_VOICE] == 255, "volume clamps at full scale");
	s_volumes[HOWL_VOLUME_TYPE_VOICE] = 1;
	SetInput(0, BTN_LEFT | BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_VOICE] == 0, "Left takes priority and volume clamps at silence");

	s_observedLabel = "MODE";
	s_valueDrawn = false;
	SetInput(BTN_DOWN, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!s_previewPlaying, "the mode row stops volume preview");
	CTR_TEST_CHECK(s_valueDrawn && strcmp(s_valueText, s_strings[LNG_STEREO]) == 0,
	               "the colon-free mode row displays the live stereo mode");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!s_stereo && strcmp(s_valueText, s_strings[LNG_MONO]) == 0, "Cross selects and displays mono");
	SetInput(BTN_CIRCLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_stereo, "Circle selects stereo again");
	s_delayScan = true;
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_juke.scan == MUSIC_SCANNING, "open jukebox before background scan completes");
	CTR_TEST_CHECK(s_juke.page == JB_SONGS && !s_juke.count && !s_previewPlaying, "open an empty jukebox from Audio");
	SetInput(BTN_RIGHT, 0);
	UpdateMenu();
	CTR_TEST_CHECK(Juke_Browser()->source == JB_TRACKS && Juke_FirstSong() == 2, "tracks hide ROM and category");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	CTR_TEST_CHECK(!Juke_InEditor() && s_currentSection >= 0 && sdata->ptrActiveMenu->rowSelected == AUDIO_CONFIG_JUKEBOX,
	               "back leaves the jukebox and preserves Audio focus");
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(Juke_Browser()->source == JB_RETAIL && !s_juke.preferredBank, "new session starts on retail with original bank");
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_juke.page == JB_TARGETS && s_juke.scan == MUSIC_SCANNING, "open destinations during scan");
	s_delayScan = false;
	Juke_Update(BTN_RIGHT);
	char name[JB_NAME];
	CTR_TEST_CHECK(s_juke.group == JB_LEVELS && Juke_Target(1, name).level == DINGO_CANYON &&
	               Juke_Target(TURBO_TRACK + 1, name).level == TURBO_TRACK &&
	               Juke_Target(NITRO_COURT + 1, name).level == NITRO_COURT &&
	               Juke_Target(Juke_TargetCount(), name).level == LAB_BASEMENT, "level covers all tracks and arenas");
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(Juke_Target(1, name).level == GEM_STONE_VALLEY && Juke_Target(Juke_TargetCount(), name).level == CITADEL_CITY,
	               "hub boundaries");
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(Juke_Target(1, name).boss == 0 && Juke_TargetCount() == (int)len(data.lng_challenge), "boss identities");
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.group == JB_SCENES && Juke_TargetCount() == 9 &&
	               Juke_Target(1, name).level == NAUGHTY_DOG_CRATE && Juke_Target(5, name).level == CREDITS_CRASH &&
	               Juke_Target(6, name).event == MUSIC_EVENT_VICTORY && Juke_Target(7, name).event == MUSIC_EVENT_DEFEAT &&
	               Juke_Target(8, name).event == MUSIC_EVENT_START_RACE &&
	               Juke_Target(9, name).event == MUSIC_EVENT_FINAL_LAP_JINGLE,
	               "scene levels and race results");
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.group == JB_MASKS && Juke_TargetCount() == 2 &&
	               Juke_Target(1, name).event == MUSIC_EVENT_AKU && Juke_Target(2, name).event == MUSIC_EVENT_UKA,
	               "independent mask themes");
	Juke_Update(BTN_RIGHT);
	CTR_TEST_CHECK(s_juke.group == JB_CUSTOM_TRACKS && Juke_TargetCount() == s_trackFixtureCount, "custom track category");
	Juke_Update(BTN_RIGHT);
	SetInput(BTN_DOWN | BTN_CROSS, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_juke.page == JB_EDIT && s_juke.target.level == MAIN_MENU_LEVEL && !s_juke.draft.count, "edit main menu");
	TestJukePool();
	SetInput(BTN_TRIANGLE, 0);
	UpdateMenu();
	Juke_Open(true, &s_trackFixture, true);
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_SONGS && Juke_FirstSong() == Juke_Browser()->headers + 1, "track picker offers file import");
	s_juke.lists[JB_SONGS].row = Juke_FirstSong() - 1;
	s_dialogResult = NATIVE_FOLDER_DIALOG_SELECTED;
	Juke_Update(BTN_CROSS);
	Juke_Update(0);
	Juke_Update(0);
	Juke_Update(0);
	CTR_TEST_CHECK(s_musicFiles.page == FILES_REVIEW, "track picker shares music review");
	Juke_Update(BTN_UP | BTN_CROSS);
	Juke_Update(0);
	CTR_TEST_CHECK(s_juke.page == JB_DETAIL && s_juke.selection.song == 41 && !s_juke.draft.count,
	               "import returns to song details before assigning");
	s_juke.lists[JB_DETAIL].row = JB_LAP;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_FINAL && Juke_LapChoice() == JB_AUTO, "custom track offers automatic final lap");
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_DETAIL && Juke_LapChoice() == JB_UNCHANGED, "keep normal tempo");
	Juke_Update(BTN_CROSS);
	Juke_Update(BTN_DOWN);
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_SONGS, "choose a final song in the same picker");
	Juke_Update(BTN_TRIANGLE);
	CTR_TEST_CHECK(s_juke.page == JB_FINAL && Juke_LapChoice() == JB_UNCHANGED && s_juke.selection.song == 41,
	               "cancel picker without losing the main song");
	Juke_Update(BTN_CROSS);
	s_juke.lists[JB_SONGS].row = 0;
	Juke_Update(BTN_RIGHT);
	Juke_Update(BTN_RIGHT);
	s_juke.lists[JB_SONGS].row = Juke_FirstSong();
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_DETAIL && !Juke_HasFinalLap(), "variant details cannot nest");
	uint64_t finalId = s_juke.selection.song;
	s_juke.lists[JB_DETAIL].row = Juke_Rows() - 1;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.page == JB_DETAIL && s_juke.selection.song == 41 && Juke_LapChoice() == JB_CUSTOM &&
	               s_juke.selection.finalLap->song == finalId, "return to the main song with the selected variant");
	s_juke.lists[JB_DETAIL].row = JB_USE;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(s_juke.draft.count == 1 && !strcmp(s_juke.summaries[1].value, "WAV"), "show format for recordings");
	s_juke.finalSong.song = 0;
	CTR_TEST_CHECK(s_juke.draft.count && s_juke.draft.items[0].finalLap && s_juke.draft.items[0].finalLap->song == finalId,
	               "draft owns the chosen variant");
	s_juke.lists[JB_EDIT].row = Juke_Rows() - 2;
	Juke_Update(BTN_CROSS);
	CTR_TEST_CHECK(!s_juke.draft.count && s_juke.page == JB_EDIT, "restore original clears only the draft");
	Juke_Update(BTN_TRIANGLE);
	s_dialogResult = NATIVE_FOLDER_DIALOG_CANCELLED;
	int savedRules = s_jukeSaves;
	for (int install = 0; install < 2; install++)
	{
		Juke_Open(true, &s_trackFixture, true);
		struct MusicCorrection correction = {.to = {.index = 1}};
		struct MusicSelection item = {.song = 1, .bank = 12, .corrections = &correction, .count = 1};
		CTR_TEST_CHECK(Juke_SetItem(&s_juke.draft, 0, item) && Juke_Save() && s_jukeSaves == savedRules,
		               "saving a track under review defers publication");
		Juke_Close();
		if (install)
		{
			CTR_TEST_CHECK(Juke_StartInstall() && Juke_ReviewSave() && s_jukeSaves == savedRules + 1,
			               "a successful install publishes the included track rule once");
		}
		Juke_DropReview();
		CTR_TEST_CHECK(!s_pendingRules, "discard or finish releases the review draft");
	}
	sdata->ptrActiveMenu->rowSelected = AUDIO_CONFIG_ROW_MODE;

	SetInput(BTN_UP, 0);
	UpdateMenu();
	CTR_TEST_CHECK(s_previewPlaying, "returning to a volume row restarts its preview");
	SetInput(BTN_TRIANGLE | BTN_CROSS, BTN_RIGHT);
	UpdateMenu();
	CTR_TEST_CHECK(!s_previewPlaying && s_currentSection == -1, "leaving Audio stops preview and returns to sections");
	CTR_TEST_CHECK(s_tracker.gameMode1 == gameMode, "Audio preserves the session's game and pause flags");
	CTR_TEST_CHECK(g_config.audioFxVolume == s_volumes[HOWL_VOLUME_TYPE_FX] &&
	               g_config.audioMusicVolume == s_volumes[HOWL_VOLUME_TYPE_MUSIC] &&
	               g_config.audioVoiceVolume == s_volumes[HOWL_VOLUME_TYPE_VOICE] && g_config.audioStereo == s_stereo,
	               "leaving Audio records the options in config.ini");
	g_config.audioSaved = false;
	GAME_SAVE.options.volumes[HOWL_VOLUME_TYPE_FX] = 77;
	sdata->boolHasLoadedOptions = false;
	RaceConfig_LoadGameOptions();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_FX] == 77, "without audio in config.ini the memory card's options apply");
	CTR_TEST_CHECK(g_config.audioSaved && g_config.audioFxVolume == 77, "the card's options are adopted so config.ini never receives the defaults");
	g_config.audioSaved = true;
	g_config.audioFxVolume = 33;
	g_config.audioMusicVolume = 44;
	g_config.audioVoiceVolume = 55;
	g_config.audioStereo = false;
	sdata->boolHasLoadedOptions = false;
	RaceConfig_LoadGameOptions();
	CTR_TEST_CHECK(s_volumes[HOWL_VOLUME_TYPE_FX] == 33 && s_volumes[HOWL_VOLUME_TYPE_VOICE] == 55 && !s_stereo,
	               "audio saved in config.ini takes precedence over the memory card");

	OpenEntry(audioEntry, context);
	SetInput(0, 0);
	UpdateMenu();
	MM_ConfigMenu_Open(&s_caller, context);
	CTR_TEST_CHECK(!s_previewPlaying, "reopening Options from Audio also stops its preview");
	CTR_TEST_CHECK(strcmp(s_strings[LNG_FX], "FX:") == 0 && strcmp(s_strings[LNG_MODE], "MODE:") == 0,
	               "Audio leaves the shared localized strings intact");
	s_observedLabel = NULL;
}

static void SetupPauseRows(struct RectMenu *menu, struct MenuRow *rows, int count)
{
	for (int row = 0; row < count - 1; row++)
	{
		rows[row] = (struct MenuRow){LNG_RESUME, 0, 0, 0, 0};
	}
	rows[2].stringIndex = LNG_OPTIONS;
	rows[count - 1].stringIndex = RECTMENU_STRING_NONE;
	menu->rows = rows;
}

static void TestPauseEntryPoints(void)
{
	SetupPauseRows(&data.menuAdvHub, data.rowsAdvHub, len(data.rowsAdvHub));
	SetupPauseRows(&data.menuAdvRace, data.rowsAdvRace, len(data.rowsAdvRace));
	SetupPauseRows(&data.menuAdvCup, data.rowsAdvCup, len(data.rowsAdvCup));
	SetupPauseRows(&data.menuBattle, data.rowsBattle, len(data.rowsBattle));
	SetupPauseRows(&data.menuArcadeCup, data.rowsArcadeCup, len(data.rowsArcadeCup));
	SetupPauseRows(&data.menuArcadeRace, data.rowsArcadeRace, len(data.rowsArcadeRace));
	const int modes[] = {ARCADE_MODE, TIME_TRIAL, BATTLE_MODE, ADVENTURE_MODE,
	                     ADVENTURE_MODE | ADVENTURE_ARENA, ADVENTURE_MODE | ADVENTURE_CUP,
	                     ARCADE_MODE};
	for (int index = 0; index < (int)len(modes); index++)
	{
		for (int players = 1; players <= PLATFORM_INPUT_PAD_COUNT; players++)
		{
			for (int chaos = 0; chaos <= 1; chaos++)
			{
				s_tracker.gameMode1 = modes[index] | PAUSE_1;
				s_tracker.gameMode2 = index == (int)len(modes) - 1 ? CUP_ANY_KIND : 0;
				s_tracker.numPlyrCurrGame = players;
				s_tracker.cooldownfromPauseUntilUnpause = 0;
				sdata->chaosSettings.armed = chaos;
				s_hubLoaded = true;
				s_hubDestroys = 0;
				s_hubUpdates = 0;
				s_unpauses = 0;
				s_layoutChecks = s_layoutRefreshes = s_cameraCuts = 0;
				s_layoutChanged = players == 2 && !chaos && !(modes[index] & ADVENTURE_ARENA);
				s_backgroundDeactivations = 0;
				struct RectMenu *caller = MainFreeze_GetMenuPtr();
				caller->rowSelected = 2;
				caller->funcState = RECTMENU_FUNC_STATE_INPUT;
				sdata->ptrActiveMenu = caller;
				const int mode = s_tracker.gameMode1;
				MainFreeze_MenuPtrDefault(caller);
				CTR_TEST_CHECK(sdata->ptrDesiredMenu == &g_configMenu && s_configSession.context == CONFIG_MENU_PAUSE,
				               "every pause menu opens shared Options in pause context");
				CTR_TEST_CHECK(s_hubDestroys == ((mode & ADVENTURE_ARENA) != 0),
				               "opening Options cleans up Adventure hub presentation only in the hub");
				sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
				CTR_TEST_CHECK(MM_ConfigMenu_IsActive(), "the global Start handler can recognize shared Options");
				sdata->AnyPlayerTap = BTN_START;
				SetInput(BTN_START, BTN_START);
				UpdateMenu();
				CTR_TEST_CHECK(sdata->ptrDesiredMenu == caller && caller->rowSelected == 2,
				               "Start returns to the exact pause menu and Options row");
				CTR_TEST_CHECK(s_tracker.gameMode1 == mode && s_unpauses == 0 && s_backgroundDeactivations == 0,
				               "Options exit keeps the game, audio and captured background paused");
				CTR_TEST_CHECK(sdata->AnyPlayerTap == 0, "Start is consumed before returning to pause");
				CTR_TEST_CHECK(s_layoutChecks == 0, "leaving Options alone keeps the active layout");
				sdata->ptrActiveMenu = caller;
				CTR_TEST_CHECK(!MM_ConfigMenu_IsActive(), "Start can resume again after returning to the pause menu");
				caller->funcState = RECTMENU_FUNC_STATE_UPDATE;
				MainFreeze_MenuPtrDefault(caller);
				CTR_TEST_CHECK(s_hubUpdates == ((mode & ADVENTURE_ARENA) != 0),
				               "returning to Adventure hub pause restores its presentation update");
				caller->funcState = RECTMENU_FUNC_STATE_INPUT;
				caller->rowSelected = 0;
				MainFreeze_MenuPtrDefault(caller);
				CTR_TEST_CHECK((s_tracker.gameMode1 & PAUSE_ALL) == 0 && s_unpauses == 1 && s_backgroundDeactivations == 1,
				               "Resume still unpauses the game and audio and releases the captured background");
				CTR_TEST_CHECK(s_layoutChecks == 1 && s_layoutRefreshes == s_layoutChanged && s_cameraCuts == s_layoutChanged,
				               "only a changed layout refreshes the HUD and cuts interpolation on Resume");
			}
		}
	}

	s_tracker.gameMode1 = ADVENTURE_MODE | ADVENTURE_ARENA | PAUSE_1;
	s_hubLoaded = false;
	s_hubDestroys = 0;
	data.menuAdvHub.rowSelected = 2;
	MainFreeze_MenuPtrDefault(&data.menuAdvHub);
	CTR_TEST_CHECK(s_hubDestroys == 0, "Options does not call unloaded Adventure hub code");
	s_hubLoaded = true;
	sdata->chaosSettings.armed = true;
	struct RectMenu *caller = MainFreeze_GetMenuPtr();
	caller->rowSelected = len(data.rowsAdvHub) - 1;
	MainFreeze_MenuPtrDefault(caller);
	CTR_TEST_CHECK(s_chaosCaller == caller, "Chaos Rules keeps its independent pause-menu entry point");
}

static void UpdateCharacterMenu(struct RectMenu *menu, u32 buttons)
{
	SetInput(buttons, 0);
	MM_CustomCharacters_Update(menu, &sdata->gGamepads->gamepad[0], &s_tracker, s_buffer.otMem.uiOT);
}

void RECTMENU_DrawOuterRect_HighLevel(RECT *rect, const Color *color, s16 flags, u32 *ot)
{
	(void)rect; (void)color; (void)flags; (void)ot;
}

static void TestCharacterManagementMenu(void)
{
	CTR_TEST_SECTION("character management navigation and portraits");
	struct RectMenu menu = {0};
	memset(&s_characterFixture, 0, sizeof(s_characterFixture));
	strcpy(s_characterFixture.identity, "fixture.character");
	strcpy(s_characterFixture.name, "Character");
	strcpy(s_characterFixture.author, "Author");
	strcpy(s_characterFixture.base, "polar");
	strcpy(s_characterFixture.shortName, "Short");
	struct NativeCharacterMetadata edited = s_characterFixture;
	CharacterEdit_SetText(&edited, CHARACTER_MENU_SHORT_NAME, "New short");
	CTR_TEST_CHECK(strcmp(CharacterEdit_Value(&edited, CHARACTER_MENU_SHORT_NAME), "New short") == 0 &&
	               strcmp(edited.name, "Character") == 0 && strcmp(edited.author, "Author") == 0,
	               "the shared character editor changes only the selected text field");
	data.MetaDataCharacters[POLAR].name_Debug = "polar";
	s_characterFixture.active = true;
	s_characterInstalled = true;
	s_characterIconDraws = 0;
	MM_CustomCharacters_Open(&menu, true);
	UpdateCharacterMenu(&menu, 0);
	CTR_TEST_CHECK(s_characterIconDraws == 1 && CUSTOM_CHARACTERS_LIST_ITEM_HEIGHT == NATIVE_CHARACTER_ICON_HEIGHT + 5,
	               "each installed character has a full-sized portrait in a taller list item");
	UpdateCharacterMenu(&menu, BTN_RIGHT);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_LIST && !s_characterFixture.active,
	               "Right on the character list deactivates the highlighted character without opening it");
	UpdateCharacterMenu(&menu, BTN_LEFT);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_LIST && s_characterFixture.active,
	               "Left on the character list activates the highlighted character again");
	UpdateCharacterMenu(&menu, BTN_CROSS | BTN_LEFT);
	CTR_TEST_CHECK(s_characterFixture.active, "confirm takes priority over Left without changing the character");
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && menu.rowSelected == (CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET),
	               "details open with Active selected after removing the ID row");
	CTR_TEST_CHECK(s_characterIconOT == &s_buffer.otMem.uiOT[0], "detail portrait is above the frame fill");
	int frames = s_characterFrameDraws;
	UpdateCharacterMenu(&menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_LIST && s_characterFrameDraws > frames,
	               "returning to the list draws the destination in the transition frame");
	frames = s_characterFrameDraws;
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && s_characterFrameDraws > frames,
	               "opening details draws the destination in the transition frame");
	UpdateCharacterMenu(&menu, BTN_RIGHT);
	CTR_TEST_CHECK(!s_characterFixture.active && menu.rowSelected == (CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET),
	               "Active is navigable and toggles directly instead of being skipped");
	UpdateCharacterMenu(&menu, BTN_UP);
	CTR_TEST_CHECK(menu.rowSelected == CUSTOM_CHARACTERS_ROW_BACK, "up from the first row wraps to Back");
	UpdateCharacterMenu(&menu, BTN_DOWN);
	CTR_TEST_CHECK(menu.rowSelected == (CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET), "down from Back returns to Active");
	menu.rowSelected = (CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_MODELS, "the model rows are available from the main menu");
	UpdateCharacterMenu(&menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && menu.rowSelected == (CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET),
	               "closing the preview restores the Models row");
	char *oldNames[GAME_CHARACTER_COUNT];
	char *oldString = s_strings[0];
	s_strings[0] = "POLAR";
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++)
	{
		oldNames[i] = data.MetaDataCharacters[i].name_Debug;
		data.MetaDataCharacters[i].name_Debug = "polar";
	}
	menu.rowSelected = CUSTOM_CHARACTERS_ROW_SKIN;
	frames = s_characterFrameDraws;
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_SKIN && s_characterFrameDraws > frames,
	               "the skin choices open as a full-screen menu in the same frame");
	UpdateCharacterMenu(&menu, BTN_DOWN);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && menu.rowSelected == CUSTOM_CHARACTERS_ROW_SKIN &&
	               strcmp(s_characterFixture.skinOf, "polar") == 0,
	               "confirming a skin parent saves it and returns to the skin row");
	UpdateCharacterMenu(&menu, BTN_CROSS);
	UpdateCharacterMenu(&menu, BTN_TRIANGLE);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && strcmp(s_characterFixture.skinOf, "polar") == 0,
	               "back closes the skin menu without changing the saved parent");
	bool sameParent = true;
	for (int active = 0; active <= 1; active++)
	{
		s_characterFixture.active = active;
		sameParent &= CharacterEdit_Value(&s_characterFixture, CHARACTER_MENU_SKIN) == LANG_GetString(data.MetaDataCharacters[POLAR].name_LNG_long);
	}
	CTR_TEST_CHECK(sameParent, "the parent is named whether the skin is active or not");
	strcpy(s_characterFixture.skinOf, "missing-parent");
	CTR_TEST_CHECK(strcmp(CharacterEdit_Value(&s_characterFixture, CHARACTER_MENU_SKIN),
	                      LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN_UNAVAILABLE)) == 0 &&
	               strcmp(s_characterFixture.skinOf, "missing-parent") == 0,
	               "an unavailable parent is shown without discarding its saved identity");
	memset(&s_characterChild, 0, sizeof(s_characterChild));
	strcpy(s_characterChild.identity, "fixture.child");
	strcpy(s_characterChild.skinOf, s_characterFixture.identity);
	s_characterChildInstalled = true;
	s_characterFixture.skinOf[0] = '\0';
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && s_characterFixture.skinOf[0] == '\0' &&
	               s_customCharactersMessage == LANG_GetString(LNG_EXPANDED_CHARACTERS_SKIN_HAS_CHILDREN),
	               "a parent with an installed inactive skin cannot become a skin and explains why");
	s_characterChildInstalled = false;
	for (int i = 0; i < GAME_CHARACTER_COUNT; i++) { data.MetaDataCharacters[i].name_Debug = oldNames[i]; }
	s_strings[0] = oldString;
	MM_CustomCharacters_Open(&menu, false);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	menu.rowSelected = (CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET);
	UpdateCharacterMenu(&menu, BTN_CROSS);
	CTR_TEST_CHECK(s_customCharactersPage == CUSTOM_CHARACTERS_DETAIL && !CustomCharacters_RowEnabled((CHARACTER_MENU_MODELS - CHARACTER_MENU_INSTALLED_OFFSET)) &&
	               CustomCharacters_RowEnabled((CHARACTER_MENU_STATUS - CHARACTER_MENU_INSTALLED_OFFSET)), "pause permits activation but never opens the model preview");
	MM_CustomCharacters_ResetNavigation();
	s_characterInstalled = false;
}

static int TestModelSave(const struct NativeCharacterMetadata *entry, int detail, const char *relative, void *context)
{
	(void)context;
	struct NativeCharacterMetadata *edited = (struct NativeCharacterMetadata *)entry;
	if (relative == NULL) { edited->models[detail][0] = '\0'; }
	else
	{
		size_t prefix = strlen(edited->directory), length = strlen(relative);
		if (prefix + length + 2 > NATIVE_CHARACTER_PATH_BYTES) { return 0; }
		memcpy(edited->models[detail], edited->directory, prefix);
		edited->models[detail][prefix] = '/';
		memcpy(edited->models[detail] + prefix + 1, relative, length + 1);
	}
	return 1;
}

static int TestAnimationSave(const struct NativeCharacterMetadata *entry, int animation, int source, void *context)
{
	(void)context;
	((struct NativeCharacterMetadata *)entry)->animations[animation] = (unsigned char)source;
	return 1;
}

static int TestRefuseExhaustSave(const struct NativeCharacterMetadata *edited)
{
	(void)edited;
	return 0;
}

static void TestExhaustEditor(void)
{
	CTR_TEST_SECTION("exhaust preview and per-field saves");
	struct CharacterModelMenu menu = {0};
	struct CharacterModelMenuSave save = {.exhausts = NativeCharacterLibrary_Save};
	struct NativeCharacterMetadata entry = {0};
	strcpy(entry.base, "polar");
	struct GamepadBuffer *pad = &GAMEPADS->gamepad[0];
	pad->stickRX = 128;
	pad->buttonsHeldCurrFrame = 0;
	MM_CharacterModels_Open(&menu, &entry, CHARACTER_MODEL_MENU_EXHAUSTS);
	CTR_TEST_CHECK(menu.layout.count == 2 && !menu.exhausts.configured, "legacy outlets appear without an override");
	struct Instance kart = {.scale = {FP_ONE, FP_ONE, FP_ONE}};
	kart.matrix = (MATRIX){.m = {{FP_ONE, 0, 0}, {0, FP_ONE, 0}, {0, 0, FP_ONE}}};
	struct Driver driver = {.instSelf = &kart};
	struct Driver *previous = s_tracker.drivers[MM_CHARACTER_PREVIEW_PLAYER];
	s_tracker.drivers[MM_CHARACTER_PREVIEW_PLAYER] = &driver;
	pad->stickRY = 128;
	struct CharacterModelMenu sample = menu;
	sample.exhausts.outlets[0] = (struct VehExhaustOutlet){-255, 0, 123, -180, 90, VEH_FLAME_AUTO};
	char outletLabel[48];
	CharacterExhaust_Label(outletLabel, sizeof(outletLabel), 0);
	s_observedLabel = outletLabel;
	CharacterExhaust_DrawRow(&sample, 0, 0, s_buffer.otMem.uiOT);
	s_observedLabel = NULL;
	s_observingRow = false;
	CTR_TEST_CHECK(strcmp(s_valueText, "X-255 Y   0 Z 123  H  90 V-180") == 0, "list aligns position, yaw and pitch");
	int prepares = s_modelPrepares;
	CTR_TEST_CHECK(CharacterModels_Rows(&menu) == 4, "two outlets, add and reset");
	menu.row = 2;
	save.exhausts = TestRefuseExhaustSave;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.layout.count == 2 && menu.message, "failed add preserves the list");
	save.exhausts = NativeCharacterLibrary_Save;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.outlet == 2 && menu.layout.count == 3, "add opens the new outlet");
	menu.row = EXHAUST_SHAPE;
	save.exhausts = TestRefuseExhaustSave;
	MM_CharacterModels_Update(&menu, &entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(menu.message && menu.exhausts.outlets[2].shape == VEH_FLAME_AUTO, "failed shape edit keeps Auto");
	save.exhausts = NativeCharacterLibrary_Save;
	MM_CharacterModels_Update(&menu, &entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(!menu.message && menu.layout.poses[2].shape == VEH_FLAME_RIGHT, "left wraps Auto to Right");
	MM_CharacterModels_Update(&menu, &entry, BTN_RIGHT, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(s_characterFixture.exhausts.outlets[2].shape == VEH_FLAME_CENTER &&
	               menu.layout.poses[2].shape == VEH_FLAME_CENTER, "shape saves and previews immediately");
	menu.row = EXHAUST_ROTATION;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_UP, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	menu.row = EXHAUST_DUPLICATE;
	save.exhausts = TestRefuseExhaustSave;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.outlet == 2 && menu.layout.count == 3 && menu.message, "failed duplicate stays on the original");
	save.exhausts = NativeCharacterLibrary_Save;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.outlet == 3 && menu.row == EXHAUST_POSITION && menu.layout.count == 4 &&
	               !memcmp(&menu.exhausts.outlets[2], &menu.exhausts.outlets[3], sizeof(struct VehExhaustOutlet)),
	               "duplicate opens an identical copy");
	menu.row = EXHAUST_DUPLICATE;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	menu.row = EXHAUST_DUPLICATE;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.layout.count == 5 && menu.outlet == 4, "duplicate stops at five");
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	CTR_TEST_CHECK(menu.row == 4 && menu.firstRow > 0 && menu.outlet == VEH_EXHAUST_ALL, "back selects the copy in the list");
	menu.row = 5;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	CTR_TEST_CHECK(CharacterModels_Rows(&menu) == VEH_EXHAUST_MAX + 1 && s_characterFixture.exhausts.count == VEH_EXHAUST_MAX,
	               "six outlets leave only reset below the list");
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == VEH_EXHAUST_MAX && s_previewFlames == VEH_EXHAUST_MAX, "list starts with both effects");
	menu.row = 1;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(s_previewOutlets == 0, "opening an outlet clears all previous smoke");
	struct VehExhaustOutlet initial = menu.exhausts.outlets[1];
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == 1 && s_previewOutlet == 1, "detail isolates the second outlet");
	MM_CharacterModels_Update(&menu, &entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(menu.exhausts.outlets[1].x == initial.x, "coordinates are read-only outside adjustment mode");
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlet == 1 && s_previewOutlets == 1 && s_previewFlame == 1 && s_previewFlames == 1,
	               "position isolates both effects for the second outlet");
	MM_CharacterModels_Update(&menu, &entry, BTN_SQUARE, &save);
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == 1 && !s_previewFlames && menu.adjustment.active, "Square selects smoke while adjusting");
	MM_CharacterModels_Update(&menu, &entry, BTN_SQUARE, &save);
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(!s_previewOutlets && s_previewFlames == 1 && s_previewFlame == 1, "flame mode clears old smoke");
	MM_CharacterModels_Update(&menu, &entry, BTN_SQUARE, &save);
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == 1 && s_previewFlames == 1 && menu.adjustment.active, "Square cycles back to both");
	uint16_t rotation = menu.rotation;
	CTR_TEST_CHECK(rotation + MM_CHARACTER_SELECT_ANGLE_OFFSET == ANG_PI, "exhaust editing starts directly behind the kart");
	pad->stickRX = 255;
	pad->stickRY = 0;
	MM_CharacterModels_Update(&menu, &entry, BTN_L2, &save);
	CTR_TEST_CHECK(menu.adjustment.active && menu.row == EXHAUST_POSITION && menu.rotation == rotation &&
	               menu.exhausts.outlets[1].x == initial.x - 1 && menu.exhausts.outlets[1].y == initial.y + 1 &&
	               menu.exhausts.outlets[1].z == initial.z + 1, "from behind, right decreases X, up raises Y and L2 moves toward the nose");
	pad->stickRX = pad->stickRY = 128;
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	CTR_TEST_CHECK(!menu.adjustment.active && !memcmp(&initial, &menu.exhausts.outlets[1], sizeof(initial)),
	               "back restores just the active field");
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == 1, "cancel stays in detail");
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	pad->stickRX = 192;
	MM_CharacterModels_Update(&menu, &entry, 0, &save);
	CTR_TEST_CHECK(menu.exhausts.outlets[1].x == initial.x, "a light touch retains fractional motion");
	MM_CharacterModels_Update(&menu, &entry, 0, &save);
	CTR_TEST_CHECK(menu.exhausts.outlets[1].x == initial.x - 1, "two half-speed steps move one coordinate");
	pad->stickRX = 128;
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	kart.matrix = (MATRIX){.m = {{0, 0, FP_ONE}, {0, FP_ONE, 0}, {-FP_ONE, 0, 0}}};
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_RIGHT | BTN_UP, &save);
	CTR_TEST_CHECK(menu.exhausts.outlets[1].x == initial.x - 1 && menu.exhausts.outlets[1].y == initial.y + 1 &&
	               menu.exhausts.outlets[1].z == initial.z, "direction buttons keep the stick's local axes after a quarter turn");
	MM_CharacterModels_Update(&menu, &entry, BTN_R2, &save);
	CTR_TEST_CHECK(menu.exhausts.outlets[1].z == initial.z - 1 && menu.exhausts.outlets[1].x == initial.x - 1,
	               "R2 changes only local Z after turning the preview");
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_DOWN, &save);
	CTR_TEST_CHECK(menu.row == EXHAUST_ROTATION, "confirm resumes navigation");
	CTR_TEST_CHECK(s_characterFixture.exhausts.outlets[1].x == initial.x - 1, "confirm saves position without leaving the editor");
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == 1, "accept stays in detail");
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlet == 1 && s_previewOutlets == 1, "rotation isolates the selected outlet");
	MM_CharacterModels_Update(&menu, &entry, BTN_DOWN, &save);
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	CTR_TEST_CHECK(menu.exhausts.outlets[1].pitch == 0 && menu.exhausts.outlets[1].z == initial.z - 1,
	               "cancelling aim keeps the accepted position");
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	pad->stickRX = 255;
	pad->stickRY = 0;
	pad->buttonsHeldCurrFrame = BTN_R1;
	MM_CharacterModels_Update(&menu, &entry, 0, &save);
	pad->stickRX = pad->stickRY = 128;
	pad->buttonsHeldCurrFrame = 0;
	save.exhausts = TestRefuseExhaustSave;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(menu.adjustment.active && menu.message && s_characterFixture.exhausts.outlets[1].pitch == 0,
	               "a failed rotation save leaves the adjustment open for retry");
	save.exhausts = NativeCharacterLibrary_Save;
	MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(!menu.adjustment.active && !menu.message && s_characterFixture.exhausts.outlets[1].pitch == 1,
	               "retry saves the angle directly");
	CTR_TEST_CHECK(menu.layout.poses[1].position[0] == initial.x - 1 && menu.layout.poses[1].rotation[0][2] > 0 &&
	               menu.exhausts.outlets[1].pitch == 1 && menu.rotation != rotation &&
	               menu.exhausts.outlets[0].yaw == 0 && !entry.exhausts.configured && s_modelPrepares == prepares,
	               "aiming updates one jet while R1 turns the view without reloading the model");
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	s_previewOutlets = 0;
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == VEH_EXHAUST_MAX && (s_tracker.renderFlags & RENDER_FLAG_PARTICLES),
	               "the preview emits racing smoke for all six outlets");
	for (int i = VEH_EXHAUST_MAX; i > 0; i--)
	{
		menu.row = 0;
		MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
		menu.row = EXHAUST_DELETE;
		MM_CharacterModels_Update(&menu, &entry, BTN_CROSS, &save);
		CTR_TEST_CHECK(menu.layout.count == i - 1 && menu.outlet == VEH_EXHAUST_ALL, "delete returns to the shorter list");
	}
	MM_CharacterModels_Draw(&menu, &entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_previewOutlets == 0, "zero immediately clears the previous smoke");
	s_tracker.drivers[MM_CHARACTER_PREVIEW_PLAYER] = previous;
	CTR_TEST_CHECK(!menu.layout.count && CharacterModels_Rows(&menu) == 2, "zero leaves only add and reset");
	MM_CharacterModels_Update(&menu, &entry, BTN_TRIANGLE, &save);
	CTR_TEST_CHECK(s_characterFixture.exhausts.configured && !s_characterFixture.exhausts.count, "back preserves the saved zero count");
	MM_CharacterModels_Open(&menu, &s_characterFixture, CHARACTER_MODEL_MENU_EXHAUSTS);
	menu.row = 1;
	MM_CharacterModels_Update(&menu, &s_characterFixture, BTN_CROSS, &save);
	CTR_TEST_CHECK(!s_characterFixture.exhausts.configured && menu.layout.count == 2, "reset saves the standard pair immediately");
	MM_CharacterModels_Close(&menu);
}

static void TestSharedCharacterModelMenu(void)
{
	CTR_TEST_SECTION("shared installed and import character model editor");
	struct CharacterModelMenu menu = {0};
	struct NativeCharacterMetadata *entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { CtrTest_Bail("cannot allocate model menu snapshot"); }
	snprintf(entry->base, sizeof(entry->base), "polar");
	snprintf(entry->directory, sizeof(entry->directory), "prepared/character");
	s_modelChoices = 2;
	struct GamepadBuffer *pad = &GAMEPADS->gamepad[0];
	pad->stickRX = 128;
	pad->buttonsHeldCurrFrame = 0;
	const struct CharacterModelMenuSave save = {TestModelSave, TestAnimationSave, NativeCharacterLibrary_Save, NULL};
	CTR_TEST_CHECK(MM_CharacterModels_Open(&menu, entry, CHARACTER_MODEL_MENU_MODELS),
	               "the shared model menu scans the staged package independently of the installed library");
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(menu.rotation == 0, "neutral input leaves the model still");
	pad->stickRX = 255;
	MM_CharacterModels_Update(&menu, entry, 0, &save);
	uint16_t turned = menu.rotation;
	CTR_TEST_CHECK(turned > 0, "right stick turns the preview");
	pad->stickRX = 128;
	CTR_TEST_CHECK(strstr(entry->models[NATIVE_CHARACTER_MODEL_HI], "models/hi.ctr") != NULL, "right from fallback selects the first available model");
	MM_CharacterModels_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(strcmp(entry->models[NATIVE_CHARACTER_MODEL_HI], entry->models[NATIVE_CHARACTER_MODEL_MED]) == 0, "the same available model can be selected independently for MED");
	MM_CharacterModels_Update(&menu, entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(entry->models[NATIVE_CHARACTER_MODEL_HI][0] != '\0' && entry->models[NATIVE_CHARACTER_MODEL_MED][0] == '\0', "changing MED to fallback preserves HI");
	CTR_TEST_CHECK(menu.rotation == turned, "release and model changes preserve the angle");
	pad->buttonsHeldCurrFrame = BTN_L1;
	MM_CharacterModels_Update(&menu, entry, 0, &save);
	CTR_TEST_CHECK(menu.rotation < turned, "held left shoulder rotates without a tap");
	pad->buttonsHeldCurrFrame = BTN_R1;
	MM_CharacterModels_Update(&menu, entry, 0, &save);
	pad->buttonsHeldCurrFrame = 0;
	CTR_TEST_CHECK(menu.rotation == turned, "opposite shoulder restores the angle");
	MM_CharacterModels_Update(&menu, entry, 0, &save);
	int prepares = s_modelPrepares;
	MM_CharacterModels_Draw(&menu, entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, "Rotate"), "the footer shows rotation controls");
	menu.message = "Save failed";
	MM_CharacterModels_Draw(&menu, entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(!strcmp(s_lastPrompt, menu.message), "save errors take precedence over rotation controls");
	CTR_TEST_CHECK(s_previewRotation == turned, "drawing uses the angle prepared during input");
	CTR_TEST_CHECK(s_modelPrepares == prepares, "drawing uses the preview prepared during input and performs no model discovery or loading");
	CTR_TEST_CHECK(!MM_CharacterModels_Update(&menu, entry, BTN_TRIANGLE, &save) && menu.models == NULL,
	               "back releases shared model and viewport resources");
	CTR_TEST_CHECK(MM_CharacterModels_Open(&menu, entry, CHARACTER_MODEL_MENU_ANIMATIONS), "the animation page opens over the same package");
	CTR_TEST_CHECK(menu.rotation == 0, "reopening resets the preview angle");
	pad->stickRX = 0;
	MM_CharacterModels_Update(&menu, entry, 0, &save);
	pad->stickRX = 255;
	MM_CharacterModels_Update(&menu, entry, 0, &save);
	pad->stickRX = 128;
	CTR_TEST_CHECK(menu.rotation == 0, "opposite stick inputs cancel across angle wraparound");
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_FALLBACK,
	               "a model without its own frames steps from off to fallback, skipping custom");
	MM_CharacterModels_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_OFF,
	               "custom is not offered without the model's own frames");
	MM_CharacterModels_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterModels_Update(&menu, entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(entry->animations[NATIVE_CHARACTER_ANIMATION_REVERSE] == NATIVE_CHARACTER_SOURCE_FALLBACK &&
	               entry->animations[NATIVE_CHARACTER_ANIMATION_TURN] == NATIVE_CHARACTER_SOURCE_OFF &&
	               menu.previewAnimation == NATIVE_CHARACTER_ANIMATION_REVERSE,
	               "each animation keeps its own source and the preview plays the selected one");
	MM_CharacterModels_Close(&menu);
	s_modelChoices = 0;
	free(entry);
}

static int TestVoicesSave(const struct NativeCharacterMetadata *entry, int source, bool muteMissing, void *context)
{
	(void)context;
	((struct NativeCharacterMetadata *)entry)->voices = (unsigned char)source;
	((struct NativeCharacterMetadata *)entry)->muteMissingVoices = muteMissing;
	return 1;
}

static void TestSharedCharacterVoiceMenu(void)
{
	CTR_TEST_SECTION("shared installed and import character voice page");
	struct CharacterVoiceMenu menu;
	struct NativeCharacterMetadata *entry = calloc(1, sizeof(*entry));
	if (entry == NULL) { CtrTest_Bail("cannot allocate voice menu snapshot"); }
	snprintf(entry->base, sizeof(entry->base), "polar");
	const struct CharacterVoiceMenuSave save = {TestVoicesSave, NULL};
	MM_CharacterVoices_Open(&menu);
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->voices == NATIVE_CHARACTER_SOURCE_OFF, "a package without voices plays custom as fallback and steps on to off");
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->voices == NATIVE_CHARACTER_SOURCE_FALLBACK, "custom is not offered without the package's own voices");
	snprintf(entry->xaVoices[0], sizeof(entry->xaVoices[0]), "prepared/voices/boost_1.xa");
	MM_CharacterVoices_Update(&menu, entry, BTN_LEFT, &save);
	CTR_TEST_CHECK(entry->voices == NATIVE_CHARACTER_SOURCE_CUSTOM, "custom returns once the package has a voice");
	MM_CharacterVoices_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(menu.row == CHARACTER_VOICE_MENU_MISSING && entry->muteMissingVoices && entry->voices == NATIVE_CHARACTER_SOURCE_CUSTOM,
	               "an incomplete custom set chooses silence for its missing voices");
	entry->voices = NATIVE_CHARACTER_SOURCE_FALLBACK;
	MM_CharacterVoices_Update(&menu, entry, BTN_RIGHT, &save);
	CTR_TEST_CHECK(entry->muteMissingVoices, "the missing choice is locked unless custom voices are incomplete");
	MM_CharacterVoices_Update(&menu, entry, BTN_DOWN, &save);
	MM_CharacterVoices_Update(&menu, entry, BTN_CROSS, &save);
	CTR_TEST_CHECK(s_lastMenuSound == CustomCharacter_ShortVoiceSound(POLAR, 0) && sdata->customCharacterVoicePreview == NULL,
	               "confirming a voice plays the base's sound with the entry speaking only for that call");
	for (int i = 0; i < CHARACTER_VOICE_MENU_ROWS; i++) { MM_CharacterVoices_Update(&menu, entry, BTN_DOWN, &save); }
	MM_CharacterVoices_Draw(&menu, entry, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(menu.row == CHARACTER_VOICE_MENU_FIRST_VOICE && menu.scroll == 0, "the voice list scrolls and wraps through every voice");
	CTR_TEST_CHECK(!MM_CharacterVoices_Update(&menu, entry, BTN_TRIANGLE, &save), "back leaves the voice page");
	free(entry);
}

int main(void)
{
	// Other unity-build menus use these shared helpers; this suite tests Config only.
	sdata->gGT = &s_tracker;
	s_initialConfig = g_config;
	sdata->gGamepads = &sdata->gamepadSystem;
	sdata->lngStrings = s_strings;
	s_strings[LNG_OPTIONS] = "OPTIONS";
	s_strings[LNG_FX] = "FX:";
	s_strings[LNG_MUSIC] = "MUSIC:";
	s_strings[LNG_VOICE] = "VOICE:";
	s_strings[LNG_MODE] = "MODE:";
	s_strings[LNG_MONO] = "MONO";
	s_strings[LNG_STEREO] = "STEREO";
	s_tracker.backBuffer = &s_buffer;
	CTR_TEST_SECTION("import text editing");
	struct TrackImportReviewView review = {.title = "Circuit", .author = "Author", .row = TRACK_REVIEW_TITLE};
	s_promptDraws = 0;
	CustomTracks_DrawImportReview(&review, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_promptDraws == 0, "the editing hint is hidden while not typing");
	review.editing = 1;
	review.editingValue = "Circuit";
	data.font_charPixHeight[FONT_SMALL] = 8;
	sdata->frameCounter = 0;
	s_cursorDraws = 0;
	CustomTracks_DrawImportReview(&review, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_promptDraws == 1 && s_cursorDraws == 1, "editing shows the hint and cursor");
	CTR_TEST_CHECK(s_promptY == SCREEN_HEIGHT - 12 && s_promptRect.y + s_promptRect.h == SCREEN_HEIGHT,
	               "the hint box is positioned at the bottom of the screen");
	CTR_TEST_CHECK(s_promptOrder < s_promptBoxOrder && s_promptBoxOrder < s_frameOrder,
	               "the reversed ordering table draws the hint text and box above the menu");
	sdata->frameCounter = 15;
	s_cursorDraws = 0;
	CustomTracks_DrawImportReview(&review, &s_tracker, s_buffer.otMem.uiOT);
	CTR_TEST_CHECK(s_cursorDraws == 0, "the editing cursor blinks off");
	data.font_charPixHeight[FONT_SMALL] = 0;
	TestProfileMenu();
	TestNavigation();
	TestRomMenu();
	TestTrackImportMenu();
	TestCharacterManagementMenu();
	TestSharedCharacterModelMenu();
	TestExhaustEditor();
	TestSharedCharacterVoiceMenu();
	CTR_TEST_SECTION("Main-menu session");
	TestSession(CONFIG_MENU_MAIN, MAIN_MENU);
	CTR_TEST_SECTION("Paused race session");
	TestSession(CONFIG_MENU_PAUSE, ARCADE_MODE | PAUSE_1);
	CTR_TEST_SECTION("Reopening resets section navigation");
	struct RectMenu caller = {0};
	MM_ConfigMenu_Open(&caller, CONFIG_MENU_MAIN);
	sdata->ptrActiveMenu = sdata->ptrDesiredMenu;
	SetInput(BTN_CROSS, 0);
	UpdateMenu();
	MM_ConfigMenu_Open(&caller, CONFIG_MENU_PAUSE);
	CTR_TEST_CHECK(s_currentSection == -1 && s_configScroll.offset == 0,
	               "a new session starts at the section list with reset scrolling");
	CTR_TEST_SECTION("Pause availability policy");
	TestAvailability();
	TestLanguagePicker();
	TestRetailDiscPreference();
	TestExportActiveLanguage();
	CTR_TEST_SECTION("Main-menu editing and values");
	TestEditing(CONFIG_MENU_MAIN);
	TestCharacterSelectionTools();
	CTR_TEST_SECTION("Paused editing, disabled values and colors");
	TestEditing(CONFIG_MENU_PAUSE);
	CTR_TEST_SECTION("Disabling Developer Hacks while paused");
	TestDeveloperGate();
	CTR_TEST_SECTION("Audio from the main menu");
	TestJukeBrowser();
	TestAssignmentSummaries();
	TestAudio(CONFIG_MENU_MAIN, MAIN_MENU);
	CTR_TEST_SECTION("Audio while paused");
	TestAudio(CONFIG_MENU_PAUSE, ARCADE_MODE | PAUSE_1);
	CTR_TEST_SECTION("Pause entry points, hub cleanup, return and Resume");
	TestPauseEntryPoints();
	CTR_TEST_CHECK(FullScreenMenu_CycleChoice(-10, 3, 1) >= 0 && FullScreenMenu_CycleChoice(-10, 3, -1) < 3,
	               "cycling a choice stored out of range still lands on a valid index");
	return CtrTest_Summary();
}

struct ScreenElementCapture screenElements;
