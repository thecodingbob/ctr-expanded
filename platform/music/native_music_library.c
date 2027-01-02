#include <platform/music/music_job.h>
#include <platform/native_assets.h>
#include <platform/native_disc_image.h>
#include <platform/custom-tracks/native_track_library.h>
#include "catalog_internal.h"
#include <platform/native_xa_table.h>
#include <platform/music/xa/native_music_xa.h>

static const char s_howlFile[] = "SOUNDS/KART.HWL";
static char s_xnfFile[] = "XA/ENG.XNF";

struct MusicInputs
{
	char directory[NATIVE_DISC_IMAGE_PATH_MAX];
	char base[NATIVE_DISC_IMAGE_PATH_MAX], xnf[NATIVE_DISC_IMAGE_PATH_MAX];
};

static bool CaptureInputs(struct MusicInputs *inputs)
{
	if (!NativeAssets_BuildPath("music", inputs->directory, sizeof(inputs->directory))) { return false; }
	const char *base = NativeDiscImage_Path(NATIVE_DISC_IMAGE_BASE);
	if (base) { SDL_strlcpy(inputs->base, base, sizeof(inputs->base)); }
	if (!NativeAssets_ResolvePath(s_xnfFile, inputs->xnf, sizeof(inputs->xnf))) { inputs->xnf[0] = 0; }
	return true;
}

static bool AppendRaceCues(struct MusicCatalog *catalog, const unsigned char *bytes, size_t size)
{
	static const unsigned char tracks[] = {MUSIC_XA_VICTORY, MUSIC_XA_DEFEAT, MUSIC_XA_START_RACE, MUSIC_XA_FINAL_LAP};
	uint64_t id = MusicHash(MUSIC_HASH_START, (const unsigned char *)s_xnfFile, sizeof(s_xnfFile) - 1);
	for (size_t i = 0; i < SDL_arraysize(tracks); i++)
	{
		const unsigned char *entry = NativeXA_TrackEntry(bytes, size, NATIVE_XA_MUSIC, tracks[i]);
		if (!entry || (int16_t)NativeBytes_ReadLE16(entry + 2) <= 0) { continue; }
		char label[24];
		SDL_snprintf(label, sizeof(label), "CTR XA %u", tracks[i]);
		struct MusicSource source = {.path = s_xnfFile, .name = label, .song = tracks[i],
		                             .origin = MUSIC_DISC, .game = "CTR"};
		// Identify the cue by its retail index without scanning the interleaved audio.
		if (!MusicCatalog_Add(catalog, MUSIC_XA, MUSIC_SCENE, MusicHash(id, &tracks[i], 1), 0, &source)) { return false; }
	}
	return true;
}

static bool ReadRaceCues(struct MusicCatalog *catalog, struct NativeDiscImage *reader, const char *host)
{
	size_t size = 0;
	void *data = *host ? SDL_LoadFile(host, &size) : NULL;
	if (data)
	{
		bool ok = AppendRaceCues(catalog, data, size);
		SDL_free(data);
		return ok;
	}
	struct NativeAssetsByteBuffer bytes = {0};
	if (!reader || !NativeDiscImage_ReadFileBytesFrom(reader, s_xnfFile, 0, &bytes.data, &bytes.size)) { return true; }
	bool ok = AppendRaceCues(catalog, bytes.data, bytes.size);
	NativeAssets_FreeBytes(&bytes);
	return ok;
}

static bool LoadInputs(struct MusicCatalog *catalog, const struct MusicSource *tracks,
                       const struct MusicInputs *inputs)
{
	struct MusicCatalog next = {0};
	struct NativeDiscImage *reader = *inputs->base ? NativeDiscImage_OpenReader(inputs->base) : NULL;
	if (*inputs->base && !reader)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Music: cannot reopen CTR image %s: %s", inputs->base, SDL_GetError());
		next.rejected++;
	}
	else if (reader)
	{
		// Retail identities and banks always come from the same NTSC-U image.
		int size = 0;
		if (NativeDiscImage_ReadFileBytesFrom(reader, s_howlFile, 0, &next.howl, &size) &&
		    MusicCatalog_AppendHowl(&next, next.howl, size))
		{
			next.howlSize = size;
		}
		else
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Music: cannot load %s from %s", s_howlFile, inputs->base);
			MusicCatalog_Clear(&next);
			next.rejected++;
		}
	}
	bool ok = ReadRaceCues(&next, reader, inputs->xnf);
	if (reader) { NativeDiscImage_CloseReader(reader); }
	if (!ok) { MusicCatalog_Clear(&next); return false; }
	if (next.count) { MusicCatalog_ApplyNames(&next, "CTR", "ctr.toml"); }
	return MusicCatalog_Finish(catalog, &next, inputs->directory, tracks);
}

static struct
{
	struct MusicInputs inputs;
	struct MusicSource *tracks;
	struct MusicCatalog catalog, *menu;
	unsigned library;
	SDL_Thread *thread;
	SDL_AtomicInt done;
	bool cached, dirty;
} s_scan;

void MusicLibrary_Changed(const struct MusicCatalog *updated)
{
	// A merge already updated its destination. Never clear a pending rescan.
	if (!updated || updated != (s_scan.menu ? s_scan.menu : &s_scan.catalog))
	{
		s_scan.dirty = true;
	}
}

static int SDLCALL ScanMusicLibrary(void *unused)
{
	(void)unused;
	bool ok = LoadInputs(&s_scan.catalog, s_scan.tracks, &s_scan.inputs);
	MusicCatalog_FreeSources(s_scan.tracks);
	s_scan.tracks = NULL;
	if (!ok) { SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Music: catalog scan failed in %s", s_scan.inputs.directory); }
	SDL_SetAtomicInt(&s_scan.done, 1);
	return ok;
}

void MusicLibrary_Shutdown(void)
{
	if (s_scan.thread) { SDL_WaitThread(s_scan.thread, NULL); }
	MusicCatalog_FreeSources(s_scan.tracks);
	MusicCatalog_Clear(&s_scan.catalog);
	SDL_zero(s_scan);
}

static enum MusicScanResult PrepareLibrary(const struct NativeTrackRegistry *tracks, bool background)
{
	if (s_scan.thread)
	{
		if (background && !SDL_GetAtomicInt(&s_scan.done)) { return MUSIC_SCANNING; }
		int ok = 0;
		SDL_WaitThread(s_scan.thread, &ok);
		s_scan.thread = NULL;
		if (!ok) { MusicLibrary_Shutdown(); return MUSIC_SCAN_FAILED; }
		s_scan.cached = true;
	}
	unsigned library = NativeTrackLibrary_Generation();
	if (!s_scan.cached || library != s_scan.library || s_scan.dirty)
	{
		MusicLibrary_Shutdown();
		s_scan.library = library;
		if (!CaptureInputs(&s_scan.inputs) || !MusicCatalog_TrackSources(tracks, &s_scan.tracks))
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Music: cannot prepare catalog inputs: %s", SDL_GetError());
			MusicLibrary_Shutdown();
			return MUSIC_SCAN_FAILED;
		}
		if (background)
		{
			s_scan.thread = SDL_CreateThread(ScanMusicLibrary, "music-library", NULL);
			if (s_scan.thread) { return MUSIC_SCANNING; }
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Music: cannot start catalog scan: %s", SDL_GetError());
			MusicLibrary_Shutdown();
			return MUSIC_SCAN_FAILED;
		}
		s_scan.cached = ScanMusicLibrary(NULL);
		if (!s_scan.cached) { return MUSIC_SCAN_FAILED; }
	}
	return MUSIC_READY;
}

struct MusicCatalog *MusicLibrary_Get(const struct NativeTrackRegistry *tracks)
{
	// A menu can be editing the same catalog while the menu theme resumes.
	if (s_scan.menu) { return s_scan.menu; }
	return PrepareLibrary(tracks, false) == MUSIC_READY ? &s_scan.catalog : NULL;
}

enum MusicScanResult MusicLibrary_Take(struct MusicCatalog *out, const struct NativeTrackRegistry *tracks)
{
	if (s_scan.menu)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Music: catalog already open in another menu");
		return MUSIC_SCAN_FAILED;
	}
	enum MusicScanResult state = PrepareLibrary(tracks, true);
	if (state != MUSIC_READY) { return state; }
	s_scan.menu = out;
	*out = s_scan.catalog;
	s_scan.catalog = (struct MusicCatalog){0};
	s_scan.cached = false;
	return MUSIC_READY;
}

void MusicLibrary_Return(struct MusicCatalog *catalog)
{
	if (s_scan.menu != catalog) { return; }
	s_scan.menu = NULL;
	s_scan.catalog = *catalog;
	*catalog = (struct MusicCatalog){0};
	s_scan.cached = true;
}
