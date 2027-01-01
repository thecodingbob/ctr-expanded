#ifndef CTR_NATIVE_CHAOS_EVENT_H
#define CTR_NATIVE_CHAOS_EVENT_H

// Setup supplies a prediction; runtime supplies the number of spawned bots.
// characters counts the character families a racer can take, custom ones included.
static inline bool ChaosEvent_EffectFits(ChaosEffectId effect, int gameMode1, int players, int bots, int characters)
{
	const ChaosEffectDef *def = ChaosEffect_Def(effect);
	if (def == NULL || ((gameMode1 & ADVENTURE_ARENA) != 0 && (def->disallowInHub || def->scope == CHAOS_SCOPE_BOTS)))
	{
		return false;
	}
	if (effect == CHAOS_EFFECT_EARLY_VERDICT)
	{
		return (gameMode1 & (BATTLE_MODE | CRYSTAL_CHALLENGE | RELIC_RACE | TIME_TRIAL)) == 0;
	}
	if (effect == CHAOS_EFFECT_IDENTITY_CRISIS)
	{
		return players + bots < characters;
	}
	if (effect == CHAOS_EFFECT_YARDRAT_TRAINING || effect == CHAOS_EFFECT_DEFECTIVE_TELEPORT ||
	    effect == CHAOS_EFFECT_DIRECTORS_CUT)
	{
		return (gameMode1 & (BATTLE_MODE | CRYSTAL_CHALLENGE)) == 0;
	}
	return def->scope != CHAOS_SCOPE_BOTS || bots > 0;
}

#endif
