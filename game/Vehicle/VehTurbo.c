#include "VehTurboFlames.h"

enum
{
	TURBO_FIRE_SIZE_MIN = 4,
	TURBO_FIRE_SIZE_MAX = 8,
	TURBO_FIRE_MATRIX_SCALE_SHIFT = 3,
	TURBO_COOLDOWN_SIGN_SCALE = 0x10000,
	TURBO_ALPHA_RUMBLE_THRESHOLD = 2500,
	TURBO_RUMBLE_FRAMES = 4,
	TURBO_RUMBLE_FORCE = 4,
	TURBO_SECONDARY_MODEL_FRAME_OFFSET = 3,
	TURBO_ANIM_FRAME_COUNT = TURBO_FRAME_COUNT,
	TURBO_ANIM_FRAME_MASK = TURBO_ANIM_FRAME_COUNT - 1,
	TURBO_AUDIO_SLOT = 3,
	TURBO_AUDIO_VOLUME_BASE = 0x100,
	TURBO_AUDIO_ALPHA_SHIFT = 4,
	TURBO_AUDIO_VOLUME_MAX = 0x82,
	TURBO_AUDIO_DISTORT_STEP = 0x10,
	TURBO_AUDIO_DISTORT_MAX = 0x80,
	TURBO_AUDIO_DISTORT_INCREMENT_LIMIT = 0xc0,
	TURBO_AUDIO_SFX_ID = 0xe,
	TURBO_RESERVES_DISAPPEAR_THRESHOLD = 0x10,
	TURBO_ALPHA_FULL_MINUS_ONE = 0xfff,
	TURBO_FADE_FAST_STEP = 0x100,
	TURBO_FADE_SLOW_STEP = 0x40,
	TURBO_STOP_SFX_ID = -1,
};

// NOTE(aalhendi): Retail emits all three GTE result stores from one base; native reads the same emulated registers as ordinary C values.
#define VEH_TURBO_STORE_TRANSLATION(out) \
	do                                   \
	{                                    \
		(out)[0] = (s32)MFC2(9);         \
		(out)[1] = (s32)MFC2(10);        \
		(out)[2] = (s32)MFC2(11);        \
	} while (0)

void VehTurbo_ProcessBucket(struct Thread *turboThread)
{
	for (; turboThread; turboThread = turboThread->siblingThread)
	{
		struct Turbo *turbo = turboThread->object;
		struct Instance *kart = turbo->driver->instSelf;
		const struct VehExhaustLayout *layout = VehExhaust_Layout(turbo->driver);
		for (int i = 0; i < turbo->flameCount; i++)
		{
			if (i < VehExhaust_Count(layout))
			{
				RenderBucket_Attach(turbo->flames[i], kart, VehExhaust_Anchor(layout, i, false));
			}
		}
	}
}

static void VehTurbo_ReleaseFlames(struct Turbo *turbo, int keep)
{
	while (turbo->flameCount > keep)
	{
		INSTANCE_Death(turbo->flames[--turbo->flameCount]);
		turbo->flames[turbo->flameCount] = NULL;
	}
}

void VehTurbo_ThDestroy(struct Thread *t)
{
	struct Turbo *turboObj = t->object;
	struct Driver *d = turboObj->driver;
	d->actionsFlagSet &= ~ACTION_TURBO_ITEM;

	VehTurbo_ReleaseFlames(turboObj, 0);
}

static void VehTurbo_PoseFlame(const struct Driver *driver, struct Instance *flame, int index,
                               const struct VehExhaustLayout *layout, int size)
{
	const struct Instance *kart = driver->instSelf;
	const bool mirror = layout ? layout->poses[index].shape == VEH_FLAME_RIGHT : (index & 1) != 0;
	for (int row = 0; row < 3; row++)
	{
		for (int col = 0; col < 3; col++)
		{
			int axis = kart->matrix.m[row][col];
			if (layout)
			{
				const int16_t (*rotation)[3] = layout->poses[index].rotation;
				const s16 *basis = kart->matrix.m[row];
				axis = (basis[0] * rotation[0][col] + basis[1] * rotation[1][col] + basis[2] * rotation[2][col]) >> FRACTIONAL_BITS;
			}
			if (col == 0 && mirror) { axis = -axis; }
			flame->matrix.m[row][col] = (s16)(axis * size >> TURBO_FIRE_MATRIX_SCALE_SHIFT);
		}
	}
	VehPhysForce_ScaleMatrix(driver, &flame->matrix);
	Vec3 pos = VehExhaust_Position(layout, index, kart, false);
	MTC2(CTR_PackS16Pair(pos.x, pos.y), 0);
	MTC2(pos.z, 1);
	gte_rt();
	VEH_TURBO_STORE_TRANSLATION(flame->matrix.t);
}

static struct Model *VehTurbo_Frame(int animation, int index, const struct VehExhaustLayout *layout)
{
	int frame = (animation + index * TURBO_SECONDARY_MODEL_FRAME_OFFSET) & TURBO_ANIM_FRAME_MASK;
	if (layout && layout->poses[index].shape == VEH_FLAME_CENTER)
	{
		struct Model *center = &sdata->centeredFlames[frame].model;
		if (center->headers) { return center; }
	}
	return GAME_TRACKER->modelPtr[STATIC_TURBO_EFFECT + frame];
}

void VehTurbo_ClearPreview(struct Turbo *preview)
{
	VehTurbo_ReleaseFlames(preview, 0);
	preview->fireAnimIndex = 0;
}

// Visuals only. Preview instances have no gameplay thread or boost lifetime.
void VehTurbo_PreviewFlames(struct Turbo *preview, struct Driver *driver, const struct VehExhaustLayout *layout, int cameraID, int outlet)
{
	struct GameTracker *game = GAME_TRACKER;
	const int count = outlet == VEH_EXHAUST_ALL ? VehExhaust_Count(layout) : 1;
	VehTurbo_ReleaseFlames(preview, count);
	VehGteSetRotTransMatrix(&driver->instSelf->matrix);
	for (int i = 0; i < count; i++)
	{
		int index = outlet == VEH_EXHAUST_ALL ? i : outlet;
		struct Model *model = VehTurbo_Frame(preview->fireAnimIndex, index, layout);
		if (!model)
		{
			VehTurbo_ReleaseFlames(preview, i);
			break;
		}
		if (i == preview->flameCount)
		{
			struct Instance *inst = INSTANCE_Birth3D(model, VEH_TURBO2_NAME, NULL);
			if (!inst) { break; }
			inst->flags |= DEPTH_FADE | DRAW_BILLBOARD;
			for (int view = 0; view < game->numPlyrCurrGame; view++)
			{
				inst->idpp[view].pushBuffer = view == cameraID ? &game->pushBuffer[view] : NULL;
			}
			preview->flames[preview->flameCount++] = inst;
		}
		struct Instance *flame = preview->flames[i];
		flame->model = model;
		VehTurbo_PoseFlame(driver, flame, index, layout, TURBO_FIRE_SIZE_MAX);
	}
	preview->fireAnimIndex = (preview->fireAnimIndex + 1) & TURBO_ANIM_FRAME_MASK;
}

static void VehTurbo_UpdateFlames(struct Thread *thread)
{
	struct Turbo *turbo = thread->object;
	struct Instance *kart = turbo->driver->instSelf;
	const struct VehExhaustLayout *layout = VehExhaust_Layout(turbo->driver);
	const int count = VehExhaust_Count(layout);
	if (count != turbo->requestedFlames)
	{
		VehTurbo_ReleaseFlames(turbo, count ? count : 1);
		VehTurbo_AddFlames(thread, count);
	}
	int size = turbo->fireSize;
	if (size < TURBO_FIRE_SIZE_MIN) { size = TURBO_FIRE_SIZE_MIN; }
	if (size > TURBO_FIRE_SIZE_MAX) { size = TURBO_FIRE_SIZE_MAX; }
	VehGteSetRotTransMatrix(&kart->matrix);
	for (int i = 0; i < turbo->flameCount; i++)
	{
		struct Instance *flame = turbo->flames[i];
		const u32 surface = SPLIT_LINE | REFLECTIVE;
		flame->flags = (flame->flags & ~surface) | (kart->flags & surface);
		if (kart->flags & surface) { flame->vertSplit = kart->vertSplit; }
		if (!count || turbo->fireVisibilityCooldown) { flame->flags |= HIDE_MODEL; }
		else { flame->flags &= ~HIDE_MODEL; }
		if (count) { VehTurbo_PoseFlame(turbo->driver, flame, i, layout, size); }
		flame->model = VehTurbo_Frame(turbo->fireAnimIndex, i, count ? layout : NULL);
	}
}

void VehTurbo_ThTick(struct Thread *turboThread)
{
	struct Turbo *turbo = (struct Turbo *)turboThread->object;
	struct Driver *driver = turbo->driver;
	struct Instance *instance = turboThread->inst;
	struct Instance *instanceDriver = driver->instSelf;
	u32 *driverAudio = &driver->driverAudioPtrs[TURBO_AUDIO_SLOT];
	s16 elapsedTime;
	u8 kartState;
	// These transient bindings preserve the retail allocator
	// choices; they are unused here and keep the same C semantics.
	register u32 fireAudioDistort CTR_PSX_REGISTER("$4");
	register int fireSfxVolume CTR_PSX_REGISTER("$3");
	register u32 fireAudioDistortSource CTR_PSX_REGISTER("$2");
	register u32 fireAudioVolumeField CTR_PSX_REGISTER("$5");
	register u32 fireSfxParams CTR_PSX_REGISTER("$2");
	register u32 fireRecycleParams CTR_PSX_REGISTER("$6");
	u32 stopSfxParams;

	// NOTE(aalhendi): Retail thread ticks re-enter after ThTick_FastRET instead of returning as one-shot callbacks.
	do
	{
		if ((
		        // if not burnt
		        (driver->burnTimer == 0) &&

		        // if alpha of turbo is zero
		        ((u16)instance->alphaScale == 0)) &&


		    (instanceDriver->thread->modelIndex != DYNAMIC_GHOST))
		{
			// cut driverInst transparency in half
			instanceDriver->alphaScale = (u16)instanceDriver->alphaScale >> 1;
		}

		// decrease turbo visibility cooldown by elapsed milliseconds per frame, ~32
		elapsedTime = turbo->fireVisibilityCooldown - GAME_TRACKER->elapsedTimeMS;
		turbo->fireVisibilityCooldown = elapsedTime;

		// don't allow negatives
		if (elapsedTime * TURBO_COOLDOWN_SIGN_SCALE < 0)
		{
			turbo->fireVisibilityCooldown = 0;
		}

		VehTurbo_UpdateFlames(turboThread);

		if ((u16)instance->alphaScale < TURBO_ALPHA_RUMBLE_THRESHOLD)
		{
			// gamepad vibration
			GAMEPAD_ShockFreq(driver, TURBO_RUMBLE_FRAMES, TURBO_RUMBLE_FORCE);
		}

		turbo->fireAnimIndex++;

		// if eight or higher, back to zero
		if (turbo->fireAnimIndex >= TURBO_ANIM_FRAME_COUNT)
		{
			turbo->fireAnimIndex = 0;
		}

		if (turbo->fireDisappearCountdown > 0)
		{
			turbo->fireDisappearCountdown--;
		}

		// player of any kind
		if (instanceDriver->thread->modelIndex == DYNAMIC_PLAYER)
		{
			fireSfxVolume = TURBO_AUDIO_VOLUME_BASE;
			fireSfxVolume -= (u16)instance->alphaScale >> TURBO_AUDIO_ALPHA_SHIFT;

			if (fireSfxVolume < 0)
			{
				fireSfxVolume = 0;
			}
			else
			{
				if (TURBO_AUDIO_VOLUME_MAX < fireSfxVolume)
				{
					fireSfxVolume = TURBO_AUDIO_VOLUME_MAX;
				}
			}

			fireAudioDistortSource = (u32)turbo->fireAudioDistort;
			fireAudioDistort = fireAudioDistortSource + TURBO_AUDIO_DISTORT_STEP;

			if ((int)fireAudioDistort < 0)
			{
				fireAudioDistort = 0;
			}
			else
			{
				if ((int)fireAudioDistort > TURBO_AUDIO_DISTORT_MAX)
				{
					fireAudioDistort = TURBO_AUDIO_DISTORT_MAX;
				}
			}

			fireAudioVolumeField = fireSfxVolume << 16;
			fireAudioDistort <<= 8;
			if ((driver->actionsFlagSet & ACTION_ENGINE_ECHO) != 0)
			{
				fireSfxParams = fireAudioDistort | HOWL_SFX_ECHO_FLAG;
				fireSfxParams = fireAudioVolumeField | fireSfxParams;
			}
			else
			{
				fireSfxParams = fireAudioVolumeField | fireAudioDistort;
			}

			// driver audio
			fireRecycleParams = fireSfxParams | HOWL_SFX_LR_CENTER;
			OtherFX_RecycleNew(driverAudio, TURBO_AUDIO_SFX_ID, fireRecycleParams);

			// manipulate turbo audio distort to change sound each frame
			if (turbo->fireAudioDistort < TURBO_AUDIO_DISTORT_INCREMENT_LIMIT)
			{
				turbo->fireAudioDistort++;
			}
		}

		if (instanceDriver->thread->modelIndex != DYNAMIC_GHOST)
		{
			kartState = driver->kartState;
			if ((kartState == KS_MASK_GRABBED) || (kartState == KS_CRASHING) || (kartState == KS_WARP_PAD))
			{
				goto RestoreDriverAlpha;
			}
		}
		goto UpdateFade;

	RestoreDriverAlpha:
		instanceDriver->alphaScale = driver->alphaScaleBackup;
		goto StopTurbo;

	UpdateFade:
		if ((driver->reserves < TURBO_RESERVES_DISAPPEAR_THRESHOLD) || (turbo->fireDisappearCountdown == 0))
		{
			if (TURBO_ALPHA_FULL_MINUS_ONE < (u16)instance->alphaScale)
			{
				goto StopTurbo;
			}

			if (turbo->fireDisappearCountdown == 0)
			{
				instance->alphaScale += TURBO_FADE_FAST_STEP;
			}
			else
			{
				instance->alphaScale += TURBO_FADE_SLOW_STEP;
			}
		}
		else if (TURBO_ALPHA_FULL_MINUS_ONE < (u16)instance->alphaScale)
		{
			goto StopTurbo;
		}
		goto ContinueTurbo;

	StopTurbo:
		if (instanceDriver->thread->modelIndex == DYNAMIC_PLAYER)
		{
			stopSfxParams = HOWL_SFX_CENTER_NO_DISTORTION;
			if ((driver->actionsFlagSet & ACTION_ENGINE_ECHO) != 0)
			{
				stopSfxParams = HOWL_SFX_CENTER_NO_DISTORTION | HOWL_SFX_ECHO_FLAG;
			}

			OtherFX_RecycleNew(driverAudio, TURBO_STOP_SFX_ID, stopSfxParams);
		}
		turboThread->flags |= THREAD_FLAG_DEAD;

	ContinueTurbo:
		for (int i = 1; i < turbo->flameCount; i++)
		{
			turbo->flames[i]->alphaScale = instance->alphaScale;
		}
		ThTick_FastRET(turboThread);
		// NOTE(aalhendi): Native ticks are ordinary callbacks; the retail fast-return trampoline is a no-op there.
		return;
	} while (1);
}

#undef VEH_TURBO_STORE_TRANSLATION
