#pragma once

#include "LOAD_ModelVertexCount.h"

// The last strip alternates the nozzle and the outer rim, starting at
// negative X. Pair each point with its reflection across the YZ plane.
static inline void LOAD_CenteredFlame(struct CenteredFlame *dst, const struct Model *src)
{
	enum { RING = 8, STRIP = 2 * RING, X_ORIGIN = 128, CORE = 34 };
	dst->model.headers = NULL;
	if (!src || src->numHeaders != 1 || !src->headers) { return; }
	const struct ModelHeader *header = src->headers;
	const struct ModelFrame *frame = header->ptrFrameData;
	if (!frame || header->numAnimations || header->unk3 || frame->vertexOffset != sizeof(*frame) ||
	    LOAD_ModelVertexCount(header) != TURBO_FRAME_VERTICES) { return; }

	const u8 (*vertices)[3] = (const u8 (*)[3])((const u8 *)frame + frame->vertexOffset);
	const u8 (*strip)[3] = vertices + TURBO_FRAME_VERTICES - STRIP;
	for (int i = 0; i < TURBO_FRAME_VERTICES; i++)
	{
		u8 *out = dst->vertices[i];
		const u8 *v = vertices[i];
		if (i == CORE)
		{
			// Keep the animated core's height and depth on the midplane.
			out[0] = X_ORIGIN;
			out[1] = v[1];
			out[2] = v[2];
			continue;
		}
		// Earlier strips repeat rim vertices with up to one unit of quantization.
		int j = 0;
		while (j < STRIP && (abs(v[0] - strip[j][0]) > 1 || abs(v[1] - strip[j][1]) > 1 || abs(v[2] - strip[j][2]) > 1))
		{
			j++;
		}
		if (j == STRIP) { return; }
		const int opposite = (RING + RING / 2 - j / 2) % RING;
		const u8 *other = strip[2 * opposite + j % 2];
		out[0] = X_ORIGIN + (strip[j][0] - other[0]) / 2;
		out[1] = (strip[j][1] + other[1]) / 2;
		out[2] = (strip[j][2] + other[2]) / 2;
	}
	dst->frame = *frame;
	dst->frame.pos.x = -X_ORIGIN;
	dst->header = *header;
	dst->header.ptrFrameData = &dst->frame;
	dst->model = *src;
	dst->model.headers = &dst->header;
}
