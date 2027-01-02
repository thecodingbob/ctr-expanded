#include <common.h>
#include <character_defaults.h>
#include <custom-characters/character_model_menu.h>
#include <game/custom-characters/character_adventure.h>
#include <custom-characters/character_resources.h>
#include <widescreen.h>
#include <platform/custom-characters/native_character_library.h>
#include <platform/native_assets.h>
#include "character_select_grid.h"
#include "../menu-helpers/MM_IconFrame.h"
#include <game/custom-characters/character_skins.h>
#include <text/content_text.h>
#include <text/text_format.h>

enum
{
	MM_CHARACTER_SELECT_SCREEN_W = 0x200,
	MM_CHARACTER_SELECT_SCREEN_H = 0xd8,
	MM_CHARACTER_SELECT_DISTANCE_TO_SCREEN = 0x100,
	MM_CHARACTER_SELECT_MODEL_MOVE_FP = 0x1000,
	MM_CHARACTER_SELECT_MODEL_MOVE_FP_SHIFT = 0xc,
	MM_CHARACTER_SELECT_MODEL_MOVE_NEXT = 1,
	MM_CHARACTER_SELECT_MODEL_MOVE_PREV = -1,
	MM_CHARACTER_SELECT_ICON_COUNT = 0x10,
	MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT = 8,
	MM_CHARACTER_SELECT_MAX_PLAYERS = 4,
	MM_CHARACTER_SELECT_LIMITED_LAYOUT_OFFSET = 4,
	MM_CHARACTER_SELECT_FULL_LAYOUT_COUNT = 2,
	MM_CHARACTER_SELECT_TRANSITION_FRAMES = 0xc,
	MM_CHARACTER_SELECT_TRANSITION_STEP = 8,
	MM_CHARACTER_SELECT_ANGLE_STEP = 0x400,
	MM_CHARACTER_SELECT_ANGLE_OFFSET = 400,
	MM_CHARACTER_SELECT_SPIN_STEP = 0x40,
	MM_CHARACTER_SELECT_LAYOUT_1P = 0,
	MM_CHARACTER_SELECT_LAYOUT_2P = 1,
	MM_CHARACTER_SELECT_LAYOUT_3P = 2,
	MM_CHARACTER_SELECT_LAYOUT_4P = 3,
	MM_CHARACTER_SELECT_LAYOUT_1P_LIMITED = 4,
	MM_CHARACTER_SELECT_LAYOUT_2P_LIMITED = 5,
	MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX = CHARACTER_SELECT_TITLE_TRANSITION,
	MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST = CHARACTER_SELECT_FIRST_WINDOW_TRANSITION,
	MM_CHARACTER_SELECT_3P_TITLE_X = 0x9c,
	MM_CHARACTER_SELECT_3P_SELECT_Y = 0x14,
	MM_CHARACTER_SELECT_3P_CHARACTER_Y = 0x26,
	MM_CHARACTER_SELECT_4P_TITLE_X = 0xfc,
	MM_CHARACTER_SELECT_4P_SELECT_Y = 8,
	MM_CHARACTER_SELECT_4P_CHARACTER_Y = 0x18,
	MM_CHARACTER_SELECT_LIMITED_TITLE_X = 0xfc,
	MM_CHARACTER_SELECT_LIMITED_TITLE_Y = 10,
	MM_CHARACTER_SELECT_INPUT_DPAD = BTN_RIGHT | BTN_LEFT | BTN_DOWN | BTN_UP,
	MM_CHARACTER_SELECT_INPUT_CONFIRM = BTN_CIRCLE | BTN_CROSS_one,
	MM_CHARACTER_SELECT_INPUT_BACK = BTN_TRIANGLE,
	MM_CHARACTER_SELECT_INPUT_MENU = MM_CHARACTER_SELECT_INPUT_CONFIRM | MM_CHARACTER_SELECT_INPUT_BACK,
	MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_Y = 4,
	MM_CHARACTER_SELECT_ICON_RECT_W = 0x34,
	MM_CHARACTER_SELECT_ICON_RECT_H = 0x21,
	MM_CHARACTER_SELECT_WHEEL_SIZE = 0xccc,
	MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_X = -6,
	MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_Y = -3,
	MM_CHARACTER_SELECT_CUSTOM_ROWS_TOP = -MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_Y,
	MM_CHARACTER_SELECT_CUSTOM_ROW_STEP =
	    (MM_CHARACTER_SELECT_SCREEN_H - MM_CHARACTER_SELECT_ICON_RECT_H - MM_CHARACTER_SELECT_CUSTOM_ROWS_TOP) /
	    (CHARACTER_GRID_ROWS - 1),
	MM_CHARACTER_SELECT_SELECTED_BORDER_COUNT = 2,
	MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_X = 3,
	MM_CHARACTER_SELECT_SELECTED_BORDER_INSET_Y = 2,
	MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_W = 6,
	MM_CHARACTER_SELECT_SELECTED_BORDER_SHRINK_H = 4,
	MM_CHARACTER_SELECT_4P_NAME_BOTTOM_OFFSET = -6,
	MM_CHARACTER_SELECT_AUTHOR_MARGIN_X = 4,
	// Room for the text around the author in its credit line.
	MM_CHARACTER_SELECT_AUTHOR_CREDIT_BYTES = 64,
	MM_CHARACTER_SELECT_COLOR_PHASE_FRAME_STEP = 0x100,
	MM_CHARACTER_SELECT_COLOR_PHASE_PLAYER_STEP = 0x400,
	MM_CHARACTER_SELECT_COLOR_TRIG_MASK = 0x3ff,
	MM_CHARACTER_SELECT_COLOR_TRIG_HIGH_HALF_BIT = 0x400,
	MM_CHARACTER_SELECT_COLOR_TRIG_NEGATE_BIT = 0x800,
	MM_CHARACTER_SELECT_COLOR_PULSE_THRESHOLD = 0xc00,
	MM_CHARACTER_SELECT_COLOR_PULSE_SCALE_SHIFT = 7,
	MM_CHARACTER_SELECT_COLOR_PULSE_FP_SHIFT = 0xc,
	MM_CHARACTER_UNLOCK_TROPY = 5,
	MM_CHARACTER_UNLOCK_PENTA = 6,
	MM_CHARACTER_UNLOCK_ROO = 7,
	MM_CHARACTER_UNLOCK_PAPU = 8,
	MM_CHARACTER_UNLOCK_JOE = 9,
	MM_CHARACTER_UNLOCK_PINSTRIPE = 10,
	MM_CHARACTER_UNLOCK_FAKE_CRASH = 11,
};

// One character chosen for something else than a player: any of them, locked ones included.
static struct
{
	// What receives the choice and tells where to go next; NULL while players choose theirs.
	MM_CharacterPicked picked;
	struct CharacterReference current;
	u8 players;
	u8 engines[len(sdata_static.selectedEngineClass)];
} s_characterPick;

static bool MM_Characters_IsPicking(void)
{
	return s_characterPick.picked != NULL;
}

struct MM_CharacterIconLayout
{
	RECT frame;
	int scale, side, top, portraitWidth;
};

static struct MM_CharacterIconLayout MM_Characters_IconLayout(int scale)
{
	RECT frame = {0, 0, FP_MULT(MM_CHARACTER_SELECT_ICON_RECT_W, scale), FP_MULT(MM_CHARACTER_SELECT_ICON_RECT_H, scale)};
	MM_IconFrame_Compress(&frame);
	return (struct MM_CharacterIconLayout){
		.frame = frame, .scale = scale, .side = MM_IconFrame_Side(scale), .top = MM_IconFrame_Top(scale),
		.portraitWidth = MM_IconFrame_Width(FP_MULT(NATIVE_CHARACTER_ICON_WIDTH - 1, scale)),
	};
}

static RECT MM_Characters_CellRect(const struct MM_CharacterIconLayout *layout, int index, const struct CharacterSelectMeta *meta)
{
	const struct TransitionMeta *transition = &MM_CHARACTER_SELECT_TRANSITION_META[index];
	const int halfWidth = MM_CHARACTER_SELECT_ICON_RECT_W / 2;
	const int center = (MM_ACTIVE_CHARACTER_SELECT_META[0].posX + MM_ACTIVE_CHARACTER_SELECT_META[3].posX) / 2 + halfWidth;
	RECT cell = layout->frame;
	cell.x += center + Widescreen_ScaleWidth(transition->currX + meta->posX + halfWidth - center) - halfWidth;
	cell.y = transition->currY + meta->posY;
	return cell;
}

// NOTE(aalhendi): These local seams reproduce the few instructions whose
// register choices GCC 2.8.1 cannot express through C alone. Native builds
// retain the same game-state operations without the PSX scheduling controls.
#define MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER(gameTracker)    ((gameTracker) = (u32)GAME_TRACKER)
#define MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER(gameTracker) ((gameTracker) = GAME_TRACKER)

// Snapshot of the active roster, rebuilt each time the screen is entered: the
// standalone characters, then the skins, each in library order.
static const struct NativeCharacterMetadata **s_characterSelectCustomEntries;
static int s_characterSelectCustomCount;
static int s_characterSelectSkinCount;

// Appends the active entries that are, or are not, skins after the first written.
static int MM_Characters_AppendCustomEntries(int count, bool skins, int written)
{
	for (int index = 0; index < count; index++)
	{
		const struct NativeCharacterMetadata *entry = CustomCharacter_AvailableEntry(index);
		if (CustomCharacter_IsSkin(entry) == skins) { s_characterSelectCustomEntries[written++] = entry; }
	}
	return written;
}

static void MM_CharactersExpanded_Release(void);

static void MM_Characters_ReleaseRoster(void)
{
	MM_CharactersExpanded_Release();
	free(s_characterSelectCustomEntries);
	s_characterSelectCustomEntries = NULL;
	s_characterSelectCustomCount = 0;
	s_characterSelectSkinCount = 0;
}

static void MM_Characters_PrepareCustomEntries(void)
{
	int count = CustomCharacter_PrepareAvailableCount();
	if (count == 0) { return; }
	s_characterSelectCustomEntries = malloc((size_t)count * sizeof(*s_characterSelectCustomEntries));
	if (s_characterSelectCustomEntries == NULL) { return; }
	s_characterSelectCustomCount = MM_Characters_AppendCustomEntries(count, false, 0);
	s_characterSelectSkinCount = MM_Characters_AppendCustomEntries(count, true, s_characterSelectCustomCount) - s_characterSelectCustomCount;
}

// Custom entries the retail grid has slots for.
static int MM_Characters_GridCustomCount(void)
{
	return s_characterSelectCustomCount < CHARACTER_SELECT_EXTRA_SLOT_CAPACITY ? s_characterSelectCustomCount
	                                                                          : CHARACTER_SELECT_EXTRA_SLOT_CAPACITY;
}

static const struct NativeCharacterMetadata *MM_Characters_CustomEntry(int entry)
{
	int index = entry - CHARACTER_SELECT_RETAIL_SLOT_COUNT;
	return index >= 0 && index < s_characterSelectCustomCount + s_characterSelectSkinCount ? s_characterSelectCustomEntries[index] : NULL;
}

// The family of a roster entry; see character_skins.h.
static int MM_Characters_EntryFamily(int entry)
{
	const struct NativeCharacterMetadata *custom = MM_Characters_CustomEntry(entry);
	return custom != NULL ? CustomCharacter_CustomFamily(custom) : entry;
}

struct CharacterReference MM_Characters_GetReference(int entry)
{
	if (entry < 0 || entry >= CHARACTER_SELECT_RETAIL_SLOT_COUNT + s_characterSelectCustomCount + s_characterSelectSkinCount)
	{
		return Character_FromSavedID(-1);
	}
	const struct NativeCharacterMetadata *custom = MM_Characters_CustomEntry(entry);
	return custom == NULL ? Character_FromSavedID(entry) : (struct CharacterReference){
		.baseID = CustomCharacter_GetBaseID(custom->base), .identity = custom->identity,
	};
}

static struct CharacterGrid *MM_Characters_ActiveGrid(void)
{
	int layout = MM_CHARACTER_SELECT_LAYOUT_INDEX;
	int grid = layout >= MM_CHARACTER_SELECT_LAYOUT_1P_LIMITED ? 3 : layout < MM_CHARACTER_SELECT_LAYOUT_3P ? 0 : layout - 1;
	return &D230.characterSelectGrids[grid];
}

// MM_CharactersExpanded.c chooses the layout once on entry.
static bool MM_CharactersExpanded_IsActive(void);
static bool MM_CharactersExpanded_ToolsActive(void);
static void MM_CharactersExpanded_Prepare(void);
static void MM_CharactersExpanded_SetMenuLayout(void);
static void MM_CharactersExpanded_RestoreCursor(int playerIndex, int entry, bool restoreSkin);
static int MM_CharactersExpanded_HoveredEntry(int playerIndex);

// The roster entry under the player's cursor; negative for a grid cell without one.
static int MM_Characters_HoveredEntry(int playerIndex)
{
	if (MM_CharactersExpanded_IsActive()) { return MM_CharactersExpanded_HoveredEntry(playerIndex); }
	return CharacterSelectGrid_At(MM_Characters_ActiveGrid(), D230.nativeCharacterCursor[playerIndex]);
}

// A retail preview follows its character; a custom one, its own wheels choice.
static bool MM_Characters_PreviewHasWheels(int playerIndex, int characterID)
{
	if (D230.nativeCharacterPreviewCurrent[playerIndex] >= CHARACTER_SELECT_RETAIL_SLOT_COUNT)
	{
		const struct NativeCharacterMetadata *entry = MM_Characters_CustomEntry(D230.nativeCharacterPreviewCurrent[playerIndex]);
		if (entry != NULL) { return CustomCharacter_HasWheels(entry); }
	}
	return characterID != NITROS_OXIDE;
}

static const char *MM_Characters_GetPreviewIdentity(int playerIndex)
{
	if (D230.nativeCharacterPreviewCurrent[playerIndex] < CHARACTER_SELECT_RETAIL_SLOT_COUNT)
	{
		return NULL;
	}

	const struct NativeCharacterMetadata *entry = MM_Characters_CustomEntry(D230.nativeCharacterPreviewCurrent[playerIndex]);
	return entry != NULL ? entry->identity : NULL;
}

static b32 MM_Characters_IsUnlocked(const struct CharacterSelectMeta *meta)
{
	if (MM_Characters_IsPicking())
	{
		return true;
	}
	for (int entry = CHARACTER_SELECT_RETAIL_SLOT_COUNT; entry < D230.nativeCharacterSlotCount; entry++)
	{
		if (meta == &D230.characterSelectEntries[entry])
		{
			return true;
		}
	}
    if (meta->characterID == NITROS_OXIDE)
    {
      return g_config.unlockNitrosOxide;
    }

    return (s16)meta->unlockFlags == MM_CHARACTER_UNLOCK_ALWAYS ||
           CHECK_ADV_BIT(GAME_PROGRESS.unlocks, meta->unlockFlags) ||
            g_config.unlockAllCharacters;
}

static const u16 s_characterUnlockRequirements[MM_CHARACTER_SELECT_ICON_COUNT] = {
	[CRASH_BANDICOOT] = MM_CHARACTER_UNLOCK_ALWAYS,
	[NEO_CORTEX] = MM_CHARACTER_UNLOCK_ALWAYS,
	[TINY_TIGER] = MM_CHARACTER_UNLOCK_ALWAYS,
	[COCO_BANDICOOT] = MM_CHARACTER_UNLOCK_ALWAYS,
	[N_GIN] = MM_CHARACTER_UNLOCK_ALWAYS,
	[DINGODILE] = MM_CHARACTER_UNLOCK_ALWAYS,
	[POLAR] = MM_CHARACTER_UNLOCK_ALWAYS,
	[PURA] = MM_CHARACTER_UNLOCK_ALWAYS,
	[PINSTRIPE] = MM_CHARACTER_UNLOCK_PINSTRIPE, [PAPU_PAPU] = MM_CHARACTER_UNLOCK_PAPU,
	[RIPPER_ROO] = MM_CHARACTER_UNLOCK_ROO, [KOMODO_JOE] = MM_CHARACTER_UNLOCK_JOE,
	[N_TROPY] = MM_CHARACTER_UNLOCK_TROPY, [PENTA_PENGUIN] = MM_CHARACTER_UNLOCK_PENTA,
	[FAKE_CRASH] = MM_CHARACTER_UNLOCK_FAKE_CRASH,
	[NITROS_OXIDE] = MM_CHARACTER_UNLOCK_ALWAYS,
};

b32 MM_Characters_IsCharacterUnlocked(s16 characterID)
{
	if ((u16)characterID >= MM_CHARACTER_SELECT_ICON_COUNT)
	{
		return false;
	}

	const struct CharacterSelectMeta meta = {.characterID = characterID, .unlockFlags = s_characterUnlockRequirements[characterID]};
	return MM_Characters_IsUnlocked(&meta);
}

void MM_Characters_AnimateColors(u8 *colorData, s16 playerID, s16 flag)
{
	s32 colorAdjustmentValue;
	s32 scaledColorAdjustment;
	register u8 *colorOutput CTR_PSX_REGISTER("$8");
	register u8 *ptrColor CTR_PSX_REGISTER("$7");
	register s32 trigApprox CTR_PSX_REGISTER("$4");
	u32 trigApproximationIndex;

	colorOutput = colorData;

	// access int RGBA as a char array,
	// for editing components of color
	ptrColor = (u8 *)MM_COLOR_POINTERS[playerID + PLAYER_BLUE];

	trigApprox = 0;

	// if player has not selected character yet
	// see MM_Characters_MenuProc
	if (flag == 0)
	{
		trigApprox = (u32)MM_TRIG_APPROX;
		trigApproximationIndex = (s16)MM_FRAME_COUNTER * MM_CHARACTER_SELECT_COLOR_PHASE_FRAME_STEP + playerID * MM_CHARACTER_SELECT_COLOR_PHASE_PLAYER_STEP;

		// approximate trigonometry
		trigApprox = (s32)CTR_ReadU32AlignedLE(&((struct TrigTable *)trigApprox)[trigApproximationIndex & MM_CHARACTER_SELECT_COLOR_TRIG_MASK]);

		if ((trigApproximationIndex & MM_CHARACTER_SELECT_COLOR_TRIG_HIGH_HALF_BIT) == 0)
		{
			trigApprox = (s32)((u32)trigApprox << 0x10);
		}
		trigApprox = trigApprox >> 0x10;

		if ((trigApproximationIndex & MM_CHARACTER_SELECT_COLOR_TRIG_NEGATE_BIT) != 0)
		{
			trigApprox = -(int)trigApprox;
		}
	}

	colorAdjustmentValue = 0;
	if (MM_CHARACTER_SELECT_COLOR_PULSE_THRESHOLD < trigApprox)
	{
		scaledColorAdjustment = trigApprox << MM_CHARACTER_SELECT_COLOR_PULSE_SCALE_SHIFT;
		colorAdjustmentValue = scaledColorAdjustment >> MM_CHARACTER_SELECT_COLOR_PULSE_FP_SHIFT;
		CTR_PSX_KEEP_VALUE(trigApprox);
	}

	colorOutput[0] = ptrColor[0] | colorAdjustmentValue;
	colorOutput[1] = ptrColor[1] | colorAdjustmentValue;
	colorOutput[2] = ptrColor[2] | colorAdjustmentValue;
	colorOutput[3] = 0;

	return;
}
s32 MM_Characters_GetNextDriver(s32 direction, s16 characterID)
{
	bool selectable[CHARACTER_SELECT_TITLE_TRANSITION] = {false};
	for (int i = 0; i < D230.nativeCharacterSlotCount; i++)
	{
		selectable[i] = MM_Characters_IsUnlocked(&MM_ACTIVE_CHARACTER_SELECT_META[i]);
	}
	return CharacterSelectGrid_Next(MM_Characters_ActiveGrid(), characterID, direction, selectable);
}
b32 MM_Characters_boolIsInvalid(s16 *iconPerPlayer, s16 characterID, s32 player)
{
	register b32 isInvalid CTR_PSX_REGISTER("$8");
	s16 playerToSkip;
	u8 playerCount;
	s16 playerIndex;

	isInvalid = false;
	playerToSkip = (s16)player;
	playerCount = GAME_TRACKER->numPlyrNextGame;

	// loop through players
	for (playerIndex = 0; playerIndex < playerCount; playerIndex++)
	{
		// if driver is taken
		if ((playerIndex != playerToSkip) && (characterID == iconPerPlayer[playerIndex]))
		{
			isInvalid = true;
			break;
		}
	}

	// if driver is not taken
	return isInvalid;
}

void MM_Characters_DrawWindows(b32 showDrivers)
{
	register b32 boolShowDrivers CTR_PSX_REGISTER("$22");
	register s16 *desiredCharacterIDs CTR_PSX_REGISTER("$21");
	register u32 dataPointer CTR_PSX_REGISTER("$2");
	register u32 transitionOffsetOrPointer CTR_PSX_REGISTER("$3");
	register struct PushBuffer *pb CTR_PSX_REGISTER("$8");
	struct Instance *driverInst;
	register struct GameTracker *loopGameTracker CTR_PSX_REGISTER("$5");
	struct Model *model;
	register SVec2 *windowPos CTR_PSX_REGISTER("$7");
	s16 *currCharacterID;
	s16 *moveTimer;
	SVec3 rot;
	s32 indexOrSlideFactor;
	register s32 playerWindowIndex CTR_PSX_REGISTER("$4");
	register s32 pushBufferOffset CTR_PSX_REGISTER("$5");
	register u32 gameTrackerPage CTR_PSX_REGISTER("$6");
	s16 playerIndex;
	s16 moveFrames;
	s16 nextMoveTimer;

	boolShowDrivers = showDrivers;

	if (boolShowDrivers != 0)
	{
		// enable drawing wheels
		GAME_TRACKER->renderFlags |= RENDER_FLAG_TIRES;
	}

	CTR_PSX_LOAD_SYMBOL_PAGE(gameTrackerPage, RETAIL_GAME_TRACKER_ASM_NAME);
	playerIndex = 0;
	if (CTR_PSX_PAGE_LVALUE(struct GameTracker *, gameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER)->numPlyrNextGame == 0)
	{
		goto LAB_Characters_DrawWindows_End;
	}

	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, MM_CHARACTER_SELECT_DESIRED_IDS_ASM_NAME);
	CTR_PSX_ADD_SYMBOL_LOW(desiredCharacterIDs, dataPointer, MM_CHARACTER_SELECT_DESIRED_IDS_ASM_NAME, MM_CHARACTER_SELECT_DESIRED_IDS);

LAB_Characters_DrawWindows_Loop:
	playerWindowIndex = playerIndex;
	pushBufferOffset = playerWindowIndex * sizeof(*pb) + offsetof(struct GameTracker, pushBuffer);
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS_ASM_NAME);
	transitionOffsetOrPointer = playerWindowIndex * sizeof(*windowPos);
	CTR_PSX_LOAD_WORD_FROM_PAGE(windowPos, dataPointer, MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS_ASM_NAME, MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS);
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, MM_CHARACTER_SELECT_TRANSITION_META_ASM_NAME);
	CTR_PSX_LOAD_WORD_FROM_PAGE(dataPointer, dataPointer, MM_CHARACTER_SELECT_TRANSITION_META_ASM_NAME, (u32)MM_CHARACTER_SELECT_TRANSITION_META);
	CTR_PSX_LOAD_WORD_FROM_PAGE(gameTrackerPage, gameTrackerPage, RETAIL_GAME_TRACKER_ASM_NAME, (u32)GAME_TRACKER);
	windowPos = (SVec2 *)(transitionOffsetOrPointer + (u32)windowPos);
	transitionOffsetOrPointer += playerWindowIndex;
	transitionOffsetOrPointer <<= 1;
	transitionOffsetOrPointer += dataPointer;
	transitionOffsetOrPointer += MM_CHARACTER_SELECT_DRIVER_WINDOW_TRANSITION_FIRST * sizeof(struct TransitionMeta);
	pb = (struct PushBuffer *)(gameTrackerPage + pushBufferOffset);
	pb->rect.x = windowPos->x + ((struct TransitionMeta *)transitionOffsetOrPointer)->currX;
	pb->rect.y = windowPos->y + ((struct TransitionMeta *)transitionOffsetOrPointer)->currY;
	pb->rect.w = MM_CHARACTER_SELECT_WINDOW_WIDTH;
	pb->rect.h = MM_CHARACTER_SELECT_WINDOW_HEIGHT;

	// negative StartX
	if ((s16)pb->rect.x < 0)
	{
		pb->rect.w -= pb->rect.x;
		pb->rect.x = 0;
		if ((s16)pb->rect.w < 0)
		{
			pb->rect.w = 0;
		}
	}

	// negative StartY
	if ((s16)pb->rect.y < 0)
	{
		pb->rect.h -= pb->rect.y;
		pb->rect.y = 0;
		if ((s16)pb->rect.h < 0)
		{
			pb->rect.h = 0;
		}
	}

	{
		register s32 rectPosition CTR_PSX_REGISTER("$4");
		register s32 rectEnd CTR_PSX_REGISTER("$2");
		register s32 rectSize CTR_PSX_REGISTER("$3");

		// startX + sizeX out of bounds
		rectEnd = (s16)pb->rect.x;
		rectSize = (s16)pb->rect.w;
		CTR_PSX_RELOAD(pb->rect.x);
		rectPosition = (u16)pb->rect.x;
		rectEnd += rectSize;
		rectEnd = rectEnd < MM_CHARACTER_SELECT_SCREEN_W + 1;
		CTR_PSX_RELOAD(pb->rect.w);
		rectSize = (u16)pb->rect.w;
		CTR_PSX_OBSERVE_VALUE(rectSize);
		if (rectEnd == 0)
		{
			rectEnd = MM_CHARACTER_SELECT_SCREEN_W;
			rectEnd -= rectPosition;
			pb->rect.w = rectEnd;
			if ((s16)rectEnd < 0)
			{
				rectEnd = MM_CHARACTER_SELECT_SCREEN_W;
				pb->rect.x = rectEnd;
				pb->rect.w = 0;

				// NOTE(aalhendi): Native renderer guard; retail leaves w at zero.
				pb->rect.w = 1;
			}
		}

		// startY + sizeY out of bounds
		rectEnd = (s16)pb->rect.y;
		rectSize = (s16)pb->rect.h;
		CTR_PSX_RELOAD(pb->rect.y);
		rectPosition = (u16)pb->rect.y;
		rectEnd += rectSize;
		rectEnd = rectEnd < MM_CHARACTER_SELECT_SCREEN_H + 1;
		CTR_PSX_RELOAD(pb->rect.h);
		rectSize = (u16)pb->rect.h;
		CTR_PSX_OBSERVE_VALUE(rectSize);
		if (rectEnd == 0)
		{
			rectEnd = MM_CHARACTER_SELECT_SCREEN_H;
			rectEnd -= rectPosition;
			pb->rect.h = rectEnd;
			if ((s16)rectEnd < 0)
			{
				rectEnd = MM_CHARACTER_SELECT_SCREEN_H;
				pb->rect.y = rectEnd;
				pb->rect.h = 0;

				// NOTE(aalhendi): Native renderer guard; retail leaves h at zero.
				pb->rect.h = 1;
			}
		}
	}

	CTR_PSX_CLOBBER("$2");
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, RETAIL_GAME_TRACKER_ASM_NAME);
	CTR_PSX_CLOBBER("$4");
	playerWindowIndex = playerIndex;
	CTR_PSX_OBSERVE_VALUE(playerWindowIndex);
	CTR_PSX_LOAD_WORD_FROM_PAGE_AFTER(loopGameTracker, dataPointer, RETAIL_GAME_TRACKER_ASM_NAME, GAME_TRACKER, playerWindowIndex);
	dataPointer = playerWindowIndex * sizeof(loopGameTracker->drivers[0]);
	CTR_PSX_OBSERVE_VALUE(dataPointer);

	// player -> instance
	dataPointer = (u32)loopGameTracker + dataPointer;
	driverInst = ((struct GameTracker *)dataPointer)->drivers[0]->instSelf;

	indexOrSlideFactor = playerIndex;

	CTR_PSX_CLOBBER("$2");
	CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, MM_CHARACTER_SELECT_CURRENT_IDS_ASM_NAME);
	CTR_PSX_ADD_SYMBOL_LOW(dataPointer, dataPointer, MM_CHARACTER_SELECT_CURRENT_IDS_ASM_NAME, (u32)MM_CHARACTER_SELECT_CURRENT_IDS);
	currCharacterID = (s16 *)(indexOrSlideFactor * sizeof(*currCharacterID) + dataPointer);

	// Set position of player
	CTR_PSX_CLOBBER("$3");
	CTR_PSX_LOAD_SYMBOL_PAGE(transitionOffsetOrPointer, MM_CHARACTER_SELECT_DRIVER_POS_ASM_NAME);
	dataPointer = CTR_PSX_PAGE_LVALUE(s16, transitionOffsetOrPointer, MM_CHARACTER_SELECT_DRIVER_POS_PAGE_OFFSET, MM_CHARACTER_SELECT_DRIVER_POS.x);
	CTR_PSX_ADD_SYMBOL_LOW(transitionOffsetOrPointer, transitionOffsetOrPointer, MM_CHARACTER_SELECT_DRIVER_POS_ASM_NAME, (u32)&MM_CHARACTER_SELECT_DRIVER_POS);
	driverInst->matrix.t[0] = dataPointer;
	dataPointer = ((s16 *)transitionOffsetOrPointer)[1];
	driverInst->matrix.t[1] = dataPointer;
	dataPointer = ((s16 *)transitionOffsetOrPointer)[2];
	driverInst->matrix.t[2] = dataPointer;

	moveTimer = &MM_CHARACTER_SELECT_MOVE_TIMERS[indexOrSlideFactor];

	// if transition between players
	if (*moveTimer != 0)
	{
		register s32 slideProduct CTR_PSX_REGISTER("$9");

		// get timer
		nextMoveTimer = *moveTimer + -1;
		*moveTimer = nextMoveTimer;
		moveFrames = MM_CHARACTER_SELECT_MOVE_FRAMES;

		// if timer is before midpoint
		if ((int)nextMoveTimer < (int)moveFrames)
		{
			s32 moveFrameScale;

			// make driver fly off screen
			*currCharacterID = desiredCharacterIDs[indexOrSlideFactor];
			D230.nativeCharacterPreviewCurrent[playerIndex] = D230.nativeCharacterPreviewDesired[playerIndex];
			moveFrameScale = RaceFlag_MoveModels((int)nextMoveTimer, (int)moveFrames);

			transitionOffsetOrPointer = (s16)MM_CHARACTER_SELECT_SLIDE_DISTANCE;
			slideProduct = moveFrameScale * (s32)transitionOffsetOrPointer;
			CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, MM_CHARACTER_SELECT_MOVE_DIR_ASM_NAME);
			CTR_PSX_ADD_SYMBOL_LOW(dataPointer, dataPointer, MM_CHARACTER_SELECT_MOVE_DIR_ASM_NAME, (u32)MM_CHARACTER_SELECT_MOVE_DIR);
			dataPointer = (indexOrSlideFactor * (s32)sizeof(s16)) + dataPointer;
			dataPointer = *(s16 *)dataPointer;
			CTR_PSX_OBSERVE_VALUE(slideProduct);
			dataPointer = -(s32)dataPointer;
			CTR_PSX_OBSERVE_VALUE(dataPointer);
			transitionOffsetOrPointer = slideProduct >> MM_CHARACTER_SELECT_MODEL_MOVE_FP_SHIFT;
		}

		// if timer is after midpoint
		else
		{
			register s32 moveFactor CTR_PSX_REGISTER("$4");
			s32 moveFrameScale;

			// make new driver fly on screen
			moveFrameScale = RaceFlag_MoveModels((int)nextMoveTimer - (int)moveFrames, (int)moveFrames);

			moveFactor = MM_CHARACTER_SELECT_MODEL_MOVE_FP;
			transitionOffsetOrPointer = (s16)MM_CHARACTER_SELECT_SLIDE_DISTANCE;
			moveFactor -= moveFrameScale;
			slideProduct = moveFactor * (s32)transitionOffsetOrPointer;
			CTR_PSX_LOAD_SYMBOL_PAGE(dataPointer, MM_CHARACTER_SELECT_MOVE_DIR_ASM_NAME);
			CTR_PSX_ADD_SYMBOL_LOW(dataPointer, dataPointer, MM_CHARACTER_SELECT_MOVE_DIR_ASM_NAME, (u32)MM_CHARACTER_SELECT_MOVE_DIR);
			dataPointer = (indexOrSlideFactor * (s32)sizeof(s16)) + dataPointer;
			CTR_PSX_OBSERVE_VALUE(slideProduct);
			transitionOffsetOrPointer = *(s16 *)dataPointer;
			CTR_PSX_OBSERVE_VALUE(transitionOffsetOrPointer);
			dataPointer = slideProduct >> MM_CHARACTER_SELECT_MODEL_MOVE_FP_SHIFT;
		}

		slideProduct = (s32)dataPointer * (s32)transitionOffsetOrPointer;
		driverInst->matrix.t[0] += slideProduct;
	}

	// If no transition between players
	else
	{
		int selectedEntry = MM_Characters_HoveredEntry(playerIndex);
		if (*currCharacterID != GAME_CHARACTER_IDS[indexOrSlideFactor] || D230.nativeCharacterPreviewCurrent[playerIndex] != selectedEntry)
		{
			*moveTimer = MM_CHARACTER_SELECT_MOVE_FRAMES * 2;
			desiredCharacterIDs[indexOrSlideFactor] = GAME_CHARACTER_IDS[indexOrSlideFactor];
			D230.nativeCharacterPreviewDesired[playerIndex] = selectedEntry;
		}
	}

	model = LOAD_GetCharacterPreviewModel(playerIndex, *currCharacterID, MM_Characters_GetPreviewIdentity(playerIndex));
	SVec3 position = {(s16)driverInst->matrix.t[0], (s16)driverInst->matrix.t[1], (s16)driverInst->matrix.t[2]};
	rot = MM_CHARACTER_SELECT_DRIVER_ROT;
	rot.y += MM_CHARACTER_SELECT_ANGLE[playerIndex];
	MenuModelPreview_Present(playerIndex, &pb->rect, model, MM_Characters_PreviewHasWheels(playerIndex, *currCharacterID), &position, &rot,
	                         MM_CHARACTER_SELECT_DISTANCE_TO_SCREEN, boolShowDrivers != 0);
	playerIndex++;
	CTR_PSX_LOAD_SYMBOL_PAGE(gameTrackerPage, RETAIL_GAME_TRACKER_ASM_NAME);
	CTR_PSX_LOAD_WORD_FROM_PAGE(transitionOffsetOrPointer, gameTrackerPage, RETAIL_GAME_TRACKER_ASM_NAME, (u32)GAME_TRACKER);
	if (playerIndex < ((struct GameTracker *)transitionOffsetOrPointer)->numPlyrNextGame)
	{
		goto LAB_Characters_DrawWindows_Loop;
	}

LAB_Characters_DrawWindows_End:
	return;
}
void MM_Characters_SetMenuLayout(void)
{
	if (MM_CharactersExpanded_IsActive())
	{
		MM_CharactersExpanded_SetMenuLayout();
		return;
	}

	b16 expandRoster;
	s16 layoutIndex;

	const int customCount = MM_Characters_GridCustomCount();
	expandRoster = customCount > 0;

	layoutIndex = GAME_TRACKER->numPlyrNextGame - 1;
	// By default, draw "Select character" in 3P menu
	MM_CHARACTER_SELECT_ROSTER_EXPANDED = expandRoster;

	// Loop through bottom characters,
	// if any are unlocked, use expanded
	const int expandedCharacters[] = {KOMODO_JOE, PENTA_PENGUIN, FAKE_CRASH, NITROS_OXIDE};
	for (size_t i = 0; i < len(expandedCharacters); i++)
	{
		if (MM_Characters_IsCharacterUnlocked(expandedCharacters[i]))
		{
			expandRoster = true;
			MM_CHARACTER_SELECT_ROSTER_EXPANDED = true;
		}
	}

	if (
	    // if 1P or 2P
	    (GAME_TRACKER->numPlyrNextGame < MM_CHARACTER_SELECT_FULL_LAYOUT_COUNT + 1) &&

	    // if very few characters are unlocked
	    (!expandRoster))
	{
		// layout [4] and [5] for 1P2P without expansion
		layoutIndex += MM_CHARACTER_SELECT_LIMITED_LAYOUT_OFFSET;
	}

	MM_CHARACTER_SELECT_LAYOUT_INDEX = layoutIndex;

	MM_ACTIVE_CHARACTER_SELECT_WINDOW_POS = MM_CHARACTER_SELECT_WINDOW_POS_BY_LAYOUT[layoutIndex];
	MM_ACTIVE_CHARACTER_SELECT_META = D230.characterSelectEntries;
	D230.nativeCharacterSlotCount = CHARACTER_SELECT_RETAIL_SLOT_COUNT + customCount;
	struct CharacterGrid *grid = MM_Characters_ActiveGrid();
	CharacterSelectGrid_FillCustom(grid, customCount);
	bool uniformCustomRows = customCount > 0 &&
	                         (layoutIndex == MM_CHARACTER_SELECT_LAYOUT_3P || layoutIndex == MM_CHARACTER_SELECT_LAYOUT_4P);
	for (int entry = 0; entry < D230.nativeCharacterSlotCount; entry++)
	{
		struct CharacterSelectMeta *meta = &D230.characterSelectEntries[entry];
		struct CharacterGridPosition position = CharacterSelectGrid_Find(grid, entry);
		meta->posX = grid->columnX[position.column];
		// Fit all six rows with the smallest reduction from retail spacing.
		meta->posY = uniformCustomRows
		                 ? MM_CHARACTER_SELECT_CUSTOM_ROWS_TOP + position.row * MM_CHARACTER_SELECT_CUSTOM_ROW_STEP
		                 : grid->rowY[position.row];
		const struct NativeCharacterMetadata *custom = MM_Characters_CustomEntry(entry);
		meta->characterID = custom == NULL ? entry : CustomCharacter_GetBaseID(custom->base);
		meta->unlockFlags = s_characterUnlockRequirements[meta->characterID];
	}

	MM_CHARACTER_SELECT_WINDOW_WIDTH = MM_CHARACTER_SELECT_LAYOUT_WINDOW_W[layoutIndex];
	MM_CHARACTER_SELECT_WINDOW_HEIGHT = MM_CHARACTER_SELECT_LAYOUT_WINDOW_H[layoutIndex];
	MM_CHARACTER_SELECT_NAME_TEXT_Y = MM_CHARACTER_SELECT_LAYOUT_TEXT_Y[layoutIndex];
	MM_CHARACTER_SELECT_DRIVER_POS.y = MM_CHARACTER_SELECT_LAYOUT_DRIVER_POS_Y[layoutIndex];
	MM_CHARACTER_SELECT_DRIVER_POS.z = MM_CHARACTER_SELECT_LAYOUT_DRIVER_POS_Z[layoutIndex];

	MM_CHARACTER_SELECT_TRANSITION_META = MM_CHARACTER_SELECT_TRANSITION_BY_PLAYER_COUNT[GAME_TRACKER->numPlyrNextGame - 1];
}
void MM_Characters_BackupIDs(void)
{
	CustomCharacter_BackupSelections();
	return;
}
void MM_Characters_PreventOverlap(void)
{
	struct PackedCharacterIDs
	{
		s8 values[MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT];
	};
	struct PackedCharacterIDs availableDefaultCharacters;
	s8 *defaultCharacter;
	s8 freeCharacter;
	s32 characterID;
	s16 defaultIndex;
	s16 previousPlayer;
	s16 playerIndex;

	// default 0,1,2,3,4,5,6,7
	memcpy(&availableDefaultCharacters, MM_DEFAULT_CHARACTER_ID_WORDS, sizeof(availableDefaultCharacters));

	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		// get character ID
		characterID = GAME_CHARACTER_IDS[playerIndex];

		// if not a secret character
		if (characterID < MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT)
		{
			// character is taken
			availableDefaultCharacters.values[characterID] = -1;
		}
	}

	for (playerIndex = 1; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		for (previousPlayer = 0; previousPlayer < playerIndex; previousPlayer++)
		{
			// if two characters are the same
			if (GAME_CHARACTER_IDS[playerIndex] == GAME_CHARACTER_IDS[previousPlayer])
			{
				bool custom = CustomCharacter_IsSelected(playerIndex);
				bool previousCustom = CustomCharacter_IsSelected(previousPlayer);
				if (custom != previousCustom || (custom && strcmp(sdata->customCharacters[playerIndex].identity,
				    sdata->customCharacters[previousPlayer].identity) != 0))
				{
					continue;
				}
				// look for a new character
				for (defaultIndex = 0; defaultIndex < MM_CHARACTER_SELECT_DEFAULT_DRIVER_COUNT; defaultIndex++)
				{
					// get default character
					defaultCharacter = &availableDefaultCharacters.values[defaultIndex];
					freeCharacter = *defaultCharacter;

					// if character is not taken
					if (-1 < freeCharacter)
					{
						// assign free character
						GAME_CHARACTER_IDS[playerIndex] = (s16)freeCharacter;
						CustomCharacter_Select(playerIndex, NULL);

						// character is now taken
						*defaultCharacter = -1;

						break;
					}
				}
			}
		}
	}
	return;
}

static void MM_Characters_PrepareRoster(void)
{
	MM_Characters_PrepareCustomEntries();
	MM_CharactersExpanded_Prepare();
	MM_Characters_SetMenuLayout();
}

static void MM_Characters_RestoreCursor(int playerIndex, bool restoreSkin)
{
	int entry = GAME_CHARACTER_IDS[playerIndex];
	const bool expanded = MM_CharactersExpanded_IsActive();
	if (CustomCharacter_IsSelected(playerIndex))
	{
		int count = expanded ? s_characterSelectCustomCount + s_characterSelectSkinCount : MM_Characters_GridCustomCount();
		for (int index = 0; index < count; index++)
		{
			if (strcmp(sdata->customCharacters[playerIndex].identity, s_characterSelectCustomEntries[index]->identity) == 0)
			{
				entry = CHARACTER_SELECT_RETAIL_SLOT_COUNT + index;
				break;
			}
		}
	}
	if (expanded) { MM_CharactersExpanded_RestoreCursor(playerIndex, entry, restoreSkin); }
	else
	{
		D230.nativeCharacterCursor[playerIndex] = CharacterSelectGrid_Find(MM_Characters_ActiveGrid(), entry);
	}
	int hovered = MM_Characters_HoveredEntry(playerIndex);
	D230.nativeCharacterPreviewCurrent[playerIndex] = hovered;
	D230.nativeCharacterPreviewDesired[playerIndex] = hovered;
}

// Checkpoints restore D230 and the drivers, but not the heap-backed menu views.
void MM_Characters_RestoreResources(void)
{
	MM_Characters_ReleaseRoster();
	if (!(GAME_TRACKER->gameMode1 & MAIN_MENU) ||
	    (MM_DESIRED_MENU ? MM_DESIRED_MENU : MM_ACTIVE_MENU) != &MM_MENU_CHARACTER_SELECT)
	{
		s_characterPick.picked = NULL;
		return;
	}
	MM_Characters_PrepareRoster();
	for (int i = 0; i < GAME_TRACKER->numPlyrNextGame; i++)
	{
		MM_Characters_RestoreCursor(i, true);
	}
}

static void MM_Characters_Open(void)
{
	s16 playerIndex;
	// The library is scanned at startup and after content changes: rereading it
	// here would stall the menu's slide-in.
	MM_ACTIVE_CHARACTER_SELECT_META = NULL;
	LOAD_PrepareCharacterIcons();

	memset(sdata->selectedEngineClass, 0, sizeof(sdata->selectedEngineClass));

	// erase select bits
	MM_CHARACTER_SELECT_FLAGS = 0;
	MM_CHARACTER_SELECT_TRANSITION_FRAME = MM_CHARACTER_SELECT_TRANSITION_FRAMES;
	MM_CHARACTER_SELECT_MENU_STATE = ENTERING_MENU;

	CustomCharacter_RestoreSelections();
	if (MM_Characters_IsPicking())
	{
		GAME_CHARACTER_IDS[0] = s_characterPick.current.baseID;
		CustomCharacter_Select(0, CustomCharacter_FindPlayable(s_characterPick.current.identity));
	}

	MM_Characters_PrepareRoster();

	{
		struct CharacterSelectMeta *activeMeta;
		struct GameTracker *gGT;
		register struct GameTracker *loopGT CTR_PSX_REGISTER("$7");
		register struct GameProgress *progress CTR_PSX_REGISTER("$9");
		register s32 unlockAlways CTR_PSX_REGISTER("$10");
		u32 progressPage;
		s16 *characterIDs;
		s16 unlockPlayerIndex;

		gGT = GAME_TRACKER;
		unlockPlayerIndex = 0;

		if (gGT->numPlyrNextGame != 0)
		{
			characterIDs = GAME_CHARACTER_IDS;
			activeMeta = MM_ACTIVE_CHARACTER_SELECT_META;
			unlockAlways = MM_CHARACTER_UNLOCK_ALWAYS;
			CTR_PSX_LOAD_SYMBOL_PAGE(progressPage, RETAIL_GAME_SAVE_ASM_NAME);
			CTR_PSX_ADD_SYMBOL_LOW(progress, progressPage, RETAIL_GAME_SAVE_ASM_NAME, &GAME_PROGRESS);
			CTR_PSX_CLOBBER("$7");
			loopGT = gGT;

			do
			{
				s16 *currID;
				s16 unlocked;

				// Determine if this icon is unlocked (and drawing)
				currID = (s16 *)((u32)(unlockPlayerIndex * sizeof(*currID)) + (u32)characterIDs);
				unlocked = activeMeta[(s32)*currID].unlockFlags;

				if (unlocked != unlockAlways && !CustomCharacter_IsSelected(unlockPlayerIndex))
				{
					// NOTE(aalhendi): Keep the shared loop increment available to both
					// retail branch delay slots without changing native control flow.
					CTR_PSX_MEMORY_BARRIER();
				    if (!MM_Characters_IsUnlocked(&activeMeta[(s32)*currID]))
				    {
				      *currID = CRASH_BANDICOOT;
				    }
				}
				unlockPlayerIndex++;
			} while (unlockPlayerIndex < loopGT->numPlyrNextGame);
		}
	}

	MM_Characters_PreventOverlap();

	for (playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
	{
		D230.nativeCharacterCursor[playerIndex] = CharacterSelectGrid_Find(MM_Characters_ActiveGrid(), CRASH_BANDICOOT);
		D230.nativeCharacterPreviewCurrent[playerIndex] = CRASH_BANDICOOT;
		D230.nativeCharacterPreviewDesired[playerIndex] = CRASH_BANDICOOT;
	}
	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		s16 characterID;

		// set name string ID to the character ID of each player.
		// The string will only draw if both these variables match
		characterID = MM_CHARACTER_SELECT_DESIRED_IDS[playerIndex] = (MM_CHARACTER_SELECT_CURRENT_IDS[playerIndex] = GAME_CHARACTER_IDS[playerIndex]);
		(void)characterID;

		// something to do with transitioning between icons
		MM_CHARACTER_SELECT_MOVE_TIMERS[playerIndex] = 0;

		// rotation of each driver, 90 degrees difference
		MM_CHARACTER_SELECT_ANGLE[playerIndex] = (playerIndex * MM_CHARACTER_SELECT_ANGLE_STEP) + MM_CHARACTER_SELECT_ANGLE_OFFSET;
		MM_Characters_RestoreCursor(playerIndex, false);
	}

	MM_Characters_DrawWindows(0);
	return;
}

void MM_Characters_RestoreIDs(void)
{
	s_characterPick.picked = NULL;
	MM_Characters_Open();
}

void MM_Characters_Pick(struct CharacterReference current, MM_CharacterPicked picked)
{
	s_characterPick.picked = picked;
	s_characterPick.current = current;
	s_characterPick.players = GAME_TRACKER->numPlyrNextGame;
	memcpy(s_characterPick.engines, sdata->selectedEngineClass, sizeof(s_characterPick.engines));
	GAME_TRACKER->numPlyrNextGame = 1;
	RECTMENU_ClearInput();
	// The title scene shares the first viewport; the main menu brings it back.
	MM_Title_KillThread();
	MM_Characters_Open();
	MM_DESIRED_MENU = &MM_MENU_CHARACTER_SELECT;
}

// Hands over the choice and gives the players back their own characters. False when there was
// nothing to pick.
static bool MM_Characters_FinishPick(void)
{
	if (!MM_Characters_IsPicking())
	{
		return false;
	}
	const struct CharacterReference chosen = Character_FromDriver(0);
	MM_Characters_HideDrivers();
	MM_DESIRED_MENU = s_characterPick.picked(MM_CHARACTER_SELECT_EXITS_FORWARD != 0 ? &chosen : NULL);
	s_characterPick.picked = NULL;
	CustomCharacter_RestoreSelections();
	GAME_TRACKER->numPlyrNextGame = s_characterPick.players;
	memcpy(sdata->selectedEngineClass, s_characterPick.engines, sizeof(s_characterPick.engines));
	return true;
}

void MM_Characters_HideDrivers(void)
{
	s16 playerIndex;

	for (playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
	{
		PushBuffer_Init(&GAME_TRACKER->pushBuffer[playerIndex], 0, 1);

		GAME_TRACKER->drivers[playerIndex]->instSelf->flags |= HIDE_MODEL;
	}

	return;
}

// Spinning model in a framed window, presented like a 1P selection window. The
// second viewport is used because the title scene draws only in the first one.
// MM_Characters_ClosePreview restores the viewports and the instance's model.

// Everything the preview changes, restored when it closes. The caller may then
// release the previewed model's storage.
static struct
{
	bool active;
	RECT rect;
	int distanceToScreenCurr;
	int distanceToScreenPrev;
	SVec3 pos;
	SVec3 rot;
	int cameraMode;
	u32 renderFlags;
	u32 flags;
	u16 wheelSize;
	u8 animIndex;
	s16 animFrame;
	int playing;
	int clock;
	struct Model *model;
	MATRIX matrix;
	struct PushBuffer *idppPushBuffers[MM_CHARACTER_SELECT_MAX_PLAYERS];
} s_characterPreview;

void MM_Characters_ClosePreview(void)
{
	if (!s_characterPreview.active) { return; }
	struct GameTracker *gGT = GAME_TRACKER;
	struct PushBuffer *pb = &gGT->pushBuffer[MM_CHARACTER_PREVIEW_PLAYER];
	struct Instance *inst = gGT->drivers[MM_CHARACTER_PREVIEW_PLAYER]->instSelf;
	pb->rect = s_characterPreview.rect;
	pb->distanceToScreen_CURR = s_characterPreview.distanceToScreenCurr;
	pb->distanceToScreen_PREV = s_characterPreview.distanceToScreenPrev;
	pb->pos = s_characterPreview.pos;
	pb->rot = s_characterPreview.rot;
	gGT->cameraDC[MM_CHARACTER_PREVIEW_PLAYER].cameraMode = s_characterPreview.cameraMode;
	Particle_ClearLocal(inst, MM_CHARACTER_PREVIEW_PLAYER);
	const u32 previewFlags = RENDER_FLAG_TIRES | RENDER_FLAG_PARTICLES;
	gGT->renderFlags = (gGT->renderFlags & ~previewFlags) | (s_characterPreview.renderFlags & previewFlags);
	inst->flags = s_characterPreview.flags;
	inst->model = s_characterPreview.model;
	inst->matrix = s_characterPreview.matrix;
	inst->animIndex = s_characterPreview.animIndex;
	inst->animFrame = s_characterPreview.animFrame;
	gGT->drivers[MM_CHARACTER_PREVIEW_PLAYER]->wheelSize = s_characterPreview.wheelSize;
	for (int player = 0; player < MM_CHARACTER_SELECT_MAX_PLAYERS; player++)
	{
		inst->idpp[player].pushBuffer = s_characterPreview.idppPushBuffers[player];
	}
	s_characterPreview.active = false;
}

static void MM_Characters_OpenPreview(struct GameTracker *gGT, struct PushBuffer *pb, struct Instance *inst)
{
	s_characterPreview.active = true;
	s_characterPreview.playing = -1;
	s_characterPreview.clock = 0;
	s_characterPreview.rect = pb->rect;
	s_characterPreview.distanceToScreenCurr = pb->distanceToScreen_CURR;
	s_characterPreview.distanceToScreenPrev = pb->distanceToScreen_PREV;
	s_characterPreview.pos = pb->pos;
	s_characterPreview.rot = pb->rot;
	s_characterPreview.cameraMode = gGT->cameraDC[MM_CHARACTER_PREVIEW_PLAYER].cameraMode;
	s_characterPreview.renderFlags = gGT->renderFlags;
	s_characterPreview.flags = inst->flags;
	s_characterPreview.model = inst->model;
	s_characterPreview.matrix = inst->matrix;
	s_characterPreview.animIndex = inst->animIndex;
	s_characterPreview.animFrame = inst->animFrame;
	s_characterPreview.wheelSize = gGT->drivers[MM_CHARACTER_PREVIEW_PLAYER]->wheelSize;
	for (int player = 0; player < MM_CHARACTER_SELECT_MAX_PLAYERS; player++)
	{
		s_characterPreview.idppPushBuffers[player] = inst->idpp[player].pushBuffer;
	}
}

enum
{
	MM_CHARACTER_PREVIEW_HOLD_FRAMES = 2 * CTR_FRAMES_PER_SECOND,
	MM_CHARACTER_PREVIEW_PAUSE_FRAMES = CTR_FRAMES_PER_SECOND / 2,
};

// Plays an animation on the preview: forward, holding the last frame, then back to the
// first, which it holds briefly before repeating. Another animation restarts the clock.
static void MM_Characters_PlayPreview(struct Instance *inst, int animation)
{
	if (animation != s_characterPreview.playing)
	{
		s_characterPreview.playing = animation;
		s_characterPreview.clock = 0;
	}
	if (animation < 0) { return; }
	int frames = (int)VehFrameInst_GetNumAnimFrames(inst, animation);
	if (frames <= 1) { return; }
	int last = frames - 1;
	int held = last + MM_CHARACTER_PREVIEW_HOLD_FRAMES;
	int returned = held + last;
	int time = s_characterPreview.clock++ % (returned + MM_CHARACTER_PREVIEW_PAUSE_FRAMES);
	int frame = time < last ? time : time < held ? last : time < returned ? returned - time : 0;
	inst->animIndex = (u8)animation;
	inst->animFrame = (s16)frame;
}

void MM_Characters_DrawPreview(const RECT *window, struct Model *model, bool wheels, int animation, int rotation)
{
	enum { PREVIEW_PLAYER = MM_CHARACTER_PREVIEW_PLAYER };
	struct GameTracker *gGT = GAME_TRACKER;
	struct PushBuffer *pb = &gGT->pushBuffer[PREVIEW_PLAYER];
	struct Instance *inst = gGT->drivers[PREVIEW_PLAYER]->instSelf;
	if (!s_characterPreview.active) { MM_Characters_OpenPreview(gGT, pb, inst); }

	SVec3 position = {MM_CHARACTER_SELECT_DRIVER_POS.x,
	                  MM_CHARACTER_SELECT_LAYOUT_DRIVER_POS_Y[MM_CHARACTER_SELECT_LAYOUT_1P],
	                  MM_CHARACTER_SELECT_LAYOUT_DRIVER_POS_Z[MM_CHARACTER_SELECT_LAYOUT_1P]};
	SVec3 rot = MM_CHARACTER_SELECT_DRIVER_ROT;
	rot.y += MM_CHARACTER_SELECT_ANGLE_OFFSET + rotation;
	MenuModelPreview_Present(PREVIEW_PLAYER, window, model, wheels, &position, &rot, MM_CHARACTER_SELECT_DISTANCE_TO_SCREEN, true);
	MM_Characters_PlayPreview(inst, animation);

	Color color;
	MM_Characters_AnimateColors((u8 *)&color, 0, 1);
	MenuModelPreview_DrawFrame(window, &color);
	MenuModelPreview_DrawBackground(PREVIEW_PLAYER, window);
}

b32 MM_Characters_PreviewActive(void)
{
	return s_characterPreview.active;
}

static inline u8 MM_Characters_ScaleColor(u8 color)
{
	return (u8)((int)((u32)color << 2) / 5);
}

#include "MM_CharacterSelectShared.c"
static void MM_Characters_DrawPortrait(int character, RECT cell, Color color, const struct MM_CharacterIconLayout *layout)
{
	struct Icon *icon = LOAD_GetCharacterIcon(MM_Characters_GetReference(character));
	if (!icon)
	{
		return;
	}
	struct GameTracker *gGT = GAME_TRACKER;
	cell.x += cell.w - layout->side - layout->portraitWidth;
	cell.y += FP_MULT(MM_CHARACTER_SELECT_ICON_DECAL_OFFSET_Y, layout->scale);
	cell.w = layout->portraitWidth;
	cell.h = FP_MULT(icon->texLayout.v2 - icon->texLayout.v0, layout->scale);
	DecalHUD_DrawFramedIcon(icon, cell, &gGT->backBuffer->primMem, gGT->pushBuffer_UI.ptrOT, color, TRANS_50_DECAL);
}

static void MM_Characters_DrawHighlight(int playerIndex, RECT cell, const struct MM_CharacterIconLayout *layout)
{
	if (MM_Characters_IsConfirmed(playerIndex))
	{
		return;
	}
	struct GameTracker *gGT = GAME_TRACKER;
	Color color;
	MM_Characters_AnimateColors((u8 *)&color, playerIndex, 0);
	color.r = MM_Characters_ScaleColor(color.r);
	color.g = MM_Characters_ScaleColor(color.g);
	color.b = MM_Characters_ScaleColor(color.b);
	MM_IconFrame_Inset(&cell, layout->side, layout->top);
	MM_DRAW_SOLID_BOX_WITH_PRIM_MEM(&cell, &color, gGT->backBuffer->otMem.uiOT, &gGT->backBuffer->primMem);
}

#include "MM_CharactersExpanded.c"

void MM_Characters_MenuProc(struct RectMenu *unused)
{
	s16 iconPerPlayer[4];
	s16 playerIndex;

	RECT drawRect;

	u32 outerGameTrackerPage;
	register struct GameTracker *outerGameTracker CTR_PSX_REGISTER("$2");
	register struct GameTracker *outerLoopGameTracker CTR_PSX_REGISTER("$3");
	struct CharacterSelectMeta *preInputCharacterMeta;


	(void)unused;


	for (playerIndex = 0; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
	{
		int entry = MM_Characters_HoveredEntry(playerIndex);
		iconPerPlayer[playerIndex] = entry >= 0 ? entry : CRASH_BANDICOOT;
	}

	if (MM_CHARACTER_SELECT_MENU_STATE == IN_MENU)
	{
		if (MM_CharactersExpanded_ToolsActive()) { MM_CharacterSort_Update(); }
		MM_Characters_DrawHints();
	}
	if (!MM_Characters_UpdateMenuState()) { return; }
	if (MM_CharactersExpanded_IsActive())
	{
		MM_CharactersExpanded_Update();
		return;
	}
	const struct MM_CharacterIconLayout icons = MM_Characters_IconLayout(FP_ONE);

	switch (MM_CHARACTER_SELECT_LAYOUT_INDEX)
	{
	case MM_CHARACTER_SELECT_LAYOUT_1P:
	case MM_CHARACTER_SELECT_LAYOUT_2P:
		goto dontDrawSelectCharacter;

	// 3P character selection
	case MM_CHARACTER_SELECT_LAYOUT_3P:

		// If you have a lot of characters unlocked, do not draw SELECT CHARACTER
		if (MM_CHARACTER_SELECT_ROSTER_EXPANDED)
		{
			goto dontDrawSelectCharacter;
		}

		DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[LNG_SELECT_CHARACTER_SELECT],
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_3P_TITLE_X,
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_3P_SELECT_Y, FONT_BIG,
		                   (JUSTIFY_CENTER | ORANGE));
		DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[LNG_CHARACTER],
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_3P_TITLE_X,
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_3P_CHARACTER_Y, FONT_BIG,
		                   (JUSTIFY_CENTER | ORANGE));
		break;

	// 4P character selection
	case MM_CHARACTER_SELECT_LAYOUT_4P:

		// If Fake Crash is unlocked, do not draw "Select Character"
		if (D230.nativeCharacterSlotCount > CHARACTER_SELECT_RETAIL_SLOT_COUNT || (GAME_PROGRESS.unlocks[0] & UNLOCK_FAKE_CRASH) != 0)
		{
			goto dontDrawSelectCharacter;
		}

		DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[LNG_SELECT_CHARACTER_SELECT],
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_4P_TITLE_X,
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_4P_SELECT_Y,
		                   FONT_CREDITS, (JUSTIFY_CENTER | ORANGE));
		DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[LNG_CHARACTER],
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_4P_TITLE_X,
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_4P_CHARACTER_Y,
		                   FONT_CREDITS, (JUSTIFY_CENTER | ORANGE));
		break;

	// If you are in 1P or 2P character selection,
	// when you do NOT have a lot of characters selected
	case MM_CHARACTER_SELECT_LAYOUT_1P_LIMITED:
	case MM_CHARACTER_SELECT_LAYOUT_2P_LIMITED:
		DecalFont_DrawLine(GAME_LANGUAGE_STRINGS[LNG_SELECT_CHARACTER],
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currX + MM_CHARACTER_SELECT_LIMITED_TITLE_X,
		                   MM_CHARACTER_SELECT_TRANSITION_META[MM_CHARACTER_SELECT_TITLE_TRANSITION_INDEX].currY + MM_CHARACTER_SELECT_LIMITED_TITLE_Y,
		                   FONT_BIG, (JUSTIFY_CENTER | ORANGE));
		break;

	default:
		goto dontDrawSelectCharacter;
	}

dontDrawSelectCharacter:
	outerGameTrackerPage = MM_GAME_TRACKER_PAGE_VALUE;
	outerGameTracker = CTR_PSX_PAGE_LVALUE(struct GameTracker *volatile, outerGameTrackerPage, MM_GAME_TRACKER_PAGE_OFFSET, GAME_TRACKER);
	CTR_PSX_OBSERVE_VALUE(outerGameTrackerPage);
	playerIndex = 0;
	if (playerIndex >= outerGameTracker->numPlyrNextGame)
	{
		goto outerPlayerLoopComplete;
	}
	do
	{
		b32 playerSelectedBeforeInput;
		b32 playerSelectedAfterInput;
		const Color *outlineColor;
		u32 outlineGameTrackerPage;
		u32 candidateIcon;
		s32 candidateIconIndex;
		Color playerColor;
		u32 button;

		candidateIcon = (u16)iconPerPlayer[playerIndex];
		MM_Characters_AnimateColors((u8 *)&playerColor, playerIndex, (int)(s16)(MM_CHARACTER_SELECT_FLAGS & (u16)(1 << playerIndex)));

		preInputCharacterMeta = &MM_ACTIVE_CHARACTER_SELECT_META[(s16)candidateIcon];
		MM_Characters_HandleEngineInput(playerIndex);

		button = MM_Characters_MenuButtons(playerIndex);
		if (MM_CHARACTER_SELECT_MENU_STATE == IN_MENU &&
		    (button & (MM_CHARACTER_SELECT_INPUT_DPAD | MM_CHARACTER_SELECT_INPUT_MENU)) != 0)
		{
			playerSelectedBeforeInput = (((int)(s16)MM_CHARACTER_SELECT_FLAGS >> playerIndex) & 1U) != 0;

			// if character has not been selected by this player
			if (!playerSelectedBeforeInput)
			{
				// If you pressed any of the D-pad buttons
				if ((button & MM_CHARACTER_SELECT_INPUT_DPAD) != 0)
				{
					int inputDirection = MM_Characters_ReadDirection(playerIndex, button);
					bool selectable[CHARACTER_SELECT_TITLE_TRANSITION] = {false};
					for (int entry = 0; entry < D230.nativeCharacterSlotCount; entry++)
					{
						selectable[entry] = MM_Characters_IsUnlocked(&MM_ACTIVE_CHARACTER_SELECT_META[entry]) &&
						                    !MM_Characters_boolIsInvalid(iconPerPlayer, entry, playerIndex);
					}
					int next = CharacterSelectGrid_Next(MM_Characters_ActiveGrid(), candidateIcon, inputDirection, selectable);
					if (next != (int)candidateIcon) { OtherFX_Play(0, 1); }
					candidateIcon = next;
				}
			}
			MM_Characters_HandleButtons(playerIndex, button, playerSelectedBeforeInput);

			// clear input
			MM_GAME_BUTTON_TAPS[playerIndex] = 0;
		}

		candidateIconIndex = (s16)candidateIcon;
		if (candidateIconIndex != iconPerPlayer[playerIndex])
		{
			sdata->selectedEngineClass[playerIndex] = 0;
		}
		iconPerPlayer[playerIndex] = candidateIcon;

		// The cursor uses the new transition with the pre-input position during movement.
		drawRect = MM_Characters_CellRect(&icons, candidateIconIndex, preInputCharacterMeta);

		// if player has not selected a character
		playerSelectedAfterInput = (((int)(s16)MM_CHARACTER_SELECT_FLAGS >> playerIndex) & 1U) != 0;

		if (!playerSelectedAfterInput)
		{
			// draw string
			// "1", "2", "3", "4", above the character icon
			DecalFont_DrawLine(MM_PLAYER_NUMBER_STRINGS[playerIndex], drawRect.x + MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_X,
			                   drawRect.y + MM_CHARACTER_SELECT_CURSOR_LABEL_OFFSET_Y, FONT_BIG, WHITE);
			outlineColor = &playerColor;
		}
		else
		{
			outlineColor = &MM_CHARACTER_SELECT_OUTLINE_COLOR;
		}

		MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER(outlineGameTrackerPage);
		RECTMENU_DrawOuterRect_LowLevel(&drawRect, icons.side, icons.top, outlineColor, 0, ((struct GameTracker *)outlineGameTrackerPage)->backBuffer->otMem.uiOT);
		playerIndex++;
		MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER(outerLoopGameTracker);
	} while (playerIndex < outerLoopGameTracker->numPlyrNextGame);

outerPlayerLoopComplete:
	MM_Characters_PreventOverlap();

	for (int icon = 0; icon < D230.nativeCharacterSlotCount; icon++)
	{
		const struct CharacterSelectMeta *meta = &MM_ACTIVE_CHARACTER_SELECT_META[icon];
		if (!MM_Characters_IsUnlocked(meta))
		{
			continue;
		}
		Color color = MM_CHARACTER_SELECT_NEUTRAL_COLOR;
		for (int player = 0; player < GAME_TRACKER->numPlyrNextGame; player++)
		{
			if (iconPerPlayer[player] == icon && MM_Characters_IsConfirmed(player))
			{
				color = MM_CHARACTER_SELECT_CHOSEN_COLOR;
				break;
			}
		}
		MM_Characters_DrawPortrait(icon, MM_Characters_CellRect(&icons, icon, meta), color, &icons);
	}

	{
		register struct CharacterSelectMeta *characterIDMeta CTR_PSX_REGISTER("$6");
		s16 *characterIDOutput;
		s16 *iconPerPlayerBase;
		s16 *iconPerPlayerAtIndex;
		s32 iconPerPlayerOffset;

		playerIndex = 0;
		characterIDOutput = GAME_CHARACTER_IDS;
		iconPerPlayerBase = iconPerPlayer;
		characterIDMeta = MM_ACTIVE_CHARACTER_SELECT_META;

		for (; playerIndex < MM_CHARACTER_SELECT_MAX_PLAYERS; playerIndex++)
		{
			iconPerPlayerOffset = playerIndex * sizeof(*iconPerPlayerBase);
			iconPerPlayerAtIndex = iconPerPlayerBase;
			iconPerPlayerAtIndex = (s16 *)((u8 *)iconPerPlayerAtIndex + iconPerPlayerOffset);
			characterIDOutput[playerIndex] = characterIDMeta[(int)*iconPerPlayerAtIndex].characterID;
			D230.nativeCharacterCursor[playerIndex] = CharacterSelectGrid_Find(MM_Characters_ActiveGrid(), *iconPerPlayerAtIndex);
			const struct NativeCharacterMetadata *custom = playerIndex < GAME_TRACKER->numPlyrNextGame
			                                               ? MM_Characters_CustomEntry(*iconPerPlayerAtIndex) : NULL;
			CustomCharacter_Select(playerIndex, custom);
		}
	}

	for (playerIndex = 0; playerIndex < GAME_TRACKER->numPlyrNextGame; playerIndex++)
	{
		const int playerIcon = iconPerPlayer[playerIndex];
		RECT cell = MM_Characters_CellRect(&icons, playerIcon, &MM_ACTIVE_CHARACTER_SELECT_META[playerIcon]);
		MM_Characters_DrawHighlight(playerIndex, cell, &icons);
		MM_Characters_DrawName(playerIndex, playerIcon);
		MM_CHARACTER_SELECT_ANGLE[playerIndex] += MM_CHARACTER_SELECT_SPIN_STEP;
	}

	for (int icon = 0; icon < D230.nativeCharacterSlotCount; icon++)
	{
		const struct CharacterSelectMeta *meta = &MM_ACTIVE_CHARACTER_SELECT_META[icon];
		if (MM_Characters_IsUnlocked(meta))
		{
			RECT cell = MM_Characters_CellRect(&icons, icon, meta);
			RECTMENU_DrawInnerRectWithBorder(&cell, 0, GAME_TRACKER->backBuffer->otMem.uiOT, icons.side, icons.top);
		}
	}

	MM_Characters_DrawWindowFrames();
	return;
}

#undef MM_CHARACTERS_LOAD_OUTLINE_GAME_TRACKER
#undef MM_CHARACTERS_LOAD_OUTER_LOOP_GAME_TRACKER
#undef MM_CHARACTERS_LOAD_COLLISION_GAME_TRACKER
#undef MM_CHARACTERS_CAPTURE_FINAL_COLLISION_PAGE
