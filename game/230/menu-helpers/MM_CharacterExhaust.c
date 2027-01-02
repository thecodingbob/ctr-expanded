#ifndef CTR_MM_CHARACTER_EXHAUST_C
#define CTR_MM_CHARACTER_EXHAUST_C

#include <game/Vehicle/VehExhaustPose.h>
#include <custom-characters/character_model_menu.h>
#include "MM_ContentMenu.c"

enum CharacterExhaustRow
{
	EXHAUST_COUNT,
	EXHAUST_OUTLET,
	EXHAUST_X,
	EXHAUST_Y,
	EXHAUST_Z,
	EXHAUST_PITCH,
	EXHAUST_YAW,
	EXHAUST_RESET,
	EXHAUST_APPLY,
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

static void CharacterExhaust_Adjust(struct CharacterModelMenu *menu, int field, u32 buttons)
{
	const u32 held = GAMEPADS->gamepad[0].buttonsHeldCurrFrame;
	struct VehExhaustProfile *profile = &menu->exhausts;
	if (field == EXHAUST_OUTLET)
	{
		FullScreenMenu_OptionAdjust(&menu->outlet, buttons, held, 0, profile->count - 1, 1);
		return;
	}
	if (field == EXHAUST_COUNT)
	{
		int count = profile->count;
		if (!FullScreenMenu_OptionAdjust(&count, buttons, held, 0, VEH_EXHAUST_MAX, 1)) { return; }
		profile->count = (uint8_t)count;
		if (menu->outlet >= count) { menu->outlet = count ? count - 1 : 0; }
	}
	else
	{
		struct VehExhaustOutlet *outlet = &profile->outlets[menu->outlet];
		int16_t *values[] = {&outlet->x, &outlet->y, &outlet->z, &outlet->pitch, &outlet->yaw};
		const int limit = field >= EXHAUST_PITCH ? VEH_EXHAUST_ANGLE_LIMIT : VEH_EXHAUST_POSITION_LIMIT;
		int value = *values[field - EXHAUST_X];
		if (!FullScreenMenu_OptionAdjust(&value, buttons, held, -limit, limit, 1)) { return; }
		*values[field - EXHAUST_X] = (int16_t)value;
	}
	profile->configured = true;
	menu->message = NULL;
	VehExhaust_Prepare(&menu->layout, profile);
}

static int CharacterExhaust_Update(struct CharacterModelMenu *menu, const struct NativeCharacterMetadata *entry,
                                   u32 buttons, const struct CharacterModelMenuSave *save)
{
	int field = CharacterExhaust_Field(menu, menu->row);
	if (field < EXHAUST_RESET) { CharacterExhaust_Adjust(menu, field, buttons); }
	else if (FullScreenMenu_Confirm(buttons))
	{
		if (field == EXHAUST_RESET)
		{
			CharacterExhaust_Load(menu, &(struct VehExhaustProfile){0});
			return 1;
		}
		struct NativeCharacterMetadata edited = *entry;
		edited.exhausts = menu->exhausts.configured ? menu->exhausts : (struct VehExhaustProfile){0};
		if (save->exhausts(&edited))
		{
			MM_CharacterModels_Close(menu);
			return 0;
		}
		menu->message = LANG_GetString(LNG_EXPANDED_CHARACTERS_SAVE_FAILED);
		OtherFX_Play(2, 1);
	}
	return 1;
}

static void CharacterExhaust_DrawRow(const struct CharacterModelMenu *menu, int row, int y, u32 *ot)
{
	const int field = CharacterExhaust_Field(menu, row);
	static const int labels[] = {
	    LNG_EXPANDED_CHARACTERS_EXHAUST_COUNT, LNG_EXPANDED_CHARACTERS_EXHAUST_OUTLET, 0, 0, 0,
	    LNG_EXPANDED_CHARACTERS_EXHAUST_PITCH, LNG_EXPANDED_CHARACTERS_EXHAUST_YAW,
	    LNG_EXPANDED_RESTORE_DEFAULTS, LNG_EXPANDED_CONFIRM};
	static const char *axes[] = {"X", "Y", "Z"};
	const char *label = field >= EXHAUST_X && field <= EXHAUST_Z ? axes[field - EXHAUST_X] : LANG_GetString(labels[field]);
	FullScreenMenu_DrawRowLabel(label, y, ot);
	if (field >= EXHAUST_RESET) { return; }
	const struct VehExhaustOutlet *outlet = &menu->exhausts.outlets[menu->outlet];
	const int values[] = {menu->exhausts.count, menu->outlet + 1, outlet->x, outlet->y, outlet->z, outlet->pitch, outlet->yaw};
	char text[16];
	snprintf(text, sizeof(text), "%d", values[field]);
	ContentMenu_DrawValue(text, y, ot);
}
#endif
