#ifndef CTR_MM_CHARACTER_EXHAUST_C
#define CTR_MM_CHARACTER_EXHAUST_C

#include <game/Vehicle/VehExhaustPose.h>
#include <custom-characters/character_model_menu.h>
#include "MM_ContentMenu.c"

enum CharacterExhaustRow
{
	EXHAUST_COUNT,
	EXHAUST_OUTLET,
	EXHAUST_POSITION,
	EXHAUST_ROTATION,
	EXHAUST_RESET,
	EXHAUST_ROWS,
};

static int CharacterExhaust_Rows(const struct CharacterModelMenu *menu)
{
	return menu->exhausts.count ? EXHAUST_ROWS : EXHAUST_ROWS - (EXHAUST_RESET - EXHAUST_OUTLET);
}

static int CharacterExhaust_Field(const struct CharacterModelMenu *menu, int row)
{
	return menu->exhausts.count || row == EXHAUST_COUNT ? row : row + EXHAUST_RESET - EXHAUST_OUTLET;
}

static void CharacterExhaust_Load(struct CharacterModelMenu *menu, const struct VehExhaustProfile *profile)
{
	menu->exhausts = *profile;
	menu->outlet = 0;
	menu->row = menu->firstRow = 0;
	menu->message = NULL;
	if (!profile->configured) { menu->exhausts.count = VEH_EXHAUST_STANDARD; }
	for (int i = profile->configured ? profile->count : 0; i < VEH_EXHAUST_MAX; i++)
	{
		enum { PAIR_SPACING = 12 };
		menu->exhausts.outlets[i] = VehExhaust_StandardOutlet(i % VEH_EXHAUST_STANDARD);
		menu->exhausts.outlets[i].y += (i / VEH_EXHAUST_STANDARD) * PAIR_SPACING;
	}
	VehExhaust_Prepare(&menu->layout, &menu->exhausts);
}

static int CharacterExhaust_Hint(const struct CharacterModelMenu *menu)
{
	int field = CharacterExhaust_Field(menu, menu->row);
	if (menu->adjustment.active)
	{
		return field == EXHAUST_POSITION ? LNG_EXPANDED_CHARACTERS_EXHAUST_MOVE_HINT : LNG_EXPANDED_CHARACTERS_EXHAUST_AIM_HINT;
	}
	if (field == EXHAUST_POSITION || field == EXHAUST_ROTATION) { return LNG_EXPANDED_CHARACTERS_EXHAUST_EDIT_HINT; }
	return LNG_EXPANDED_CHARACTERS_ROTATE_HINT;
}

static int CharacterExhaust_Axis(int stick, u32 buttons, u32 negative, u32 positive)
{
	enum { CENTER = 128, TRAVEL = CENTER - 1 };
	if (buttons & (negative | positive))
	{
		return FP_ONE * (((buttons & positive) != 0) - ((buttons & negative) != 0));
	}
	int value = stick - CENTER;
	if (value < -TRAVEL) { value = -TRAVEL; }
	return value * FP_ONE / TRAVEL;
}

// Accumulate sub-unit movement so a light touch and diagonal motion stay precise.
static bool CharacterExhaust_Move(int16_t *value, int *remainder, int delta, int limit)
{
	*remainder += delta;
	int step = *remainder / FP_ONE;
	*remainder %= FP_ONE;
	int next = *value;
	if (!FullScreenMenu_OptionStep(&next, step, -limit, limit, 1)) { return false; }
	*value = (int16_t)next;
	return true;
}

static bool CharacterExhaust_Save(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
                                  const struct CharacterModelMenuSave *save, const struct VehExhaustProfile *profile)
{
	struct NativeCharacterMetadata edited = *entry;
	edited.exhausts = *profile;
	if (!save->exhausts(&edited))
	{
		menu->message = LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
		OtherFX_Play(2, 1);
		return false;
	}
	menu->message = NULL;
	return true;
}

static void CharacterExhaust_Adjust(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
                                    const struct CharacterModelMenuSave *save, u32 buttons)
{
	struct VehExhaustOutlet *outlet = &menu->exhausts.outlets[menu->outlet];
	if (FullScreenMenu_Back(buttons))
	{
		*outlet = menu->adjustment.original;
		menu->exhausts.configured = menu->adjustment.wasConfigured;
		menu->message = NULL;
		VehExhaust_Prepare(&menu->layout, &menu->exhausts);
		menu->adjustment.active = false;
		return;
	}
	if (FullScreenMenu_Confirm(buttons))
	{
		if (memcmp(outlet, &menu->adjustment.original, sizeof(*outlet)) == 0)
		{
			menu->exhausts.configured = menu->adjustment.wasConfigured;
			menu->message = NULL;
		}
		else if (!CharacterExhaust_Save(menu, entry, save, &menu->exhausts)) { return; }
		menu->adjustment.active = false;
		return;
	}
	const struct GamepadBuffer *pad = &GAMEPADS->gamepad[0];
	const u32 held = buttons | pad->buttonsHeldCurrFrame;
	// Viewed from behind, local +X points left and +Z points toward the nose.
	int dx = -CharacterExhaust_Axis(pad->stickRX, held, BTN_LEFT, BTN_RIGHT);
	int dy = CharacterExhaust_Axis(pad->stickRY, held, BTN_UP, BTN_DOWN);
	bool changed;
	if (menu->row == EXHAUST_POSITION)
	{
		int dz = FP_ONE * (((held & BTN_L2) != 0) - ((held & BTN_R2) != 0));
		changed = CharacterExhaust_Move(&outlet->x, &menu->adjustment.remainder[0], dx, VEH_EXHAUST_POSITION_LIMIT);
		changed |= CharacterExhaust_Move(&outlet->y, &menu->adjustment.remainder[1], -dy, VEH_EXHAUST_POSITION_LIMIT);
		changed |= CharacterExhaust_Move(&outlet->z, &menu->adjustment.remainder[2], dz, VEH_EXHAUST_POSITION_LIMIT);
	}
	else
	{
		changed = CharacterExhaust_Move(&outlet->yaw, &menu->adjustment.remainder[0], dx, VEH_EXHAUST_ANGLE_LIMIT);
		changed |= CharacterExhaust_Move(&outlet->pitch, &menu->adjustment.remainder[1], -dy, VEH_EXHAUST_ANGLE_LIMIT);
	}
	if (changed)
	{
		menu->message = NULL;
		menu->exhausts.configured = true;
		VehExhaust_Prepare(&menu->layout, &menu->exhausts);
	}
}

static void CharacterExhaust_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
                                   u32 buttons, const struct CharacterModelMenuSave *save)
{
	int field = CharacterExhaust_Field(menu, menu->row);
	const u32 held = GAMEPADS->gamepad[0].buttonsHeldCurrFrame;
	if (field == EXHAUST_COUNT)
	{
		int count = menu->exhausts.count;
		if (FullScreenMenu_OptionAdjust(&count, buttons, held, 0, VEH_EXHAUST_MAX, 1))
		{
			struct VehExhaustProfile updated = menu->exhausts;
			updated.count = (uint8_t)count;
			updated.configured = true;
			if (!CharacterExhaust_Save(menu, entry, save, &updated)) { return; }
			menu->exhausts = updated;
			if (menu->outlet >= count) { menu->outlet = count ? count - 1 : 0; }
			VehExhaust_Prepare(&menu->layout, &menu->exhausts);
		}
	}
	else if (field == EXHAUST_OUTLET)
	{
		FullScreenMenu_OptionAdjust(&menu->outlet, buttons, held, 0, menu->exhausts.count - 1, 1);
	}
	else if (FullScreenMenu_Confirm(buttons))
	{
		if (field == EXHAUST_POSITION || field == EXHAUST_ROTATION)
		{
			menu->message = NULL;
			Particle_ClearLocal(GAME_TRACKER->drivers[MM_CHARACTER_PREVIEW_PLAYER]->instSelf, MM_CHARACTER_PREVIEW_PLAYER);
			menu->adjustment.active = true;
			menu->adjustment.original = menu->exhausts.outlets[menu->outlet];
			menu->adjustment.wasConfigured = menu->exhausts.configured;
			memset(menu->adjustment.remainder, 0, sizeof(menu->adjustment.remainder));
			return;
		}
		const struct VehExhaustProfile defaults = {0};
		if (CharacterExhaust_Save(menu, entry, save, &defaults)) { CharacterExhaust_Load(menu, &defaults); }
	}
}

static void CharacterExhaust_DrawRow(const struct CharacterModelMenu *menu, int row, int y, u32 *ot)
{
	const int field = CharacterExhaust_Field(menu, row);
	static const int labels[] = {
	    LNG_EXPANDED_CHARACTERS_EXHAUST_COUNT, LNG_EXPANDED_CHARACTERS_EXHAUST_OUTLET,
	    LNG_EXPANDED_CHARACTERS_EXHAUST_POSITION, LNG_EXPANDED_CHARACTERS_EXHAUST_ROTATION,
	    LNG_EXPANDED_RESTORE_DEFAULTS};
	FullScreenMenu_DrawRowLabel(LANG_GetString(labels[field]), y, ot);
	if (field >= EXHAUST_RESET) { return; }
	const struct VehExhaustOutlet *outlet = &menu->exhausts.outlets[menu->outlet];
	char text[48];
	if (field == EXHAUST_POSITION)
	{
		snprintf(text, sizeof(text), "X %d  Y %d  Z %d", outlet->x, outlet->y, outlet->z);
	}
	else if (field == EXHAUST_ROTATION)
	{
		snprintf(text, sizeof(text), "H %d  V %d", outlet->yaw, outlet->pitch);
	}
	else { snprintf(text, sizeof(text), "%d", field == EXHAUST_COUNT ? menu->exhausts.count : menu->outlet + 1); }
	FullScreenMenu_DrawValueTextColored(text, y, menu->adjustment.active && menu->row == row ? TROPY_LIGHT_BLUE : WHITE, ot);
}
#endif
