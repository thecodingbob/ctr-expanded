#include <common.h>
#include <chaos/chaos_gate.h>
#include <game/Vehicle/VehPhysForce.h>
#include "RB_ChaosRuntime.h"

enum
{
	CHAOS_TOP_DOWN_HEIGHT = 0xa00,
	CHAOS_TOP_DOWN_PITCH = 0x400,
	CHAOS_TOP_DOWN_YAW_OFFSET = 0x800,
	CHAOS_TOP_DOWN_CUTAWAY_HEIGHT = 0x80,
};

static void Chaos_SetTopDownCamera(struct CameraDC *camera, const struct Driver *driver)
{
	struct PushBuffer *pushBuffer = camera->pushBuffer;
	const int x = driver->posCurr.x >> 8;
	const int y = driver->posCurr.y >> 8;
	const int z = driver->posCurr.z >> 8;
	const int height = y + CHAOS_TOP_DOWN_HEIGHT;
	pushBuffer->pos.x = (s16)x;
	pushBuffer->pos.y = (s16)(height > INT16_MAX ? INT16_MAX : height);
	pushBuffer->pos.z = (s16)z;
	pushBuffer->rot.x = CHAOS_TOP_DOWN_PITCH;
	pushBuffer->rot.y = (s16)(driver->angle + CHAOS_TOP_DOWN_YAW_OFFSET);
	pushBuffer->rot.z = 0;
	pushBuffer->distanceToScreen_PREV = pushBuffer->distanceToScreen_CURR;
	struct QuadBlock *ground = driver->underDriver != NULL ? driver->underDriver : driver->currBlockTouching;
	if (ground != NULL)
	{
		camera->ptrQuadBlock = ground;
		camera->quadBlockSearchHit = true;
	}
}

static bool Chaos_TopDownHidesQuadBlock(const struct Driver *driver, const struct QuadBlock *block, const struct LevVertex *vertices)
{
	if (block == driver->underDriver || block == driver->currBlockTouching)
	{
		return false;
	}
	// Same high-detail triangles and normal winding as COLL_FIXED_QUADBLK.
	static const u8 triangles[][3] = {
		{0, 4, 5}, {4, 6, 5}, {6, 4, 1}, {5, 6, 2},
		{8, 6, 7}, {7, 3, 8}, {1, 7, 6}, {2, 6, 8},
	};
	const int numTriangles = block->index[2] == block->index[3] ? 4 : (int)len(triangles);
	bool ceiling = false;
	for (int i = 0; i < numTriangles; i++)
	{
		const SVec3 *a = &vertices[block->index[triangles[i][0]]].pos;
		const SVec3 *b = &vertices[block->index[triangles[i][1]]].pos;
		const SVec3 *c = &vertices[block->index[triangles[i][2]]].pos;
		const s64 normalY = (s64)(c->z - a->z) * (b->x - a->x) - (s64)(c->x - a->x) * (b->z - a->z);
		if (normalY > 0)
		{
			// Keep any road-facing part, including unflagged ramps and mixed blocks.
			return false;
		}
		ceiling |= normalY < 0;
	}
	// Ceiling classification is independent of kart position and block bounds.
	return ceiling;
}

static bool Chaos_TopDownHidesInstance(const struct Driver *driver, const struct PushBuffer *pushBuffer,
                                     const struct Instance *instance, int nearestDepth, bool coversKart)
{
	if (!coversKart || instance->instDef == NULL || instance->thread != NULL)
	{
		return false;
	}
	const int ceiling = (driver->posCurr.y >> 8) + VehPhysForce_ScaleValue(driver, CHAOS_TOP_DOWN_CUTAWAY_HEIGHT);
	return nearestDepth < (pushBuffer->pos.y - ceiling) * 4;
}

// The hub's save screen puts the driver on an empty thread until its camera has returned.
static bool Chaos_IsAtSaveScreen(const struct GameTracker *tracker, const struct Driver *driver)
{
	return (tracker->gameMode1 & ADVENTURE_ARENA) != 0 && driver != NULL && driver->instSelf != NULL &&
	       driver->instSelf->thread != NULL && driver->instSelf->thread->funcThTick == VehBirth_NullThread;
}

static const struct Driver *Chaos_TopDownDriver(const struct PushBuffer *pushBuffer)
{
	const struct GameTracker *tracker = sdata->gGT;
	const bool raceView = sdata->chaosRuntime.raceInitialized && sdata->chaosSettings.armed &&
	                      ChaosGate_IsRaceEligible(tracker->gameMode1 & ~PAUSE_ALL, tracker->overlayIndex_Threads,
	                                               tracker->trafficLightsTimer < 1);
	if (pushBuffer == NULL || (!raceView && !Chaos_IsHubView(tracker)))
	{
		return NULL;
	}
	// SceneRedraw rebuilds each world view in a separate buffer with the same camera ID.
	const unsigned view = pushBuffer->cameraID;
	if (view >= tracker->numPlyrCurrGame || view >= len(tracker->cameraDC))
	{
		return NULL;
	}
	const struct CameraDC *camera = &tracker->cameraDC[view];
	// UI buffers can share player zero's ID.
	if (!camera->pushBuffer || (camera->pushBuffer != pushBuffer && pushBuffer->rot.x != CHAOS_TOP_DOWN_PITCH))
	{
		return NULL;
	}
	const struct Driver *driver = camera->driverToFollow;
	if (Chaos_IsAtSaveScreen(tracker, driver))
	{
		return NULL;
	}
	return Chaos_HasEffectForDriver(CHAOS_EFFECT_CLASSIC_GTA, driver) && (driver->actionsFlagSet & ACTION_BOT) == 0 ? driver : NULL;
}

// Returns whether the view moved overhead, which changes what the camera must see.
bool Chaos_ApplyCameraRules(struct CameraDC *camera)
{
	const struct Driver *driver = Chaos_TopDownDriver(camera->pushBuffer);
	const bool topDown = driver != NULL && driver == camera->driverToFollow;
	if (topDown)
	{
		Chaos_SetTopDownCamera(camera, driver);
	}
	Chaos_ApplyTiltPanicRoll(camera);
	return topDown;
}

bool Chaos_HideCameraQuadBlock(const struct PushBuffer *pushBuffer, const struct QuadBlock *block, const struct LevVertex *vertices)
{
	const struct Driver *driver = Chaos_TopDownDriver(pushBuffer);
	if (driver == NULL)
	{
		return false;
	}
	return Chaos_TopDownHidesQuadBlock(driver, block, vertices);
}

bool Chaos_UsesTopDownCamera(const struct PushBuffer *pushBuffer)
{
	return Chaos_TopDownDriver(pushBuffer) != NULL;
}

bool Chaos_HideCameraInstance(const struct PushBuffer *pushBuffer, const struct Instance *instance, int nearestDepth, bool coversKart)
{
	const struct Driver *driver = Chaos_TopDownDriver(pushBuffer);
	if (driver == NULL)
	{
		return false;
	}
	return Chaos_TopDownHidesInstance(driver, pushBuffer, instance, nearestDepth, coversKart);
}


bool Chaos_UsesDirectorsCut(const struct Driver *driver)
{
	return sdata->chaosRuntime.raceInitialized && driver != NULL && (driver->actionsFlagSet & ACTION_BOT) == 0 &&
	       Chaos_HasEffectForDriver(CHAOS_EFFECT_DIRECTORS_CUT, driver);
}

void Chaos_CancelCameraBlend(int cameraID)
{
	sdata->chaosRuntime.cameraBlendPending[cameraID] = false;
	sdata->chaosRuntime.restart[cameraID].cameraBlendPending = false;
}
