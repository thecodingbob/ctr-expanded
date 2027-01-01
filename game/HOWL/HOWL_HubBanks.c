#include <common.h>
#include <game/Podium.h>

// Finish the pending transfer before advancing to another driver or dance.
static bool Music_HubBanksReady(const struct GameTracker *gGT)
{
	if (!Bank_AssignSpuAddrs()) { return false; }

	struct Bank bank;
	if (sdata->bankCount == 0)
	{
		if (!sdata->bankLoad54 && data.characterIDs[0] <= PURA)
		{
			Bank_Load(HOWL_BANK_CRASH_DRIVER + data.characterIDs[0], &bank);
		}
		sdata->bankCount++;
		return false;
	}

	if (gGT->podiumRewardID == NOFUNC || !GAME_AUDIO_ENABLED) { return true; }
	while (sdata->bankPodiumStage < PODIUM_RANK_COUNT)
	{
		const int rank = sdata->bankPodiumStage++;
		const int dance = Podium_RetailDanceID(gGT, rank);
		if (!dance) { continue; }
		const int id = HOWL_BANK_CRASH_DANCE + (dance - STATIC_CRASHDANCE);
		if (!Bank_IsLoaded(id) && Bank_Load(id, &bank)) { return false; }
	}
	return true;
}
