#include <shared/ctr_test.h>
#include <common.h>
#include <math.h>

NativeConfig g_config;
struct sData sdata_static;
struct Data data;

#include "platform/native_pgxp.c"
#include "platform/native_gte_core.c"
#include "platform/native_inline_c.c"
#include "game/widescreen.c"
#include "game/230/menu-helpers/MM_IconFrame.h"
#include "game/MATH/MATH_7_MatrixStubs.c"
#include "game/CameraView.c"
#include "game/PushBuffer.c"
#include "game/UI/UI_HudLayout.c"
#include <game/UI/UI_VsResults.h>
#include <platform/native_memtrack.h>
#include "game/RenderLevel/RenderLists.c"

const struct NativeTrackRegistry *NativeTrackLibrary_Current(void) { return NULL; }
const struct NativeTrackMetadata *NativeTrackRegistry_Get(const struct NativeTrackRegistry *registry, int levelID)
{
	(void)registry;
	(void)levelID;
	return NULL;
}
int NativeTrackLibrary_TrackRomLod(const struct NativeTrackMetadata *track) { (void)track; return 0; }

// Draw-environment and primitive emission belong to other PushBuffer paths; the
// view-projection setup under test never reaches them.
void AddPrim(void *ot, void *primitive)
{
	(void)ot;
	(void)primitive;
}

void SetDrawEnv(DR_ENV *primitive, DRAWENV *drawEnv)
{
	(void)primitive;
	(void)drawEnv;
}

static u8 s_scratchpad[CTR_SCRATCHPAD_SIZE];

// Populate the packed first quadrant used by the game matrix routines.
static void InitTrigTable(void)
{
	for (int i = 0; i < ANG_HALF_PI; i++)
	{
		const double angle = i * 6.283185307179586 / ANG_TWO_PI;
		data.trigApprox[i].sin = (s16)lround(sin(angle) * FP_ONE);
		data.trigApprox[i].cos = (s16)lround(cos(angle) * FP_ONE);
	}
}

// Presented frame aspect, mirroring NativeRenderer's aspect table.
static void PresentedAspect(int aspectRatio, double *width, double *height)
{
	switch (aspectRatio)
	{
		case 1: *width = 16; *height = 9; break;
		case 2: *width = 16; *height = 10; break;
		case 3: *width = 64; *height = 27; break;
		default: *width = 4; *height = 3; break;
	}
}

static double RowNorm(const MATRIX *matrix, int row)
{
	double sum = 0;
	for (int column = 0; column < 3; column++)
	{
		double value = matrix->m[row][column];
		sum += value * value;
	}
	return sqrt(sum);
}

// Pixels per unit of a camera-aligned circle: a round object keeps this ratio
// at 1 when the presented frame has the aspect it was projected for.
static double CircleRatio(int aspectRatio)
{
	struct PushBuffer pb = {0};
	pb.rect.w = 0x200;
	pb.rect.h = 0xf0;
	g_config.aspectRatio = aspectRatio;
	PushBuffer_SetUIProjection(&pb);

	double frameWidth;
	double frameHeight;
	PresentedAspect(aspectRatio, &frameWidth, &frameHeight);

	double xScale = RowNorm(&pb.matrix_ViewProj, 0);
	double yScale = RowNorm(&pb.matrix_ViewProj, 1);
	return (xScale / yScale) * (frameWidth / frameHeight);
}

static void TestCircleStaysRound(void)
{
	CTR_TEST_SECTION("a camera-aligned circle keeps its shape at every aspect ratio");
	const double reference = CircleRatio(0);
	for (int aspect = 1; aspect < 4; aspect++)
	{
		const double ratio = CircleRatio(aspect);
		const double deviation = fabs(ratio / reference - 1.0);
		// Expected deviation is zero; the tolerance covers the fixed-point rounding of the
		// Q12 scale multiplications.
		CTR_TEST_CHECK(deviation < 0.01, "the widened view keeps X and Y scale proportional to the presented frame");
	}
}

u8 *gCTRNativeScratchpadBase;

static void TestCameraViews(void)
{
	static struct GameTracker game;
	struct PushBuffer *source = &game.pushBuffer[0];
	struct PushBuffer target = {0};
	u32 ot = 0;
	target.ptrOT = &ot;
	game.numPlyrCurrGame = 2;
	PushBuffer_Init(source, 0, 2);
	PushBuffer_Init(&game.pushBuffer[1], 1, 2);
	game.pushBuffer[1].pos.z = -321;
	source->pos = (SVec3){10, -20, 100};
	source->rot.y = ANG_TWO_PI - 32;
	g_config.aspectRatio = 0;
	CameraView_PrepareTick(&game);
	const struct CameraView from = CameraView_Capture(source);
	source->pos = (SVec3){110, 40, 300};
	source->rot.y = 32;
	source->distanceToScreen_PREV = 192;
	CameraView_PrepareTick(&game);
	const struct CameraView to = CameraView_Capture(source);
	const struct PushBuffer saved = *source;
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE / 2);
	CTR_TEST_CHECK(target.pos.x == 60 && target.pos.y == 10 && target.pos.z == 200, "midpoint in world coordinates");
	CTR_TEST_CHECK_EQ(target.rot.y, 0, "heading crosses zero on the short arc");
	CTR_TEST_CHECK_EQ(target.distanceToScreen_PREV, 224, "zoom uses the same phase");
	CTR_TEST_CHECK_EQ(target.matrix_ViewProj.t[0], -60, "projection follows the moving camera");
	CTR_TEST_CHECK_EQ(target.frustumReferencePoint.z, 312, "visibility reference uses sampled distance");
	CTR_TEST_CHECK(memcmp(&source->bbox, &target.bbox, sizeof(target.bbox)) != 0, "visibility bounds move with the camera");
	CTR_TEST_CHECK(target.ptrOT == &ot, "target retains its own ordering table");
	CTR_TEST_CHECK_EQ(PushBuffer_GetFrustumSavedCameraZ(), -321, "presentation preserves the last logical viewport Z");
	CTR_TEST_CHECK(memcmp(source, &saved, sizeof(saved)) == 0, "sampling leaves the original push buffer intact");
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE + 1);
	CTR_TEST_CHECK(memcmp(&source->matrix_ViewProj, &target.matrix_ViewProj, sizeof(MATRIX)) == 0, "endpoint reproduces the projection");
	CTR_TEST_CHECK(memcmp(source->frustumPlanes, target.frustumPlanes, sizeof(target.frustumPlanes)) == 0, "endpoint reproduces culling planes");
	game.gameMode1 = PAUSE_ALL;
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE / 2);
	CTR_TEST_CHECK_EQ(target.pos.z, 100, "pause holds the starting pose");
	game.gameMode1 = 0;
	CameraView_Rebuild(&target, 0, NULL, &to, &game, 0);
	CTR_TEST_CHECK_EQ(target.pos.z, 300, "a camera cut takes the new pose");
	const struct CameraView second = CameraView_Capture(&game.pushBuffer[1]);
	CameraView_Rebuild(&target, 0, &to, &second, &game, FP_ONE / 2);
	CTR_TEST_CHECK_EQ(target.pos.z, -321, "different viewports never blend");
}

static void TestIntegerCameraParity(void)
{
	static struct GameTracker game;
	game.numPlyrCurrGame = 1;
	struct PushBuffer *pb = &game.pushBuffer[0];
	PushBuffer_Init(pb, 0, 1);
	pb->pos = (SVec3){-3124, 176, 695};
	for (int angle = 0; angle < FP_ONE; angle += 257)
	{
		pb->rot = (SVec3){angle / 3, angle, -angle / 2};
		g_config.renderer = RENDERER_CLASSIC;
		CameraView_PrepareTick(&game);
		const struct PushBuffer classic = *pb;
		g_config.renderer = RENDERER_NATIVE;
		CameraView_PrepareTick(&game);
		CTR_TEST_CHECK(!memcmp(&classic.matrix_ViewProj, &pb->matrix_ViewProj, sizeof(pb->matrix_ViewProj)),
		               "camera rotation and translation preserve integer rounding");
		CTR_TEST_CHECK(!memcmp(classic.frustumPlanes, pb->frustumPlanes, sizeof(pb->frustumPlanes)),
		               "native visibility planes agree with the integer camera");
		CTR_TEST_CHECK(!memcmp(&classic.frustumReferencePoint, &pb->frustumReferencePoint, sizeof(pb->frustumReferencePoint)),
		               "camera reference point preserves integer visibility");
	}
}

static void TestDistantRidge(void)
{
	// Sunset Vista. Both outer rays meet the X limits before reaching the
	// ridge, while the middle of the view still extends past it.
	struct PushBuffer view = {0};
	PushBuffer_Init(&view, 0, 1);
	view.pos = (SVec3){2769, 28, 3385};
	view.rot = (SVec3){1940, 7, 0};
	view.distanceToScreen_PREV = 256;
	const struct BoundingBox ridge = {.min = {-1594, 11296, -30959}, .max = {824, 12620, -30518}};
	const struct CameraPose pose = CameraPose_FromVectors(&view.pos, &view.rot);
	g_config.aspectRatio = 1;
	g_config.increaseDrawDistance = true;
	PushBuffer_UpdateFrustum(&view, 0, &pose);
	CTR_TEST_CHECK(RenderLists_BoxPassesFrustum(&view, &ridge), "the distant ridge lies between the side planes");
	CTR_TEST_CHECK(RenderLists_BoxOverlapsPushBuffer(&ridge, &view.bbox), "the broad visibility test retains the ridge");
	g_config.increaseDrawDistance = false;
	g_config.aspectRatio = 0;
}

static void TestMovingFrustum(void)
{
	static struct GameTracker game;
	struct PushBuffer view = {0}, source = {0};
	PushBuffer_Init(&source, 0, 1);
	const struct BoundingBox box = {.min = {-16, -16, 496}, .max = {16, 16, 528}};
	source.pos.x = -1200;
	const struct CameraView left = CameraView_Capture(&source);
	source.pos.x = 1200;
	const struct CameraView right = CameraView_Capture(&source);
	CameraView_Rebuild(&view, 0, &left, &right, &game, 0);
	CTR_TEST_CHECK(!RenderLists_BoxPassesFrustum(&view, &box), "level box starts outside the view");
	CameraView_Rebuild(&view, 0, &left, &right, &game, FP_ONE / 2);
	CTR_TEST_CHECK(RenderLists_BoxPassesFrustum(&view, &box), "intermediate view finds geometry absent at both endpoints");
	CameraView_Rebuild(&view, 0, &left, &right, &game, FP_ONE);
	CTR_TEST_CHECK(!RenderLists_BoxPassesFrustum(&view, &box), "level box exits the moving view");
	if (g_config.renderer == RENDERER_NATIVE)
	{
		view.matrix_ViewProj = (MATRIX){.m = {{0}, {0}, {0, 0, FP_ONE}}, .t = {0, 0, 100}};
		const struct BoundingBox point = {.min = {0, 0, 37}, .max = {0, 0, 37}};
		CTR_TEST_CHECK_EQ(RenderLists_ProjectDistance(&view, &point), 137, "LOD uses the selected view");
		view.matrix_ViewProj.t[2] = -100;
		CTR_TEST_CHECK_EQ(RenderLists_ProjectDistance(&view, &point), 0, "LOD clamps negative depth");
	}
}

static void TestPreciseCamera(void)
{
	static struct GameTracker game;
	struct PushBuffer source = {0}, target = {0};
	PushBuffer_Init(&source, 0, 1);
	g_config.renderer = RENDERER_PGXP;
	const float start[] = {10.25f, 0, 0};
	const float end[] = {13.75f, 0, 0};
	source.pos.x = 10;
	NativePgxp_SetPosition(&source.pos, &source.pos.x, start);
	const struct CameraView from = CameraView_Capture(&source);
	source.pos.x = 13;
	NativePgxp_SetPosition(&source.pos, &source.pos.x, end);
	const struct CameraView to = CameraView_Capture(&source);
	NativePgxp_EndFrame();
	CameraView_Rebuild(&target, 0, &from, &to, &game, FP_ONE / 2);
	double rotation[9], translation[3];
	const MATRIX *vp = &target.matrix_ViewProj;
	NativePgxp_GetTransform(vp, &vp->m[0][0], vp->t, rotation, translation);
	CTR_TEST_CHECK_EQ(target.pos.x, 11, "integer interpolation keeps fixed-point rounding");
	CTR_TEST_CHECK(fabs(translation[0] + 12.0) < 0.0001, "PGXP retains precise endpoints across generations");
	NativePgxp_EndFrame();
	const struct CameraProjection *projection = CameraView_Projection(&target);
	CTR_TEST_CHECK(projection && !CameraView_Projection(&source) && fabs(projection->translation[0] + 12.0) < 0.0001,
	               "the sampled view retains its projection after the shadow generation ends");
}

static void TestNativeUIProjection(void)
{
	static struct GameTracker game;
	struct PushBuffer *ui = &game.pushBuffer_UI;
	game.numPlyrCurrGame = 1;
	PushBuffer_Init(ui, 0, 1);
	PushBuffer_Init(&game.pushBuffer[0], 0, 1);
	ui->rot.x = ANG_PI;
	g_config.renderer = RENDERER_NATIVE;
	g_config.aspectRatio = 0;
	PushBuffer_SetUIProjection(ui);
	const struct CameraProjection *projection = CameraView_UIProjection();
	CTR_TEST_CHECK(projection && projection->source == ui && projection->pose.rotation.x == ANG_PI,
	               "native HUD keeps its own inverted camera");
	const double scale = projection->rotation[0];
	NativePgxp_EndFrame();
	CameraView_PrepareTick(&game);
	CTR_TEST_CHECK(CameraView_UIProjection() == projection && projection->rotation[0] == scale &&
	               CameraView_Projection(&game.pushBuffer[0]) != projection,
	               "rebuilding the world camera preserves the HUD lens");
	g_config.aspectRatio = 1;
	PushBuffer_SetUIProjection(ui);
	CTR_TEST_CHECK(CameraView_UIProjection()->rotation[0] != scale, "aspect changes refresh the native HUD lens");
	g_config.renderer = RENDERER_CLASSIC;
	PushBuffer_SetUIProjection(ui);
	CTR_TEST_CHECK(!CameraView_UIProjection(), "classic UI retires the native projection");
	g_config.aspectRatio = 0;
}

static void TestNativeDriverTransition(void)
{
	static struct GameTracker game;
	struct PushBuffer *view = &game.pushBuffer[0], sample = {0};
	const SVec3 start = {.x = 10}, angles = {0};
	g_config.renderer = RENDERER_NATIVE;
	game.numPlyrCurrGame = 1;
	PushBuffer_Init(view, 0, 1);
	view->pos.x = 13;
	CameraView_TransitionDriver(&game, view, &start, &angles, FP_ONE / 2);
	NativePgxp_EndFrame();
	CameraView_PrepareTick(&game);
	const struct CameraView from = CameraView_Capture(view);
	CTR_TEST_CHECK(from.pose.position.x == 11 && from.pose.precisePosition[0] == 11.5f,
	               "native transition retains the fractional camera position without PGXP");
	CameraView_PrepareTick(&game);
	const struct CameraView to = CameraView_Capture(view);
	CTR_TEST_CHECK(to.pose.precisePosition[0] == 11, "transition precision expires after one tick");
	CameraView_Rebuild(&sample, 0, &from, &to, &game, FP_ONE / 2);
	CTR_TEST_CHECK(CameraView_Capture(&sample).pose.precisePosition[0] == 11.25f,
	               "native sampling uses the captured fractional endpoint");
}

static void TestHudLayouts(void)
{
	static struct GameTracker game;
	const int originalAspect = g_config.aspectRatio;
	const struct UiElement2D *shared = UI_HudLayout_GetShared();
	game.numPlyrCurrGame = 1;
	CTR_TEST_CHECK(UI_HudLayout_Get(&game) == shared && shared[UI_HUD_SLOT_WEAPON].x == 232,
	               "solo racing uses the shared anchors");
	game.gameMode1 = RELIC_RACE;
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		const struct UiElement2D *hud = UI_HudLayout_Get(&game);
		const int offset = Widescreen_ScaleWidth(40);
		CTR_TEST_CHECK(hud[UI_HUD_SLOT_WEAPON].x == 232 + offset && hud[UI_HUD_SLOT_FRUIT_MODEL].x == 316 + offset &&
		               hud[UI_HUD_SLOT_WUMPA_COUNT].x == 336 + offset && hud[UI_HUD_SLOT_RACING_WEAPON_BG].x == 286 + offset,
		               "solo relic items, count and shine follow aspect changes together");
	}
	g_config.aspectRatio = 0;
	game.gameMode1 = CRYSTAL_CHALLENGE;
	const struct UiElement2D *hud = UI_HudLayout_Get(&game);
	CTR_TEST_CHECK(hud[UI_HUD_SLOT_WEAPON].x == 232 && hud[UI_HUD_SLOT_FRUIT_MODEL].x == 312 &&
	               shared[UI_HUD_SLOT_FRUIT_MODEL].x == 316, "solo crystal clearance leaves shared positions untouched");
	game.numPlyrCurrGame = 2;
	hud = UI_HudLayout_Get(&game);
	CTR_TEST_CHECK(hud[UI_HUD_SLOT_WEAPON].y == 40 && hud[UI_HUD_SLOT_BATTLE_WEAPON_BG].y == 30 &&
	               hud[UI_HUD_SLOT_FRUIT_MODEL].x == 310 && hud[UI_HUD_SLOT_COUNT + UI_HUD_SLOT_FRUIT_MODEL].x == 430,
	               "horizontal crystal clearance affects only the top player");
	game.gameMode1 = RELIC_RACE;
	hud = UI_HudLayout_Get(&game);
	CTR_TEST_CHECK(hud[UI_HUD_SLOT_WEAPON].x == 340 && hud[UI_HUD_SLOT_BATTLE_WEAPON_BG].x == 317 &&
	               hud[UI_HUD_SLOT_COUNT + UI_HUD_SLOT_WEAPON].x == 20, "horizontal relic shifts only the first item and shine");
	game.gameMode1 = 0;
	game.numPlyrCurrGame = 3;
	hud = UI_HudLayout_Get(&game);
	game.numPlyrCurrGame = 4;
	CTR_TEST_CHECK(UI_HudLayout_Get(&game) == hud && hud[3 * UI_HUD_SLOT_COUNT + UI_HUD_SLOT_WEAPON].x == 470,
	               "three and four players share the grid layout");
	g_config.aspectRatio = originalAspect;
}

static void TestVersusResults(void)
{
	for (int vertical = 0; vertical <= 1; vertical++)
	{
		g_config.verticalSplitScreen2P = vertical;
		for (int player = 0; player < 2; player++)
		{
			struct PushBuffer view = {0};
			PushBuffer_Init(&view, player, 2);
			CTR_TEST_CHECK(UI_VsResults_StatX(&view.rect, 2, 256) == view.rect.x + view.rect.w / 2,
			               "battle statistics stay centered in each viewport");
			CTR_TEST_CHECK(UI_VsResults_StatX(&view.rect, 4, 60) == view.rect.x + 60,
			               "four-player statistics keep the original column offsets");
			if (vertical)
			{
				struct Icon icon = {0};
				icon.texLayout.u1 = 32;
				icon.texLayout.v2 = 24;
				const int suffix = 24;
				const struct UiPositionBlock rank = UI_VsResults_BattleRank(&view.rect, &icon, suffix, 8);
				const int width = Widescreen_ScaleWidth(48);
				const int left = rank.number.x + (48 - width) / 2;
				CTR_TEST_CHECK(left + width == rank.suffix.x && abs(left + rank.suffix.x + suffix - 2 * view.rect.x - view.rect.w) <= 1,
				               "battle rank and suffix center together without overlap");
				CTR_TEST_CHECK(rank.number.y > 0 && rank.number.y + 36 < UI_BATTLE_RESULT_QUIP_Y &&
				               UI_BATTLE_RESULT_QUIP_Y + 19 < UI_BATTLE_RESULT_PROMPT_Y,
				               "rank, comment and stats header have separate space");
			}
			for (int frame = 0; frame < 25; frame++)
			{
				UI_VsResults_ResizeWinner2P(&view);
			}
			CTR_TEST_CHECK(view.rect.h == SPLIT_ROW_HEIGHT && view.rect.w == (vertical ? SPLIT_COLUMN_WIDTH : 248) &&
			               view.distanceToScreen_CURR == 128, "the winning view fits the results panel with the results lens");
		}
	}
}

static void TestVerticalSplit(void)
{
	static struct GameTracker game;
	game.numPlyrCurrGame = 2;
	g_config.verticalSplitScreen2P = true;
	for (int i = 0; i < 2; i++)
	{
		struct PushBuffer *view = &game.pushBuffer[i];
		PushBuffer_Init(view, i, 2);
		CTR_TEST_CHECK(view->rect.x == i * 259 && view->rect.y == 0 &&
		               view->rect.w == 253 && view->rect.h == 216, "two full-height columns with a six-unit gap");
		CTR_TEST_CHECK(view->aspectX == 2 && view->aspectY == 3 && view->distanceToScreen_PREV == 184 &&
		               view->distanceToScreen_CURR == 184, "vertical split uses the wider lens");
	}

	g_config.verticalSplitScreen2P = false;
	CTR_TEST_CHECK(SplitScreen_IsVertical2P(&game), "layout follows the initialized views until reload");
	const struct UiElement2D *hud = UI_HudLayout_Get(&game);
	const struct UiElement2D *lap = &hud[UI_HUD_SLOT_LAP_COUNT];
	const struct UiElement2D *turbo = &hud[UI_HUD_SLOT_SLIDE_METER];
	enum { LABEL_HEIGHT = 8, COUNT_HEIGHT = 17, TURBO_HEIGHT = 7 };
	CTR_TEST_CHECK(lap->x == turbo->x + 3 && lap->x < game.pushBuffer[0].rect.w &&
	               lap->y + LABEL_HEIGHT + COUNT_HEIGHT < turbo->y - TURBO_HEIGHT,
	               "the two lap lines sit slightly right of the turbo bar and clear its top");
	CTR_TEST_CHECK(hud[UI_HUD_SLOT_WEAPON].x < hud[UI_HUD_SLOT_BIG1].x &&
	               hud[UI_HUD_SLOT_BATTLE_WEAPON_BG].x == hud[UI_HUD_SLOT_COUNT + UI_HUD_SLOT_BATTLE_WEAPON_BG].x &&
	               hud[UI_HUD_SLOT_RACING_WEAPON_BG].x == hud[UI_HUD_SLOT_COUNT + UI_HUD_SLOT_RACING_WEAPON_BG].x,
	               "items sit on the left and both drivers' shines use viewport coordinates");
	const struct UiElement2D *score = &hud[UI_HUD_SLOT_BATTLE_SCORE];
	CTR_TEST_CHECK(score->x + 64 == SPLIT_COLUMN_WIDTH - 8 &&
	               score->y + 16 == turbo->y && hud[UI_HUD_SLOT_RANK].x < SPLIT_COLUMN_WIDTH / 2,
	               "points and lives sit at the bottom right in battle");
	const int slots[] = {UI_HUD_SLOT_WEAPON, UI_HUD_SLOT_LAP_COUNT, UI_HUD_SLOT_BIG1, UI_HUD_SLOT_RANK,
	                     UI_HUD_SLOT_FRUIT_MODEL, UI_HUD_SLOT_WUMPA_COUNT, UI_HUD_SLOT_SLIDE_METER, UI_HUD_SLOT_BATTLE_SCORE};
	for (size_t i = 0; i < len(slots); i++)
	{
		const struct UiElement2D *left = &hud[slots[i]];
		const struct UiElement2D *right = left + UI_HUD_SLOT_COUNT;
		CTR_TEST_CHECK(left->x > 0 && left->x < 253 && left->y > 0 && left->y < 216 &&
		               right->x == left->x + 259 && right->y == left->y, "HUD anchors stay in matching columns");
	}

	game.gameMode2 = TOKEN_RACE;
	const struct UiElement2D c = UI_HudLayout_CtrLetter(&game, STATIC_C);
	const struct UiElement2D t = UI_HudLayout_CtrLetter(&game, STATIC_T);
	const struct UiElement2D r = UI_HudLayout_CtrLetter(&game, STATIC_R);
	const struct UiElement2D *p2 = hud + UI_HUD_SLOT_COUNT;
	CTR_TEST_CHECK(c.x > p2[UI_HUD_SLOT_WEAPON].x + UI_CTR_LETTER_STEP && r.x < SPLIT_WIDTH &&
	               t.x - c.x == UI_CTR_LETTER_STEP && r.x - t.x == UI_CTR_LETTER_STEP,
	               "the entire shared CTR row clears the divider and P2's weapon");
	CTR_TEST_CHECK(t.y > p2[UI_HUD_SLOT_FRUIT_MODEL].y && c.y == r.y && c.y == t.y + 1 &&
	               r.y < UI_CTR_VERTICAL_BOTTOM, "letters sit below P2's fruit and above Chaos notices");
	game.gameMode2 = 0;
	game.gameMode1 = RELIC_RACE;
	const struct UiElement2D *relic = UI_HudLayout_Get(&game);
	const struct UiElement2D *second = relic + UI_HUD_SLOT_COUNT;
	CTR_TEST_CHECK(relic[UI_HUD_SLOT_BATTLE_WEAPON_BG].y > UI_RELIC_VERTICAL_CLOCK_BOTTOM &&
	               relic[UI_HUD_SLOT_WEAPON].y > relic[UI_HUD_SLOT_BATTLE_WEAPON_BG].y,
	               "P1's weapon and shine sit below the platinum time");
	CTR_TEST_CHECK(relic[UI_HUD_SLOT_FRUIT_MODEL].y == hud[UI_HUD_SLOT_FRUIT_MODEL].y &&
	               second[UI_HUD_SLOT_WEAPON].y == hud[UI_HUD_SLOT_COUNT + UI_HUD_SLOT_WEAPON].y,
	               "the inner corners keep their normal positions");
	CTR_TEST_CHECK(second[UI_HUD_SLOT_RACING_WEAPON_BG].y > UI_CHALLENGE_VERTICAL_COUNTER_Y &&
	               second[UI_HUD_SLOT_WUMPA_COUNT].y - hud[UI_HUD_SLOT_WUMPA_COUNT].y ==
	                   second[UI_HUD_SLOT_FRUIT_MODEL].y - hud[UI_HUD_SLOT_FRUIT_MODEL].y,
	               "P2's Wumpa model, count and shine move below the crate counter");
	const struct UiElement2D *shared = &UI_HudLayout_GetShared()[UI_HUD_SLOT_TIMEBOX];
	for (int aspect = 0; aspect < 4; aspect++)
	{
		const int originalAspect = g_config.aspectRatio;
		g_config.aspectRatio = aspect;
		const int width = Widescreen_ScaleWidth(6 * 13);
		const struct UiElement2D crate = UI_HudLayout_VerticalCounter(UI_HUD_SLOT_TIMEBOX, SPLIT_WIDTH - UI_CHALLENGE_VERTICAL_MARGIN - width);
		CTR_TEST_CHECK(crate.x > SPLIT_RIGHT_X && crate.x + width < SPLIT_WIDTH &&
		               crate.y < second[UI_HUD_SLOT_FRUIT_MODEL].y && crate.scale < shared->scale && crate.z == shared->z,
		               "the smaller shared crate and count fit above P2's Wumpas");
		const struct UiElement2D gem = UI_HudLayout_VerticalCounter(UI_HUD_SLOT_CRYSTAL, SPLIT_WIDTH - UI_CHALLENGE_VERTICAL_MARGIN - width);
		const struct UiElement2D original = UI_HudLayout_GetShared()[UI_HUD_SLOT_CRYSTAL];
		CTR_TEST_CHECK(gem.x == crate.x && gem.y == crate.y && gem.scale < original.scale && gem.z == original.z,
		               "the smaller crystal shares the crate anchor and keeps its own depth");
		g_config.aspectRatio = originalAspect;
	}
	game.gameMode1 = CRYSTAL_CHALLENGE;
	const struct UiElement2D *challenge = UI_HudLayout_Get(&game);
	CTR_TEST_CHECK(challenge[UI_HUD_SLOT_BATTLE_WEAPON_BG].y > UI_CRYSTAL_VERTICAL_CLOCK_BOTTOM &&
	               challenge[UI_HUD_SLOT_WEAPON].y < relic[UI_HUD_SLOT_WEAPON].y &&
	               challenge[UI_HUD_SLOT_FRUIT_MODEL].y == hud[UI_HUD_SLOT_FRUIT_MODEL].y,
	               "P1's weapon clears the short crystal clock and Wumpas stay at the top");
	CTR_TEST_CHECK(memcmp(challenge + UI_HUD_SLOT_COUNT, second, sizeof(*second) * UI_HUD_SLOT_COUNT) == 0,
	               "both challenges share P2's layout");
	game.gameMode1 = ARCADE_MODE | PAUSE_1;
	CTR_TEST_CHECK(!PushBuffer_RefreshSplitScreen(&game), "editing the preference keeps both paused views intact");
	game.gameMode1 = ARCADE_MODE;
	u32 ot[2] = {0};
	for (int i = 0; i < 2; i++)
	{
		game.pushBuffer[i].ptrOT = &ot[i];
		game.pushBuffer[i].pos.x = 100 + i;
		game.pushBuffer[i].fadeFromBlack_currentValue = 123;
		game.cameraDC[i].flags = CAMERA_FLAG_REVERSE;
	}
	CTR_TEST_CHECK(PushBuffer_RefreshSplitScreen(&game), "resume updates both active views");
	for (int i = 0; i < 2; i++)
	{
		const struct PushBuffer *view = &game.pushBuffer[i];
		const RECT rect = view->rect;
		CTR_TEST_CHECK(rect.x == 0 && rect.y == i * 110 && rect.w == 512 && rect.h == 106, "restore horizontal split");
		CTR_TEST_CHECK(view->aspectX == 8 && view->distanceToScreen_PREV == 256 && view->distanceToScreen_CURR == 256,
		               "both cameras return to the horizontal lens");
		CTR_TEST_CHECK(view->ptrOT == &ot[i] && view->pos.x == 100 + i && view->fadeFromBlack_currentValue == 123,
		               "relayout preserves the ordering table, camera position and fade");
		CTR_TEST_CHECK((game.cameraDC[i].flags & CAMERA_FLAG_DIRECTION_CHANGED) && (game.cameraDC[i].flags & CAMERA_FLAG_REVERSE),
		               "the next camera tick snaps to the new framing without dropping reverse view");
	}
	CTR_TEST_CHECK(SplitScreen_IsHorizontal2P(&game) && UI_HudLayout_Get(&game)[UI_HUD_SLOT_WEAPON].x == 20,
	               "horizontal split uses the original HUD");
	const struct UiElement2D horizontal = UI_HudLayout_CtrLetter(&game, STATIC_C);
	const struct UiElement2D *solo = &UI_HudLayout_GetShared()[UI_HUD_SLOT_TOKEN_OR_CTR];
	CTR_TEST_CHECK(horizontal.x == solo->x && horizontal.y == solo->y && horizontal.z == c.z,
	               "switching back restores the original letter anchor without changing depth");
	game.pushBuffer[0].distanceToScreen_PREV = 240;
	CTR_TEST_CHECK(!PushBuffer_RefreshSplitScreen(&game) && game.pushBuffer[0].distanceToScreen_PREV == 240,
	               "resuming with the same layout preserves a temporary zoom");
	g_config.verticalSplitScreen2P = true;
	game.gameMode1 = BATTLE_MODE;
	CTR_TEST_CHECK(PushBuffer_RefreshSplitScreen(&game) && SplitScreen_IsVertical2P(&game) &&
	               game.pushBuffer[0].distanceToScreen_PREV == 184 && UI_HudLayout_Get(&game) == hud,
	               "battle can return to the vertical layout without a reload");
	g_config.verticalSplitScreen2P = false;
	for (int players = 1; players <= 4; players++)
	{
		if (players != 2)
		{
			game.numPlyrCurrGame = players;
			CTR_TEST_CHECK(!PushBuffer_RefreshSplitScreen(&game), "other player counts ignore the 2P option");
		}
	}
}

static void TestSplitProjections(void)
{
	static struct GameTracker game;
	struct PushBuffer sample[len(game.pushBuffer)] = {0};
	g_config.renderer = RENDERER_NATIVE;
	for (int players = (int)len(game.pushBuffer); players > 0; players--)
	{
		game.numPlyrCurrGame = players;
		for (int i = 0; i < players; i++)
		{
			PushBuffer_Init(&game.pushBuffer[i], i, players);
			const struct PushBuffer *view = &game.pushBuffer[i];
			if (players == 1)
			{
				CTR_TEST_CHECK(view->rect.x == 0 && view->rect.y == 0 && view->rect.w == 512 && view->rect.h == 216 &&
				               view->distanceToScreen_PREV == 256, "1P retains the full display");
			}
			else if (players >= 3)
			{
				CTR_TEST_CHECK(view->rect.x == (i % 2) * 259 && view->rect.y == (i / 2) * 110 &&
				               view->rect.w == 253 && view->rect.h == 106 && view->distanceToScreen_PREV == 128,
				               "3P and 4P retain their quadrants");
			}
			game.pushBuffer[i].pos.z = 100 * (i + 1);
		}
		CameraView_PrepareTick(&game);
		for (int i = 0; i < players; i++)
		{
			struct PushBuffer *view = &game.pushBuffer[i];
			const struct CameraProjection *projection = CameraView_Projection(view);
			CTR_TEST_CHECK(projection && projection->pose.precisePosition[2] == view->pos.z, "every confirmed camera retains its own position");
			CTR_TEST_CHECK(!CameraView_Projection(&sample[i]), "new tick retires sampled projections");
		}
		for (int i = 0; i < players; i++)
		{
			struct CameraView from = CameraView_Capture(&game.pushBuffer[i]);
			struct CameraView to = from;
			to.pose.position.z += 20;
			to.pose.precisePosition[2] += 20;
			CameraView_Rebuild(&sample[i], i, &from, &to, &game, FP_ONE / 2);
			CTR_TEST_CHECK(sample[i].rect.x == from.rect.x && sample[i].rect.y == from.rect.y &&
			               sample[i].rect.w == from.rect.w && sample[i].rect.h == from.rect.h &&
			               sample[i].distanceToScreen_PREV == from.distance, "sampling preserves viewport and lens");
		}
		for (int i = 0; i < (int)len(sample); i++)
		{
			const struct CameraProjection *projection = CameraView_Projection(&sample[i]);
			CTR_TEST_CHECK(i < players ? projection && projection->pose.precisePosition[2] == game.pushBuffer[i].pos.z + 10 : !projection,
			               "only active interpolated cameras have a current projection");
			CTR_TEST_CHECK(!CameraView_Projection(&game.pushBuffer[i]), "sampling retires the confirmed camera set");
		}
	}
	NativePgxp_EndFrame();
}

static void TestMenuIconFrames(void)
{
	CTR_TEST_SECTION("Character portraits and retail track thumbnails");
	const int scales[] = {FP_ONE, FP(0.75), FP(0.5)};
	for (int aspect = 0; aspect < 4; aspect++)
	{
		g_config.aspectRatio = aspect;
		for (size_t i = 0; i < len(scales); i++)
		{
			const int scale = scales[i];
			RECT cell = {0, 0, FP_MULT(52, scale), FP_MULT(33, scale)};
			MM_IconFrame_Compress(&cell);
			CTR_TEST_CHECK(abs(cell.w * 1000 - FP_MULT(52, scale) * Widescreen_GetFactor()) <= 500, "nearest frame width");
			RECT highlight = cell;
			MM_IconFrame_Inset(&highlight, MM_IconFrame_Side(scale), MM_IconFrame_Top(scale));
			CTR_TEST_CHECK(highlight.w >= MM_IconFrame_Width(FP_MULT(43, scale)), "the portrait fits the highlight");
			const int expectedSide = aspect == 0 ? 2 : 1;
			CTR_TEST_CHECK_EQ(highlight.x - cell.x, scale == FP_ONE ? expectedSide + 1 : expectedSide, "side border follows the icon scale");
			CTR_TEST_CHECK_EQ(highlight.y - cell.y, scale == FP_ONE ? 2 : 1, "top border follows the icon scale");
			CTR_TEST_CHECK_EQ(highlight.y - cell.y, cell.y + cell.h - highlight.y - highlight.h, "equal vertical borders");
			CTR_TEST_CHECK_EQ(highlight.x - cell.x, cell.x + cell.w - highlight.x - highlight.w, "equal side borders");
		}
		RECT preview = {0, 0, 176, 75};
		MM_IconFrame_Compress(&preview);
		const int widths[] = {176, 132, 147, 99};
		CTR_TEST_CHECK_EQ(preview.w, widths[aspect], "retail frame width");
		MM_IconFrame_Inset(&preview, MM_IconFrame_Side(FP_ONE), MM_ICON_TOP);
		CTR_TEST_CHECK_EQ(preview.h, 71, "thumbnail and video share the full inner height");
		CTR_TEST_CHECK_EQ(preview.w, widths[aspect] - 2 * MM_IconFrame_Side(FP_ONE), "preview spans both inside edges");
		CTR_TEST_CHECK(abs(preview.w - MM_IconFrame_Width(170)) <= 1, "video fits within rounding tolerance");
	}
}

static void TestMenuViewReset(void)
{
	static struct GameTracker game;
	CTR_TEST_SECTION("menu view identity after leaving character selection");
	SplitScreen_InitViews(&game, 4);
	SplitScreen_InitViews(&game, 1);
	for (int i = 0; i < (int)len(game.pushBuffer); i++)
	{
		const struct PushBuffer *view = &game.pushBuffer[i];
		CTR_TEST_CHECK(view->cameraID == i && view->rect.w == SCREEN_WIDTH && view->rect.h == SCREEN_HEIGHT,
		               "full-screen menu views retain their own particle filter and interpolation slot");
	}
}

int main(void)
{
	TestMenuViewReset();
	TestMenuIconFrames();
	gCTRNativeScratchpadBase = s_scratchpad;
	g_config.aspectRatio = 0;
	InitTrigTable();
	TestCircleStaysRound();
	CTR_TEST_SECTION("camera samples and world visibility");
	TestCameraViews();
	g_config.renderer = RENDERER_CLASSIC;
	TestMovingFrustum();
	g_config.renderer = RENDERER_NATIVE;
	TestMovingFrustum();
	TestPreciseCamera();
	TestNativeUIProjection();
	TestNativeDriverTransition();
	TestHudLayouts();
	TestVersusResults();
	TestVerticalSplit();
	g_config.verticalSplitScreen2P = true;
	TestSplitProjections();
	g_config.verticalSplitScreen2P = false;
	TestSplitProjections();
	TestIntegerCameraParity();
	TestDistantRidge();
	return CtrTest_Summary();
}
