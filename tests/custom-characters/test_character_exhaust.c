#include <shared/ctr_test.h>
#include <common.h>
#include <game/Vehicle/VehCommon.h>

NativeConfig g_config;
struct sData sdata_static;
#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"
#include "game/Vehicle/VehTurbo.c"
#include <game/LOAD/LOAD_CenteredFlames.h>

static struct GameTracker tracker;
static struct Instance flames[VEH_EXHAUST_MAX];
static struct
{
	struct Instance inst;
	struct InstDrawPerPlayer views[2];
} previewInstances[VEH_EXHAUST_MAX];
static bool previewing;
static int allocated, capacity, shared, sounds, shocks;

struct Instance *INSTANCE_Birth3D(struct Model *model, const char *name, struct Thread *thread)
{
	(void)model; (void)name; (void)thread;
	if (allocated >= capacity) { return NULL; }
	if (previewing) { return &previewInstances[allocated++].inst; }
	return &flames[allocated++];
}

void INSTANCE_Death(struct Instance *inst)
{
	CTR_TEST_CHECK(allocated > 0 && inst == (previewing ? &previewInstances[allocated - 1].inst : &flames[allocated - 1]), "each admitted flame is released once in reverse order");
	allocated--;
}

void RenderBucket_Attach(struct Instance *child, struct Instance *owner, SVec3 anchor)
{
	CTR_TEST_CHECK(child == &flames[shared] && owner, "each captured flame stays bound to its kart");
	if (owner->model == sdata->customDriverModels[0].model)
	{
		const int16_t *point = sdata->customDriverModels[0].exhausts.poses[shared].position;
		CTR_TEST_CHECK(anchor.x == point[0] && anchor.y == point[1] && anchor.z == point[2], "custom flame uses its own outlet");
	}
	else
	{
		CTR_TEST_CHECK(anchor.x == (shared ? -18 : 18) && anchor.y == 48 && anchor.z == -52, "standard flame keeps its retail offset");
	}
	shared++;
}

void OtherFX_RecycleNew(u32 *id, u32 sound, u32 flags)
{
	(void)id; (void)sound; (void)flags;
	sounds++;
}

void GAMEPAD_ShockFreq(struct Driver *driver, s32 frame, s32 value)
{
	(void)driver; (void)frame; (void)value;
	shocks++;
}

void ThTick_FastRET(struct Thread *thread) { (void)thread; }
void VehPhysForce_ScaleMatrix(const struct Driver *driver, MATRIX *matrix) { (void)driver; (void)matrix; }

static void TestRetailOffsets(void)
{
	Vec3 velocity = VehExhaust_Velocity(NULL, 0, 0x400, -0x400);
	CTR_TEST_CHECK(!velocity.x && velocity.y == 0x400 && velocity.z == -0x400, "standard smoke keeps the original upward launch");
	struct Instance kart = {0};
	kart.scale.x = 0xccc;
	kart.scale.y = 0xd01;
	kart.scale.z = 0xbc1;
	kart.matrix = (MATRIX){.m = {{2896, 0, 2896}, {0, FP_ONE, 0}, {-2896, 0, 2896}}};
	CTR_GteSetRotMatrix(&kart.matrix);
	for (int i = 0; i < VEH_EXHAUST_STANDARD; i++)
	{
		const int x = i ? -18 * kart.scale.x >> 4 : 9 * kart.scale.x >> 3;
		MTC2(CTR_PackS16Pair(x, 7 * kart.scale.y >> 1), 0);
		MTC2(-56 * kart.scale.z >> 4, 1);
		gte_rtv0();
		VECTOR smoke = ModelAttachment_Rotate(&kart.matrix, VehExhaust_Position(NULL, i, &kart, true));
		CTR_TEST_CHECK(smoke.vx == MFC2_S(25) && smoke.vy == MFC2_S(26) && smoke.vz == MFC2_S(27),
		               "rotated smoke matches the original GTE at nonuniform scale");
		Vec3 fire = VehExhaust_Position(NULL, i, &kart, false);
		CTR_TEST_CHECK(fire.x == (i ? -18 * kart.scale.x >> 12 : 9 * kart.scale.x >> 11) &&
		               fire.y == (3 * kart.scale.y >> 8) && fire.z == (-52 * kart.scale.z >> 12),
		               "flame offsets retain retail rounding");
	}
}

static void TestFirstOutletEdit(void)
{
	struct VehExhaustProfile profile = {.configured = true, .count = VEH_EXHAUST_STANDARD};
	for (int i = 0; i < profile.count; i++) { profile.outlets[i] = VehExhaust_StandardOutlet(i); }
	profile.outlets[0].x++;
	struct VehExhaustLayout layout;
	VehExhaust_Prepare(&layout, &profile);
	for (int i = 0; i < profile.count; i++)
	{
		for (int smoke = 0; smoke <= 1; smoke++)
		{
			SVec3 before = VehExhaust_Anchor(NULL, i, smoke);
			SVec3 after = VehExhaust_Anchor(&layout, i, smoke);
			CTR_TEST_CHECK(after.x == before.x + (i == 0) && after.y == before.y && after.z == before.z,
			               "first edit moves only the selected outlet along the edited axis");
		}
	}
}

static void TestOutletViews(void)
{
	const struct VehExhaustProfile profile = {.configured = true, .count = 1, .outlets = {{10, 43, -59, 0, 0, VEH_FLAME_AUTO}}};
	struct VehExhaustLayout layout;
	VehExhaust_Prepare(&layout, &profile);
	Vec3 jet = VehExhaust_Velocity(&layout, 0, FP8_ONE, -FP8_ONE);
	CTR_TEST_CHECK(!jet.x && jet.y == FP8_ONE && jet.z == -FP8_ONE, "zero angles preserve the retail upward and backward launch");
	static const struct
	{
		int cosine, sine;
		int x, z;
	} views[] = {{-1, 0, -10, -59}, {1, 0, 10, 59}, {0, 1, 59, -10}, {0, -1, -59, 10}};
	for (size_t i = 0; i < len(views); i++)
	{
		int c = views[i].cosine * FP_ONE, s = views[i].sine * FP_ONE;
		struct Instance kart = {.matrix = {.m = {{c, 0, -s}, {0, -FP_ONE, 0}, {-s, 0, -c}}},
		                        .scale = {FP_ONE, FP_ONE, FP_ONE}};
		struct Instance flame = {0};
		struct Driver driver = {.instSelf = &kart};
		VehGteSetRotTransMatrix(&kart.matrix);
		VehTurbo_PoseFlame(&driver, &flame, 0, &layout, TURBO_FIRE_SIZE_MAX);
		VECTOR smoke = ModelAttachment_Offset(&kart.matrix, kart.scale, VehExhaust_Anchor(&layout, 0, true), FRACTIONAL_BITS_8);
		CTR_TEST_CHECK(flame.matrix.t[0] == views[i].x && flame.matrix.t[1] == -43 && flame.matrix.t[2] == views[i].z,
		               "rear, front and both sides transform the same local outlet");
		CTR_TEST_CHECK(smoke.vx == (views[i].x + 4 * views[i].sine) * FP8_ONE && smoke.vy == -51 * FP8_ONE &&
		               smoke.vz == (views[i].z + 4 * views[i].cosine) * FP8_ONE, "smoke offset follows the kart in every view");
	}
}

static void TestFlameShapes(void)
{
	struct VehExhaustProfile profile = {.configured = true, .count = VEH_EXHAUST_MAX,
	    .outlets = {{.x = -2}, {.x = 2}, {.x = 0}, {.x = 2, .shape = VEH_FLAME_RIGHT},
	                {.x = -2, .shape = VEH_FLAME_LEFT}, {.x = 2, .shape = VEH_FLAME_CENTER}}};
	struct VehExhaustLayout layout;
	VehExhaust_Prepare(&layout, &profile);
	struct Instance kart = {.matrix = {.m = {{FP_ONE, 0, 0}, {0, FP_ONE, 0}, {0, 0, FP_ONE}}}};
	struct Driver driver = {.instSelf = &kart};
	struct Instance flame = {0};
	VehGteSetRotTransMatrix(&kart.matrix);
	for (int i = 0; i < profile.count; i++)
	{
		VehTurbo_PoseFlame(&driver, &flame, i, &layout, TURBO_FIRE_SIZE_MAX);
		CTR_TEST_CHECK(flame.matrix.m[0][0] == (i % 3 == 0 ? -FP_ONE : FP_ONE), "Auto uses X and explicit shape overrides X");
	}
	CTR_TEST_CHECK(layout.poses[2].shape == VEH_FLAME_CENTER && layout.poses[5].shape == VEH_FLAME_CENTER,
	               "zero X and explicit Center both select symmetric geometry");

	struct CenteredFlame source = {0};
	u32 commands[TURBO_FRAME_VERTICES + 2] = {0};
	for (int i = 1; i <= TURBO_FRAME_VERTICES; i++) { commands[i] = 1u << 16; }
	commands[TURBO_FRAME_VERTICES + 1] = UINT32_MAX;
	source.model = (struct Model){.numHeaders = 1, .headers = &source.header};
	source.header.ptrCommandList = (u32)(uintptr_t)commands;
	source.header.ptrFrameData = &source.frame;
	source.frame.vertexOffset = sizeof(source.frame);
	const int strip = TURBO_FRAME_VERTICES - 16;
	source.vertices[strip][0] = 10;
	source.vertices[strip + 8][0] = 90;
	source.vertices[strip + 8][2] = 40;
	struct CenteredFlame *center = &sdata->centeredFlames[0];
	LOAD_CenteredFlame(center, &source.model);
	CTR_TEST_CHECK(center->model.headers == &center->header && center->header.ptrFrameData == &center->frame &&
	               center->vertices[strip][0] + center->frame.pos.x == -40 &&
	               center->vertices[strip + 8][0] + center->frame.pos.x == 40 &&
	               center->vertices[strip][2] == 20 && center->vertices[strip + 8][2] == 20 &&
	               source.vertices[strip][0] == 10, "center pairs vertices without changing the source");
	CTR_TEST_CHECK(VehTurbo_Frame(2, 2, &layout) == &center->model, "center uses the staggered model frame");
	LOAD_CenteredFlame(center, NULL);
	CTR_TEST_CHECK(!center->model.headers, "unloading disc models invalidates the centered frame");
}

static void TestSmokeLift(void)
{
	struct ParticleAxis race = {.startVal = -0x400, .velocity = 0x400, .accel = -FP8_ONE};
	struct ParticleAxis menu = {.startVal = 0x400, .velocity = -0x400, .accel = -FP8_ONE};
	VehExhaust_ApplyVerticalMotion(&race, false);
	VehExhaust_ApplyVerticalMotion(&menu, true);
	for (int tick = 0; tick < 5; tick++)
	{
		race.startVal += race.velocity;
		menu.startVal += menu.velocity;
		race.velocity += race.accel;
		menu.velocity += menu.accel;
		CTR_TEST_CHECK(race.startVal == -menu.startVal && race.velocity == -menu.velocity,
		               "menu smoke matches the race trajectory throughout its lifetime");
	}
	CTR_TEST_CHECK(race.startVal == 6 * FP8_ONE && race.accel == -FP8_ONE, "all outlets use retail acceleration");
}

int main(void)
{
	TestRetailOffsets();
	TestFirstOutletEdit();
	TestOutletViews();
	TestSmokeLift();
	static struct Model custom, retail;
	static struct Driver driver;
	static struct Instance kart;
	struct Thread player = {.modelIndex = DYNAMIC_PLAYER};
	struct Turbo turbo = {.driver = &driver, .fireSize = 8, .fireDisappearCountdown = -1, .flameCount = 1, .flames = {flames}};
	struct Thread thread = {.object = &turbo, .inst = flames};
	sdata->gGT = &tracker;
	TestFlameShapes();
	tracker.numPlyrCurrGame = 1;
	driver.instSelf = &kart;
	driver.reserves = 100;
	kart.thread = &player;
	kart.model = &custom;
	kart.scale.x = kart.scale.y = kart.scale.z = FP_ONE;
	kart.matrix.m[0][0] = kart.matrix.m[1][1] = kart.matrix.m[2][2] = FP_ONE;
	kart.matrix.t[0] = 100;
	struct CustomCharacterModelCache *cache = sdata->customDriverModels;
	cache->attempted = cache->hasExhaustLayout = true;
	cache->model = &custom;
	allocated = 1;
	capacity = VEH_EXHAUST_MAX;
	VehTurbo_ThTick(&thread);
	CTR_TEST_CHECK(driver.exhaustModelSlot == 1, "an unset slot binds on first use");
	CTR_TEST_CHECK(allocated == 1 && (flames[0].flags & HIDE_MODEL) && sounds == 1 && shocks == 1,
	               "zero outlets hides the owner but preserves audio and vibration");
	struct VehExhaustProfile profile = {.configured = true, .count = VEH_EXHAUST_MAX,
	    .outlets = {{12, 42, -55, 0, 90, VEH_FLAME_AUTO}, {-20, 33, -40, 90, 0, VEH_FLAME_AUTO}}};
	VehExhaust_Prepare(&cache->exhausts, &profile);
	VehTurbo_ThTick(&thread);
	CTR_TEST_CHECK(allocated == VEH_EXHAUST_MAX && !(flames[0].flags & HIDE_MODEL), "live model changes reveal all six outlets");
	CTR_TEST_CHECK(flames[0].matrix.t[0] == 112 && flames[0].matrix.t[2] == -55 && flames[0].matrix.m[0][2] == -FP_ONE &&
	               flames[1].matrix.t[0] == 80 && flames[1].matrix.m[1][2] == -FP_ONE, "independent local positions and tilt");
	Vec3 velocity = VehExhaust_Velocity(&cache->exhausts, 0, FP8_ONE, -FP8_ONE);
	CTR_TEST_CHECK(velocity.x == FP8_ONE && velocity.y == FP8_ONE && !velocity.z, "yaw turns the backward component and preserves lift");
	velocity = VehExhaust_Velocity(&cache->exhausts, 1, FP8_ONE, -FP8_ONE);
	CTR_TEST_CHECK(!velocity.x && velocity.y == FP8_ONE && velocity.z == FP8_ONE, "pitch rotates both components of the retail launch");
	Vec3 origin = VehExhaust_Position(&cache->exhausts, 1, &kart, true);
	CTR_TEST_CHECK(origin.x == -20 * FP8_ONE && origin.y == 41 * FP8_ONE && origin.z == -44 * FP8_ONE,
	               "pitch changes launch direction without moving the smoke anchor");
	const MATRIX turn = {.m = {{0, 0, FP_ONE}, {0, FP_ONE, 0}, {-FP_ONE, 0, 0}}};
	VECTOR rotated = ModelAttachment_Rotate(&turn, (Vec3){200 * FP8_ONE, 0, -40 * FP8_ONE});
	CTR_TEST_CHECK(rotated.vx == -40 * FP8_ONE && rotated.vz == -200 * FP8_ONE, "wide particle offsets rotate without truncation");
	VehTurbo_ProcessBucket(&thread);
	CTR_TEST_CHECK(shared == VEH_EXHAUST_MAX, "all flames share the kart range");
	kart.model = &retail;
	VehExhaust_Bind(&driver);
	VehTurbo_ThTick(&thread);
	shared = 0;
	VehTurbo_ProcessBucket(&thread);
	CTR_TEST_CHECK(shared == VEH_EXHAUST_STANDARD, "retail flames use the same attachment path after a model swap");
	CTR_TEST_CHECK(allocated == 2 && flames[0].matrix.t[0] == 118 && flames[1].matrix.t[0] == 82 &&
	               flames[1].matrix.m[0][0] == -FP_ONE, "retail fallback restores mirrored flames");
	Vec3 smoke = VehExhaust_Position(NULL, 1, &kart, true);
	CTR_TEST_CHECK(smoke.x == -18 * FP8_ONE && smoke.y == 56 * FP8_ONE && smoke.z == -56 * FP8_ONE, "retail smoke offsets");
	kart.model = &custom;
	VehExhaust_Bind(&driver);
	capacity = 3;
	VehTurbo_ThTick(&thread);
	CTR_TEST_CHECK(turbo.flameCount == capacity && driver.reserves == 100, "partial allocation preserves boost");
	cache->exhausts.count = 1;
	VehTurbo_ThTick(&thread);
	CTR_TEST_CHECK(allocated == 1 && !(flames[0].flags & HIDE_MODEL), "one visible outlet reuses the owner");
	VehTurbo_ThDestroy(&thread);
	CTR_TEST_CHECK(!allocated, "no flames survive teardown");
	static struct Model frames[TURBO_ANIM_FRAME_COUNT];
	for (int i = 0; i < TURBO_ANIM_FRAME_COUNT; i++) { tracker.modelPtr[STATIC_TURBO_EFFECT + i] = &frames[i]; }
	previewing = true;
	tracker.numPlyrCurrGame = 2;
	struct Turbo preview = {0};
	int oldSounds = sounds, oldShocks = shocks;
	VehTurbo_PreviewFlames(&preview, &driver, NULL, 1, VEH_EXHAUST_ALL);
	CTR_TEST_CHECK(allocated == 2 && preview.flames[0]->model == frames && preview.flames[1]->model == &frames[3],
	               "preview uses the staggered race frames");
	CTR_TEST_CHECK(!previewInstances[0].views[0].pushBuffer && previewInstances[0].views[1].pushBuffer == &tracker.pushBuffer[1],
	               "flames stay inside the preview viewport");
	VehExhaust_Prepare(&cache->exhausts, &profile);
	VehTurbo_PreviewFlames(&preview, &driver, &cache->exhausts, 1, 1);
	CTR_TEST_CHECK(allocated == 1 && preview.flames[0]->model == &frames[4] && preview.flames[0]->matrix.t[0] == 80 &&
	               preview.flames[0]->matrix.m[1][2] == -FP_ONE, "isolated outlet keeps its index, pose and animation phase");
	VehTurbo_ClearPreview(&preview);
	CTR_TEST_CHECK(!allocated && sounds == oldSounds && shocks == oldShocks, "preview releases flames without audio or rumble");
	return CtrTest_Summary();
}
