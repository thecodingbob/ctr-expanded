#ifndef CTR_VEH_EXHAUST_H
#define CTR_VEH_EXHAUST_H

#include <stdbool.h>
#include <stdint.h>

enum
{
	VEH_EXHAUST_MAX = 6,
	VEH_EXHAUST_STANDARD = 2,
	VEH_EXHAUST_POSITION_LIMIT = 255,
	VEH_EXHAUST_ANGLE_LIMIT = 180,
};

enum VehFlameShape
{
	VEH_FLAME_AUTO,
	VEH_FLAME_LEFT,
	VEH_FLAME_CENTER,
	VEH_FLAME_RIGHT,
	VEH_FLAME_SHAPE_COUNT,
};

struct VehExhaustOutlet
{
	int16_t x, y, z;
	int16_t pitch, yaw;
	uint8_t shape;
};

struct VehExhaustProfile
{
	bool configured;
	uint8_t count;
	struct VehExhaustOutlet outlets[VEH_EXHAUST_MAX];
};

struct VehExhaustPose
{
	int16_t position[3];
	int16_t rotation[3][3];
	uint8_t shape;
};

struct VehExhaustLayout
{
	uint8_t count;
	struct VehExhaustPose poses[VEH_EXHAUST_MAX];
};

#endif
