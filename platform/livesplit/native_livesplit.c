#include <common.h>
#include <game/adventure-rules/AdventureSession.h>
#include <platform/config/native_config.h>
#include <platform/livesplit/native_livesplit.h>
#include <platform/livesplit/native_livesplit_client.h>
#include <platform/native_log.h>
#include <platform/native_replay_scheduler.h>

#include <stdio.h>
#include <string.h>

enum
{
	LIVESPLIT_GAMEPLAY_STATE = 3, // sdata->mainGameState while a level runs
	LIVESPLIT_COMMAND_SIZE = 48,
	LIVESPLIT_SEND_INTERVAL_MS = 33,
	LIVESPLIT_MS_PER_SECOND = 1000,
	LIVESPLIT_SECONDS_PER_MINUTE = 60,
	LIVESPLIT_MINUTES_PER_HOUR = 60,
};

// Kept outside sdata: loading a quick state must not turn the clock back.
static struct
{
	bool active;
	bool wasLoading;
	bool stateLoaded; // no run starts from a quick state
	bool won[ADV_RULES_MAX_EVENTS];
	int splits;
	uint64_t previousMS;
	uint64_t runMS; // real time without loading
	uint64_t sentMS;
} s_run;

static void LiveSplit_SendTime(void)
{
	if (!NativeLiveSplitClient_IsConnected())
	{
		return;
	}
	const unsigned int milliseconds = (unsigned int)(s_run.runMS % LIVESPLIT_MS_PER_SECOND);
	const unsigned int totalSeconds = (unsigned int)(s_run.runMS / LIVESPLIT_MS_PER_SECOND);
	const unsigned int totalMinutes = totalSeconds / LIVESPLIT_SECONDS_PER_MINUTE;
	char command[LIVESPLIT_COMMAND_SIZE];
	snprintf(command, sizeof(command), "setgametime %u:%02u:%02u.%03u", totalMinutes / LIVESPLIT_MINUTES_PER_HOUR,
	         totalMinutes % LIVESPLIT_MINUTES_PER_HOUR, totalSeconds % LIVESPLIT_SECONDS_PER_MINUTE, milliseconds);
	NativeLiveSplitClient_Send(command);
	s_run.sentMS = s_run.runMS;
}

static void LiveSplit_LogRun(const char *event)
{
	Platform_Log("[LiveSplit] %s, %d won, %llu ms\n", event, s_run.splits, (unsigned long long)s_run.runMS);
}

static void LiveSplit_ResetRun(void)
{
	if (s_run.active)
	{
		NativeLiveSplitClient_Send("reset");
		LiveSplit_LogRun("run reset");
	}
	s_run.active = false;
}

static bool LiveSplit_IsNewAdventure(const struct GameTracker *gGT)
{
	return gGT->levelID == N_SANITY_BEACH && (gGT->gameMode1 & ADVENTURE_MODE) != 0 && (gGT->gameMode1 & START_OF_RACE) == 0 &&
	       gGT->numPlyrCurrGame == 1 && !gGT->boolDemoMode && gGT->currAdvProfile.numTrophies == 0 &&
	       gGT->currAdvProfile.numKeys == 0 && gGT->currAdvProfile.completionPercent == 0;
}

static void LiveSplit_Start(uint64_t nowMS)
{
	memset(&s_run, 0, sizeof(s_run));
	s_run.active = true;
	s_run.previousMS = nowMS;
	NativeLiveSplitClient_Send("reset");
	NativeLiveSplitClient_Send("starttimer");
	// Game Time then only shows the times sent to it.
	NativeLiveSplitClient_Send("pausegametime");
	LiveSplit_SendTime();
	LiveSplit_LogRun("run started");
}

// A first win of a trophy or boss race splits, in whatever order they are run.
static bool LiveSplit_IsWin(const struct GameTracker *gGT)
{
	const u32 otherEvents = RELIC_RACE | CRYSTAL_CHALLENGE | ADVENTURE_CUP | START_OF_RACE;
	const struct Driver *driver = gGT->drivers[0];
	return (gGT->gameMode1 & ADVENTURE_MODE) != 0 && (gGT->gameMode1 & otherEvents) == 0 &&
	       (gGT->gameMode2 & TOKEN_RACE) == 0 && gGT->levelID >= 0 && gGT->levelID < NITRO_COURT &&
	       driver != NULL && (driver->actionsFlagSet & ACTION_RACE_FINISHED) != 0 && driver->driverRank == 0;
}

static void LiveSplit_UpdateRun(const struct GameTracker *gGT)
{
	if (!LiveSplit_IsWin(gGT))
	{
		return;
	}
	const bool isBoss = (gGT->gameMode1 & ADVENTURE_BOSS) != 0;
	const int event = isBoss ? AdventureSession_BossEventByID(gGT->bossID)
	                         : AdventureSession_PadEvent(ADV_EVENT_TROPHY_RACE, AdventureSession_PadOfLevel(gGT->levelID));
	if (event < 0 || event >= ADV_RULES_MAX_EVENTS || s_run.won[event])
	{
		return;
	}
	s_run.won[event] = true;
	s_run.splits++;
	LiveSplit_SendTime();
	NativeLiveSplitClient_Send("split");
	s_run.active = !isBoss || (gGT->bossID != ADV_BOSS_ID_OXIDE && gGT->bossID != ADV_BOSS_ID_OXIDE_FINAL);
	LiveSplit_LogRun(s_run.active ? "split" : "run finished");
}

void NativeLiveSplit_Update(const struct GameTracker *gGT, uint64_t nowMS)
{
	if (!g_config.liveSplit || NativeReplayScheduler_IsPlayback())
	{
		LiveSplit_ResetRun();
		NativeLiveSplitClient_Close();
		return;
	}
	const bool wasConnected = NativeLiveSplitClient_IsConnected();
	NativeLiveSplitClient_Update(LIVESPLIT_DEFAULT_PORT, nowMS);
	if (wasConnected != NativeLiveSplitClient_IsConnected())
	{
		Platform_Log("[LiveSplit] %s\n", wasConnected ? "disconnected" : "connected");
	}

	const bool loading = sdata->mainGameState != LIVESPLIT_GAMEPLAY_STATE || sdata->Loading.stage != LOAD_IDLE ||
	                     (gGT->gameMode1 & LOADING) != 0;
	if (gGT->levelID == MAIN_MENU_LEVEL)
	{
		// Also passed, while loading, when a save is loaded from a hub.
		LiveSplit_ResetRun();
		s_run.stateLoaded = false;
	}
	if (s_run.active)
	{
		// The time since the last pass is loading when either end of it was.
		if (!loading && !s_run.wasLoading)
		{
			s_run.runMS += nowMS - s_run.previousMS;
		}
		if (!loading)
		{
			LiveSplit_UpdateRun(gGT);
		}
		if (s_run.active && s_run.runMS - s_run.sentMS >= LIVESPLIT_SEND_INTERVAL_MS)
		{
			LiveSplit_SendTime();
		}
	}
	else if (!loading && !s_run.stateLoaded && NativeLiveSplitClient_IsConnected() &&
	         !(gGT->gameMode1 & PAUSE_1) && LiveSplit_IsNewAdventure(gGT))
	{
		LiveSplit_Start(nowMS);
	}
	s_run.wasLoading = loading;
	s_run.previousMS = nowMS;
}

void NativeLiveSplit_NoteStateLoad(void)
{
	LiveSplit_ResetRun();
	s_run.stateLoaded = true;
}
