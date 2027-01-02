#pragma once
#include <platform/music/music_playback.h>

/* Empty restores the original soundtrack. Multiple entries form a random pool. */
struct MusicRule
{
	const struct MusicSelection *items;
	size_t count;
};

struct NativeTrackRegistry;
enum MusicEvent
{
	MUSIC_EVENT_NONE, MUSIC_EVENT_AKU, MUSIC_EVENT_UKA, MUSIC_EVENT_VICTORY, MUSIC_EVENT_DEFEAT,
	MUSIC_EVENT_START_RACE, MUSIC_EVENT_FINAL_LAP_JINGLE
};

struct MusicTarget
{
	enum MusicEvent event;
	int level;
	int boss; /* -1 outside boss events */
	const char *track; /* custom identity overrides the transient level slot */
};

/* Returned items are borrowed until a successful edit or shutdown. */
struct MusicRule MusicAssignments_Get(struct MusicTarget target);
bool MusicAssignments_Save(struct MusicTarget target, const struct MusicRule *rule);
bool MusicAssignments_Uses(uint64_t song, uint64_t bank);
void MusicAssignments_Shutdown(void);
void Music_OnAssignmentSaved(struct MusicTarget target);
void Music_PreloadCatalog(void);
/* Copies the selection for this race only. A temporary song takes priority. */
bool Music_SetOverride(const struct MusicSelection *selection);
bool Music_CanChangeBank(void);
enum MusicShuffleTarget { MUSIC_SHUFFLE_SONG, MUSIC_SHUFFLE_BANK };
void Music_Shuffle(enum MusicShuffleTarget target, uint32_t random);
void Music_PlayTemporary(uint64_t song);
void Music_RestoreAssignment(void);
void Music_OnRaceRestart(void);
void Music_OnHubChange(int hubMask);

/* Caller owns the prepared playback. Resume keeps the last song and bank. */
struct MusicPlayback *MusicAssignments_Prepare(struct MusicTarget target, const struct NativeTrackRegistry *tracks,
                                               bool resume);
