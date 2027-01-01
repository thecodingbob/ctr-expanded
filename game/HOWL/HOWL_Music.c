#include <common.h>
#include <game/Podium.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/custom-tracks/native_track_library.h>
static void Music_ApplyAssignment(bool resume);
#include "HOWL_MusicPreview.c"
#include "HOWL_Assignments.c"

static bool CustomMusic_ResolveXa(const char *identity, unsigned char *streams[2], size_t sizes[2])
{
	const struct NativeTrackRegistry *registry = s_musicPreviewActive && s_musicPreviewCurrent == MUSIC_PREVIEW_CUSTOM ?
	    s_musicPreviewCurrentRegistry : NativeTrackLibrary_Current();
	int level;
	if (!NativeTrackRegistry_Find(registry, identity, &level)) { return false; }
	streams[0] = CustomMusic_Read(registry, level, NATIVE_TRACK_FILE_MUSIC, TRACK_XA_LIMIT, &sizes[0]);
	streams[1] = CustomMusic_Read(registry, level, NATIVE_TRACK_FILE_FINAL_LAP, TRACK_XA_LIMIT, &sizes[1]);
	return streams[0] && streams[1];
}

static void Music_LoadLevelBank(int id, struct Bank *bank)
{
	Bank_FreeSamples(&s_songSamples);
	s_loadingSongBank = Bank_Load(id, bank) != 0;
}

void Music_SetIntro(void)
{
	struct Bank thisBank;
	// NOTE(aalhendi): Retail prepares the bank ID before clearing the one-byte loading state.
	register int bankID CTR_PSX_REGISTER("$4") = 33;

	*(u8 *)&sdata->audioDefaults[7] = 0;
	CTR_PSX_MEMORY_BARRIER();

	Music_LoadLevelBank(bankID, &thisBank);

	while (Bank_AssignSpuAddrs() == 0)
	{
	}

	howl_SetSong(HOWL_SONG_ND_CRATE);

	while (howl_LoadSong() == 0)
	{
	}
	Music_ApplyAssignment(false);
}

void Music_LoadBanks(void)
{
	if (!s_musicPreviewActive && s_activeMusic)
	{
		NativeAudio_SyncMusic(NULL);
		MusicBinding_Release();
	}
	NativeMusicXa_Load(NULL, 0);
	u32 bankID;
	struct Bank thisBank;
	struct GameTracker *gGT = sdata->gGT;
	int level = MusicPreview_Level(gGT->levelID);
	const struct NativeTrackMetadata *customTrack = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), level);
	int retailMusic = customTrack != NULL ? NativeTrackLibrary_Music(customTrack) : -1;
	if (customTrack != NULL)
	{
		level = retailMusic >= 0 ? retailMusic : CRASH_COVE;
	}
	u8 *arr = (u8 *)&sdata->audioDefaults[7];

	if (!s_musicPreviewActive)
	{
		Bank_StartDriverVoices(level < GEM_STONE_VALLEY ? MainInit_ConfiguredDriverCount(gGT) : 0);
	}

	Audio_SetReverbMode(
	    // Level ID
	    level);

	if (level == INTRO_RACE_TODAY)
	{
		Bank_DestroyAll();
		bankID = 0x22;
	}

	else if (level == NAUGHTY_DOG_CRATE)
	{
		Bank_DestroyAll();
		bankID = 0x21;
	}

	else
	{
		if (arr[0] == 0)
		{
			Bank_DestroyAll();

			Bank_Load(0, &thisBank);

			arr[0] = 1;
		}

		else
		{
			Bank_DestroyUntilIndex(0);
		}

		// loading state of song (one byte)
		arr[1] = 0;
		return;
	}

	arr[0] = 0;

	Music_LoadLevelBank(bankID, &thisBank);

	// loading state of song (one byte)
	arr[1] = 3;
}

// A bank for each player. An original boss speaks from the boss bank; anyone else in their place
// needs their own, and drives right after the players.
static int Music_CharacterBankCount(const struct GameTracker *gGT)
{
	const bool needsBoss = IS_BOSS_RACE(gGT->gameMode1) && AdventureRules_OriginalBoss(AdventureSession_Boss(gGT->bossID)) == ADV_BOSS_NONE;
	return gGT->numPlyrCurrGame + (needsBoss ? 1 : 0);
}

// Two ranks can use the same retail dancer. A pending transfer must finish
// before the parser requests the next bank.
static bool Music_LoadNextPodiumBank(const struct GameTracker *gGT, struct Bank *bank)
{
	while (sdata->bankPodiumStage < PODIUM_RANK_COUNT)
	{
		const int rank = sdata->bankPodiumStage++;
		const int dance = Podium_RetailDanceID(gGT, rank);
		if (!dance) { continue; }
		const int id = HOWL_BANK_CRASH_DANCE + (dance - STATIC_CRASHDANCE);
		bool loaded = false;
		for (int i = 0; i < GAME_AUDIO_BANK_COUNT; i++)
		{
			if (GAME_AUDIO_BANKS[i].bankID == id) { loaded = true; break; }
		}
		if (!loaded && Bank_Load(id, bank)) { return true; }
	}
	return false;
}

u32 Music_AsyncParseBanks(void)
{
	u16 index;
	u32 uVar4;
	struct GameTracker *gGT = sdata->gGT;
	struct Bank thisBank;
	int level = gGT->levelID;
	const struct NativeTrackMetadata *customTrack = NativeTrackRegistry_Get(NativeTrackLibrary_Current(), level);
	int retailMusic = customTrack != NULL ? NativeTrackLibrary_Music(customTrack) : -1;
	if (s_musicPreviewActive && s_musicPreviewCurrent != MUSIC_PREVIEW_MENU)
	{
		retailMusic = s_musicPreviewCurrent;
		level = MusicPreview_Level(level);
		customTrack = retailMusic == MUSIC_PREVIEW_CUSTOM ?
		    NativeTrackRegistry_Get(s_musicPreviewCurrentRegistry, NATIVE_TRACK_CUSTOM_ID_BASE) : NULL;
	}
	if (customTrack != NULL)
	{
		level = retailMusic >= 0 ? retailMusic : CRASH_COVE;
	}
	u8 *arr = (u8 *)&sdata->audioDefaults[7];

	if (arr[1] == 5)
	{
		return 1;
	}
	if (arr[1] > 4)
	{
		return 0;
	}

	// loading state of song (one byte)
	switch (arr[1])
	{
	// Load Level FX Bank
	case 0:
		// unsuccessful
		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		// If you're in a Boss Race
		if (IS_BOSS_RACE(gGT->gameMode1))
		{
			if (gGT->bossID >= 6)
			{
				break;
			}

			index = sdata->songBankBossID[AdventureSession_BossIdentity(gGT->bossID)];
		}

		// any driving track
		else if (level < INTRO_RACE_TODAY)
		{
			if (sdata->boolAudioEnabled && customTrack && retailMusic < 0 && customTrack->finalLapPath)
			{
				NativeMusicXa_Load(customTrack->identity, sdata->vol_Music);
			}
			index = data.levBank_FX[level];
		}

		else if (level == MAIN_MENU_LEVEL)
		{
			index = HOWL_BANK_MENU;
		}

		// If you're drawing Any% ending cutscene
		else if (level == OXIDE_ENDING)
		{
			index = 0x23;
		}

		// If you're drawing 100% ending cutscene
		else if (level == OXIDE_TRUE_ENDING)
		{
			index = 0x24;
		}

		// if you're drawing credits
		else if (level == CREDITS_CRASH)
		{
			index = 0x25;
		}

		// go to next stage
		else
		{
			break;
		}

		Music_LoadLevelBank(index, &thisBank);

		// go to next stage
		break;

	// Finish Song Bank, Start Default8 Bank
	case 1:
		// unsuccessful
		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		sdata->bankCount = 0;
		sdata->bankPodiumStage = 0;
		sdata->bankLoad54 = 0;

		// if not driving track, skip
		if (level >= GEM_STONE_VALLEY)
		{
			break;
		}

		uVar4 = gGT->gameMode1;

		if (

		    // If this is a race with 8 drivers

		    (
		        // If you're in Adventure Mode
		        (uVar4 & ADVENTURE_MODE) != 0 &&

		        // Not in any of these...
		        // Boss Race or Adventure Arena
		        // Or Crystal Challenge or Relic Race
		        ((uVar4 & 0x8c100000) == 0) &&

		        // If not purple gem cup
		        (((uVar4 & ADVENTURE_CUP) == 0) || (gGT->cup.cupID != CUP_ID_PURPLE_GEM))

		            ) ||

		    ((uVar4 & ARCADE_MODE) != 0))
		{
			// Load bank with 8 drivers
			Bank_Load(54, &thisBank);
			sdata->bankLoad54 = 1;
		}

		// go to next stage
		break;

	// Finish Default8 Bank, start Character Bank
	case 2:

		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		// If you're on any Arcade or Battle map
		if (level < GEM_STONE_VALLEY)
		{
			// If you're not in Adventure Cup
			if (((gGT->gameMode1 & ADVENTURE_MODE) == 0) ||

			    // If you're not in Adventure Cup
			    ((gGT->gameMode1 & ADVENTURE_CUP) == 0) ||

			    // If this is not the purple gem cup
			    (gGT->cup.cupID != CUP_ID_PURPLE_GEM))
			{
				// numPlyrCurrGame
				if (sdata->bankCount < Music_CharacterBankCount(gGT))
				{
					if (
					    // if bank of 8 drivers is loaded
					    (sdata->bankLoad54 != 0) &&

					    // if characterID is part of original 8
					    (data.characterIDs[sdata->bankCount] < PINSTRIPE))
					{
						// skip load bank
						goto LAB_8002e178;
					}

					// load bank for character
					index = data.characterIDs[sdata->bankCount] + 0x37;
					goto LOAD_BANK;
				}
			}

			// if purple gem cup
			else
			{
				// load 5 banks, one for each driver
				if (sdata->bankCount < 5)
				{
					index = data.characterIDs[sdata->bankCount] + 0x37;

				LOAD_BANK:

					Bank_Load(index, &thisBank);

				LAB_8002e178:
					sdata->bankCount = sdata->bankCount + 1;
					goto PARSE_FINISH;
				}
			}
		}

		// if adventure arena
		else if (level < INTRO_RACE_TODAY)
		{
			if (sdata->bankCount == 0)
			{
				if ((sdata->bankLoad54 != 0) ||

				    // characterID is special character
				    (PURA < data.characterIDs[0]))
				{
					goto LAB_8002e178;
				}

				// bank = characterID + 0x37
				index = data.characterIDs[0] + 0x37;

				// load bank
				goto LOAD_BANK;
			}

			if (gGT->podiumRewardID != NOFUNC && Music_LoadNextPodiumBank(gGT, &thisBank)) { return 0; }
		}
		break;

	// Finish Character Bank, Start Level Song Bank
	case 3:

		if (Bank_AssignSpuAddrs() == 0)
		{
			goto PARSE_FINISH;
		}

		// If you're in a Boss Race
		// 0x80000000
		if (IS_BOSS_RACE(gGT->gameMode1))
		{
			if (gGT->bossID >= 6)
			{
				break;
			}

			index = HOWL_SONG_BOSS_RACE;
		}

		// any level you can drive on
		else if (level < INTRO_RACE_TODAY)
		{
			// Set Song ID depending on track
			index = data.levBank_Song[level];
		}

		else if (level == MAIN_MENU_LEVEL)
		{
			index = HOWL_SONG_MAIN_MENU;
		}

		else if (level == INTRO_RACE_TODAY)
		{
			index = HOWL_SONG_INTRO_RACE;
		}

		else if (level == NAUGHTY_DOG_CRATE)
		{
			index = HOWL_SONG_ND_CRATE;
		}

		// any%
		else if (level == OXIDE_ENDING)
		{
			index = HOWL_SONG_OXIDE_END;
		}

		// 100% ending
		else if (level == OXIDE_TRUE_ENDING)
		{
			index = HOWL_SONG_OXIDE_TRUE;
		}

		else if (level == CREDITS_CRASH)
		{
			index = HOWL_SONG_CREDITS;
		}

		else
		{
			break;
		}

		howl_SetSong(index);
		break;

	// Finish Level Song Bank
	case 4:

		if (howl_LoadSong() == 0)
		{
			goto PARSE_FINISH;
		}
		Bank_UploadDriverVoices();
		if (sdata->chaosSettings.armed && (gGT->gameMode1 & TIME_TRIAL) == 0 &&
		    level < GEM_STONE_VALLEY)
		{
			Bank_EnsureOtherFX(HOWL_SFX_SWISH);
		}
		// The startup voice-over already drew the Naughty Dog theme.
		if (!s_musicPreviewActive) { Music_ApplyAssignment(level == NAUGHTY_DOG_CRATE); }

		// go to next stage
		break;

	default:
		return 0;
	}

	// loading state of song (one byte)
	arr[1]++;

PARSE_FINISH:
	// state == 5 is finished.
	// if false, function failed.
	return (arr[1] == 5);
}

void Music_SetDefaults(void)
{
	Smart_EnterCriticalSection();
	// no music playing
	sdata->cseqBoolPlay = false;
	sdata->cseqHighestIndex = -1;
	sdata->cseqTempo = 0;
	// NOTE(aalhendi): Retail leaves the return delay slot empty after these stores.
	CTR_PSX_MEMORY_BARRIER();
	Smart_ExitCriticalSection();
}

// param_1 - SongID (playing)
// param_2 - deltaBPM
// param_3 - 8008d068 for AdvHub
// param_4 - songSetActiveBits
void Music_Adjust(u32 songID, int newTempo, struct SongSet *set, u32 songSetActiveBits)
{
	Smart_EnterCriticalSection();
	songID &= 0xffff;

	// if cseq music can play
	if (sdata->cseqBoolPlay != 0)
	{
		if (sdata->cseqHighestIndex == songID)
		{
			// if tempo has changed
			if (sdata->cseqTempo != newTempo)
			{
				CseqMusic_ChangeTempo(sdata->cseqHighestIndex, newTempo);
				sdata->cseqTempo = newTempo;
			}
		}
		else
		{
			CseqMusic_Stop(sdata->cseqHighestIndex);
		}
	}

	// if new SongID
	if (sdata->cseqHighestIndex != songID)
	{
		if (CseqMusic_Start(songID, newTempo, set, songSetActiveBits, 1))
		{
			sdata->cseqBoolPlay = true;
			sdata->cseqHighestIndex = songID;
			sdata->cseqTempo = newTempo;
		}
		else { Music_End(); }
	}
	Smart_ExitCriticalSection();
}

// happens during "FINAL LAP!"
void Music_LowerVolume(void)
{
	Smart_EnterCriticalSection();
	u32 setVolume;

	if (sdata->cseqBoolPlay != 0)
	{
		// 50% volume
		setVolume = 150;

		if ((u32)(sdata->cseqHighestIndex - 1) >= 2)
		{
			// 25% volume
			setVolume = 90;
		}

		CseqMusic_ChangeVolume(sdata->cseqHighestIndex & 0xffff, setVolume, 8);
	}
	Smart_ExitCriticalSection();
}

// after "FINAL LAP!" is done
void Music_RaiseVolume(void)
{
	Smart_EnterCriticalSection();
	u32 setVolume;

	if (sdata->cseqBoolPlay != 0)
	{
		// 100% volume
		setVolume = 255;

		if ((u32)(sdata->cseqHighestIndex - 1) >= 2)
		{
			// 75% volume
			setVolume = 190;
		}

		CseqMusic_ChangeVolume(sdata->cseqHighestIndex & 0xffff, setVolume, 8);
	}
	Smart_ExitCriticalSection();
}

void Music_Restart(void)
{
	Smart_EnterCriticalSection();
	// if cseq music is playing
	if (sdata->cseqBoolPlay != 0)
	{
		CseqMusic_Restart(sdata->cseqHighestIndex, 8);
	}
	Smart_ExitCriticalSection();
}

void Music_Stop(void)
{
	Smart_EnterCriticalSection();
	if (sdata->cseqBoolPlay != 0)
	{
		CseqMusic_Stop(sdata->cseqHighestIndex & 0xffff);
		Music_End();
	}
	Smart_ExitCriticalSection();
}

void Music_Start(u32 songID)
{
	Smart_EnterCriticalSection();
	sdata->cseqBoolPlay = true;

	// set highest song index
	sdata->cseqHighestIndex = songID & 0xffff;
	// NOTE(aalhendi): Keep the final store before retail's empty return delay slot.
	CTR_PSX_MEMORY_BARRIER();
	Smart_ExitCriticalSection();
}

void Music_End(void)
{
	sdata->cseqBoolPlay = false;

	// no songs are playing
	sdata->cseqHighestIndex = -1;
	// NOTE(aalhendi): Keep the final store before retail's empty return delay slot.
	CTR_PSX_MEMORY_BARRIER();
}

u32 Music_GetHighestSongPlayIndex(void)
{
	// 0xffff - no cseq music
	// 0x0000 - song[0] (level music)
	// 0x0001 - song[1] (game aku)

	// "could" be 2 from [2] (menu aku),
	// but the game never sets it

	Smart_EnterCriticalSection();
	u32 index = sdata->cseqHighestIndex;
	Smart_ExitCriticalSection();
	return index;
}

bool Music_IsPlaying(void)
{
	Smart_EnterCriticalSection();
	bool playing = sdata->cseqBoolPlay != 0;
	Smart_ExitCriticalSection();
	return playing;
}

bool Music_IsBeforeIntroTime(int time)
{
	Smart_EnterCriticalSection();
	const struct Song *song = &sdata->songPool[0];
	bool waiting = (song->flags & 3) == 1 && song->timeSpentPlaying < time;
	Smart_ExitCriticalSection();
	return waiting;
}
