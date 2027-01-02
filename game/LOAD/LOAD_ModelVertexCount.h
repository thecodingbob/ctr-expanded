#pragma once

#include <common.h>

// Command-list words: the terminator, and the flag of a command reusing a cached vertex.
static const u32 MODEL_VERTEX_COMMAND_END = 0xffffffffu;
static const u32 MODEL_VERTEX_COMMAND_CACHED = 0x04000000u;

static inline int LOAD_ModelVertexCount(const struct ModelHeader *header)
{
	const u32 *command = (const u32 *)(uintptr_t)header->ptrCommandList;
	if (command == NULL) { return 0; }
	int count = 0;
	for (command++; *command != MODEL_VERTEX_COMMAND_END; command++)
	{
		if ((*command >> 16) != 0 && (*command & MODEL_VERTEX_COMMAND_CACHED) == 0) { count++; }
	}
	return count;
}
