#ifndef CTR_VEH_TURBO_FLAMES_H
#define CTR_VEH_TURBO_FLAMES_H

#include "VehCommon.h"
#include "VehExhaustPose.h"

CTR_STATIC_ASSERT(sizeof(struct Turbo) < THREAD_SMALL_STACK_SIZE - sizeof(struct Item));

static inline u32 VehTurbo_FlameFlags(void)
{
	return DEPTH_FADE | DRAW_BILLBOARD | HIDE_MODEL |
	       (GAME_TRACKER->numPlyrCurrGame == 1 ? VISIBLE_DURING_GAMEPLAY : 0);
}

// The first instance owns the thread even when the layout has no visible outlets.
static inline void VehTurbo_AddFlames(struct Thread *thread, int requested)
{
	struct Turbo *turbo = thread->object;
	turbo->requestedFlames = requested;
	while (turbo->flameCount < requested)
	{
		struct Instance *inst = INSTANCE_Birth3D(GAME_TRACKER->modelPtr[STATIC_TURBO_EFFECT], VEH_TURBO2_NAME, thread);
		if (!inst) { break; }
		inst->flags |= VehTurbo_FlameFlags();
		turbo->flames[turbo->flameCount++] = inst;
	}
}

#endif
