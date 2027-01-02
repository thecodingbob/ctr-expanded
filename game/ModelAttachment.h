#pragma once

#include <common.h>

// Local anchors are copied at capture. Rendering needs no model metadata.
void RenderBucket_Attach(struct Instance *child, struct Instance *owner, SVec3 anchor);
void Particle_AttachOrigin(struct Particle *particle, SVec3 anchor);

static inline Vec3 ModelAttachment_Scale(SVec3 point, SVec3 scale, int fractionalBits)
{
	const int shift = FRACTIONAL_BITS - fractionalBits;
	return (Vec3){scale.x * point.x >> shift, scale.y * point.y >> shift, scale.z * point.z >> shift};
}

// Particle offsets include eight fractional bits and may exceed the GTE input range.
static inline int ModelAttachment_Dot(const s16 *basis, Vec3 point)
{
	return (int)(((int64_t)basis[0] * point.x + (int64_t)basis[1] * point.y + (int64_t)basis[2] * point.z) >> FRACTIONAL_BITS);
}

static inline VECTOR ModelAttachment_Rotate(const MATRIX *matrix, Vec3 local)
{
	return (VECTOR){.vx = ModelAttachment_Dot(matrix->m[0], local), .vy = ModelAttachment_Dot(matrix->m[1], local),
	                .vz = ModelAttachment_Dot(matrix->m[2], local)};
}

static inline VECTOR ModelAttachment_Offset(const MATRIX *matrix, SVec3 scale, SVec3 anchor, int fractionalBits)
{
	return ModelAttachment_Rotate(matrix, ModelAttachment_Scale(anchor, scale, fractionalBits));
}
