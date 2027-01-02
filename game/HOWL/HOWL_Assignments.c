#include <platform/music/music_assignments.h>
#include "MusicCheckpoint.h"

static struct MusicTarget Music_CurrentTarget(void)
{
	const struct GameTracker *g = sdata->gGT;
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), g->levelID);
	return (struct MusicTarget){
		.level = g->levelID,
		.boss = IS_BOSS_RACE(g->gameMode1) ? AdventureSession_BossIdentity(g->bossID) : -1,
		.track = track ? track->identity : NULL,
	};
}

static void Music_Activate(struct MusicPlayback *p)
{
	MusicBinding_Apply(p);
	/* A local XA pair otherwise intercepts song zero before HOWL. */
	if (p->sequence) { NativeMusicXa_Load(NULL, 0); }
	s_activeMusic = p;
}

static const struct MusicEntry *Music_ResidentSong(const struct MusicCatalog *catalog);

static struct MusicPlayback *Music_PrepareAssignment(struct MusicTarget target, bool resume)
{
	const struct NativeTrackRegistry *tracks = NativeTrackLibrary_Current();
	struct MusicPlayback *p = MusicAssignments_Prepare(target, tracks, resume);
	if (p || !target.track || target.boss >= 0) { return p; }
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(tracks, target.level);
	if (!track || !track->musicPath || track->finalLapPath || NativeTrackLibrary_Music(track) >= 0) { return NULL; }
	const struct MusicCatalog *catalog = MusicLibrary_Get(tracks);
	const struct MusicEntry *song = catalog ? Music_ResidentSong(catalog) : NULL;
	return song ? MusicPlayback_Prepare(catalog, &(struct MusicSelection){.song = song->id}) : NULL;
}

enum { FINAL_LAP_KEEP_TEMPO = UINT16_MAX };
static uint16_t s_finalLapItem;

static void Music_ApplyAssignment(bool resume)
{
	if (!sdata->boolAudioEnabled) { return; }
	struct MusicPlayback *p = Music_PrepareAssignment(Music_CurrentTarget(), resume);
	s_finalLapItem = p ? p->finalLapItem : 0;
	if (p) { Music_Activate(p); }
}

enum MusicChange { MUSIC_REDRAW, MUSIC_OVERRIDE, MUSIC_TEMPORARY, MUSIC_RESTORE };

static void Music_SaveOverride(struct MusicSelection selection)
{
	if (selection.bank == MUSIC_BANK_RANDOM) { selection.bank = s_activeMusic->sequence->bankId; }
	if (selection.count)
	{
		memcpy(s_overrideCorrections, selection.corrections, selection.count * sizeof(*s_overrideCorrections));
	}
	selection.corrections = selection.count ? s_overrideCorrections : NULL;
	s_musicOverride = selection;
}

static struct MusicPlayback *Music_PrepareSelection(const struct MusicSelection *selection)
{
	return MusicPlayback_Prepare(MusicLibrary_Get(NativeTrackLibrary_Current()), selection);
}

/* Retries and direct hub crossings retain resident banks. Leave vanilla
 * transitions untouched when neither side has a music override. */
static bool Music_ChangeInPlace(enum MusicChange change, const struct MusicSelection *selection)
{
	if (!sdata->boolAudioEnabled || MusicPreview_Busy()) { return false; }
	struct MusicTarget target = Music_CurrentTarget();
	struct MusicSelection previous = s_musicOverride;
	if (change == MUSIC_RESTORE && previous.song) { selection = &previous; }
	struct MusicPlayback *replacement = selection ? Music_PrepareSelection(selection) : NULL;
	if (!replacement && (change == MUSIC_OVERRIDE || change == MUSIC_TEMPORARY)) { return false; }
	if (!replacement && !s_activeMusic && !MusicAssignments_Get(target).count) { return false; }
	bool wasAssigned = s_activeMusic != NULL;
	Music_ClearPlayback();
	if (replacement)
	{
		Music_Activate(replacement);
		s_temporaryMusic = change == MUSIC_TEMPORARY;
		if (change == MUSIC_OVERRIDE) { Music_SaveOverride(*selection); }
		else { s_musicOverride = previous; }
		return true;
	}
	struct MusicPlayback *assigned = Music_PrepareAssignment(target, change != MUSIC_REDRAW);
	if (change == MUSIC_REDRAW) { s_finalLapItem = assigned ? assigned->finalLapItem : 0; }
	if (assigned)
	{
		Music_Activate(assigned);
		return true;
	}
	if (!wasAssigned) { return true; }
	NativeMusicXa_Load(NULL, 0);
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), target.level);
	if (target.boss < 0 && track && track->finalLapPath && NativeTrackLibrary_Music(track) < 0)
	{
		NativeMusicXa_Load(track->identity, sdata->vol_Music);
	}
	return true;
}

static bool Music_SwitchSong(enum MusicChange change, const struct MusicSelection *selection)
{
	int tempo = sdata->cseqTempo;
	if (!Music_ChangeInPlace(change, selection)) { return false; }
	if (sdata->audioState != AUDIO_RACE_END) { Music_Adjust(CSEQ_SONG_LEVEL, tempo, NULL, 0); }
	return true;
}

static bool Music_PlayEvent(enum MusicEvent event)
{
	if (!sdata->boolAudioEnabled || MusicPreview_Busy()) { return false; }
	struct MusicTarget target = {.event = event, .boss = -1};
	struct MusicPlayback *p = MusicAssignments_Prepare(target, NativeTrackLibrary_Current(), false);
	if (!p) { return false; }
	struct MusicSelection previous = s_musicOverride;
	Music_ClearPlayback();
	s_musicOverride = previous;
	Music_Activate(p);
	s_musicEvent = event;
	return true;
}

static bool Music_IsRaceJingle(void)
{
	return s_musicEvent == MUSIC_EVENT_START_RACE || s_musicEvent == MUSIC_EVENT_FINAL_LAP_JINGLE;
}

static bool Music_PlayRaceCue(enum MusicEvent event)
{
	if (!Music_PlayEvent(event)) { return false; }
	Music_Adjust(CSEQ_SONG_LEVEL, 0, NULL, 0);
	return true;
}

static unsigned Music_NextRaceIntro(void)
{
	unsigned index = sdata->desiredXA_RaceIntroIndex;
	sdata->desiredXA_RaceIntroIndex = (index + 1) % MUSIC_XA_START_RACE_COUNT;
	return index;
}

static void Music_EndRaceJingle(void)
{
	if (Music_IsRaceJingle()) { Music_ChangeInPlace(MUSIC_RESTORE, NULL); }
}

static bool Music_PlayResult(unsigned index)
{
	if (index != MUSIC_XA_VICTORY && index != MUSIC_XA_DEFEAT) { return false; }
	return Music_PlayRaceCue(index == MUSIC_XA_VICTORY ? MUSIC_EVENT_VICTORY : MUSIC_EVENT_DEFEAT);
}

static int Music_FinalLapTempo(int tempo)
{
	if (!tempo || !s_finalLapItem || s_musicEvent || s_temporaryMusic) { return tempo; }
	if (s_finalLapItem == FINAL_LAP_KEEP_TEMPO) { return 0; }

	struct MusicRule rule = MusicAssignments_Get(Music_CurrentTarget());
	const struct MusicSelection *final = s_finalLapItem <= rule.count ? rule.items[s_finalLapItem - 1].finalLap : NULL;
	s_finalLapItem = 0;
	if (!final || (final->song && !Music_ChangeInPlace(MUSIC_OVERRIDE, final))) { return tempo; }
	s_finalLapItem = FINAL_LAP_KEEP_TEMPO;
	return 0;
}

static void Music_AdjustMask(unsigned song, int tempo)
{
	if (Music_IsRaceJingle() || s_musicEvent == MUSIC_EVENT_VICTORY || s_musicEvent == MUSIC_EVENT_DEFEAT) { return; }
	enum MusicEvent event = song == CSEQ_SONG_AKU ? MUSIC_EVENT_AKU :
	    song == CSEQ_SONG_UKA ? MUSIC_EVENT_UKA : MUSIC_EVENT_NONE;
	if (event != s_musicEvent && !s_temporaryMusic)
	{
		bool switched = event && sdata->cseqHighestIndex != song && Music_PlayEvent(event);
		if (!switched && s_musicEvent) { Music_ChangeInPlace(MUSIC_RESTORE, NULL); }
	}
	if (song == CSEQ_SONG_LEVEL) { tempo = Music_FinalLapTempo(tempo); }
	Music_Adjust(s_musicEvent ? CSEQ_SONG_LEVEL : song, tempo, NULL, 0);
}

static struct MusicSelection s_residentMusic;
static bool s_hasAlternateBank;

static const struct MusicEntry *Music_ResidentSong(const struct MusicCatalog *catalog)
{
	const struct GameTracker *g = sdata->gGT;
	const struct NativeTrackMetadata *track = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), g->levelID);
	bool custom = track && track->musicPath && NativeTrackLibrary_Music(track) < 0 && !IS_BOSS_RACE(g->gameMode1);
	for (size_t i = 0; i < catalog->count; i++)
	{
		const struct MusicEntry *entry = &catalog->songs[i];
		for (const struct MusicSource *source = entry->sources; source; source = source->next)
		{
			if (custom)
			{
				if (source->origin == MUSIC_TRACK && !strcmp(track->musicPath, source->path)) { return entry; }
			}
			else if (source->howl && !source->section && sdata->howl_songOffsets &&
			         sdata->howl_songOffsets[source->song] == sdata->songSectorOffset) { return entry; }
		}
	}
	return NULL;
}

void Music_PreloadCatalog(void)
{
	const struct MusicCatalog *catalog = sdata->boolAudioEnabled ? MusicLibrary_Get(NativeTrackLibrary_Current()) : NULL;
	const struct MusicEntry *entry = catalog ? Music_ResidentSong(catalog) : NULL;
	// Keep IDs only. The library may be rebuilt from the pause menu.
	s_residentMusic = entry ? (struct MusicSelection){.song = entry->id, .bank = entry->bankId} : (struct MusicSelection){0};
	s_hasAlternateBank = catalog && catalog->bankCount > 1;
}

static struct MusicSelection Music_CurrentSong(void)
{
	if (!s_activeMusic) { return s_residentMusic; }
	return (struct MusicSelection){.song = s_activeMusic->songId, .bank = s_levelBank ? s_levelBank->bankId : 0};
}

static bool Music_CanOverride(void)
{
	return sdata->boolAudioEnabled && !s_musicEvent && !s_temporaryMusic && !MusicPreview_Busy();
}

bool Music_CanChangeBank(void)
{
	return Music_CanOverride() && sdata->cseqBoolPlay && sdata->cseqHighestIndex == CSEQ_SONG_LEVEL &&
	       s_hasAlternateBank && Music_CurrentSong().bank;
}

bool Music_SetOverride(const struct MusicSelection *selection)
{
	if (!Music_CanOverride() || !selection || !selection->song || selection->count > MUSIC_TONES) { return false; }
	if (!selection->bank || selection->song != Music_CurrentSong().song || !Music_CanChangeBank())
	{
		return Music_SwitchSong(MUSIC_OVERRIDE, selection) && s_musicOverride.song != 0;
	}

	struct MusicPlayback *playback = Music_PrepareSelection(selection);
	if (!playback) { return false; }
	if (!MusicBinding_ReplaceBank(playback))
	{
		MusicPlayback_Free(playback);
		return false;
	}
	Music_SaveOverride(*selection);
	return true;
}

static uint64_t Music_ShuffleId(const struct MusicCatalog *catalog, enum MusicShuffleTarget target, size_t index)
{
	return target == MUSIC_SHUFFLE_BANK ? catalog->banks[index].id : catalog->songs[index].id;
}

void Music_Shuffle(enum MusicShuffleTarget target, uint32_t random)
{
	bool bank = target == MUSIC_SHUFFLE_BANK;
	if (bank ? !Music_CanChangeBank() : !Music_CanOverride()) { return; }
	const struct MusicCatalog *catalog = MusicLibrary_Get(NativeTrackLibrary_Current());
	if (!catalog) { return; }

	struct MusicSelection selection = Music_CurrentSong();
	if (!bank) { selection.bank = 0; }
	uint64_t *id = bank ? &selection.bank : &selection.song;
	size_t count = bank ? catalog->bankCount : catalog->count;
	size_t current = 0;
	while (current < count && Music_ShuffleId(catalog, target, current) != *id) { current++; }
	size_t choices = count - (current < count);
	if (!choices) { return; }
	size_t pick = random % choices;
	for (size_t i = 0; i < choices; i++, pick = (pick + 1) % choices)
	{
		*id = Music_ShuffleId(catalog, target, pick + (pick >= current));
		if (Music_SetOverride(&selection)) { return; }
	}
}

void Music_PlayTemporary(uint64_t song)
{
	if (Music_CanOverride()) { Music_SwitchSong(MUSIC_TEMPORARY, &(struct MusicSelection){.song = song}); }
}

void Music_RestoreAssignment(void)
{
	if (s_temporaryMusic) { Music_SwitchSong(MUSIC_RESTORE, NULL); }
}

void Music_OnRaceRestart(void)
{
	Music_ChangeInPlace(MUSIC_REDRAW, NULL);
}

void Music_OnHubChange(int hubMask)
{
	// A direct crossing keeps the same session and its live song override.
	if (s_musicOverride.song)
	{
		return;
	}
	if (Music_ChangeInPlace(MUSIC_REDRAW, NULL))
	{
		Music_Adjust(CSEQ_SONG_LEVEL, 0, &sdata->advHubSongSet, hubMask);
	}
	else
	{
		CseqMusic_AdvHubSwap(0, &sdata->advHubSongSet, hubMask);
	}
}


void MusicCheckpoint_Capture(struct MusicCheckpoint *state)
{
	*state = (struct MusicCheckpoint){0};
	MusicRetail_Capture(state);
	if (!s_activeMusic) { return; }
	state->finalLapItem = s_finalLapItem;
	state->song = s_activeMusic->songId;
	state->temporary = s_temporaryMusic;
	state->event = s_musicEvent;
	state->previousSong = s_musicOverride.song;
	state->previousBank = s_musicOverride.bank;
	if (s_levelSequence)
	{
		state->songBase = (uintptr_t)s_levelSequence->song;
		state->songBytes = s_levelSequence->songBytes;
	}
	if (s_levelBank)
	{
		state->bank = s_levelBank->bankId;
		for (size_t i = 0; i < s_levelBank->count; i++)
		{
			const struct MusicMapping *row = &s_levelBank->mapping[i];
			if (row->manual) { state->mapping[state->corrections++] = row->pair; }
		}
	}
}

// The checkpoint contains the resident song pool and bank-relative sample offsets.
// Only the level sequence can have note cursors outside resident memory.
static bool MusicCheckpoint_Rebase(const struct MusicCheckpoint *state, const struct MusicSequence *seq)
{
	if (!seq || seq->songBytes != state->songBytes) { return false; }
	for (size_t i = 0; i < len(sdata->songPool); i++)
	{
		struct Song *song = &sdata->songPool[i];
		if (!(song->flags & 1) || song->id != CSEQ_SONG_LEVEL) { continue; }
		for (int j = 0; j < song->numSequences; j++)
		{
			struct SongSeq *channel = song->CseqSequences[j];
			uintptr_t first = (uintptr_t)channel->firstNote - state->songBase;
			uintptr_t current = (uintptr_t)channel->currNote - state->songBase;
			if (first >= seq->songBytes || current >= seq->songBytes) { return false; }
			channel->firstNote = seq->song + first;
			channel->currNote = seq->song + current;
		}
	}
	return true;
}

void MusicCheckpoint_Restore(const struct MusicCheckpoint *state)
{
	s_finalLapItem = state->finalLapItem;
	MusicRetail_Restore(state);
	for (size_t i = 0; i < len(sdata->songPool); i++)
	{
		struct Song *song = &sdata->songPool[i];
		if (!(song->flags & 1) || (state->song && song->id == CSEQ_SONG_LEVEL)) { continue; }
		if (!MusicBinding_ForSong(song->id)) { CseqMusic_Stop(song->id); }
	}
	if (!state->song) { return; }
	struct MusicSelection selection = {state->song, state->bank, state->mapping, state->corrections, NULL};
	struct MusicPlayback *p = state->corrections <= MUSIC_TONES ? Music_PrepareSelection(&selection) : NULL;
	if (!p || (state->songBytes && !MusicCheckpoint_Rebase(state, p->sequence)))
	{
		MusicPlayback_Free(p);
		CseqMusic_Stop(CSEQ_SONG_LEVEL);
		return;
	}
	Music_Activate(p);
	s_musicEvent = state->event;
	if (!p->sequence) { NativeMusicXa_Control(Music_IsRaceJingle() ? MUSIC_XA_START_ONCE : MUSIC_XA_START, sdata->cseqTempo); }
	else if (!state->songBytes) { s_levelSequence = NULL; }
	s_temporaryMusic = state->temporary;
	s_musicOverride = (struct MusicSelection){.song = state->previousSong, .bank = state->previousBank};
}
