#include <common.h>
#include "RB_ChaosControls.h"
#include "RB_ChaosRuntime.h"
#include "RB_ChaosGhost.h"

enum
{
	CHAOS_BUTTERFINGERS_DELAY_MS = 500,
	CHAOS_STICK_CENTER = 0x80,
	CHAOS_STICK_RANGE = 0x80,
	CHAOS_WOBBLE_RANGE_NUMERATOR = 3,
	CHAOS_WOBBLE_RANGE_DENOMINATOR = 4,
	CHAOS_ANALOG_ACTION_DEAD_ZONE = 0x30,
};

static const u32 s_chaosControlButtons[CHAOS_CONTROL_COUNT] = {
	BTN_SQUARE_one, BTN_CIRCLE, BTN_L1, BTN_R1,
};

static const u32 s_chaosControlMask = BTN_SQUARE_one | BTN_CIRCLE | BTN_L1 | BTN_R1;

static u32 Chaos_AnalogActions(const struct GamepadBuffer *pad)
{
	u32 actions = 0;
	if (pad->stickRY > CHAOS_STICK_CENTER + CHAOS_ANALOG_ACTION_DEAD_ZONE ||
	    pad->stickLY > CHAOS_STICK_CENTER + CHAOS_ANALOG_ACTION_DEAD_ZONE)
	{
		actions |= BTN_SQUARE_one;
	}
	return actions;
}

// All input effects target humans. Share one scan between axis updates,
// held-item timing and input reads until the pool changes.
static const struct ChaosPlayerRuntime *Chaos_InputPool(const struct Driver *driver)
{
	struct ChaosPlayerRuntime *pool = Chaos_HumanPoolForDriver(driver);
	if (pool == NULL || pool->input.valid)
	{
		return pool;
	}

	struct ChaosInputEffects input = {.valid = true, .wobbleIndex = -1};
	for (int i = 0; i < pool->numActive; i++)
	{
		const ChaosEffectId effect = pool->active[i].effect;
		input.remap |= effect == CHAOS_EFFECT_WHO_BOUND_THIS;
		input.mirror |= effect == CHAOS_EFFECT_MIRROR_MIRROR;
		input.sabotage |= effect == CHAOS_EFFECT_SABOTAGE;
		input.butterfingers |= effect == CHAOS_EFFECT_BUTTERFINGERS;
		if (effect == CHAOS_EFFECT_TOTALLY_SOBER)
		{
			input.wobbleIndex = i;
		}
	}
	pool->input = input;
	return pool;
}

void Chaos_UpdateControlAxes(void)
{
	for (int i = 0; i < (int)len(sdata->chaosRuntime.controls); i++)
	{
		const struct ChaosPlayerRuntime *pool = Chaos_InputPool(sdata->gGT->drivers[i]);
		if (pool != NULL && pool->input.remap)
		{
			struct ChaosControlShuffle *controls = &sdata->chaosRuntime.controls[i];
			controls->analogPrev = controls->analogHeld;
			controls->analogHeld = Chaos_AnalogActions(&GAMEPADS->gamepad[i]);
		}
	}
}

void Chaos_ShuffleControls(struct ChaosControlShuffle *controls, const struct GamepadBuffer *pad)
{
	bool changed;
	do
	{
		for (int i = 0; i < CHAOS_CONTROL_COUNT; i++)
		{
			controls->destination[i] = i;
		}
		for (int i = CHAOS_CONTROL_COUNT - 1; i > 0; i--)
		{
			const int other = ChaosEffect_NextRandom(&sdata->chaosRng) % (i + 1);
			const u8 saved = controls->destination[i];
			controls->destination[i] = controls->destination[other];
			controls->destination[other] = saved;
		}
		changed = false;
		for (int i = 0; i < CHAOS_CONTROL_COUNT; i++)
		{
			changed |= controls->destination[i] != i;
		}
	} while (!changed);
	controls->analogHeld = Chaos_AnalogActions(pad);
	controls->analogPrev = controls->analogHeld;
}

static u32 Chaos_RemapButtons(const struct ChaosControlShuffle *controls, u32 buttons)
{
	u32 remapped = buttons & ~s_chaosControlMask;
	for (int i = 0; i < CHAOS_CONTROL_COUNT; i++)
	{
		if ((buttons & s_chaosControlButtons[i]) != 0)
		{
			remapped |= s_chaosControlButtons[controls->destination[i]];
		}
	}
	return remapped;
}

static void Chaos_RemapControls(const struct ChaosControlShuffle *controls, struct GamepadBuffer *pad)
{
	const u32 mask = s_chaosControlMask;
	const u32 held = pad->buttonsHeldCurrFrame | controls->analogHeld;
	const u32 previous = pad->buttonsHeldPrevFrame | controls->analogPrev;
	pad->buttonsHeldCurrFrame = Chaos_RemapButtons(controls, held);
	pad->buttonsHeldPrevFrame = Chaos_RemapButtons(controls, previous);
	pad->buttonsTapped = Chaos_RemapButtons(controls, (pad->buttonsTapped & ~mask) | (held & ~previous & mask));
	pad->buttonsReleased = Chaos_RemapButtons(controls, (pad->buttonsReleased & ~mask) | (previous & ~held & mask));
	// Only the reverse half of the right stick is shuffled; the throttle half stays live.
	if (pad->stickRY > CHAOS_STICK_CENTER)
	{
		pad->stickRY = CHAOS_STICK_CENTER;
	}
	if (pad->stickLY > CHAOS_STICK_CENTER)
	{
		pad->stickLY = CHAOS_STICK_CENTER;
	}
}

static int Chaos_InvertSteering(const struct GamepadBuffer *pad)
{
	const int center = pad->rwd != NULL ? pad->rwd->gamepadCenter : CHAOS_STICK_CENTER;
	// Keep 256 signed when mirroring the local input.
	return 2 * center - pad->stickLX;
}

static void Chaos_DisableBraking(struct GamepadBuffer *pad)
{
	pad->buttonsHeldCurrFrame &= ~BTN_SQUARE_one;
	if (pad->stickRY > CHAOS_STICK_CENTER)
	{
		pad->stickRY = CHAOS_STICK_CENTER;
	}
	if (pad->stickLY > CHAOS_STICK_CENTER)
	{
		pad->stickLY = CHAOS_STICK_CENTER;
	}
}

static int Chaos_WobbleSteering(const struct ChaosActivation *entry, const struct GamepadBuffer *pad)
{
	const int center = pad->rwd != NULL ? pad->rwd->gamepadCenter : CHAOS_STICK_CENTER;
	const int range = pad->rwd != NULL ? pad->rwd->range : CHAOS_STICK_RANGE;
	if (range <= 0)
	{
		return pad->stickLX;
	}
	const int amplitude = range * CHAOS_WOBBLE_RANGE_NUMERATOR / CHAOS_WOBBLE_RANGE_DENOMINATOR;
	const u32 angle = (entry->elapsedMS % CHAOS_WOBBLE_PERIOD_MS) * ANG_TWO_PI / CHAOS_WOBBLE_PERIOD_MS;
	int steering = pad->stickLX + MATH_Sin(angle) * amplitude / FP(1.0);
	if (steering < center - range)
	{
		steering = center - range;
	}
	else if (steering > center + range)
	{
		steering = center + range;
	}
	return steering;
}

static bool Chaos_IsButterfingersArmed(const struct Driver *driver, const struct ChaosPlayerRuntime *pool)
{
	return pool != NULL && pool->input.butterfingers &&
	       driver->heldItemID != HELD_ITEM_NONE && driver->heldItemID != HELD_ITEM_ROULETTE &&
	       driver->itemRollTimer == 0 && driver->noItemTimer == 0;
}

void Chaos_UpdateButterfingers(struct GameTracker *gGT)
{
	for (int player = 0; player < (int)len(sdata->chaosRuntime.heldItemMS); player++)
	{
		const struct Driver *driver = gGT->drivers[player];
		s16 *heldMS = &sdata->chaosRuntime.heldItemMS[player];
		if (!Chaos_IsButterfingersArmed(driver, Chaos_InputPool(driver)))
		{
			*heldMS = 0;
		}
		else if (*heldMS < CHAOS_BUTTERFINGERS_DELAY_MS &&
		    (driver->instSelf == NULL || !Chaos_ShouldFreezeThread(driver->instSelf->thread)))
		{
			*heldMS += gGT->elapsedTimeMS;
		}
	}
}

void Chaos_ApplyInputRules(const struct Driver *driver, struct GamepadBuffer *pad)
{
	if (!Chaos_RulesApply(sdata->gGT))
	{
		return;
	}
	const struct ChaosPlayerRuntime *pool = Chaos_InputPool(driver);
	if (pool != NULL)
	{
		const struct ChaosInputEffects *input = &pool->input;
		// Remap physical controls before filtering the resulting gameplay actions.
		if (input->remap)
		{
			Chaos_RemapControls(&sdata->chaosRuntime.controls[driver->driverID], pad);
		}
		if (input->mirror || sdata->chaosRuntime.alwaysOn[CHAOS_EFFECT_MIRROR_MIRROR])
		{
			pad->stickLX = Chaos_InvertSteering(pad);
		}
		if (input->wobbleIndex >= 0)
		{
			pad->stickLX = Chaos_WobbleSteering(&pool->active[input->wobbleIndex], pad);
		}
		if (input->sabotage)
		{
			Chaos_DisableBraking(pad);
		}
		if (Chaos_IsButterfingersArmed(driver, pool) &&
		    sdata->chaosRuntime.heldItemMS[driver->driverID] >= CHAOS_BUTTERFINGERS_DELAY_MS)
		{
			pad->buttonsTapped |= BTN_CIRCLE;
		}
	}
	if (Chaos_IsGhost(driver))
	{
		// A ghost cannot attack; the press is dropped before it spends the item.
		pad->buttonsTapped &= ~BTN_CIRCLE;
	}
}

