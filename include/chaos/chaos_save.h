#ifndef CTR_NATIVE_CHAOS_SAVE_H
#define CTR_NATIVE_CHAOS_SAVE_H

#include <namespace_Memcard.h>

static inline bool ChaosSave_IsSupported(const struct ChaosSettingsSaved *saved)
{
	return saved->format == CHAOS_SAVE_FORMAT_V1 || saved->format == CHAOS_SAVE_FORMAT_V2 ||
	       saved->format == CHAOS_SAVE_FORMAT_V3 || saved->format == CHAOS_SAVE_FORMAT_V4;
}

static inline bool ChaosSave_IsArmed(const struct ChaosSettingsSaved *saved)
{
	return ChaosSave_IsSupported(saved) && saved->armed != 0;
}

static inline void ChaosSave_Decode(const struct ChaosSettingsSaved *saved, struct ChaosSettings *settings)
{
	memset(settings, 0, sizeof(*settings));
	if (!ChaosSave_IsSupported(saved))
	{
		return;
	}

	const bool v4 = saved->format == CHAOS_SAVE_FORMAT_V4;
	const int triggerCount = v4 ? CHAOS_TRIGGER_COUNT : CHAOS_TRIGGER_NONE;
	settings->trigger = saved->trigger < triggerCount ? saved->trigger : CHAOS_TRIGGER_RANDOM;
	settings->armed = ChaosSave_IsArmed(saved);
	if (v4)
	{
		settings->durationSeconds = saved->timersAndPlayers.durationSeconds;
		settings->triggerIntervalSeconds = saved->timersAndPlayers.triggerIntervalSeconds;
		settings->cooldownSeconds = saved->timersAndPlayers.cooldownSeconds;
		const u8 flags = saved->timersAndPlayers.playerFlags;
		settings->distribution = (flags & CHAOS_SAVE_PERSONAL) ? CHAOS_DISTRIBUTION_PER_PLAYER : CHAOS_DISTRIBUTION_SHARED;
		for (int player = 0; player < CHAOS_MAX_HUMAN_PLAYERS; player++)
		{
			settings->disabledPlayers[player] = (flags & (1u << player)) != 0;
		}
	}
	else
	{
		settings->durationSeconds = saved->durationSeconds;
		settings->triggerIntervalSeconds = saved->triggerIntervalSeconds;
		settings->cooldownSeconds = saved->format == CHAOS_SAVE_FORMAT_V3 ? saved->v3.cooldownSeconds : CHAOS_COOLDOWN_DEFAULT_SECONDS;
		if (saved->format != CHAOS_SAVE_FORMAT_V1)
		{
			settings->distribution = saved->v2.distribution < CHAOS_DISTRIBUTION_COUNT
			                             ? saved->v2.distribution : CHAOS_DISTRIBUTION_SHARED;
			for (int player = 0; player < CHAOS_MAX_HUMAN_PLAYERS; player++)
			{
				settings->disabledPlayers[player] = saved->v2.disabledPlayers[player] != 0;
			}
		}
	}
	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		const u8 bit = (u8)(1u << (id % 8));
		settings->effects[id] = ChaosEffect_Def((ChaosEffectId)id) != NULL && (saved->effectBits[id / 8] & bit) != 0;
		// Replay in catalogue order so the higher ID wins a conflicting pair.
		if (v4 && (saved->v4.alwaysOnBits[id / 8] & bit) != 0)
		{
			ChaosEffect_SetAlwaysOn(settings->alwaysOn, (ChaosEffectId)id, true);
		}
	}
	settings->enabledCount = (u8)ChaosEffect_CountEnabled(settings->effects);
	ChaosEffect_BuildExclusions(settings->alwaysOn, settings->blockedByAlwaysOn);
}

static inline bool ChaosSave_UsesAlwaysOn(const struct ChaosSettings *settings)
{
	if (!settings->armed)
	{
		return false;
	}
	if (settings->trigger == CHAOS_TRIGGER_NONE)
	{
		return true;
	}
	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		if (settings->alwaysOn[id] && ChaosEffect_CanStayOn((ChaosEffectId)id))
		{
			return true;
		}
	}
	return false;
}

static inline void ChaosSave_Encode(const struct ChaosSettings *settings, struct ChaosSettingsSaved *saved)
{
	memset(saved, 0, sizeof(*saved));
	const bool v4 = ChaosSave_UsesAlwaysOn(settings);
	saved->format = v4 ? CHAOS_SAVE_FORMAT_V4 : CHAOS_SAVE_FORMAT_V3;
	saved->trigger = settings->trigger;
	saved->armed = settings->armed;
	for (int id = 0; id < CHAOS_EFFECT_COUNT; id++)
	{
		const u8 bit = (u8)(1u << (id % 8));
		if (ChaosEffect_IsEnabled(settings->effects, (ChaosEffectId)id))
		{
			saved->effectBits[id / 8] |= bit;
		}
		if (v4 && settings->alwaysOn[id] && ChaosEffect_CanStayOn((ChaosEffectId)id))
		{
			saved->v4.alwaysOnBits[id / 8] |= bit;
		}
	}
	if (v4)
	{
		saved->timersAndPlayers.durationSeconds = (u8)settings->durationSeconds;
		saved->timersAndPlayers.triggerIntervalSeconds = (u8)settings->triggerIntervalSeconds;
		saved->timersAndPlayers.cooldownSeconds = settings->cooldownSeconds;
		saved->timersAndPlayers.playerFlags = settings->distribution == CHAOS_DISTRIBUTION_PER_PLAYER ? CHAOS_SAVE_PERSONAL : 0;
		for (int player = 0; player < CHAOS_MAX_HUMAN_PLAYERS; player++)
		{
			saved->timersAndPlayers.playerFlags |= (u8)(settings->disabledPlayers[player] << player);
		}
		return;
	}
	saved->durationSeconds = settings->durationSeconds;
	saved->triggerIntervalSeconds = settings->triggerIntervalSeconds;
	saved->v3.cooldownSeconds = settings->cooldownSeconds;
	saved->v3.distribution = settings->distribution;
	for (int player = 0; player < CHAOS_MAX_HUMAN_PLAYERS; player++)
	{
		saved->v3.disabledPlayers[player] = settings->disabledPlayers[player];
	}
}

#endif
