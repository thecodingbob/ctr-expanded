#include <common.h>
#include <character_defaults.h>
#include <game/Vehicle/VehPickupItem.h>
#include <game/Vehicle/VehTalkMask.h>
#include <chaos/chaos_gate.h>
#include <chaos/chaos_event.h>
#include <game/custom-characters/character_skins.h>
#include <platform/native_audio.h>
#include <platform/music/music_assignments.h>
#include "RB_ChaosAudio.h"
#include "RB_ChaosVacuum.h"
#include "RB_ChaosGhost.h"
#include "RB_ChaosControls.h"
#include <game/CAM/CAM_DemoCamera.h>
#include "RB_ChaosEffects.h"
#include "RB_ChaosIdentity.h"
#include "RB_ChaosItems.h"
#include "RB_ChaosRestart.h"
#include "RB_ChaosRuntime.h"
#include "RB_ChaosScheduler.h"

// Retail XA cues in resources/music/ctr.toml.
static const uint64_t s_victorySong = UINT64_C(0x0640a2b68cd178d5);
static const uint64_t s_defeatSong = UINT64_C(0x0640a1b68cd17722);
static const uint64_t s_tiltPanicSong = UINT64_C(0x5fbf7ae50d567011); // Crash Bash

enum
{
	CHAOS_BOT_COOLDOWN_MS = 30000,
	CHAOS_TIME_SKIP_PALETTE_MS = 500,
};

bool Chaos_IsPlayerEnabled(int player)
{
	return player >= 0 && player < CHAOS_MAX_HUMAN_PLAYERS &&
	       !sdata->chaosSettings.disabledPlayers[player];
}

bool Chaos_HasEnabledPlayer(void)
{
	for (int player = 0; player < sdata->gGT->numPlyrCurrGame; player++)
	{
		if (Chaos_IsPlayerEnabled(player))
		{
			return true;
		}
	}
	return false;
}

static bool Chaos_ScopeTargetsDriver(enum ChaosEffectScope scope, const struct Driver *driver)
{
	return driver != NULL &&
	       (driver->actionsFlagSet & ACTION_RACE_FINISHED) == 0 &&
	       (scope != CHAOS_SCOPE_HUMANS || Chaos_IsPlayerEnabled(driver->driverID)) &&
	       ChaosEffect_AppliesToDriver(scope, driver->driverID, sdata->gGT->numPlyrCurrGame);
}

static bool Chaos_TargetsDriver(ChaosEffectId effect, const struct Driver *driver)
{
	const ChaosEffectDef *def = ChaosEffect_Def(effect);
	return def != NULL && Chaos_ScopeTargetsDriver(def->scope, driver);
}

const struct ChaosPlayerRuntime *Chaos_HumanPoolForDriver(const struct Driver *driver)
{
	if (!Chaos_ScopeTargetsDriver(CHAOS_SCOPE_HUMANS, driver))
	{
		return NULL;
	}
	return &sdata->chaosRuntime.players[Chaos_UsesPersonalPools() ? driver->driverID : 0];
}

bool Chaos_UsesPersonalPools(void)
{
	return sdata->chaosSettings.distribution == CHAOS_DISTRIBUTION_PER_PLAYER;
}

int Chaos_PlayerPoolCount(void)
{
	if (!Chaos_UsesPersonalPools())
	{
		return 1;
	}
	const int players = sdata->gGT->numPlyrCurrGame;
	return players < CHAOS_MAX_HUMAN_PLAYERS ? players : CHAOS_MAX_HUMAN_PLAYERS;
}

bool Chaos_PlayerHasTimeStop(int player)
{
	if (player < 0 || player >= Chaos_PlayerPoolCount())
	{
		return false;
	}
	return sdata->chaosRuntime.players[player].effects[CHAOS_EFFECT_ZA_WARUDO].active;
}

bool Chaos_PlayerCanReceive(int player)
{
	if (player < 0 || player >= Chaos_PlayerPoolCount() || !Chaos_IsPlayerEnabled(player))
	{
		return false;
	}
	const struct Driver *driver = sdata->gGT->drivers[player];
	return driver != NULL && (driver->actionsFlagSet & (ACTION_RACE_FINISHED | ACTION_BOT)) == 0;
}

static s32 *Chaos_EffectCooldown(ChaosEffectId effect, int player)
{
	struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	return ChaosEffect_Def(effect)->scope == CHAOS_SCOPE_HUMANS
	           ? &runtime->players[player].effectCooldownMS[effect]
	           : &runtime->globalEffectCooldownMS[effect];
}

static const struct ChaosActivation *Chaos_FindActivation(ChaosEffectId effect)
{
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		const struct ChaosActivation *entry = &sdata->chaosRuntime.players[player].effects[effect];
		if (entry->active)
		{
			return entry;
		}
	}
	return NULL;
}

static bool Chaos_TiltOwnsMusic(void)
{
	const struct ChaosActivation *tilt = Chaos_FindActivation(CHAOS_EFFECT_TILT_PANIC);
	return tilt != NULL && !tilt->alwaysOn;
}

// An effect on bots or the world occupies every pool, wherever it was triggered.
static bool Chaos_IsRunningFor(ChaosEffectId effect, int player)
{
	return ChaosEffect_Def(effect)->scope == CHAOS_SCOPE_HUMANS
	           ? sdata->chaosRuntime.players[player].effects[effect].active
	           : Chaos_FindActivation(effect) != NULL;
}

static bool Chaos_CanStartEffect(ChaosEffectId effect, int player)
{
	if (effect == CHAOS_EFFECT_DIRECTORS_CUT && !CAM_HasDemoShots()) { return false; }
	if (effect == CHAOS_EFFECT_WRONG_ORCHESTRA && !Music_CanChangeBank()) { return false; }
	if (effect == CHAOS_EFFECT_EARLY_VERDICT && sdata->numPlayersFinishedRace) { return false; }
	if (effect == CHAOS_EFFECT_TILT_PANIC || effect == CHAOS_EFFECT_EARLY_VERDICT || effect == CHAOS_EFFECT_SHUFFLE_HAPPENS)
	{
		if (Chaos_FindActivation(CHAOS_EFFECT_EARLY_VERDICT) != NULL) { return false; }
		if (effect != CHAOS_EFFECT_TILT_PANIC && Chaos_TiltOwnsMusic()) { return false; }
	}
	return ChaosEffect_Def(effect) != NULL && *Chaos_EffectCooldown(effect, player) <= 0 &&
	       !Chaos_IsRunningFor(effect, player) && Chaos_CanLaunchEffect(effect);
}

bool Chaos_IsEffectReady(ChaosEffectId effect, int player)
{
	return Chaos_CanStartEffect(effect, player) && !sdata->chaosSettings.blockedByAlwaysOn[effect];
}

static bool Chaos_BotEffectBlocked(void)
{
	const struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	if (runtime->botCooldownMS > 0)
	{
		return true;
	}
	// The global cooldown starts on completion, so no other bot effect may
	// start while a timed one is still running in any player's pool.
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		const struct ChaosPlayerRuntime *pool = &runtime->players[player];
		for (int i = 0; i < pool->numTicking; i++)
		{
			if (ChaosEffect_Def(pool->tickingIds[i])->scope == CHAOS_SCOPE_BOTS)
			{
				return true;
			}
		}
	}
	return false;
}

static s32 Chaos_TickCooldown(s32 remainingMS, s32 elapsedMS)
{
	return remainingMS > elapsedMS ? remainingMS - elapsedMS : 0;
}

static void Chaos_StartCooldowns(ChaosEffectId effect, int player, s32 elapsedSinceEndMS)
{
	if (ChaosEffect_Def(effect) == NULL)
	{
		return;
	}
	const s32 cooldownMS = sdata->chaosSettings.cooldownSeconds * CHAOS_MILLISECONDS_PER_SECOND;
	*Chaos_EffectCooldown(effect, player) = Chaos_TickCooldown(cooldownMS, elapsedSinceEndMS);
	if (Chaos_UsesPersonalPools() && ChaosEffect_Def(effect)->scope == CHAOS_SCOPE_BOTS)
	{
		sdata->chaosRuntime.botCooldownMS = Chaos_TickCooldown(CHAOS_BOT_COOLDOWN_MS, elapsedSinceEndMS);
	}
}

bool Chaos_ActivationTargetsDriver(ChaosEffectId effect, int player, const struct Driver *driver)
{
	if (!Chaos_TargetsDriver(effect, driver))
	{
		return false;
	}
	if (!Chaos_UsesPersonalPools() || ChaosEffect_Def(effect)->scope != CHAOS_SCOPE_HUMANS)
	{
		return true;
	}
	return driver->driverID == player;
}

static bool Chaos_EffectsShareTargets(ChaosEffectId first, int firstPlayer, ChaosEffectId second, int secondPlayer)
{
	return firstPlayer == secondPlayer ||
	       ChaosEffect_Def(first)->scope != CHAOS_SCOPE_HUMANS ||
	       ChaosEffect_Def(second)->scope != CHAOS_SCOPE_HUMANS;
}

static bool Chaos_RaceRulesApply(const struct GameTracker *gGT, bool includeCountdown)
{
	return sdata->chaosRuntime.raceInitialized && sdata->chaosSettings.armed && !gGT->boolDemoMode &&
	       sdata->ptrActiveMenu == NULL && sdata->Loading.stage == LOAD_IDLE &&
	       (gGT->gameMode1 & DEBUG_MENU) == 0 &&
	       ChaosGate_IsRaceEligible(gGT->gameMode1, gGT->overlayIndex_Threads,
	                                includeCountdown || !Chaos_IsOnGrid(gGT));
}

bool Chaos_IsOnGrid(const struct GameTracker *gGT)
{
	return sdata->chaosRuntime.raceInitialized && gGT->trafficLightsTimer > 0;
}

bool Chaos_IsRunning(const struct GameTracker *gGT)
{
	return Chaos_RaceRulesApply(gGT, false);
}

// Pausing suspends the rules but not the view.
bool Chaos_IsHubViewActive(const struct GameTracker *gGT)
{
	return sdata->chaosRuntime.hubInitialized && sdata->chaosSettings.armed &&
	       ChaosGate_IsHubEligible(gGT->gameMode1 & ~PAUSE_ALL, gGT->overlayIndex_Threads);
}

static bool Chaos_IsRunningInHub(const struct GameTracker *gGT)
{
	return Chaos_IsHubViewActive(gGT) && sdata->ptrActiveMenu == NULL && sdata->Loading.stage == LOAD_IDLE &&
	       (gGT->gameMode1 & (PAUSE_ALL | DEBUG_MENU)) == 0;
}

bool Chaos_RulesApply(const struct GameTracker *gGT)
{
	return Chaos_RaceRulesApply(gGT, true) || Chaos_IsRunningInHub(gGT);
}

void Chaos_Init(u32 seed)
{
	// Seed once per launch; checkpoints restore the exact captured RNG state.
	sdata->chaosRng = seed;
}

bool Chaos_IsTimeStopped(void)
{
	const struct GameTracker *tracker = GAME_TRACKER;
	const struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	// Pause suspends expiry but retains the frozen scene and audio ownership.
	if (!runtime->raceInitialized || sdata->Loading.stage != LOAD_IDLE ||
	    (tracker->gameMode1 & (END_OF_RACE | MAIN_MENU | GAME_CUTSCENE | ADVENTURE_ARENA | LOADING)) != 0)
	{
		return false;
	}
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		if (Chaos_PlayerHasTimeStop(player))
		{
			return true;
		}
	}
	return false;
}

static void Chaos_EarlyVerdict(struct GameTracker *gGT)
{
	struct Driver *winner = gGT->driversInRaceOrder[0];
	bool team = MainGameEnd_IsCoopRace(gGT);
	if (!winner || (winner->actionsFlagSet & ACTION_BOT) || (team && !MainGameEnd_AdventureRaceWon(gGT)) ||
	    ((gGT->gameMode2 & TOKEN_RACE) && !MainGameEnd_AllCTRLettersCollected(gGT)))
	{
		Music_PlayTemporary(s_defeatSong);
		return;
	}
	Music_PlayTemporary(s_victorySong);
	PlayLevel_Celebrate(gGT, winner, team);
	VehTalkMask_PlayLine(winner, ADV_MASK_HINT_ID_TROPHY_AWARDED);
}

static void Chaos_EndMusic(ChaosEffectId effect)
{
	if (effect == CHAOS_EFFECT_EARLY_VERDICT && !sdata->numPlayersFinishedRace)
	{
		sdata->gGT->numWinners = 0;
	}
	Music_RestoreAssignment();
}

void Chaos_Reset(void)
{
	NativeAudio_SetPausedVoices(0, false);
	NativeAudio_SetMutedVoices(0, false);
	if (sdata->chaosRuntime.raceInitialized || sdata->chaosRuntime.hubInitialized)
	{
		if (Chaos_FindActivation(CHAOS_EFFECT_EARLY_VERDICT) != NULL) { Chaos_EndMusic(CHAOS_EFFECT_EARLY_VERDICT); }
		else if (Chaos_TiltOwnsMusic()) { Chaos_EndMusic(CHAOS_EFFECT_TILT_PANIC); }
		for (int i = 0; i < (int)len(sdata->gGT->drivers); i++)
		{
			struct Driver *driver = sdata->gGT->drivers[i];
			if (driver != NULL)
			{
				if (i < (int)len(sdata->chaosRuntime.identity) && sdata->chaosRuntime.identity[i].changed)
				{
					Chaos_RestoreIdentity(driver, &sdata->chaosRuntime.identity[i]);
				}
				if (i < (int)len(sdata->chaosRuntime.restart))
				{
					Chaos_EndRestartHold(&sdata->chaosRuntime.restart[i], driver);
				}
				Chaos_ResetKartScale(driver);
				Chaos_EndGhost(driver);
				if (i < (int)len(sdata->chaosRuntime.engineClassChanged) && sdata->chaosRuntime.engineClassChanged[i])
				{
					const int defaultClass = Character_DriverEngine(driver->driverID);
					const int original = VehBirth_EngineClassForPlayer(driver->driverID, defaultClass);
					VehBirth_SetConstsForClass(driver, original);
					if (i < sdata->gGT->numPlyrCurrGame)
					{
						Chaos_ChangeEngineAudio(driver, sdata->chaosRuntime.engineClass[i], original);
					}
				}
			}
		}
	}
	memset(&sdata->chaosRuntime, 0, sizeof(sdata->chaosRuntime));
}

// Loading runs before live readiness checks can consult the prepared resources.
static bool Chaos_NeedsResourcesFor(ChaosEffectId effect)
{
	const struct ChaosSettings *settings = &sdata->chaosSettings;
	return settings->alwaysOn[effect] ||
	       (settings->trigger != CHAOS_TRIGGER_NONE && settings->effects[effect] && !settings->blockedByAlwaysOn[effect]);
}

static bool Chaos_UsesIdentityCrisis(const struct GameTracker *gGT)
{
	return !gGT->boolDemoMode && sdata->chaosSettings.armed && Chaos_NeedsResourcesFor(CHAOS_EFFECT_IDENTITY_CRISIS) &&
	       ChaosGate_IsRaceEligible(gGT->gameMode1 & ~(PAUSE_ALL | LOADING), OVERLAY_INDEX_RACING_OR_BATTLE, true);
}

void Chaos_LoadCharacterModels(struct GameTracker *gGT, struct BigHeader *bigfile)
{
	if (Chaos_UsesIdentityCrisis(gGT))
	{
		Chaos_PreloadCharacterModels(bigfile);
	}
}

void Chaos_LoadCustomCharacterModels(struct GameTracker *gGT)
{
	if (Chaos_UsesIdentityCrisis(gGT))
	{
		Chaos_PreloadCustomCharacterModels();
	}
}

static bool Chaos_EffectFitsRace(const struct GameTracker *gGT, ChaosEffectId effect)
{
	return ChaosEvent_EffectFits(effect, gGT->gameMode1, gGT->numPlyrCurrGame, gGT->numBotsNextGame, CustomCharacter_RosterCount());
}

static void Chaos_StoreActivation(struct ChaosPlayerRuntime *pool, struct ChaosActivation activation)
{
	const ChaosEffectId effect = activation.effect;
	// Personal activations share one soundtrack.
	if (effect == CHAOS_EFFECT_TILT_PANIC && Chaos_FindActivation(effect) == NULL)
	{
		if (activation.alwaysOn)
		{
			// Start with this track, but let later music effects replace it.
			Music_SetOverride(&(struct MusicSelection){.song = s_tiltPanicSong});
		}
		else
		{
			Music_PlayTemporary(s_tiltPanicSong);
		}
	}
	activation.active = true;
	pool->effects[effect] = activation;
	if (!activation.alwaysOn)
	{
		pool->numTimed++;
	}
	if (!activation.alwaysOn || ChaosEffect_Def(effect)->needsElapsedTime)
	{
		pool->tickingIds[pool->numTicking++] = effect;
	}
}

static void Chaos_StartAlwaysOn(const struct GameTracker *gGT)
{
	struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	const int characters = CustomCharacter_RosterCount();
	for (int i = 0; i < CHAOS_EFFECT_COUNT; i++)
	{
		const ChaosEffectId effect = (ChaosEffectId)i;
		if (!sdata->chaosSettings.alwaysOn[effect] || !ChaosEffect_CanStayOn(effect) ||
		    !Chaos_CanStartEffect(effect, 0) ||
		    !ChaosEvent_EffectFits(effect, gGT->gameMode1, gGT->numPlyrCurrGame, gGT->numBotsNextGame, characters))
		{
			continue;
		}
		const struct ChaosActivation activation = {.effect = effect, .alwaysOn = true};
		const bool personal = Chaos_UsesPersonalPools() && ChaosEffect_Def(effect)->scope == CHAOS_SCOPE_HUMANS;
		const int pools = personal ? Chaos_PlayerPoolCount() : 1;
		for (int player = 0; player < pools; player++)
		{
			if (personal && !Chaos_IsPlayerEnabled(player))
			{
				continue;
			}
			Chaos_StoreActivation(&runtime->players[player], activation);
			Chaos_ApplyOneOff(&activation, player);
		}
	}
}

void Chaos_BeginHub(const struct GameTracker *gGT)
{
	if (!sdata->chaosSettings.armed || gGT->boolDemoMode ||
	    !ChaosGate_IsHubEligible(gGT->gameMode1 & ~(PAUSE_ALL | LOADING), gGT->overlayIndex_Threads))
	{
		return;
	}
	sdata->chaosRuntime.hubInitialized = true;
	Chaos_StartAlwaysOn(gGT);
}

void Chaos_BeginRace(struct GameTracker *gGT)
{
	Chaos_Reset();
	// Initialization may precede unpausing; GO gates updates, not race setup.
	const bool eligible = sdata->chaosSettings.armed && !gGT->boolDemoMode &&
	    ChaosGate_IsRaceEligible(gGT->gameMode1 & ~(PAUSE_ALL | LOADING), gGT->overlayIndex_Threads, true);
	if (!eligible)
	{
		Chaos_PublishEffects();
		return;
	}
	sdata->chaosRuntime.raceInitialized = true;
	if (Chaos_NeedsResourcesFor(CHAOS_EFFECT_DIRECTORS_CUT) && Chaos_EffectFitsRace(gGT, CHAOS_EFFECT_DIRECTORS_CUT))
	{
		CAM_PrepareDemoCamera(gGT->level1);
	}
	if (Chaos_NeedsResourcesFor(CHAOS_EFFECT_TILT_PANIC) || Chaos_NeedsResourcesFor(CHAOS_EFFECT_SHUFFLE_HAPPENS) ||
	    Chaos_NeedsResourcesFor(CHAOS_EFFECT_WRONG_ORCHESTRA) || Chaos_NeedsResourcesFor(CHAOS_EFFECT_EARLY_VERDICT))
	{
		Music_PreloadCatalog();
	}
	Chaos_StartAlwaysOn(gGT);
	Chaos_PublishEffects();
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		sdata->chaosRuntime.players[player].intervalRemainingMS = Chaos_NextTriggerGap();
	}
}

static void Chaos_OnEffectDeactivated(ChaosEffectId effect, int player, s32 elapsedSinceEndMS)
{
	Chaos_StartCooldowns(effect, player, elapsedSinceEndMS);
	if ((effect == CHAOS_EFFECT_TILT_PANIC || effect == CHAOS_EFFECT_EARLY_VERDICT) && Chaos_FindActivation(effect) == NULL)
	{
		Chaos_EndMusic(effect);
		Chaos_MarkExternalEffectsDirty();
	}
	// A cooling effect stays unavailable; without a cooldown it is ready right away.
	if (*Chaos_EffectCooldown(effect, player) == 0)
	{
		Chaos_MarkExternalEffectsDirty();
	}
	if (effect != CHAOS_EFFECT_BIG_KART_ENERGY && effect != CHAOS_EFFECT_SMALL_KART_ENERGY)
	{
		return;
	}
	for (int i = 0; i < sdata->gGT->numPlyrCurrGame && i < (int) len(sdata->gGT->drivers); i++)
	{
		struct Driver *driver = sdata->gGT->drivers[i];
		if (driver != NULL && Chaos_IsPlayerEnabled(i) && (!Chaos_UsesPersonalPools() || driver->driverID == player))
		{
			Chaos_ResetKartScale(driver);
		}
	}
}

static void Chaos_RemoveInstantNotice(struct ChaosPlayerRuntime *pool, int index)
{
	struct ChaosActivation *notice = &pool->instantNotices[index];
	memmove(notice, notice + 1, (--pool->numInstantNotices - index) * sizeof(*notice));
	memset(&pool->instantNotices[pool->numInstantNotices], 0, sizeof(*notice));
}

static void Chaos_RemoveActivation(int player, int index, s32 elapsedSinceEndMS)
{
	struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[player];
	const ChaosEffectId effect = pool->tickingIds[index];
	pool->effects[effect] = (struct ChaosActivation){0};
	pool->numTimed--;
	pool->numTicking--;
	memmove(&pool->tickingIds[index], &pool->tickingIds[index + 1],
	        (pool->numTicking - index) * sizeof(pool->tickingIds[0]));
	Chaos_OnEffectDeactivated(effect, player, elapsedSinceEndMS);
}

static void Chaos_RemoveReplacedEffects(ChaosEffectId effect, int player)
{
	for (int otherPlayer = 0; otherPlayer < Chaos_PlayerPoolCount(); otherPlayer++)
	{
		struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[otherPlayer];
		for (int i = pool->numInstantNotices - 1; i >= 0; i--)
		{
			const ChaosEffectId notice = pool->instantNotices[i].effect;
			if (ChaosEffect_Replaces(effect, notice) && Chaos_EffectsShareTargets(notice, otherPlayer, effect, player))
			{
				Chaos_RemoveInstantNotice(pool, i);
			}
		}
		for (int i = pool->numTicking - 1; i >= 0; i--)
		{
			const ChaosEffectId active = pool->tickingIds[i];
			if (!pool->effects[active].alwaysOn && ChaosEffect_Replaces(effect, active) &&
			    Chaos_EffectsShareTargets(active, otherPlayer, effect, player))
			{
				Chaos_RemoveActivation(otherPlayer, i, 0);
			}
		}
	}
}

static void Chaos_EnqueueInstantNotice(const struct ChaosActivation *activation, int player)
{
	for (int otherPlayer = 0; otherPlayer < Chaos_PlayerPoolCount(); otherPlayer++)
	{
		struct ChaosPlayerRuntime *other = &sdata->chaosRuntime.players[otherPlayer];
		for (int i = 0; i < other->numInstantNotices; i++)
		{
			if (other->instantNotices[i].effect == activation->effect &&
			    Chaos_EffectsShareTargets(activation->effect, player, activation->effect, otherPlayer))
			{
				Chaos_RemoveInstantNotice(other, i);
				break;
			}
		}
	}
	struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[player];
	if (pool->numInstantNotices == CHAOS_MAX_INSTANT_NOTICES)
	{
		Chaos_RemoveInstantNotice(pool, 0);
	}
	pool->instantNotices[pool->numInstantNotices++] = *activation;
}

bool Chaos_ActivateForPlayer(ChaosEffectId effect, s32 durationMS, int player)
{
	const struct GameTracker *gGT = sdata->gGT;
	if (!Chaos_IsRunning(gGT) || durationMS <= 0 || player < 0 || player >= Chaos_PlayerPoolCount() ||
	    !Chaos_HasEnabledPlayer() ||
	    !ChaosEffect_IsEnabled(sdata->chaosSettings.effects, effect) ||
	    !Chaos_IsEffectReady(effect, player) ||
	    !Chaos_EffectFitsRace(gGT, effect))
	{
		return false;
	}
	struct ChaosActivation activation = {
		.effect = effect,
	};
	const bool personal = Chaos_UsesPersonalPools();
	if (personal && (!Chaos_PlayerCanReceive(player) || Chaos_IsTimeStopped() ||
	    (ChaosEffect_Def(effect)->scope == CHAOS_SCOPE_BOTS && Chaos_BotEffectBlocked())))
	{
		return false;
	}
	Chaos_RemoveReplacedEffects(effect, player);
	const s32 maxDurationMS = ChaosEffect_Def(effect)->maxDurationMS;
	if (maxDurationMS > 0 && durationMS > maxDurationMS)
	{
		durationMS = maxDurationMS;
	}
	const bool instant = ChaosEffect_IsInstant(effect);
	struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[player];
	if (!instant && pool->numTimed == CHAOS_MAX_ACTIVATIONS)
	{
		return false;
	}
	activation.remainingMS = durationMS;
	activation.noticeRemainingMS = CHAOS_ACTIVATION_NOTICE_MS + (instant ? 0 : CHAOS_ACTIVATION_DOCK_MS);
	if (instant)
	{
		Chaos_EnqueueInstantNotice(&activation, player);
	}
	else
	{
		if (effect == CHAOS_EFFECT_EARLY_VERDICT)
		{
			Chaos_EarlyVerdict(sdata->gGT);
		}
		Chaos_StoreActivation(pool, activation);
	}
	Chaos_ApplyOneOff(&activation, player);
	if (instant)
	{
		Chaos_StartCooldowns(effect, player, 0);
	}
	if (!instant || *Chaos_EffectCooldown(effect, player) > 0)
	{
		Chaos_MarkExternalEffectsDirty();
	}
	if (effect == CHAOS_EFFECT_ZA_WARUDO)
	{
		Chaos_PlayTimeEffectSound(SOUND_CLOCK);
		Chaos_UpdateAudioMix();
	}
	// The announcement is interface sound: nothing mutes or freezes it.
	const enum ChaosAudioOwner previousAudio = Chaos_SetAudioOwner(CHAOS_AUDIO_UI);
	OtherFX_Play_LowLevel(HOWL_SFX_SWISH, 1, HOWL_SFX_DEFAULT_FLAGS | HOWL_SFX_GAIN_DOUBLE_FLAG);
	Chaos_SetAudioOwner(previousAudio);
	return true;
}

bool Chaos_Activate(ChaosEffectId effect, s32 durationMS)
{
	return Chaos_ActivateForPlayer(effect, durationMS, 0);
}

bool Chaos_IsActive(ChaosEffectId effect)
{
	return ChaosEffect_Def(effect) && Chaos_RulesApply(sdata->gGT) && Chaos_FindActivation(effect) != NULL;
}

bool Chaos_UsesTimePalette(void)
{
	if (Chaos_IsTimeStopped())
	{
		return true;
	}
	if (!Chaos_IsRunning(GAME_TRACKER))
	{
		return false;
	}
	const struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		const struct ChaosPlayerRuntime *pool = &runtime->players[player];
		for (int i = 0; i < pool->numInstantNotices; i++)
		{
			if (pool->instantNotices[i].effect == CHAOS_EFFECT_KING_CRIMSON &&
			    pool->instantNotices[i].elapsedMS < CHAOS_TIME_SKIP_PALETTE_MS)
			{
				return true;
			}
		}
	}
	return false;
}

bool Chaos_HasEffectForDriver(ChaosEffectId effect, const struct Driver *driver)
{
	const ChaosEffectDef *def = ChaosEffect_Def(effect);
	if (def == NULL)
	{
		return false;
	}
	if (def->scope == CHAOS_SCOPE_HUMANS)
	{
		const struct ChaosPlayerRuntime *pool = Chaos_HumanPoolForDriver(driver);
		return pool != NULL && pool->effects[effect].active;
	}
	return Chaos_ScopeTargetsDriver(def->scope, driver) && Chaos_FindActivation(effect) != NULL;
}

bool Chaos_IsActiveForDriver(ChaosEffectId effect, const struct Driver *driver)
{
	return Chaos_RulesApply(sdata->gGT) && Chaos_HasEffectForDriver(effect, driver);
}

static void Chaos_TickPlayerActivations(int player, s32 elapsedMS, bool timeStopped)
{
	struct ChaosPlayerRuntime *pool = &sdata->chaosRuntime.players[player];
	for (int i = 0; i < pool->numInstantNotices;)
	{
		struct ChaosActivation *notice = &pool->instantNotices[i];
		if (timeStopped)
		{
			break;
		}
		Chaos_TickTimeEffectSound(notice, elapsedMS);
		notice->elapsedMS += elapsedMS;
		notice->noticeRemainingMS -= elapsedMS;
		if (notice->noticeRemainingMS <= 0)
		{
			Chaos_RemoveInstantNotice(pool, i);
		}
		else
		{
			i++;
		}
	}
	for (int i = 0; i < pool->numTicking;)
	{
		struct ChaosActivation *entry = &pool->effects[pool->tickingIds[i]];
		if (timeStopped && entry->effect != CHAOS_EFFECT_ZA_WARUDO)
		{
			i++;
			continue;
		}
		if (entry->alwaysOn)
		{
			entry->elapsedMS += elapsedMS;
			i++;
			continue;
		}
		Chaos_TickTimeEffectSound(entry, elapsedMS);
		if (entry->remainingMS <= elapsedMS)
		{
			const s32 overshootMS = elapsedMS - entry->remainingMS;
			Chaos_RemoveActivation(player, i, overshootMS);
			continue;
		}
		entry->remainingMS -= elapsedMS;
		entry->elapsedMS += elapsedMS;
		entry->noticeRemainingMS -= elapsedMS;
		if (entry->noticeRemainingMS < 0)
		{
			entry->noticeRemainingMS = 0;
		}
		i++;
	}
}

static void Chaos_TickActivations(s32 elapsedMS, bool timeStopped)
{
	for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
	{
		Chaos_TickPlayerActivations(player, elapsedMS, timeStopped);
	}
}

static void Chaos_TickEffectCooldown(s32 *cooldownMS, s32 elapsedMS)
{
	const bool wasCooling = *cooldownMS > 0;
	*cooldownMS = Chaos_TickCooldown(*cooldownMS, elapsedMS);
	if (wasCooling && *cooldownMS == 0)
	{
		Chaos_MarkExternalEffectsDirty();
	}
}

static void Chaos_TickCooldowns(s32 elapsedMS)
{
	struct ChaosRuntime *runtime = &sdata->chaosRuntime;
	runtime->botCooldownMS = Chaos_TickCooldown(runtime->botCooldownMS, elapsedMS);
	for (int effect = 0; effect < CHAOS_EFFECT_COUNT; effect++)
	{
		Chaos_TickEffectCooldown(&runtime->globalEffectCooldownMS[effect], elapsedMS);
		for (int player = 0; player < Chaos_PlayerPoolCount(); player++)
		{
			Chaos_TickEffectCooldown(&runtime->players[player].effectCooldownMS[effect], elapsedMS);
		}
	}
}

void Chaos_Update(struct GameTracker *gGT)
{
	if (!Chaos_RulesApply(gGT) || gGT->elapsedTimeMS <= 0)
	{
		return;
	}
	// Only permanent effects can be active in the hub or before GO.
	const bool raceRunning = sdata->chaosRuntime.raceInitialized && !Chaos_IsOnGrid(gGT);
	const bool wasTimeStopped = Chaos_IsTimeStopped();
	const bool advanceRace = raceRunning && !wasTimeStopped;
	if (advanceRace && sdata->chaosSettings.trigger != CHAOS_TRIGGER_NONE)
	{
		// Tick existing cooldowns before expiry starts any new ones this frame.
		Chaos_TickCooldowns(gGT->elapsedTimeMS);
	}
	Chaos_TickActivations(gGT->elapsedTimeMS, wasTimeStopped);
	// Runs through a time stop for the drivers it leaves unfrozen.
	Chaos_UpdateButterfingers(gGT);
	if (advanceRace)
	{
		Chaos_UpdateRestarts(gGT->elapsedTimeMS);
		Chaos_UpdateTransformations(gGT);
		Chaos_UpdateGhosts(gGT);
	}
	if (!wasTimeStopped)
	{
		Chaos_UpdateControlAxes();
		if (Chaos_FindActivation(CHAOS_EFFECT_VACUUM_CLEANER) != NULL)
		{
			Chaos_UpdateVacuum(gGT);
		}
	}
	if (advanceRace)
	{
		Chaos_UpdateSchedule(gGT->elapsedTimeMS);
	}
	if (raceRunning)
	{
		Chaos_RefreshExternalEffects();
	}
}
