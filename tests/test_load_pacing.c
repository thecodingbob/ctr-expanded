// The game build defines it; the replay check depends on it.
#define CTR_INTERNAL

#include <shared/ctr_test.h>
#include <common.h>
#include <platform/native_replay_scheduler.h>

struct sData sdata_static;
struct Data data;
NativeConfig g_config;

enum
{
	TEST_STAGE_COUNT = 10,
};

static int s_stageCalls;
static int s_queueCalls;
static int s_vramReleases;
static int s_capturing;
static bool s_unpaced;
static bool s_stall;
static uint32_t s_clockMS;
static uint32_t s_stepCostMS;
static uint32_t s_queueCostMS;
static uint32_t s_initialReadMS;
static bool s_building;

int LOAD_TenStages(struct GameTracker *gGT, int loadingStage, struct BigHeader *bigfile)
{
	(void)gGT;
	(void)bigfile;
	s_stageCalls++;
	s_clockMS += s_stepCostMS;
	if (s_stall)
	{
		return loadingStage;
	}
	return loadingStage + 1 < TEST_STAGE_COUNT ? loadingStage + 1 : LOAD_FINISHED;
}

uint32_t Platform_GetTicksMS(void) { return s_clockMS; }
bool LOAD_CharacterModelBuildsRunning(void) { return s_building; }
void LOAD_NextQueuedFile(void)
{
	s_queueCalls++;
	s_clockMS += s_queueCostMS;
}
void LOAD_FinishVramUploadNow(void) { s_vramReleases++; }
int NativeReplayScheduler_IsCapturing(void) { return s_capturing; }
bool NativeBench_Unpaced(void) { return s_unpaced; }

#include <game/LOAD/LOAD_Callbacks.c>
#include <game/LOAD/LOAD_Audio.c>
#include <game/LOAD/LOAD_Pacing.c>

static struct GameTracker s_tracker;
static int s_bankPolls, s_restores, s_packSwaps, s_stateChanges;
static int s_pack, s_state;

u32 Music_AsyncParseBanks(void) { return ++s_bankPolls == 3; }
void Cutscene_VolumeRestore(void) { s_restores++; }
bool Music_IsPlaying(void) { return true; }
void Voiceline_EmptyFunc(void) {}
void Audio_SetState(u32 state) { (void)state; CtrTest_Bail("unexpected song restart"); }
void Audio_SetState_Safe(int state) { s_stateChanges++; s_state = state; }
void MEMPACK_SwapPacks(s32 index) { s_packSwaps++; s_pack = index; }
void MEMPACK_ClearHighMem(void) { CtrTest_Bail("unexpected map cleanup"); }
void LOAD_RunPtrMap(char *origin, int *patchArr, int numPtrs)
{
	(void)origin;
	(void)patchArr;
	(void)numPtrs;
	CtrTest_Bail("unexpected level pointer map");
}

static void TestPodiumAudioResume(void)
{
	CTR_TEST_SECTION("stage 8 waits for banks after the final podium callback");
	struct { u32 prefix; struct Model model; } retail = {.model.id = STATIC_PAPUDANCE};
	struct Model custom = {.id = -1};
	struct Model stands = {.id = -1};
	struct LoadQueueSlot final = {.ptrDestination = &stands};
	sdata->gGT = &s_tracker;
	s_tracker.levelID = GEM_STONE_VALLEY;
	s_tracker.podiumRewardID = STATIC_BIG1;
	s_tracker.activeMempackIndex = LOAD_SECOND_SUBPACK_INDEX;
	sdata->load_inProgress = 1;
	data.podiumModel_firstPlace = (struct Model *)&retail;
	data.podiumModel_secondPlace = &custom;
	sdata->podiumModelKind[PODIUM_RANK_SECOND] = PODIUM_MODEL_CUSTOM_POSE;
	LOAD_Callback_Podiums(&final);
	CTR_TEST_CHECK(!sdata->load_inProgress && data.podiumModel_firstPlace == &retail.model &&
	                   s_tracker.modelPtr[STATIC_PAPUDANCE] == &retail.model && data.podiumModel_secondPlace == &custom,
	               "the callback resolves the retail header and preserves the custom pointer");
	CTR_TEST_CHECK(!LOAD_FinishLevelAudio(&s_tracker, true, false) && !LOAD_FinishLevelAudio(&s_tracker, true, false),
	               "two incomplete polls keep the loader in stage 8");
	CTR_TEST_CHECK(!s_restores && !s_packSwaps && !s_stateChanges, "no hub or audio activation before the banks finish");
	CTR_TEST_CHECK(LOAD_FinishLevelAudio(&s_tracker, true, false) && s_bankPolls == 3 &&
	                   s_restores == 1 && s_packSwaps == 1 && s_pack == LOAD_SECOND_SUBPACK_INDEX &&
	                   s_stateChanges == 1 && s_state == AUDIO_ADV_HUB_WAIT,
	               "the successful poll restores the volume and hub pack once and activates podium audio");
	CTR_TEST_CHECK(data.podiumModel_firstPlace == &retail.model && data.podiumModel_secondPlace == &custom,
	               "resuming never reapplies file offsets");
	s_tracker.podiumRewardID = NOFUNC;
	CTR_TEST_CHECK(LOAD_FinishLevelAudio(&s_tracker, false, false) && s_bankPolls == 3 && s_packSwaps == 1 &&
	                   s_state == AUDIO_ADV_HUB,
	               "a normal hub visit uses the banks already finished at stage 6");
	s_tracker.levelID = CRASH_COVE;
	CTR_TEST_CHECK(LOAD_FinishLevelAudio(&s_tracker, false, false) && s_stateChanges == 2,
	               "an ordinary track has no stage 8 audio change");
	data.podiumModel_firstPlace = data.podiumModel_secondPlace = data.podiumModel_podiumStands = NULL;
	s_tracker.modelPtr[STATIC_PAPUDANCE] = NULL;
}

static void Run(int loadingScreen, int levelID, int xaState)
{
	s_stageCalls = 0;
	s_queueCalls = 0;
	s_vramReleases = 0;
	g_config.loadingScreen = loadingScreen;
	s_tracker.levelID = levelID;
	sdata->XA_State = xaState;
	sdata->Loading.stage = LOAD_TEN_STAGES_0;
	const uint32_t startMS = s_clockMS;
	s_clockMS += s_initialReadMS;
	LOAD_AdvanceStages(&s_tracker, NULL, startMS);
}

static bool s_keepsBanks;
static bool s_silent;
static b32 s_fadedOut;

bool LOAD_KeepsSoundBanks(int levelID)
{
	return s_keepsBanks || levelID == ADVENTURE_GARAGE;
}
static int s_rebases;

void Platform_RebaseVBlanks(void) { s_rebases++; }
void NativeAudio_SetSpuFadedOut(b32 fadedOut) { s_fadedOut = fadedOut; }
b32 NativeAudio_IsSpuSilent(void) { return s_silent; }

static b32 FadedOutAt(int stage, int loadingScreen)
{
	g_config.loadingScreen = loadingScreen;
	s_tracker.levelID = CRASH_COVE;
	sdata->Loading.stage = stage;
	LOAD_UpdateSoundFade(&s_tracker);
	return s_fadedOut;
}

int main(void)
{
	CTR_TEST_SECTION("a fade keeps one stage a frame until the sounds are silent");
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "no bank is replaced under an audible sound");
	s_keepsBanks = true;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, TEST_STAGE_COUNT, "a load that keeps the banks need not wait");
	CTR_TEST_CHECK(!FadedOutAt(LOAD_TEN_STAGES_0, LOADING_SCREEN_FADE), "and keeps its sounds");
	s_keepsBanks = false;

	CTR_TEST_SECTION("sounds fade out only while a hurried load runs");
	sdata->Loading.Lev_ID_To_Load = ADVENTURE_GARAGE;
	CTR_TEST_CHECK(!FadedOutAt(LOAD_REQUESTED, LOADING_SCREEN_FADE), "a pending garage load keeps the outgoing music");
	CTR_TEST_CHECK(!FadedOutAt(LOAD_REQUESTED, LOADING_SCREEN_NO_TEXT), "the waving flag also keeps garage music");
	CTR_TEST_CHECK(FadedOutAt(LOAD_TEN_STAGES_0, LOADING_SCREEN_FADE), "the active level supersedes the pending destination");
	sdata->Loading.Lev_ID_To_Load = CRASH_COVE;
	CTR_TEST_CHECK(FadedOutAt(LOAD_REQUESTED, LOADING_SCREEN_FADE), "from the request");
	CTR_TEST_CHECK(FadedOutAt(LOAD_TEN_STAGES_0, LOADING_SCREEN_FADE), "through the stages");
	CTR_TEST_CHECK(!FadedOutAt(LOAD_FINISHED, LOADING_SCREEN_FADE), "back once finished");
	CTR_TEST_CHECK(!FadedOutAt(LOAD_IDLE, LOADING_SCREEN_FADE), "and while playing");
	CTR_TEST_CHECK(!FadedOutAt(LOAD_TEN_STAGES_0, LOADING_SCREEN_VANILLA), "retail pacing keeps the retail sound");
	s_silent = true;

	CTR_TEST_SECTION("a fade then runs every stage in one frame");
	s_rebases = 0;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, TEST_STAGE_COUNT, "all stages run");
	CTR_TEST_CHECK_EQ(sdata->Loading.stage, LOAD_FINISHED, "the load finishes");
	CTR_TEST_CHECK_EQ(s_queueCalls, TEST_STAGE_COUNT - 1, "queued files advance between stages");
	CTR_TEST_CHECK_EQ(s_vramReleases, s_queueCalls, "texture uploads do not wait for vblanks");
	CTR_TEST_CHECK(!s_fadedOut, "the sounds of the level are audible from their start");
	CTR_TEST_CHECK_EQ(s_rebases, 1, "and are not rushed by the VBlanks owed");

	CTR_TEST_SECTION("a waving flag gets the rest of each frame");
	s_stepCostMS = LOAD_FLAG_BUDGET_MS / 4;
	s_rebases = 0;
	Run(LOADING_SCREEN_NO_TEXT, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 4, "the steps stop at the budget");
	CTR_TEST_CHECK_EQ(s_rebases, 0, "an unfinished load keeps the frames paced");
	s_stepCostMS = 0;
	s_queueCostMS = LOAD_FLAG_BUDGET_MS;
	Run(LOADING_SCREEN_NO_TEXT, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "a slow queued file leaves the next stage for another frame");
	s_queueCostMS = 0;
	s_initialReadMS = LOAD_FLAG_BUDGET_MS;
	Run(LOADING_SCREEN_NO_TEXT, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 0, "the main loop read can use the entire budget");
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, TEST_STAGE_COUNT, "a still screen ignores the read budget");
	s_capturing = 1;
	Run(LOADING_SCREEN_NO_TEXT, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "a slow read cannot change replay timing");
	s_capturing = 0;
	s_unpaced = true;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "an unpaced benchmark advances one stage even with silent audio");
	CTR_TEST_CHECK(!FadedOutAt(LOAD_TEN_STAGES_0, LOADING_SCREEN_FADE), "the benchmark keeps the replay sound fade");
	s_unpaced = false;
	s_initialReadMS = 0;
	s_building = true;
	Run(LOADING_SCREEN_NO_TEXT, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "and it never waits for the model builds");
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, TEST_STAGE_COUNT, "which a still screen does");
	s_building = false;

	CTR_TEST_SECTION("everything else keeps one stage a frame");
	Run(LOADING_SCREEN_VANILLA, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "the flag keeps its pace");
	Run(LOADING_SCREEN_FADE, NAUGHTY_DOG_CRATE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "the intro keeps its timing");
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_STARTING);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "XA advances with real frames");
	s_capturing = 1;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, 1, "replays keep their loading frames");
	CTR_TEST_CHECK_EQ(s_queueCalls + s_vramReleases, 0, "a paced frame leaves the queue to the main loop");
	s_capturing = 0;

	CTR_TEST_SECTION("a stalled step still returns to the main loop");
	s_stall = true;
	Run(LOADING_SCREEN_FADE, CRASH_COVE, XA_IDLE);
	CTR_TEST_CHECK_EQ(s_stageCalls, LOAD_MAX_STEPS_PER_FRAME, "the frame is bounded");
	TestPodiumAudioResume();
	return CtrTest_Summary();
}
