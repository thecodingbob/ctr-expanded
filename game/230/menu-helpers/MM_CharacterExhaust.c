#ifndef CTR_MM_CHARACTER_EXHAUST_C
#define CTR_MM_CHARACTER_EXHAUST_C

#include <game/Vehicle/VehExhaustPose.h>
#include <custom-characters/character_model_menu.h>
#include "MM_ContentMenu.c"

enum CharacterExhaustRow
{
	EXHAUST_POSITION,
	EXHAUST_ROTATION,
	EXHAUST_SHAPE,
	EXHAUST_DELETE,
	EXHAUST_DUPLICATE,
	EXHAUST_ROWS,
};

static bool CharacterExhaust_CanDuplicate(const struct CharacterModelMenu *menu)
{
	enum { DUPLICATE_LIMIT = 5 };
	return menu->exhausts.count < DUPLICATE_LIMIT;
}

static int CharacterExhaust_Rows(const struct CharacterModelMenu *menu)
{
	if (menu->outlet != VEH_EXHAUST_ALL) { return EXHAUST_ROWS; }
	// Numbered outlets, optional Add, then Restore defaults.
	return menu->exhausts.count + (menu->exhausts.count < VEH_EXHAUST_MAX) + 1;
}

static void CharacterExhaust_Load(struct CharacterModelMenu *menu, const struct VehExhaustProfile *profile)
{
	menu->exhausts = *profile;
	menu->outlet = VEH_EXHAUST_ALL;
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
	if (menu->outlet == VEH_EXHAUST_ALL) { return LNG_EXPANDED_CHARACTERS_ROTATE_HINT; }
	int field = menu->row;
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

static void CharacterExhaust_Select(struct CharacterModelMenu *menu, int outlet, int row)
{
	Particle_ClearLocal(GAME_TRACKER->drivers[MM_CHARACTER_PREVIEW_PLAYER]->instSelf, MM_CHARACTER_PREVIEW_PLAYER);
	menu->outlet = outlet;
	menu->row = row;
	struct FullScreenMenu_Scroll scroll = {.visibleRows = CHARACTER_MODEL_MENU_VISIBLE_ROWS};
	menu->firstRow = FullScreenMenu_ScrollOffsetFor(&scroll, row, CharacterExhaust_Rows(menu));
	menu->message = NULL;
}

static void CharacterExhaust_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
                                   u32 buttons, const struct CharacterModelMenuSave *save)
{
	int selected = menu->outlet;
	if (selected != VEH_EXHAUST_ALL && menu->row == EXHAUST_SHAPE)
	{
		int direction = FullScreenMenu_ChoiceDirection(buttons);
		if (!direction) { return; }
		struct VehExhaustProfile edited = menu->exhausts;
		struct VehExhaustOutlet *outlet = &edited.outlets[selected];
		outlet->shape = FullScreenMenu_CycleChoice(outlet->shape, VEH_FLAME_SHAPE_COUNT, direction);
		edited.configured = true;
		if (CharacterExhaust_Save(menu, entry, save, &edited))
		{
			menu->exhausts = edited;
			VehExhaust_Prepare(&menu->layout, &edited);
		}
		return;
	}
	if (!FullScreenMenu_Confirm(buttons)) { return; }
	struct VehExhaustProfile updated = menu->exhausts;
	if (selected == VEH_EXHAUST_ALL)
	{
		if (menu->row < updated.count)
		{
			CharacterExhaust_Select(menu, menu->row, EXHAUST_POSITION);
			return;
		}
		if (menu->row == CharacterExhaust_Rows(menu) - 1)
		{
			const struct VehExhaustProfile defaults = {0};
			if (CharacterExhaust_Save(menu, entry, save, &defaults))
			{
				CharacterExhaust_Load(menu, &defaults);
				CharacterExhaust_Select(menu, VEH_EXHAUST_ALL, 0);
			}
			return;
		}
	}
	else if (menu->row == EXHAUST_POSITION || menu->row == EXHAUST_ROTATION)
	{
		menu->message = NULL;
		menu->adjustment.active = true;
		menu->adjustment.original = updated.outlets[selected];
		menu->adjustment.wasConfigured = updated.configured;
		memset(menu->adjustment.remainder, 0, sizeof(menu->adjustment.remainder));
		return;
	}
	updated.configured = true;
	bool deleting = selected != VEH_EXHAUST_ALL && menu->row == EXHAUST_DELETE;
	if (deleting)
	{
		updated.count--;
		memmove(&updated.outlets[selected], &updated.outlets[selected + 1],
		        (updated.count - selected) * sizeof(updated.outlets[0]));
	}
	else
	{
		if (updated.count >= VEH_EXHAUST_MAX) { return; }
		if (selected != VEH_EXHAUST_ALL)
		{
			if (!CharacterExhaust_CanDuplicate(menu)) { return; }
			updated.outlets[updated.count] = updated.outlets[selected];
		}
		updated.count++;
	}
	if (!CharacterExhaust_Save(menu, entry, save, &updated)) { return; }
	CharacterExhaust_Load(menu, &updated);
	if (deleting) { CharacterExhaust_Select(menu, VEH_EXHAUST_ALL, selected); }
	else { CharacterExhaust_Select(menu, updated.count - 1, EXHAUST_POSITION); }
}

static void CharacterExhaust_Label(char *text, size_t size, int outlet)
{
	snprintf(text, size, "%.32s %d", LANG_GetString(LNG_EXPANDED_CHARACTERS_EXHAUST_OUTLET), outlet + 1);
}

static void CharacterExhaust_DrawRow(const struct CharacterModelMenu *menu, int row, int y, u32 *ot)
{
	char text[48];
	if (menu->outlet == VEH_EXHAUST_ALL)
	{
		if (row < menu->exhausts.count)
		{
			CharacterExhaust_Label(text, sizeof(text), row);
			FullScreenMenu_DrawRowLabel(text, y, ot);
			const int available = FULLSCREEN_MENU_VALUE_X - FULLSCREEN_MENU_LABEL_X -
			                      DecalFont_GetLineWidth(text, FONT_SMALL) - FULLSCREEN_MENU_ROW_PADDING;
			const struct VehExhaustOutlet *outlet = &menu->exhausts.outlets[row];
			snprintf(text, sizeof(text), "X%4d Y%4d Z%4d  H%4d V%4d",
			         outlet->x, outlet->y, outlet->z, outlet->yaw, outlet->pitch);
			const int width = DecalFont_GetLineWidth(text, FONT_SMALL);
			const int scale = width > available && available > 0 ? available * FP_ONE / width : FP_ONE;
			DecalFont_DrawLineScaledOT(text, FULLSCREEN_MENU_VALUE_X, y, FONT_SMALL, JUSTIFY_RIGHT | WHITE, scale, ot);
		}
		else
		{
			int key = row == CharacterExhaust_Rows(menu) - 1 ? LNG_EXPANDED_RESTORE_DEFAULTS : LNG_EXPANDED_ADD;
			FullScreenMenu_DrawRowLabel(LANG_GetString(key), y, ot);
		}
		return;
	}
	static const int labels[] = {
	    LNG_EXPANDED_CHARACTERS_EXHAUST_POSITION, LNG_EXPANDED_CHARACTERS_EXHAUST_ROTATION,
	    LNG_EXPANDED_CHARACTERS_FLAME_SHAPE, LNG_DELETE, LNG_EXPANDED_CHARACTERS_EXHAUST_DUPLICATE};
	FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(labels[row]), row != EXHAUST_DUPLICATE || CharacterExhaust_CanDuplicate(menu), y, ot);
	if (row == EXHAUST_DELETE || row == EXHAUST_DUPLICATE) { return; }
	const struct VehExhaustOutlet *outlet = &menu->exhausts.outlets[menu->outlet];
	if (row == EXHAUST_SHAPE)
	{
		static const int shapes[VEH_FLAME_SHAPE_COUNT] = {
		    LNG_EXPANDED_CONFIG_FPS_AUTO, LNG_EXPANDED_CONTROLS_LEFT, LNG_EXPANDED_FLAME_CENTER, LNG_EXPANDED_CONTROLS_RIGHT};
		FullScreenMenu_DrawValueText(LANG_GetString(shapes[outlet->shape]), y, ot);
		return;
	}
	if (row == EXHAUST_POSITION)
	{
		snprintf(text, sizeof(text), "X %4d  Y %4d  Z %4d", outlet->x, outlet->y, outlet->z);
	}
	else
	{
		snprintf(text, sizeof(text), "H %d  V %d", outlet->yaw, outlet->pitch);
	}
	FullScreenMenu_DrawValueTextColored(text, y, menu->adjustment.active && menu->row == row ? TROPY_LIGHT_BLUE : WHITE, ot);
}
#endif
