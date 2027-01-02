#ifndef CTR_VEH_EXHAUST_POSE_H
#define CTR_VEH_EXHAUST_POSE_H

#include <common.h>
#include "VehExhaust.h"
#include <math.h>

#include <game/ModelAttachment.h>

// Local forward for the jet is -Z. Positive pitch raises it and positive yaw turns it toward +X.
static inline void VehExhaust_Prepare(struct VehExhaustLayout *layout, const struct VehExhaustProfile *profile)
{
	const double radians = 3.14159265358979323846 / 180.0;
	layout->count = profile->count;
	for (int i = 0; i < layout->count; i++)
	{
		const struct VehExhaustOutlet *outlet = &profile->outlets[i];
		const double sp = sin(outlet->pitch * radians), cp = cos(outlet->pitch * radians);
		const double sy = sin(outlet->yaw * radians), cy = cos(outlet->yaw * radians);
		const double rotation[3][3] = {{cy, -sy * sp, -sy * cp}, {0, cp, -sp}, {sy, cy * sp, cy * cp}};
		struct VehExhaustPose *pose = &layout->poses[i];
		pose->shape = outlet->shape;
		if (pose->shape == VEH_FLAME_AUTO)
		{
			// Viewed from behind, positive X is on the left.
			pose->shape = outlet->x > 0 ? VEH_FLAME_LEFT : outlet->x < 0 ? VEH_FLAME_RIGHT : VEH_FLAME_CENTER;
		}
		pose->position[0] = outlet->x;
		pose->position[1] = outlet->y;
		pose->position[2] = outlet->z;
		for (int row = 0; row < 3; row++)
		{
			for (int col = 0; col < 3; col++)
			{
				pose->rotation[row][col] = (s16)lround(rotation[row][col] * FP_ONE);
			}
		}
	}
}

// Bind once per model assignment. The slot survives checkpoint relocation
// and is independent of the driver's character ID and the selected skin.
static inline void VehExhaust_Bind(struct Driver *driver)
{
	const struct Model *model = driver->instSelf->model;
	driver->exhaustModelSlot = -1;
	for (size_t i = 0; i < len(sdata->customDriverModels); i++)
	{
		const struct CustomCharacterModelCache *cache = &sdata->customDriverModels[i];
		if (!cache->attempted) { break; }
		if (cache->model == model)
		{
			if (cache->hasExhaustLayout) { driver->exhaustModelSlot = (s16)(i + 1); }
			break;
		}
	}
}

static inline const struct VehExhaustLayout *VehExhaust_Layout(struct Driver *driver)
{
	// A zero slot has not yet been bound.
	if (!driver->exhaustModelSlot) { VehExhaust_Bind(driver); }
	const unsigned slot = (unsigned)(driver->exhaustModelSlot - 1);
	if (slot >= len(sdata->customDriverModels)) { return NULL; }
	const struct CustomCharacterModelCache *cache = &sdata->customDriverModels[slot];
	return cache->model == driver->instSelf->model ? &cache->exhausts : NULL;
}

enum { VEH_EXHAUST_ALL = -1 };

static inline int VehExhaust_Count(const struct VehExhaustLayout *layout)
{
	return layout ? layout->count : VEH_EXHAUST_STANDARD;
}

static inline struct VehExhaustOutlet VehExhaust_StandardOutlet(int index)
{
	return (struct VehExhaustOutlet){.x = index ? -18 : 18, .y = 48, .z = -52};
}

// Keep the retail smoke offset in kart space when an outlet becomes editable.
static inline SVec3 VehExhaust_Anchor(const struct VehExhaustLayout *layout, int index, bool smoke)
{
	enum { SMOKE_UP = 8, SMOKE_BACK = 4 };
	SVec3 anchor;
	if (layout)
	{
		const int16_t *p = layout->poses[index].position;
		anchor = (SVec3){p[0], p[1], p[2]};
	}
	else
	{
		const struct VehExhaustOutlet outlet = VehExhaust_StandardOutlet(index);
		anchor = (SVec3){outlet.x, outlet.y, outlet.z};
	}
	if (smoke)
	{
		anchor.y += SMOKE_UP;
		anchor.z -= SMOKE_BACK;
	}
	return anchor;
}

static inline Vec3 VehExhaust_Position(const struct VehExhaustLayout *layout, int index, const struct Instance *kart, bool smoke)
{
	return ModelAttachment_Scale(VehExhaust_Anchor(layout, index, smoke), kart->scale, smoke ? FRACTIONAL_BITS_8 : 0);
}

static inline Vec3 VehExhaust_Velocity(const struct VehExhaustLayout *layout, int index, int retailUp, int back)
{
	if (!layout) { return (Vec3){0, retailUp, back}; }
	// Rotate the full retail launch vector into the outlet frame.
	const int16_t (*r)[3] = layout->poses[index].rotation;
	return (Vec3){
	    (r[0][1] * retailUp + r[0][2] * back) >> FRACTIONAL_BITS,
	    (r[1][1] * retailUp + r[1][2] * back) >> FRACTIONAL_BITS,
	    (r[2][1] * retailUp + r[2][2] * back) >> FRACTIONAL_BITS};
}

static inline void VehExhaust_ApplyVerticalMotion(struct ParticleAxis *vertical, bool preview)
{
	// The preview camera points Y down, opposite to the race.
	if (preview) { vertical->accel = -vertical->accel; }
}

#endif
