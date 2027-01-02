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
	// Earlier version-26 snapshots have zeroes in this former padding.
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

// Only retail outlets have distinct smoke and flame origins.
static inline SVec3 VehExhaust_Anchor(const struct VehExhaustLayout *layout, int index, bool smoke)
{
	if (layout)
	{
		const int16_t *p = layout->poses[index].position;
		return (SVec3){p[0], p[1], p[2]};
	}
	const struct VehExhaustOutlet outlet = VehExhaust_StandardOutlet(index);
	return (SVec3){outlet.x, smoke ? 56 : outlet.y, smoke ? -56 : outlet.z};
}

static inline Vec3 VehExhaust_Position(const struct VehExhaustLayout *layout, int index, const struct Instance *kart, bool smoke)
{
	return ModelAttachment_Scale(VehExhaust_Anchor(layout, index, smoke), kart->scale, smoke ? FRACTIONAL_BITS_8 : 0);
}

static inline Vec3 VehExhaust_Velocity(const struct VehExhaustLayout *layout, int index, int retailUp, int back)
{
	if (!layout) { return (Vec3){0, retailUp, back}; }
	// Launch along the same local -Z axis as the flame.
	const int16_t (*r)[3] = layout->poses[index].rotation;
	return (Vec3){FP_MULT(r[0][2], back), FP_MULT(r[1][2], back), FP_MULT(r[2][2], back)};
}

static inline void VehExhaust_ApplyVerticalMotion(struct ParticleAxis *vertical, bool custom, bool preview)
{
	// The preview camera looks down +Z with screen Y pointing down.
	// Mirror gravity as well as the kart's launch vector.
	if (preview) { vertical->accel = -vertical->accel; }
	if (!custom) { return; }
	// Authored jets rise instead of braking the retail upward launch.
	vertical->accel = -vertical->accel;
	// The first update places the particle at the outlet. Leave its velocity
	// along the jet at that point so only subsequent motion curves upward.
	vertical->velocity -= vertical->accel;
	vertical->startVal += vertical->accel;
}

#endif
