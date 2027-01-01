#include <chaos/chaos_fixture.h>

enum
{
	LOOP_CHECKPOINTS = 24,
	LOOP_RADIUS = 6000,
	EFFECT_MS = 1000,
};

struct DemoWorld
{
	struct Level level;
	struct mesh_info mesh;
	// The root and its only leaf.
	struct BSP bsp[2];
	struct QuadBlock wall;
	struct LevVertex vertices[9];
	struct CheckpointNode nodes[LOOP_CHECKPOINTS];
	struct { struct SpawnType1 header; void *pointers[ST1_CAMERA_EOR + 1]; } spawn;
	struct TextureLayout texture;
};

static struct DemoWorld s_world;

static void SetWall(int x0, int x1, int y0, int y1, int z)
{
	// The 3x3 grid order of a quadblock: four corners, then the midpoints.
	static const u8 column[] = {0, 2, 0, 2, 1, 0, 1, 2, 1};
	static const u8 row[] = {0, 0, 2, 2, 0, 1, 1, 1, 2};
	for (int i = 0; i < (int)len(s_world.vertices); i++)
	{
		s_world.vertices[i].pos = (SVec3){(s16)(x0 + (x1 - x0) * column[i] / 2), (s16)(y0 + (y1 - y0) * row[i] / 2), (s16)z};
		s_world.wall.index[i] = (u16)i;
	}
	s_world.wall.bbox = (struct BoundingBox){.min = {(s16)x0, (s16)y0, (s16)z}, .max = {(s16)x1, (s16)y1, (s16)z}};
	for (int i = 0; i < (int)len(s_world.wall.ptr_texture_mid); i++)
	{
		s_world.wall.ptr_texture_mid[i] = &s_world.texture;
	}
}

static void SetupWorld(void)
{
	SetupRace(CHAOS_TRIGGER_EXTERNAL);
	s_tracker.gameMode1 = ARCADE_MODE;
	memset(&s_world, 0, sizeof(s_world));
	s_world.level.ptr_mesh_info = &s_world.mesh;
	s_world.level.ptr_restart_points = s_world.nodes;
	s_world.level.cnt_restart_points = LOOP_CHECKPOINTS;
	s_world.level.ptrSpawnType1 = &s_world.spawn.header;
	s_world.mesh.bspRoot = s_world.bsp;
	s_world.mesh.ptrVertexArray = s_world.vertices;
	s_world.bsp[1].data.leaf.ptrQuadBlockArray = &s_world.wall;
	s_world.bsp[1].data.leaf.numQuads = 1;
	s_world.mesh.ptrQuadBlockArray = &s_world.wall;
	s_world.mesh.numQuadBlock = 1;
	s_world.mesh.numVertex = (int)len(s_world.vertices);
	s_world.mesh.numBspNodes = (int)len(s_world.bsp);
	s_world.bsp[0].data.branch.childID[0] = 1 | BSP_CHILD_ID_LEAF_FLAG;
	s_world.bsp[0].data.branch.childID[1] = (BspChildId)BSP_CHILD_ID_NONE;
	SetWall(-100, 100, 0, 200, 20000);
	for (int i = 0; i < (int)len(data.trigApprox); i++)
	{
		const double angle = i * 3.14159265358979323846 * 2 / ANG_TWO_PI;
		data.trigApprox[i] = (struct TrigTable){.sin = (s16)lround(sin(angle) * FP_ONE), .cos = (s16)lround(cos(angle) * FP_ONE)};
	}
	for (int i = 0; i < LOOP_CHECKPOINTS; i++)
	{
		const int angle = i * ANG_TWO_PI / LOOP_CHECKPOINTS;
		s_world.nodes[i] = (struct CheckpointNode){
			.pos = {(s16)(MATH_Sin(angle) * LOOP_RADIUS / FP_ONE), 0, (s16)(MATH_Cos(angle) * LOOP_RADIUS / FP_ONE)},
			.nextIndex_forward = (u8)((i + 1) % LOOP_CHECKPOINTS), .nextIndex_left = 0xff,
			.nextIndex_backward = (u8)((i + LOOP_CHECKPOINTS - 1) % LOOP_CHECKPOINTS), .nextIndex_right = 0xff,
		};
	}
	data.EndOfRace_Camera_Size[1] = -1;
	data.EndOfRace_Camera_Size[4] = 6;
	s_tracker.level1 = &s_world.level;
	for (int i = 0; i < 2; i++)
	{
		s_tracker.pushBuffer[i].cameraID = (s8)i;
		s_tracker.cameraDC[i] = (struct CameraDC){.cameraID = i, .driverToFollow = s_tracker.drivers[i], .pushBuffer = &s_tracker.pushBuffer[i]};
	}
	sdata->chaosSettings.effects[CHAOS_EFFECT_DIRECTORS_CUT] = true;
	sdata->chaosSettings.enabledCount = (u8)ChaosEffect_CountEnabled(sdata->chaosSettings.effects);
}

static void TestPlacedShots(void)
{
	CTR_TEST_SECTION("Race setup respects the event rules");
	SetupWorld();
	s_tracker.gameMode1 = BATTLE_MODE;
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(!CAM_HasDemoShots(), "battle skips camera preparation");
	s_tracker.gameMode1 = CRYSTAL_CHALLENGE;
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(!CAM_HasDemoShots(), "crystal challenge skips camera preparation");

	CTR_TEST_SECTION("Levels without cameras get placed shots");
	SetupWorld();
	const struct CamDemoShots *shots = &sdata->demoCamera.shots;
	CAM_PrepareDemoCamera(&s_world.level);
	bool covered = CAM_HasDemoShots();
	for (int i = 0; i < LOOP_CHECKPOINTS; i++)
	{
		const int index = shots->shotAtCheckpoint[i];
		covered = covered && index < shots->count && shots->shots[index].mode == CAM_DEMO_MODE_LOOK_AT;
	}
	CTR_TEST_CHECK(covered, "every checkpoint of an open loop has a trackside shot");

	// Put a wall in front of the first shot's view of its first checkpoint.
	const SVec3 eye = shots->shots[shots->shotAtCheckpoint[0]].pos;
	const SVec3 kart = s_world.nodes[0].pos;
	const int wallX = (eye.x + kart.x) / 2;
	SetWall(wallX - 1500, wallX + 1500, -500, 8000, (eye.z + kart.z) / 2);
	CAM_PrepareDemoCamera(&s_world.level);
	CTR_TEST_CHECK(memcmp(&shots->shots[shots->shotAtCheckpoint[0]].pos, &eye, sizeof(eye)) != 0, "a blocked spot is replaced");

	s_world.level.ptr_restart_points = NULL;
	CAM_PrepareDemoCamera(&s_world.level);
	CTR_TEST_CHECK(!CAM_HasDemoShots() && !Chaos_Activate(CHAOS_EFFECT_DIRECTORS_CUT, EFFECT_MS), "a level with nothing to film refuses the effect");
}

static void TestBrokenMeshes(void)
{
	CTR_TEST_SECTION("Broken geometry is not searched");
	SetupWorld();
	struct BSP *root = &s_world.bsp[0];
	struct BSP *leaf = &s_world.bsp[1];
	CTR_TEST_CHECK(CAM_Demo_IsMeshUsable(&s_world.mesh), "a sound mesh is used");
	s_world.wall.index[8] = (u16)len(s_world.vertices);
	CTR_TEST_CHECK(!CAM_Demo_IsMeshUsable(&s_world.mesh), "a vertex past the end");
	s_world.wall.index[8] = 0;
	leaf->data.leaf.ptrQuadBlockArray = NULL;
	CTR_TEST_CHECK(!CAM_Demo_IsMeshUsable(&s_world.mesh), "a leaf without its quads");
	leaf->data.leaf.ptrQuadBlockArray = &s_world.wall;
	leaf->data.leaf.numQuads = 2;
	CTR_TEST_CHECK(!CAM_Demo_IsMeshUsable(&s_world.mesh), "a leaf with more quads than the level");
	leaf->data.leaf.numQuads = 1;
	root->data.branch.childID[1] = (BspChildId)len(s_world.bsp);
	CTR_TEST_CHECK(!CAM_Demo_IsMeshUsable(&s_world.mesh), "a node past the end");
	root->data.branch.childID[1] = 0;
	CTR_TEST_CHECK(!CAM_Demo_IsMeshUsable(&s_world.mesh), "a tree that loops");
	static struct BSP chain[COLL_BSP_PENDING_MAX * 2 + 3];
	for (int i = 0; i < (int)len(chain) - 1; i += 2)
	{
		// The search follows the second child and leaves the first one pending.
		chain[i].data.branch.childID[0] = (BspChildId)((i + 1) | BSP_CHILD_ID_LEAF_FLAG);
		chain[i].data.branch.childID[1] = (BspChildId)(i + 2);
	}
	chain[len(chain) - 1].data.branch.childID[0] = (BspChildId)BSP_CHILD_ID_NONE;
	chain[len(chain) - 1].data.branch.childID[1] = (BspChildId)BSP_CHILD_ID_NONE;
	s_world.mesh.bspRoot = chain;
	s_world.mesh.numBspNodes = (int)len(chain);
	CTR_TEST_CHECK(!CAM_Demo_IsMeshUsable(&s_world.mesh), "a tree deeper than the search stack");
	for (int i = 0; i < (int)len(chain) - 1; i += 2)
	{
		chain[i].data.branch.childID[1] = chain[i].data.branch.childID[0];
		chain[i].data.branch.childID[0] = (BspChildId)(i + 2);
	}
	CTR_TEST_CHECK(CAM_Demo_IsMeshUsable(&s_world.mesh), "visiting the leaf first keeps the mirrored tree within capacity");
}

static void TestLevelCameras(void)
{
	CTR_TEST_SECTION("A level's own cameras are used when they are valid");
	SetupWorld();
	s16 cameras[] = {1, 4, 4, 100, 200, 300};
	s_world.spawn.header.count = ST1_CAMERA_EOR + 1;
	s_world.spawn.pointers[ST1_CAMERA_EOR] = cameras;
	CAM_PrepareDemoCamera(&s_world.level);
	CTR_TEST_CHECK(sdata->demoCamera.usesLevelCameras, "its cameras are used");
	struct CameraDC *camera = &s_tracker.cameraDC[0];
	camera->driverToFollow->checkpoint.currentIndex = 8;
	CTR_TEST_CHECK(CAM_Demo_FindShot(camera) == &cameras[2], "search backwards for a shot");
	s_world.nodes[8].nextIndex_backward = 8;
	CTR_TEST_CHECK(CAM_Demo_FindShot(camera) == &cameras[2], "reuse a resolved shot");
	CAM_PrepareDemoCamera(&s_world.level);
	CTR_TEST_CHECK(CAM_Demo_FindShot(camera) == NULL, "new preparation clears the previous result");
	s_world.nodes[8].nextIndex_backward = 7;
	CTR_TEST_CHECK(CAM_Demo_FindShot(camera) == NULL, "reuse a missing shot");
	s_world.spawn.pointers[ST1_CAMERA_EOR] = (void *)0x74736574;
	s_world.level.configFlags |= TRACK_NO_END_CAMERAS;
	CAM_PrepareDemoCamera(&s_world.level);
	CTR_TEST_CHECK(!sdata->demoCamera.usesLevelCameras && CAM_HasDemoShots(), "a slot holding other data is not read");
	s_world.level.configFlags |= TRACK_NO_GENERATED_CAMERAS;
	CAM_PrepareDemoCamera(&s_world.level);
	CTR_TEST_CHECK(!CAM_HasDemoShots(), "unsafe fallback data disables the effect");
}

static bool HasNormalCamera(const struct CameraDC *camera)
{
	return camera->cameraMode == 0 && camera->currEOR == NULL && camera->BlastedLerp.framesRemaining == 0 &&
	       (camera->flags & (CAMERA_FLAG_ARCADE_END_OF_RACE_REQUESTED | CAMERA_FLAG_ARCADE_END_OF_RACE_ACTIVE)) == 0;
}

// Stands in for CAM_ThTick adopting the shot.
static void ShowShot(struct CameraDC *camera)
{
	s16 *shot = NULL;
	CAM_UpdateDemoCamera(camera);
	if (CAM_FindDemoCamera(camera, &shot) && shot != NULL)
	{
		camera->currEOR = shot;
		camera->cameraMode = shot[0];
		camera->flags |= CAMERA_FLAG_ARCADE_END_OF_RACE_ACTIVE;
		camera->BlastedLerp.framesRemaining = 5;
	}
}

static void StartDemo(struct CameraDC *camera)
{
	SetupWorld();
	CAM_PrepareDemoCamera(&s_world.level);
	Chaos_Activate(CHAOS_EFFECT_DIRECTORS_CUT, EFFECT_MS);
	ShowShot(camera);
}

static void TestResourceSelection(void)
{
	CTR_TEST_SECTION("only reachable effects request race resources");
	SetupWorld();
	struct ChaosSettings *settings = &sdata->chaosSettings;
	settings->trigger = CHAOS_TRIGGER_NONE;
	settings->effects[CHAOS_EFFECT_IDENTITY_CRISIS] = true;
	settings->effects[CHAOS_EFFECT_TILT_PANIC] = true;
	settings->alwaysOn[CHAOS_EFFECT_GROUNDED] = true;
	ChaosEffect_BuildExclusions(settings->alwaysOn, settings->blockedByAlwaysOn);
	s_musicPreloads = 0;
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(!Chaos_UsesIdentityCrisis(&s_tracker) && !CAM_HasDemoShots() && !s_musicPreloads,
	               "None ignores retained model, camera and music preferences");
	settings->trigger = CHAOS_TRIGGER_INTERVAL;
	settings->alwaysOn[CHAOS_EFFECT_CLASSIC_GTA] = true;
	ChaosEffect_BuildExclusions(settings->alwaysOn, settings->blockedByAlwaysOn);
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(Chaos_UsesIdentityCrisis(&s_tracker) && !CAM_HasDemoShots() && s_musicPreloads == 1,
	               "Classic GTA blocks only the unused cinematic shots");
	Main_ResetRaceSystems();
}

static void TestPermanentIntro(void)
{
	CTR_TEST_SECTION("permanent Director's Cut lets the chase camera finish the fly-in");
	SetupWorld();
	s_tracker.numPlyrCurrGame = 1;
	s_tracker.gameMode1 = ARCADE_MODE | START_OF_RACE;
	s_tracker.trafficLightsTimer = 1;
	sdata->chaosSettings.trigger = CHAOS_TRIGGER_NONE;
	sdata->chaosSettings.alwaysOn[CHAOS_EFFECT_DIRECTORS_CUT] = true;
	ChaosEffect_BuildExclusions(sdata->chaosSettings.alwaysOn, sdata->chaosSettings.blockedByAlwaysOn);
	Main_BeginRaceSystems(&s_tracker);
	struct CameraDC *camera = &s_tracker.cameraDC[0];
	ShowShot(camera);
	CTR_TEST_CHECK(HasNormalCamera(camera), "the intro retains control at checkpoint zero");
	s_tracker.gameMode1 &= ~START_OF_RACE;
	ShowShot(camera);
	CTR_TEST_CHECK(camera->cameraMode == CAM_DEMO_MODE_LOOK_AT, "the first shot starts during the countdown");
	Main_ResetRaceSystems();
}

static void TestHandover(void)
{
	CTR_TEST_SECTION("Director's Cut borrows the camera and gives it back");
	struct CameraDC *camera = &s_tracker.cameraDC[0];
	StartDemo(camera);
	CTR_TEST_CHECK(camera->cameraMode == CAM_DEMO_MODE_LOOK_AT, "the first shot appears at once");
	Tick(EFFECT_MS);
	CAM_UpdateDemoCamera(camera);
	CTR_TEST_CHECK(HasNormalCamera(camera), "expiry returns the chase camera");

	StartDemo(camera);
	s_tracker.drivers[0]->kartState = KS_MASK_GRABBED;
	Tick(EFFECT_MS);
	CAM_UpdateDemoCamera(camera);
	CTR_TEST_CHECK(camera->cameraMode == CAM_DEMO_MODE_LOOK_AT, "a mask grab keeps the shot past expiry");
	s_tracker.drivers[0]->kartState = KS_NORMAL;
	CAM_UpdateDemoCamera(camera);
	CTR_TEST_CHECK(HasNormalCamera(camera), "and returns the camera afterwards");

	StartDemo(camera);
	Main_ResetRaceSystems();
	CTR_TEST_CHECK(HasNormalCamera(camera), "race teardown gives the camera back");

	StartDemo(camera);
	s_tracker.drivers[0]->actionsFlagSet |= ACTION_RACE_FINISHED;
	CAM_EndOfRace(camera, s_tracker.drivers[0]);
	CAM_UpdateDemoCamera(camera);
	CTR_TEST_CHECK(HasNormalCamera(camera) && (camera->flags & CAMERA_FLAG_BATTLE_END_OF_RACE), "finishing shows the ordinary finish camera");
}

static void TestTitleDemos(void)
{
	CTR_TEST_SECTION("Title screen demos on custom tracks follow the option");
	SetupWorld();
	sdata->chaosSettings.armed = false;
	s_tracker.boolDemoMode = 1;
	s_tracker.levelID = NATIVE_TRACK_CUSTOM_ID_BASE;
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(!CAM_FilmsDemoRace(), "off by default");
	g_config.customTrackDemos = true;
	s_benchActive = true;
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(!CAM_HasDemoShots(), "benchmarks ignore the title demo camera option");
	s_benchActive = false;
	Main_BeginRaceSystems(&s_tracker);
	CTR_TEST_CHECK(CAM_FilmsDemoRace(), "a custom track without cameras is filmed");
	struct CameraDC *camera = &s_tracker.cameraDC[0];
	s_tracker.trafficLightsTimer = 1;
	ShowShot(camera);
	CTR_TEST_CHECK(HasNormalCamera(camera), "the countdown keeps the chase camera");
	s_tracker.trafficLightsTimer = 0;
	ShowShot(camera);
	Chaos_Reset();
	CTR_TEST_CHECK(CAM_FilmsDemoRace() && camera->cameraMode == CAM_DEMO_MODE_LOOK_AT,
	               "resetting Chaos leaves the active title shot intact");
	s_tracker.boolDemoMode = 0;
	ShowShot(camera);
	CTR_TEST_CHECK(camera->cameraMode == CAM_DEMO_MODE_LOOK_AT && camera->currEOR != NULL,
	               "the shot stays on screen while the transition covers the track");
	Main_ResetRaceSystems();
	CTR_TEST_CHECK(!CAM_HasDemoShots() && HasNormalCamera(camera), "race teardown clears title shots and restores the camera");
}

int main(void)
{
	TestPlacedShots();
	TestBrokenMeshes();
	TestLevelCameras();
	TestHandover();
	TestPermanentIntro();
	TestResourceSelection();
	TestTitleDemos();
	return CtrTest_Summary();
}
