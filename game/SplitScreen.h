#pragma once

#include <common.h>

enum
{
	SPLIT_WIDTH = 512,
	SPLIT_HEIGHT = 216,
	SPLIT_COLUMN_WIDTH = 253,
	SPLIT_RIGHT_X = SPLIT_WIDTH - SPLIT_COLUMN_WIDTH,
	SPLIT_ROW_HEIGHT = 106,
	SPLIT_BOTTOM_Y = SPLIT_HEIGHT - SPLIT_ROW_HEIGHT,
};

// Menu views share a full-screen layout but still own distinct camera IDs.
static inline void SplitScreen_InitViews(struct GameTracker *game, int players)
{
	for (int i = 0; i < (int)len(game->pushBuffer); i++)
	{
		PushBuffer_Init(&game->pushBuffer[i], i, players);
	}
}

static inline bool SplitScreen_IsVertical2P(const struct GameTracker *game)
{
	return game->numPlyrCurrGame == 2 && game->pushBuffer[1].rect.x == SPLIT_RIGHT_X;
}

static inline bool SplitScreen_IsHorizontal2P(const struct GameTracker *game)
{
	return game->numPlyrCurrGame == 2 && !SplitScreen_IsVertical2P(game);
}
