#include <platform/music/cseq_song.h>
#include <platform/music/xa/native_music_xa.h>

enum JukeGroup { JB_MENUS, JB_LEVELS, JB_HUBS, JB_BOSSES, JB_SCENES, JB_MASKS, JB_CUSTOM_TRACKS };

struct JukeCue
{
	int level;
	enum MusicEvent event;
	unsigned cue;
};

static const struct JukeCue s_jukeScenes[] = {
	{NAUGHTY_DOG_CRATE, MUSIC_EVENT_NONE, HOWL_SONG_ND_CRATE},
	{INTRO_RACE_TODAY, MUSIC_EVENT_NONE, HOWL_SONG_INTRO_RACE},
	{OXIDE_ENDING, MUSIC_EVENT_NONE, HOWL_SONG_OXIDE_END},
	{OXIDE_TRUE_ENDING, MUSIC_EVENT_NONE, HOWL_SONG_OXIDE_TRUE},
	{CREDITS_CRASH, MUSIC_EVENT_NONE, HOWL_SONG_CREDITS},
	{0, MUSIC_EVENT_VICTORY, MUSIC_XA_VICTORY},
	{0, MUSIC_EVENT_DEFEAT, MUSIC_XA_DEFEAT},
	{0, MUSIC_EVENT_START_RACE, MUSIC_XA_START_RACE},
	{0, MUSIC_EVENT_FINAL_LAP_JINGLE, MUSIC_XA_FINAL_LAP},
};

static const struct JukeCue s_jukeMasks[] = {
	{0, MUSIC_EVENT_AKU, CSEQ_SONG_AKU},
	{0, MUSIC_EVENT_UKA, CSEQ_SONG_UKA},
};

static const struct MusicEntry *Juke_OriginalCue(int index)
{
	unsigned cue = s_juke.group == JB_BOSSES ? HOWL_SONG_BOSS_RACE :
	    s_juke.group == JB_MASKS ? s_jukeMasks[index].cue : s_jukeScenes[index].cue;
	bool xa = s_juke.group == JB_SCENES && s_jukeScenes[index].event;
	for (size_t i = 0; i < s_juke.catalog.count; i++)
	{
		const struct MusicEntry *song = &s_juke.catalog.songs[i];
		for (const struct MusicSource *src = song->sources; src; src = src->next)
		{
			if (xa ? src->origin != MUSIC_DISC || song->format != MUSIC_XA : !src->howl) { continue; }
			if ((s_juke.group == JB_MASKS ? src->section : src->song) == cue) { return song; }
		}
	}
	return NULL;
}

static const int s_jukeGroups[] = {
	LNG_EXPANDED_JB_MENUS, LNG_EXPANDED_JB_LEVEL,
	LNG_EXPANDED_JB_HUBS, LNG_EXPANDED_ADVENTURE_RANDOMIZE_BOSSES,
	LNG_EXPANDED_JB_SCENE, LNG_EXPANDED_JB_INVINCIBILITY, LNG_EXPANDED_ADVENTURE_RANDOMIZE_POOL_CUSTOM,
};

static const struct
{
	int first, last;
} s_jukeLevels[] = {
	[JB_MENUS] = {MAIN_MENU_LEVEL, MAIN_MENU_LEVEL},
	[JB_LEVELS] = {DINGO_CANYON, LAB_BASEMENT},
	[JB_HUBS] = {GEM_STONE_VALLEY, CITADEL_CITY},
};

static int Juke_TargetCount(void)
{
	if (s_juke.group == JB_SCENES) { return len(s_jukeScenes); }
	if (s_juke.group == JB_MASKS) { return len(s_jukeMasks); }
	if (s_juke.group == JB_BOSSES) { return len(data.lng_challenge); }
	if (s_juke.group == JB_CUSTOM_TRACKS) { return (int)NativeTrackRegistry_Count(NativeTrackLibrary_Current()); }
	return s_jukeLevels[s_juke.group].last - s_jukeLevels[s_juke.group].first + 1;
}

static const struct NativeTrackMetadata *Juke_CustomTarget(int row)
{
	return NativeTrackRegistry_Get(NativeTrackLibrary_Current(), NATIVE_TRACK_CUSTOM_ID_BASE + row - 1);
}

static struct MusicTarget Juke_Target(int row, char *name)
{
	int index = row - 1;
	struct MusicTarget target = {.boss = -1};
	const char *label = NULL;
	if (s_juke.group == JB_SCENES || s_juke.group == JB_MASKS)
	{
		const struct JukeCue *cue = s_juke.group == JB_MASKS ? &s_jukeMasks[index] : &s_jukeScenes[index];
		target.level = cue->level;
		target.event = cue->event;
		if (name)
		{
			const struct MusicEntry *song = Juke_OriginalCue(index);
			label = song ? song->sources->name : LANG_GetString(LNG_EXPANDED_ROM_MISSING);
		}
	}
	else if (s_juke.group == JB_BOSSES)
	{
		target.boss = index;
		label = LANG_GetString(data.lng_challenge[index]);
	}
	else if (s_juke.group == JB_CUSTOM_TRACKS)
	{
		const struct NativeTrackMetadata *track = Juke_CustomTarget(row);
		if (track) { target.track = track->identity; label = track->title; }
	}
	else
	{
		target.level = s_jukeLevels[s_juke.group].first + index;
		label = s_juke.group == JB_MENUS ? LANG_GetString(LNG_EXPANDED_JB_MENU) :
		    sdata->lngStrings[data.metaDataLEV[target.level].name_LNG];
	}
	if (name) { Juke_Name(name, label); }
	return target;
}

static const struct MusicEntry *Juke_AssignedName(char *out, const struct MusicSelection *item)
{
	const struct MusicEntry *song = MusicCatalog_Resolve(&s_juke.catalog, item);
	const char *name = LANG_GetString(s_juke.scan == MUSIC_SCANNING ? LNG_LOADING : LNG_EXPANDED_ROM_MISSING);
	if (song) { name = song->sources->name; }
	Juke_Name(out, name);
	return song;
}

static void Juke_Summary(int row, struct JukeSummary *summary)
{
	summary->row = row;
	if (s_juke.page == JB_TARGETS)
	{
		struct MusicTarget target = Juke_Target(row, summary->name);
		struct MusicRule rule = MusicAssignments_Get(target);
		if (rule.count > 1)
		{
			snprintf(summary->value, sizeof(summary->value), "%.100s (%zu)", LANG_GetString(LNG_EXPANDED_JB_POOL), rule.count);
		}
		else if (rule.count) { Juke_AssignedName(summary->value, rule.items); }
		else { Juke_Name(summary->value, LANG_GetString(LNG_EXPANDED_CONFIG_ORIGINAL)); }
	}
	else
	{
		const struct MusicSelection *item = &s_juke.draft.items[row - 1];
		const struct MusicEntry *song = Juke_AssignedName(summary->name, item);
		const char *value = !song ? "" : song->bankId ? Juke_BankLabel(item->bank) : s_jukeFormats[song->format];
		Juke_Name(summary->value, value);
		Juke_Name(summary->origin, song ? Juke_Origin(song->sources) : "");
	}
	ContentText_Trim(summary->name, FULLSCREEN_MENU_CONTENT_W / 2 - 3 * FULLSCREEN_MENU_ROW_PADDING, FONT_SMALL);
}

// Keep only the rows visible on screen. Menu rendering never loads assignment data.
static void Juke_PrepareSummaries(const struct JukeList *list, int rows)
{
	int start = list->scroll.offset + 1;
	int count = s_juke.page == JB_TARGETS ? rows - 1 : (int)s_juke.draft.count;
	int end = SDL_min(count, FullScreenMenu_VisibleEnd(&list->scroll, rows) - 1);
	for (int row = start; row <= end; row++)
	{
		struct JukeSummary *summary = &s_juke.summaries[row % len(s_juke.summaries)];
		if (summary->row != row) { Juke_Summary(row, summary); }
	}
}

static bool Juke_PreviewTarget(int row)
{
	struct MusicTarget target = Juke_Target(row, NULL);
	if (Juke_PreviewRule(&s_juke.catalog, MusicAssignments_Get(target), NULL)) { return true; }
	if (target.boss >= 0 || s_juke.group == JB_SCENES || s_juke.group == JB_MASKS)
	{
		const struct MusicEntry *song = Juke_OriginalCue(row - 1);
		if (!song) { return false; }
		struct MusicSelection item = {.song = song->id};
		return Juke_PreviewRule(&s_juke.catalog, (struct MusicRule){&item, 1}, NULL);
	}
	if (target.track) { Juke_PreviewLocal(Juke_CustomTarget(row)); }
	else { MusicPreview_Request(target.level, NULL); }
	return true;
}

static void Juke_PreviewAssignment(int row)
{
	if (s_juke.page == JB_EDIT && row > (int)s_juke.draft.count)
	{
		s_juke.pending = 0;
		return;
	}
	if (!Juke_PreviewDue(row)) { return; }
	if (s_juke.page == JB_EDIT)
	{
		s_juke.item = row - 1;
		Juke_Select(s_juke.draft.items[s_juke.item], NULL);
		return;
	}
	if (Juke_PreviewTarget(row)) { s_juke.preview = true; }
	else { Juke_PreviewFailed(); }
}

static void Juke_TargetInput(int row, bool confirm, u32 buttons)
{
	if (!row)
	{
		const struct FullScreenMenu_Row category = {.kind = FULLSCREEN_ROW_CHOICE, .numChoices = len(s_jukeGroups)};
		if (Juke_ChangeChoice(&category, &s_juke.group, buttons, confirm)) { SDL_zeroa(s_juke.summaries); }
	}
	else if (confirm)
	{
		char name[JB_NAME];
		struct MusicTarget target = Juke_Target(row, name);
		Juke_Edit(target, name);
	}
}
