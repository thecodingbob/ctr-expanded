#include <shared/ctr_test.h>
#include <common.h>
#include <game/Vehicle/VehCommon.h>

NativeConfig g_config;
struct sData sdata_static;
#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"
#include "game/Vehicle/VehTurbo.c"

static struct GameTracker tracker;
static struct Instance flames[VEH_EXHAUST_MAX];
static int allocated, capacity, shared, sounds, shocks;

struct Instance *INSTANCE_Birth3D(struct Model *model, const char *name, struct Thread *thread)
{
	(void)model; (void)name; (void)thread;
	if (allocated >= capacity) { return NULL; }
	return &flames[allocated++];
}

void INSTANCE_Death(struct Instance *inst)
{
	CTR_TEST_CHECK(allocated > 0 && inst == &flames[allocated - 1], "each admitted flame is released once in reverse order");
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

static void TestOutletViews(void)
{
	const struct VehExhaustProfile profile = {.configured = true, .count = 1, .outlets = {{10, 43, -59, 0, 0}}};
	struct VehExhaustLayout layout;
	VehExhaust_Prepare(&layout, &profile);
	Vec3 jet = VehExhaust_Velocity(&layout, 0, FP8_ONE, -FP8_ONE);
	CTR_TEST_CHECK(!jet.x && !jet.y && jet.z == -FP8_ONE, "zero angles launch straight back");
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
		CTR_TEST_CHECK(smoke.vx == views[i].x * FP8_ONE && smoke.vy == -43 * FP8_ONE && smoke.vz == views[i].z * FP8_ONE,
		               "rear, front and both sides transform the same local outlet");
		CTR_TEST_CHECK(smoke.vx == flame.matrix.t[0] * FP8_ONE && smoke.vy == flame.matrix.t[1] * FP8_ONE &&
		               smoke.vz == flame.matrix.t[2] * FP8_ONE, "flame and smoke start together in every view");
	}
}

static void TestSmokeLift(void)
{
	for (int custom = 0; custom <= 1; custom++)
	{
		struct ParticleAxis race = {.startVal = -0x400, .velocity = 0x400, .accel = -FP8_ONE};
		struct ParticleAxis menu = {.startVal = 0x400, .velocity = -0x400, .accel = -FP8_ONE};
		VehExhaust_ApplyVerticalMotion(&race, custom, false);
		VehExhaust_ApplyVerticalMotion(&menu, custom, true);
		for (int tick = 0; tick < 5; tick++)
		{
			race.startVal += race.velocity;
			menu.startVal += menu.velocity;
			race.velocity += race.accel;
			menu.velocity += menu.accel;
			CTR_TEST_CHECK(race.startVal == -menu.startVal && race.velocity == -menu.velocity,
			               "menu smoke matches the race trajectory throughout its lifetime");
		}
		if (!custom)
		{
			CTR_TEST_CHECK(race.startVal == 6 * FP8_ONE && race.accel == -FP8_ONE, "retail race trajectory stays unchanged");
		}
	}
	for (int preview = 0; preview <= 1; preview++)
	{
		struct ParticleAxis y = {.startVal = 1000 - 20, .velocity = 20, .accel = -FP8_ONE};
		VehExhaust_ApplyVerticalMotion(&y, true, preview);
		y.startVal += y.velocity;
		y.velocity += y.accel;
		CTR_TEST_CHECK(y.startVal == 1000 && y.velocity == 20, "lift preserves the origin and launch direction");
		y.startVal += y.velocity;
		y.velocity += y.accel;
		CTR_TEST_CHECK(y.startVal == 1020 && y.velocity == 20 + (preview ? -FP8_ONE : FP8_ONE),
		               "smoke rises after the initial straight segment in both coordinate systems");
	}
}

int main(void)
{
	TestRetailOffsets();
	TestOutletViews();
	TestSmokeLift();
	static struct Model custom, retail;
	static struct Driver driver;
	static struct Instance kart;
	struct Thread player = {.modelIndex = DYNAMIC_PLAYER};
	struct Turbo turbo = {.driver = &driver, .fireSize = 8, .fireDisappearCountdown = -1, .flameCount = 1, .flames = {flames}};
	struct Thread thread = {.object = &turbo, .inst = flames};
	sdata->gGT = &tracker;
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
	CTR_TEST_CHECK(driver.exhaustModelSlot == 1, "an older checkpoint with an unset slot binds on first use");
	CTR_TEST_CHECK(allocated == 1 && (flames[0].flags & HIDE_MODEL) && sounds == 1 && shocks == 1,
	               "zero outlets hides the owner but preserves audio and vibration");
	struct VehExhaustProfile profile = {.configured = true, .count = VEH_EXHAUST_MAX,
	    .outlets = {{12, 42, -55, 0, 90}, {-20, 33, -40, 90, 0}}};
	VehExhaust_Prepare(&cache->exhausts, &profile);
	VehTurbo_ThTick(&thread);
	CTR_TEST_CHECK(allocated == VEH_EXHAUST_MAX && !(flames[0].flags & HIDE_MODEL), "live model changes reveal all six outlets");
	CTR_TEST_CHECK(flames[0].matrix.t[0] == 112 && flames[0].matrix.t[2] == -55 && flames[0].matrix.m[0][2] == -FP_ONE &&
	               flames[1].matrix.t[0] == 80 && flames[1].matrix.m[1][2] == -FP_ONE, "independent local positions and tilt");
	Vec3 velocity = VehExhaust_Velocity(&cache->exhausts, 0, FP8_ONE, -FP8_ONE);
	CTR_TEST_CHECK(velocity.x == FP8_ONE && !velocity.y && !velocity.z, "a sideways jet has no built-in lift");
	velocity = VehExhaust_Velocity(&cache->exhausts, 1, FP8_ONE, -FP8_ONE);
	CTR_TEST_CHECK(!velocity.x && velocity.y == FP8_ONE && !velocity.z, "a vertical jet has no horizontal component");
	Vec3 origin = VehExhaust_Position(&cache->exhausts, 1, &kart, true);
	CTR_TEST_CHECK(origin.x == -20 * FP8_ONE && origin.y == 33 * FP8_ONE && origin.z == -40 * FP8_ONE,
	               "authored smoke and flame origins agree");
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
	return CtrTest_Summary();
}
