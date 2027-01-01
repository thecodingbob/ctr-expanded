#include <common.h>
#include <chaos/chaos_event.h>
#include <game/custom-characters/character_skins.h>
#include "MM_ChaosTestRace.h"
#include "../menu-helpers/MM_FullScreenMenu.c"

_Static_assert(LNG_EXPANDED_CHAOS_EFFECT_DIRECTORS_CUT - LNG_EXPANDED_CHAOS_EFFECT_BASE + 1 == CHAOS_EFFECT_COUNT,
               "Chaos effect text IDs must match effect IDs");

// Shared settings: editable during creation/session setup, read-only from pause.
// Page changes draw immediately; leaving the screen happens after drawing.
static void MM_MenuProc_ChaosConfig(struct RectMenu *menu);

enum
{
	CHAOS_DURATION_MIN_SECONDS = 5,
	CHAOS_DURATION_MAX_SECONDS = 60,
	CHAOS_DURATION_STEP_SECONDS = 5,
	CHAOS_INTERVAL_MIN_SECONDS = 5,
	CHAOS_INTERVAL_MAX_SECONDS = 120,
	CHAOS_INTERVAL_STEP_SECONDS = 5,
	CHAOS_COOLDOWN_MAX_SECONDS = 120,
	CHAOS_COOLDOWN_STEP_SECONDS = 5,
};

CTR_STATIC_ASSERT(CHAOS_DURATION_MAX_SECONDS <= UINT8_MAX && CHAOS_INTERVAL_MAX_SECONDS <= UINT8_MAX);

static const int s_chaosTriggerNames[CHAOS_TRIGGER_COUNT] = {
	[CHAOS_TRIGGER_RANDOM] = LNG_EXPANDED_RANDOM,
	[CHAOS_TRIGGER_PICKUP] = LNG_EXPANDED_PICKUP,
	[CHAOS_TRIGGER_INTERVAL] = LNG_EXPANDED_INTERVAL,
	[CHAOS_TRIGGER_EXTERNAL] = LNG_EXPANDED_EXTERNAL,
	[CHAOS_TRIGGER_NONE] = LNG_EXPANDED_NONE,
};

static const int s_chaosDistributionNames[CHAOS_DISTRIBUTION_COUNT] = {
	[CHAOS_DISTRIBUTION_SHARED] = LNG_EXPANDED_CHAOS_SHARED,
	[CHAOS_DISTRIBUTION_PER_PLAYER] = LNG_EXPANDED_CHAOS_PER_PLAYER,
};

static bool Chaos_TriggerIsTimed(int trigger)
{
	return trigger == CHAOS_TRIGGER_RANDOM || trigger == CHAOS_TRIGGER_INTERVAL || trigger == CHAOS_TRIGGER_EXTERNAL;
}

static int Chaos_MenuPlayerCount(void)
{
	const struct GameTracker *tracker = sdata->gGT;
	const bool readOnly = sdata->chaosMenu.returnMenu != NULL;
	int players = readOnly ? tracker->numPlyrCurrGame : tracker->numPlyrNextGame;
	if (readOnly && (tracker->gameMode1 & (ADVENTURE_MODE | ADVENTURE_ARENA)) == (ADVENTURE_MODE | ADVENTURE_ARENA))
	{
		// The hub has one kart even when the saved Adventure races have two players.
		players = sdata->advMultiplayer.numPlayers;
	}
	return players < CHAOS_MAX_HUMAN_PLAYERS ? players : CHAOS_MAX_HUMAN_PLAYERS;
}

static bool Chaos_HasDistributionChoice(void)
{
	return Chaos_MenuPlayerCount() > 1;
}

static bool Chaos_SettingsArePersonal(void)
{
	return Chaos_HasDistributionChoice() &&
	       sdata->chaosSettings.distribution == CHAOS_DISTRIBUTION_PER_PLAYER;
}

static bool Chaos_TriggerAvailable(int trigger)
{
	return trigger != CHAOS_TRIGGER_EXTERNAL || !Chaos_SettingsArePersonal();
}

static const struct FullScreenMenu_Row s_chaosSettings[CHAOS_SETTING_COUNT] = {
	[CHAOS_SETTING_DURATION] = {
		.kind = FULLSCREEN_ROW_STEP,
		.min = CHAOS_DURATION_MIN_SECONDS, .max = CHAOS_DURATION_MAX_SECONDS,
		.step = CHAOS_DURATION_STEP_SECONDS, .suffix = "s"},
	[CHAOS_SETTING_TRIGGER] = {
		.kind = FULLSCREEN_ROW_CHOICE, .numChoices = CHAOS_TRIGGER_COUNT, .choiceLabels = s_chaosTriggerNames},
	[CHAOS_SETTING_INTERVAL] = {
		.kind = FULLSCREEN_ROW_STEP,
		.min = CHAOS_INTERVAL_MIN_SECONDS, .max = CHAOS_INTERVAL_MAX_SECONDS,
		.step = CHAOS_INTERVAL_STEP_SECONDS, .suffix = "s"},
	[CHAOS_SETTING_COOLDOWN] = {
		.kind = FULLSCREEN_ROW_STEP,
		.min = 0, .max = CHAOS_COOLDOWN_MAX_SECONDS,
		.step = CHAOS_COOLDOWN_STEP_SECONDS, .suffix = "s"},
	[CHAOS_SETTING_DISTRIBUTION] = {
		.kind = FULLSCREEN_ROW_CHOICE, .numChoices = CHAOS_DISTRIBUTION_COUNT, .choiceLabels = s_chaosDistributionNames},
	[CHAOS_SETTING_PLAYERS] = {.kind = FULLSCREEN_ROW_ACTION},
	[CHAOS_SETTING_EFFECTS] = {.kind = FULLSCREEN_ROW_ACTION},
	[CHAOS_SETTING_ALWAYS_ON] = {.kind = FULLSCREEN_ROW_ACTION},
	[CHAOS_SETTING_CONFIRM] = {.kind = FULLSCREEN_ROW_ACTION},
};

static const int s_chaosSettingLabels[CHAOS_SETTING_COUNT] = {
	[CHAOS_SETTING_DURATION] = LNG_EXPANDED_DURATION,
	[CHAOS_SETTING_TRIGGER] = LNG_EXPANDED_TRIGGER,
	[CHAOS_SETTING_DISTRIBUTION] = LNG_EXPANDED_CHAOS_DISTRIBUTION,
	[CHAOS_SETTING_PLAYERS] = LNG_PLAYERS,
	[CHAOS_SETTING_INTERVAL] = LNG_EXPANDED_INTERVAL,
	[CHAOS_SETTING_COOLDOWN] = LNG_EXPANDED_CHAOS_COOLDOWN,
	[CHAOS_SETTING_EFFECTS] = LNG_EXPANDED_EFFECTS,
	[CHAOS_SETTING_ALWAYS_ON] = LNG_EXPANDED_CHAOS_ALWAYS_ON,
	[CHAOS_SETTING_CONFIRM] = LNG_EXPANDED_CONFIRM,
};

static const int s_chaosPageTitles[CHAOS_PAGE_COUNT] = {
	[CHAOS_PAGE_SETTINGS] = LNG_EXPANDED_CHAOS_SETUP_TITLE,
	[CHAOS_PAGE_EFFECTS] = LNG_EXPANDED_CHAOS_EFFECTS_TITLE,
	[CHAOS_PAGE_PLAYERS] = LNG_PLAYERS,
	[CHAOS_PAGE_ALWAYS_ON] = LNG_EXPANDED_CHAOS_ALWAYS_ON,
};

static const int s_chaosReadOnlyPageTitles[CHAOS_PAGE_COUNT] = {
	[CHAOS_PAGE_SETTINGS] = LNG_EXPANDED_CHAOS_RULES,
	[CHAOS_PAGE_EFFECTS] = LNG_EXPANDED_ACTIVE_EFFECTS,
	[CHAOS_PAGE_PLAYERS] = LNG_PLAYERS,
	[CHAOS_PAGE_ALWAYS_ON] = LNG_EXPANDED_CHAOS_ALWAYS_ON,
};

static void Chaos_RefreshEffectRows(void)
{
	struct ChaosMenuState *state = &sdata->chaosMenu;
	state->selectedAlwaysOn = 0;
	for (int row = 0; row < state->numAlwaysOn; row++)
	{
		const ChaosEffectId effect = state->visibleAlwaysOn[row];
		if (sdata->chaosSettings.alwaysOn[effect])
		{
			state->selectedAlwaysOn++;
		}
	}

	state->selectedEffects = 0;
	int visible = 0;
	for (int row = 0; row < state->numEffects; row++)
	{
		const ChaosEffectId effect = state->visibleEffects[row];
		if (!sdata->chaosSettings.blockedByAlwaysOn[effect])
		{
			state->selectedEffects += sdata->chaosSettings.effects[effect];
			if (state->returnMenu != NULL)
			{
				state->visibleEffects[visible++] = effect;
			}
		}
	}
	if (state->returnMenu != NULL)
	{
		state->numEffects = visible;
	}
}

// The pause view names Always On only when something is on.
static bool Chaos_ShowsAlwaysOn(void)
{
	return sdata->chaosMenu.returnMenu == NULL || sdata->chaosMenu.selectedAlwaysOn > 0;
}

// Without a trigger nothing starts, so the rules about starting effects mean nothing.
static bool Chaos_SettingNeedsTrigger(int setting)
{
	return setting == CHAOS_SETTING_DURATION || setting == CHAOS_SETTING_INTERVAL ||
	       setting == CHAOS_SETTING_COOLDOWN || setting == CHAOS_SETTING_EFFECTS;
}

static void Chaos_BuildSettingRows(void)
{
	struct ChaosMenuState *state = &sdata->chaosMenu;
	const struct ChaosSettings *settings = &sdata->chaosSettings;
	state->numSettings = 0;

	for (int setting = 0; setting < CHAOS_SETTING_COUNT; setting++)
	{
		if ((setting == CHAOS_SETTING_DISTRIBUTION || setting == CHAOS_SETTING_PLAYERS) && !Chaos_HasDistributionChoice())
		{
			continue;
		}
		if (setting == CHAOS_SETTING_CONFIRM && state->returnMenu != NULL)
		{
			continue;
		}
		if (setting == CHAOS_SETTING_INTERVAL && !Chaos_TriggerIsTimed(settings->trigger))
		{
			continue;
		}
		if (settings->trigger == CHAOS_TRIGGER_NONE && Chaos_SettingNeedsTrigger(setting))
		{
			continue;
		}
		if (setting == CHAOS_SETTING_ALWAYS_ON)
		{
			if (!Chaos_ShowsAlwaysOn())
			{
				continue;
			}
			state->alwaysOnRow = state->numSettings;
		}
		if (setting == CHAOS_SETTING_EFFECTS)
		{
			state->effectsRow = state->numSettings;
		}
		if (setting == CHAOS_SETTING_PLAYERS)
		{
			state->playersRow = state->numSettings;
		}
		state->visibleSettings[state->numSettings++] = (enum ChaosSetting)setting;
	}
}

// The row a setting is on, or 0 when it is hidden.
static int Chaos_RowForSetting(enum ChaosSetting setting)
{
	const struct ChaosMenuState *state = &sdata->chaosMenu;
	for (int row = 0; row < state->numSettings; row++)
	{
		if (state->visibleSettings[row] == setting)
		{
			return row;
		}
	}
	return 0;
}

// Where each editable setting is stored. The rows work on ints; these read and write the
// field with its stored width.
#define CHAOS_FIELD(member) {offsetof(struct ChaosSettings, member), sizeof(((struct ChaosSettings *)0)->member)}

static const struct
{
	size_t offset;
	size_t size;
} s_chaosFields[CHAOS_SETTING_COUNT] = {
	[CHAOS_SETTING_DURATION] = CHAOS_FIELD(durationSeconds),
	[CHAOS_SETTING_TRIGGER] = CHAOS_FIELD(trigger),
	[CHAOS_SETTING_INTERVAL] = CHAOS_FIELD(triggerIntervalSeconds),
	[CHAOS_SETTING_COOLDOWN] = CHAOS_FIELD(cooldownSeconds),
	[CHAOS_SETTING_DISTRIBUTION] = CHAOS_FIELD(distribution),
};

static int Chaos_SettingValue(enum ChaosSetting setting)
{
	const void *field = (const u8 *)&sdata->chaosSettings + s_chaosFields[setting].offset;

	switch (s_chaosFields[setting].size)
	{
	case sizeof(u8):
		return *(const u8 *)field;
	case sizeof(u16):
		return *(const u16 *)field;
	default:
		return 0;
	}
}

// Shared row operations work on ints; commit only the changed field with its stored type.
static void Chaos_CommitSetting(enum ChaosSetting setting, int value, int direction)
{
	struct ChaosSettings *settings = &sdata->chaosSettings;
	void *field = (u8 *)settings + s_chaosFields[setting].offset;

	if (setting == CHAOS_SETTING_TRIGGER)
	{
		for (int skipped = 0; !Chaos_TriggerAvailable(value); skipped++)
		{
			if (skipped == CHAOS_TRIGGER_COUNT - 1)
			{
				return;
			}
			value = FullScreenMenu_CycleChoice(value, CHAOS_TRIGGER_COUNT, direction);
		}
	}

	if (s_chaosFields[setting].size == sizeof(u8))
	{
		*(u8 *)field = (u8)value;
	}
	else
	{
		*(u16 *)field = (u16)value;
	}

	// A personal setup cannot keep the external trigger, which has no personal provider yet.
	if (setting == CHAOS_SETTING_DISTRIBUTION && !Chaos_TriggerAvailable(settings->trigger))
	{
		settings->trigger = CHAOS_TRIGGER_INTERVAL;
	}

	// The trigger decides which rows exist.
	Chaos_BuildSettingRows();
}

// What the confirm button does to a setting.
static void Chaos_ActivateSetting(enum ChaosSetting setting)
{
	int value = Chaos_SettingValue(setting);

	if (FullScreenMenu_RowChange(&s_chaosSettings[setting], &value, 1))
	{
		Chaos_CommitSetting(setting, value, 1);
	}
}

// What the directions do to a setting.
static void Chaos_AdjustSetting(enum ChaosSetting setting, u32 tapped, u32 held)
{
	int value = Chaos_SettingValue(setting);

	if (FullScreenMenu_RowAdjust(&s_chaosSettings[setting], &value, tapped, held))
	{
		Chaos_CommitSetting(setting, value, FullScreenMenu_ChoiceDirection(tapped));
	}
}

// The effects that fit the event; the read-only view keeps only the enabled ones.
// Nothing this menu edits changes either while it is open.
static void Chaos_BuildEffectRows(void)
{
	struct ChaosMenuState *state = &sdata->chaosMenu;
	const struct GameTracker *tracker = sdata->gGT;
	const int players = Chaos_MenuPlayerCount();
	// An Adventure file spans every event type, not just the current hub/race.
	const int mode = (tracker->gameMode1 & ADVENTURE_MODE) != 0
	                     ? ADVENTURE_MODE : tracker->gameMode1 & ~MAIN_MENU;
	const int bots = LOAD_PredictRaceFieldSize(mode, tracker->cup.cupID, players) - players;
	const int characters = CustomCharacter_RosterCount();
	state->numEffects = 0;
	state->numAlwaysOn = 0;

	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		const ChaosEffectId effect = (ChaosEffectId)id;
		if (!ChaosEvent_EffectFits(effect, mode, players, bots, characters))
		{
			continue;
		}
		if (state->returnMenu == NULL || sdata->chaosSettings.effects[id])
		{
			state->visibleEffects[state->numEffects++] = effect;
		}
		if (ChaosEffect_CanStayOn(effect) && (state->returnMenu == NULL || sdata->chaosSettings.alwaysOn[id]))
		{
			state->visibleAlwaysOn[state->numAlwaysOn++] = effect;
		}
	}
}

static void Chaos_OnEnter(struct RectMenu *returnMenu, bool sessionSetup)
{
	if (returnMenu == NULL && sdata->gGT->numPlyrNextGame == 1)
	{
		sdata->chaosSettings.distribution = CHAOS_DISTRIBUTION_SHARED;
		sdata->chaosSettings.disabledPlayers[0] = false;
	}
	sdata->chaosMenu = (struct ChaosMenuState){
		.menu = FullScreenMenu_Create(MM_MenuProc_ChaosConfig),
		.page = CHAOS_PAGE_SETTINGS,
		.returnMenu = returnMenu,
		.sessionSetup = sessionSetup,
	};
	FullScreenMenu_SetShadedFrame(returnMenu == NULL);
	Chaos_BuildEffectRows();
	Chaos_RefreshEffectRows();
	Chaos_BuildSettingRows();
}

static bool Chaos_CanConfirm(void)
{
	if (Chaos_HasDistributionChoice())
	{
		bool anyEnabled = false;
		for (int player = 0; player < Chaos_MenuPlayerCount(); player++)
		{
			anyEnabled |= !sdata->chaosSettings.disabledPlayers[player];
		}
		if (!anyEnabled)
		{
			return false;
		}
	}
	if (!Chaos_TriggerAvailable(sdata->chaosSettings.trigger))
	{
		return false;
	}
	return sdata->chaosMenu.selectedAlwaysOn > 0 ||
	       (sdata->chaosSettings.trigger != CHAOS_TRIGGER_NONE && sdata->chaosMenu.selectedEffects > 0);
}

bool MM_ChaosConfig_CanConfirm(void)
{
	return Chaos_CanConfirm();
}

void MM_ChaosConfig_OnEnter(void)
{
	Chaos_OnEnter(NULL, false);
}

void MM_ChaosConfig_OpenSession(void)
{
	Chaos_OnEnter(NULL, true);
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = &sdata->chaosMenu.menu;
}

void MM_ChaosConfig_OpenReadOnly(struct RectMenu *returnMenu)
{
	Chaos_OnEnter(returnMenu, false);
	RECTMENU_ClearInput();
	sdata->ptrDesiredMenu = &sdata->chaosMenu.menu;
}

static ChaosEffectId Chaos_EffectForRow(int row)
{
	return row >= 0 && row < sdata->chaosMenu.numEffects ? sdata->chaosMenu.visibleEffects[row] : CHAOS_EFFECT_NONE;
}

static ChaosEffectId Chaos_AlwaysOnForRow(int row)
{
	return row >= 0 && row < sdata->chaosMenu.numAlwaysOn ? sdata->chaosMenu.visibleAlwaysOn[row] : CHAOS_EFFECT_NONE;
}

// Turning an effect on turns off the ones it cannot run with.
static void Chaos_SetAlwaysOn(ChaosEffectId effect, bool on)
{
	bool *alwaysOn = sdata->chaosSettings.alwaysOn;
	if (effect == CHAOS_EFFECT_NONE)
	{
		return;
	}
	for (int id = 0; on && id < CHAOS_EFFECT_COUNT; id++)
	{
		if (ChaosEffect_Replaces(effect, (ChaosEffectId)id) || ChaosEffect_Replaces((ChaosEffectId)id, effect))
		{
			alwaysOn[id] = false;
		}
	}
	alwaysOn[effect] = on;
	ChaosEffect_BuildExclusions(alwaysOn, sdata->chaosSettings.blockedByAlwaysOn);
	Chaos_RefreshEffectRows();
}

// The list pages have one on/off entry per row; their values are read and written through
// these two.
static const struct FullScreenMenu_Row s_chaosToggleRow = {.kind = FULLSCREEN_ROW_TOGGLE};

static int Chaos_ListValue(enum ChaosPage page, int row)
{
	const struct ChaosSettings *settings = &sdata->chaosSettings;

	if (page == CHAOS_PAGE_PLAYERS)
	{
		return !settings->disabledPlayers[row];
	}

	if (page == CHAOS_PAGE_ALWAYS_ON)
	{
		return ChaosEffect_IsEnabled(settings->alwaysOn, Chaos_AlwaysOnForRow(row));
	}

	return ChaosEffect_IsEnabled(settings->effects, Chaos_EffectForRow(row));
}

static void Chaos_CommitListValue(enum ChaosPage page, int row, int value)
{
	struct ChaosSettings *settings = &sdata->chaosSettings;

	if (page == CHAOS_PAGE_PLAYERS)
	{
		settings->disabledPlayers[row] = value == 0;
		return;
	}

	if (page == CHAOS_PAGE_ALWAYS_ON)
	{
		Chaos_SetAlwaysOn(Chaos_AlwaysOnForRow(row), value != 0);
		return;
	}

	const ChaosEffectId effect = Chaos_EffectForRow(row);

	if ((value != 0) != ChaosEffect_IsEnabled(settings->effects, effect))
	{
		ChaosEffect_Toggle(settings->effects, &settings->enabledCount, effect);
		sdata->chaosMenu.selectedEffects += value ? 1 : -1;
	}
}

static void Chaos_ToggleListEntry(enum ChaosPage page, int row)
{
	int value = Chaos_ListValue(page, row);

	if (FullScreenMenu_RowChange(&s_chaosToggleRow, &value, 1))
	{
		Chaos_CommitListValue(page, row, value);
	}
}

static void Chaos_DrawRow(const void *context, int row, int y, bool selected, uint32_t *ot)
{
	(void)context;
	(void)selected;
	if (sdata->chaosMenu.page == CHAOS_PAGE_PLAYERS)
	{
		FullScreenMenu_DrawRowLabel(LANG_GetString(LNG_PLAYER_1 + row), y, ot);
		FullScreenMenu_DrawRowValue(&s_chaosToggleRow, Chaos_ListValue(CHAOS_PAGE_PLAYERS, row), y, ot);
	}
	else if (sdata->chaosMenu.page == CHAOS_PAGE_EFFECTS || sdata->chaosMenu.page == CHAOS_PAGE_ALWAYS_ON)
	{
		const enum ChaosPage page = sdata->chaosMenu.page;
		const ChaosEffectId effect = page == CHAOS_PAGE_ALWAYS_ON ? Chaos_AlwaysOnForRow(row) : Chaos_EffectForRow(row);
		const bool enabled = page != CHAOS_PAGE_EFFECTS || !sdata->chaosSettings.blockedByAlwaysOn[effect];
		FullScreenMenu_DrawRowLabelEnabled(LANG_GetString(LNG_EXPANDED_CHAOS_EFFECT_BASE + effect), enabled, y, ot);
		if (enabled && sdata->chaosMenu.returnMenu == NULL)
		{
			FullScreenMenu_DrawRowValue(&s_chaosToggleRow, Chaos_ListValue(page, row), y, ot);
		}
	}
	else
	{
		const enum ChaosSetting setting = sdata->chaosMenu.visibleSettings[row];
		const char *label = LANG_GetString(setting == CHAOS_SETTING_EFFECTS && sdata->chaosMenu.returnMenu != NULL
		                                       ? LNG_EXPANDED_ACTIVE_EFFECTS : s_chaosSettingLabels[setting]);
		FullScreenMenu_DrawRowLabelEnabled(label, setting != CHAOS_SETTING_CONFIRM || Chaos_CanConfirm(), y, ot);
		if (setting == CHAOS_SETTING_ALWAYS_ON)
		{
			const int count = sdata->chaosMenu.selectedAlwaysOn;
			if (count > 0)
			{
				FullScreenMenu_DrawValueWithSuffix(count, "", y, ot);
			}
			else
			{
				FullScreenMenu_DrawValueText(LANG_GetString(LNG_EXPANDED_NONE), y, ot);
			}
			return;
		}
		FullScreenMenu_DrawRowValue(&s_chaosSettings[setting], Chaos_SettingValue(setting), y, ot);
	}
}

static int Chaos_PageRowCount(const struct ChaosMenuState *state)
{
	if (state->page == CHAOS_PAGE_PLAYERS)
	{
		return Chaos_MenuPlayerCount();
	}
	if (state->page == CHAOS_PAGE_SETTINGS)
	{
		return state->numSettings;
	}
	return state->page == CHAOS_PAGE_ALWAYS_ON ? state->numAlwaysOn : state->numEffects;
}

// What Confirm does on the selected row: flip a list entry, open a page, finish the setup or
// move a setting on to its next value.
static void Chaos_ActivateRow(struct ChaosMenuState *state, s16 *selected, bool *finish)
{
	if (state->page != CHAOS_PAGE_SETTINGS)
	{
		Chaos_ToggleListEntry(state->page, *selected);
		return;
	}

	const enum ChaosSetting setting = state->visibleSettings[*selected];
	switch (setting)
	{
	case CHAOS_SETTING_PLAYERS:
		state->page = CHAOS_PAGE_PLAYERS;
		*selected = 0;
		break;
	case CHAOS_SETTING_EFFECTS:
		state->page = CHAOS_PAGE_EFFECTS;
		*selected = 0;
		break;
	case CHAOS_SETTING_ALWAYS_ON:
		state->page = CHAOS_PAGE_ALWAYS_ON;
		*selected = 0;
		break;
	case CHAOS_SETTING_CONFIRM:
		*finish = true;
		break;
	case CHAOS_SETTING_DURATION:
	case CHAOS_SETTING_DISTRIBUTION:
	case CHAOS_SETTING_TRIGGER:
	case CHAOS_SETTING_INTERVAL:
	case CHAOS_SETTING_COOLDOWN:
		Chaos_ActivateSetting(setting);
		*selected = (s16)Chaos_RowForSetting(setting);
		break;
	case CHAOS_SETTING_COUNT:
		break;
	}
}

// Back returns from a list page to the row that opened it. Reports whether it leaves the menu.
static bool Chaos_Back(struct ChaosMenuState *state, s16 *selected)
{
	if (state->page == CHAOS_PAGE_SETTINGS)
	{
		return true;
	}

	if (state->page == CHAOS_PAGE_PLAYERS)
	{
		*selected = (s16)state->playersRow;
	}
	else
	{
		*selected = (s16)(state->page == CHAOS_PAGE_ALWAYS_ON ? state->alwaysOnRow : state->effectsRow);
	}
	state->page = CHAOS_PAGE_SETTINGS;

	return false;
}

static void MM_MenuProc_ChaosConfig(struct RectMenu *menu)
{
	struct GameTracker *gGT = sdata->gGT;
	uint32_t *ot = gGT->backBuffer->otMem.uiOT;
	struct ChaosMenuState *state = &sdata->chaosMenu;
	const bool readOnly = state->returnMenu != NULL;
	// From pause, any player's buttons drive the viewer.
	struct GamepadBuffer anyPlayer = {.buttonsTapped = sdata->AnyPlayerTap, .buttonsHeldCurrFrame = sdata->AnyPlayerHold};
	struct GamepadBuffer *pad = readOnly ? &anyPlayer : &sdata->gGamepads->gamepad[0];
	s16 selected = menu->rowSelected;
	bool leave = false;
	bool finish = false;
	ChaosEffectId testEffect = CHAOS_EFFECT_NONE;

	FullScreenMenu_NavScroll(pad, &state->scroll[state->page], &selected, Chaos_PageRowCount(state));
	if (!readOnly && !state->sessionSetup && state->page == CHAOS_PAGE_EFFECTS && g_config.chaosQuickRace &&
	    (pad->buttonsTapped & BTN_START) != 0)
	{
		testEffect = Chaos_EffectForRow(selected);
	}
	if (!readOnly && state->page == CHAOS_PAGE_SETTINGS)
	{
		const enum ChaosSetting setting = state->visibleSettings[selected];
		Chaos_AdjustSetting(setting, (u32)pad->buttonsTapped, (u32)pad->buttonsHeldCurrFrame);
		selected = (s16)Chaos_RowForSetting(setting);
	}

	const bool effectsAction = state->page == CHAOS_PAGE_SETTINGS && state->visibleSettings[selected] == CHAOS_SETTING_EFFECTS;
	const bool alwaysOnAction = state->page == CHAOS_PAGE_SETTINGS && state->visibleSettings[selected] == CHAOS_SETTING_ALWAYS_ON;
	const bool playersAction = state->page == CHAOS_PAGE_SETTINGS && state->visibleSettings[selected] == CHAOS_SETTING_PLAYERS;
	const bool confirmDisabled = state->page == CHAOS_PAGE_SETTINGS &&
	                             state->visibleSettings[selected] == CHAOS_SETTING_CONFIRM && !Chaos_CanConfirm();
	// Left and Right also flip the entries of the list pages.
	const bool sideToggle = !readOnly && state->page != CHAOS_PAGE_SETTINGS &&
	                        (pad->buttonsTapped & (BTN_LEFT | BTN_RIGHT)) != 0;
	const bool blocked = state->page == CHAOS_PAGE_EFFECTS &&
	                     ChaosEffect_IsEnabled(sdata->chaosSettings.blockedByAlwaysOn, Chaos_EffectForRow(selected));
	if (!blocked && (sideToggle || ((pad->buttonsTapped & (BTN_CROSS | BTN_CIRCLE)) != 0 && (!readOnly || effectsAction || alwaysOnAction || playersAction) && !confirmDisabled)))
	{
		FullScreenMenu_PlayChoiceSound((u32)pad->buttonsTapped);
		Chaos_ActivateRow(state, &selected, &finish);
	}

	if ((pad->buttonsTapped & BTN_TRIANGLE) != 0)
	{
		OtherFX_Play(2, 1);
		leave = Chaos_Back(state, &selected);
	}
	if (readOnly && (pad->buttonsTapped & (BTN_START | BTN_SQUARE_one)) != 0)
	{
		OtherFX_Play(2, 1);
		leave = true;
	}

	struct FullScreenMenu_Scroll *scroll = &state->scroll[state->page];
	const int numRows = Chaos_PageRowCount(state);
	FullScreenMenu_FollowScroll(scroll, &selected, numRows);
	menu->rowSelected = selected;
	const char *title = LANG_GetString(readOnly ? s_chaosReadOnlyPageTitles[state->page] : s_chaosPageTitles[state->page]);
	FullScreenMenu_DrawScreen(title, 0, scroll, numRows, selected,
	                          Chaos_DrawRow, NULL, gGT, ot);

	if (testEffect != CHAOS_EFFECT_NONE)
	{
		MM_ChaosTestRace_Start(testEffect);
	}
	else if (finish)
	{
		if (state->sessionSetup)
		{
			MM_ChaosSession_FinishSetup(true);
		}
		else
		{
			MM_AdventureOptions_Resume();
		}
	}
	else if (leave)
	{
		if (readOnly)
		{
			RECTMENU_ClearInput();
			sdata->ptrDesiredMenu = state->returnMenu;
		}
		else if (state->sessionSetup)
		{
			MM_ChaosSession_FinishSetup(false);
		}
		else
		{
			MM_AdventureOptions_Resume();
		}
	}
}
