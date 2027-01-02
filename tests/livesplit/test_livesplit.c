// The game target defines this for the replay functions.
#define CTR_INTERNAL
#include <shared/ctr_test.h>

#include <platform/livesplit/native_livesplit.c>

enum { LOG_CAPACITY = 4096, FRAME_MS = 33 };

struct sData sdata_static;
NativeConfig g_config;
static struct GameTracker game;
static struct Driver driver;
static bool connected;
static int connectionDelay;
static char sent[LOG_CAPACITY]; // every command but the running time
static char lastTime[LIVESPLIT_COMMAND_SIZE];
static uint64_t now;
static int enteredPad;

int AdventureSession_PadOfLevel(int level) { return enteredPad >= 0 ? enteredPad : level; }
int AdventureSession_PadEvent(int kind, int pad) { return kind == ADV_EVENT_TROPHY_RACE ? pad : -1; }
int AdventureSession_BossEventByID(int bossID) { return NITRO_COURT + bossID; }

int NativeReplayScheduler_IsPlayback(void) { return 0; }
void Platform_Log(const char *fmt, ...) { (void)fmt; }
void NativeLiveSplitClient_Update(uint16_t port, uint64_t nowMS)
{
	(void)port;
	(void)nowMS;
	if (connectionDelay > 0)
	{
		connectionDelay--;
		return;
	}
	connected = true;
}
bool NativeLiveSplitClient_IsConnected(void) { return connected; }
void NativeLiveSplitClient_Close(void) { connected = false; }
void NativeLiveSplitClient_Send(const char *command)
{
	if (!connected)
	{
		CtrTest_Bail("command sent before connection");
	}
	if (strncmp(command, "setgametime ", strlen("setgametime ")) == 0)
	{
		snprintf(lastTime, sizeof(lastTime), "%s", command + strlen("setgametime "));
		return;
	}
	strncat(sent, command, sizeof(sent) - strlen(sent) - 1);
	strncat(sent, ";", sizeof(sent) - strlen(sent) - 1);
}

static void Step(uint64_t elapsed)
{
	now += elapsed;
	NativeLiveSplit_Update(&game, now);
}

static void Enter(int level, u32 mode)
{
	sdata->Loading.stage = LOAD_TEN_STAGES_0;
	Step(FRAME_MS);
	Step(5000);
	sdata->Loading.stage = LOAD_IDLE;
	game.levelID = level;
	game.gameMode1 = ADVENTURE_MODE | mode;
	driver.actionsFlagSet = 0;
	driver.driverRank = 7;
	Step(FRAME_MS);
}

static void Finish(int rank)
{
	driver.actionsFlagSet = ACTION_RACE_FINISHED;
	driver.driverRank = (s16)rank;
	Step(FRAME_MS);
}

static bool Sent(const char *expected)
{
	const bool same = strcmp(sent, expected) == 0;
	if (!same)
	{
		printf("  sent: %s\n", sent);
	}
	sent[0] = '\0';
	return same;
}

static void PrepareRun(void)
{
	memset(&s_run, 0, sizeof(s_run));
	memset(&game, 0, sizeof(game));
	memset(&driver, 0, sizeof(driver));
	g_config = (NativeConfig){.liveSplit = true};
	sdata->mainGameState = LIVESPLIT_GAMEPLAY_STATE;
	game.drivers[0] = &driver;
	game.numPlyrCurrGame = 1;
	connected = false;
	enteredPad = -1;
	connectionDelay = 1;
	sent[0] = '\0';
	lastTime[0] = '\0';
}

static void NewRun(void)
{
	PrepareRun();
	Enter(N_SANITY_BEACH, 0);
}

#define START_COMMANDS "reset;starttimer;pausegametime;"

static void TestStart(void)
{
	CTR_TEST_SECTION("run start");
	NewRun();
	CTR_TEST_CHECK(Sent(START_COMMANDS), "a new Adventure starts the timer");
	CTR_TEST_CHECK(strcmp(lastTime, "0:00:00.000") == 0, "the run starts at zero");
	g_config.liveSplit = false;
	Step(FRAME_MS);
	CTR_TEST_CHECK(Sent("reset;") && !connected && !s_run.active, "disable resets before closing");

	PrepareRun();
	game.gameMode1 = ADVENTURE_MODE;
	game.levelID = N_SANITY_BEACH;
	Step(FRAME_MS);
	CTR_TEST_CHECK(!s_run.active && Sent(""), "connection pending at hub entry");
	game.gameMode1 |= PAUSE_1;
	Step(FRAME_MS);
	CTR_TEST_CHECK(connected && !s_run.active && Sent(""), "connecting in pause does not start");
	game.gameMode1 &= ~PAUSE_1;
	Step(FRAME_MS);
	Step(FRAME_MS);
	CTR_TEST_CHECK(Sent(START_COMMANDS), "starts once when connected and in control");
	connected = false;
	connectionDelay = 1;
	Step(1000);
	CTR_TEST_CHECK(s_run.runMS == 1000 + FRAME_MS && s_run.sentMS == FRAME_MS, "offline time accrues without sending");
	Step(FRAME_MS);
	CTR_TEST_CHECK(strcmp(lastTime, "0:00:01.066") == 0 && Sent(""), "reconnect updates time without restarting");
}

static void TestClock(void)
{
	CTR_TEST_SECTION("clock");
	NewRun();
	for (int i = 0; i < 60; i++)
	{
		Step(1000);
	}
	CTR_TEST_CHECK(strcmp(lastTime, "0:01:00.000") == 0, "a minute of play is a minute");
	Enter(CRASH_COVE, 0);
	CTR_TEST_CHECK(strcmp(lastTime, "0:01:00.000") == 0, "loading does not count");
	game.gameMode1 |= PAUSE_1;
	Step(3600000);
	CTR_TEST_CHECK(strcmp(lastTime, "1:01:00.000") == 0, "the pause menu counts, and hours are shown");

	// A blocking load can pass between two calls through another game state.
	sdata->mainGameState = 1;
	Step(FRAME_MS);
	sdata->mainGameState = LIVESPLIT_GAMEPLAY_STATE;
	Step(4000);
	CTR_TEST_CHECK(strcmp(lastTime, "1:01:00.000") == 0, "the first frame after loading does not count");
}

static void TestSplits(void)
{
	CTR_TEST_SECTION("splits");
	NewRun();
	sent[0] = '\0';
	Enter(ROO_TUBES, START_OF_RACE);
	Finish(0);
	CTR_TEST_CHECK(Sent(""), "stale finish data before the start does not split");
	Enter(ROO_TUBES, 0);
	Finish(0);
	Step(FRAME_MS);
	CTR_TEST_CHECK(Sent("split;"), "a win splits once");
	Enter(ROO_TUBES, 0);
	Finish(0);
	Enter(CRASH_COVE, RELIC_RACE);
	Finish(0);
	game.gameMode2 = TOKEN_RACE;
	Enter(CRASH_COVE, 0);
	Finish(0);
	game.gameMode2 = 0;
	CTR_TEST_CHECK(Sent(""), "repeated wins, relic races and CTR challenges do not split");
	Enter(ROO_TUBES, ADVENTURE_BOSS);
	Finish(0);
	CTR_TEST_CHECK(Sent("split;"), "the boss race on the same track splits");
}

static void TestEnd(void)
{
	CTR_TEST_SECTION("finish and reset");
	NewRun();
	Enter(OXIDE_STATION, 0);
	Finish(0);
	CTR_TEST_CHECK(s_run.active, "the trophy race on Oxide Station does not end the run");
	sent[0] = '\0';
	game.bossID = ADV_BOSS_ID_OXIDE;
	Enter(OXIDE_STATION, ADVENTURE_BOSS);
	Finish(0);
	CTR_TEST_CHECK(Sent("split;") && !s_run.active, "beating Oxide ends the run");
	Enter(N_SANITY_BEACH, 0);
	CTR_TEST_CHECK(Sent(START_COMMANDS), "a second run starts without restarting the game");
	Enter(MAIN_MENU_LEVEL, 0);
	CTR_TEST_CHECK(Sent("reset;") && !s_run.active, "leaving for the menu resets");
}

static void TestCustomEvents(void)
{
	CTR_TEST_SECTION("custom Adventure events");
	NewRun();
	sent[0] = '\0';
	enteredPad = CRASH_COVE;
	Enter(ROO_TUBES, 0);
	Finish(0);
	enteredPad = ROO_TUBES;
	Enter(ROO_TUBES, 0);
	Finish(0);
	CTR_TEST_CHECK(Sent("split;split;"), "two portals on the same track split separately");
	game.bossID = ADV_BOSS_ID_CITADEL_CITY;
	Enter(OXIDE_STATION, ADVENTURE_BOSS);
	Finish(0);
	CTR_TEST_CHECK(Sent("split;") && s_run.active, "a hub garage on Oxide Station is not the finish");
	game.bossID = ADV_BOSS_ID_OXIDE;
	Enter(ROO_TUBES, ADVENTURE_BOSS);
	Finish(0);
	CTR_TEST_CHECK(Sent("split;") && !s_run.active, "the Oxide garage ends the run on another track");
}

static void TestLoads(void)
{
	CTR_TEST_SECTION("loading ends the run");
	NewRun();
	sent[0] = '\0';
	// What a hub does to load a save.
	game.levelID = MAIN_MENU_LEVEL;
	sdata->Loading.stage = LOAD_REQUESTED;
	Step(FRAME_MS);
	game.currAdvProfile.numTrophies = 15;
	Enter(N_SANITY_BEACH, 0);
	CTR_TEST_CHECK(Sent("reset;"), "a save with progress ends the run and starts none");

	NewRun();
	sent[0] = '\0';
	NativeLiveSplit_NoteStateLoad();
	Step(FRAME_MS);
	CTR_TEST_CHECK(Sent("reset;"), "a quick state of a new Adventure starts none");
}

int main(void)
{
	TestStart();
	TestClock();
	TestSplits();
	TestEnd();
	TestCustomEvents();
	TestLoads();
	return CtrTest_Summary();
}
