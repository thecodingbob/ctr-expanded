#ifndef CTR_VEH_EXHAUST_POSE_H
#define CTR_VEH_EXHAUST_POSE_H

#include <common.h>
#include "VehExhaust.h"
#include <math.h>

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

static inline int VehExhaust_Count(const struct VehExhaustLayout *layout)
{
	return layout ? layout->count : VEH_EXHAUST_STANDARD;
}

static inline struct VehExhaustOutlet VehExhaust_StandardOutlet(int index)
{
	return (struct VehExhaustOutlet){.x = index ? -18 : 18, .y = 48, .z = -52};
}

// Retail smoke starts eight units above and four units behind the flame. Authored
// positions are shared, retaining sub-unit precision for particle coordinates.
static inline Vec3 VehExhaust_Position(const struct VehExhaustLayout *layout, int index, const struct Instance *kart, bool smoke)
{
	const struct VehExhaustOutlet outlet = VehExhaust_StandardOutlet(index);
	const int16_t standard[] = {outlet.x, smoke ? 56 : outlet.y, smoke ? -56 : outlet.z};
	const int16_t *p = layout ? layout->poses[index].position : standard;
	const int shift = smoke ? FRACTIONAL_BITS - FRACTIONAL_BITS_8 : FRACTIONAL_BITS;
	return (Vec3){kart->scale.x * p[0] >> shift, kart->scale.y * p[1] >> shift, kart->scale.z * p[2] >> shift};
}

// Keep the full particle offset when a custom outlet exceeds the GTE's
// signed 16-bit input range at eight fractional bits.
static inline int VehExhaust_Dot(const s16 *basis, Vec3 point)
{
	return (int)(((int64_t)basis[0] * point.x + (int64_t)basis[1] * point.y + (int64_t)basis[2] * point.z) >> FRACTIONAL_BITS);
}

static inline VECTOR VehExhaust_Transform(const MATRIX *matrix, Vec3 local)
{
	return (VECTOR){.vx = VehExhaust_Dot(matrix->m[0], local), .vy = VehExhaust_Dot(matrix->m[1], local),
	                .vz = VehExhaust_Dot(matrix->m[2], local)};
}

static inline Vec3 VehExhaust_Velocity(const struct VehExhaustLayout *layout, int index, int up, int back)
{
	if (!layout) { return (Vec3){0, up, back}; }
	const int16_t (*r)[3] = layout->poses[index].rotation;
	return (Vec3){(r[0][1] * up + r[0][2] * back) >> FRACTIONAL_BITS,
	              (r[1][1] * up + r[1][2] * back) >> FRACTIONAL_BITS,
	              (r[2][1] * up + r[2][2] * back) >> FRACTIONAL_BITS};
}

#endif
