#include <common.h>

static void LOAD_NativeAudio_SetStateAfterBankReload(u32 state)
{
	int isSameLatchedState = sdata->audioState == (s16)state;
	int isStoppedSong0State = (state == AUDIO_STOP_ALL) || (state == AUDIO_ADV_HUB) || (state == AUDIO_GARAGE_ENTRY);

	if (!Music_IsPlaying() && isSameLatchedState && isStoppedSong0State)
	{
		// NOTE(aalhendi): Native can arrive here after LOAD_TenStages
		// stopped song-0 CSEQ music for a bank reload while the retail
		// audio-state latch still matches. Re-enter the same CSEQ state
		// so post-load menu/hub music is started again.
		Voiceline_EmptyFunc();
		Audio_SetState(state);
		sdata->audioState = (s16)state;
		return;
	}

	Audio_SetState_Safe(state);
}

static bool LOAD_FinishSoundBanks(void)
{
	if (!Music_AsyncParseBanks()) { return false; }
	Cutscene_VolumeRestore();
	return true;
}

// Stage 8 can run repeatedly until the podium banks finish. Restore the hub
// pack and activate the level audio only once, on the successful step.
static bool LOAD_FinishLevelAudio(const struct GameTracker *gGT, bool podium, bool keepBanks)
{
	if (podium)
	{
		if (!keepBanks && !LOAD_FinishSoundBanks()) { return false; }
		MEMPACK_SwapPacks(gGT->activeMempackIndex);
	}

	const int level = gGT->levelID;
	int state;
	if (level == MAIN_MENU_LEVEL)
	{
		state = AUDIO_GARAGE_ENTRY;
	}
	else if ((u32)(level - GEM_STONE_VALLEY) < LOAD_ADV_HUB_COUNT)
	{
		state = gGT->podiumRewardID == NOFUNC ? AUDIO_ADV_HUB : AUDIO_ADV_HUB_WAIT;
	}
	else if (level == INTRO_RACE_TODAY)
	{
		state = LOAD_POSTLOAD_AUDIO_OXIDE_INTRO;
	}
	else if (level == CREDITS_CRASH)
	{
		state = AUDIO_STOP_ALL;
	}
	else if (level == NAUGHTY_DOG_CRATE)
	{
		state = LOAD_POSTLOAD_AUDIO_NDBOX;
	}
	else if ((u32)(level - OXIDE_ENDING) < LOAD_OUTRO_CUTSCENE_COUNT)
	{
		state = AUDIO_LOADING;
	}
	else
	{
		return true;
	}

	LOAD_NativeAudio_SetStateAfterBankReload(state);
	return true;
}
