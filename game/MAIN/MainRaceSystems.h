#ifndef CTR_MAIN_RACE_SYSTEMS_H
#define CTR_MAIN_RACE_SYSTEMS_H

#include <game/CAM/CAM_DemoCamera.h>
#include <platform/custom-tracks/native_track_registry.h>
#include <platform/native_bench.h>

static inline void Main_ResetRaceSystems(void)
{
	CAM_ResetDemoCamera();
	Chaos_Reset();
}

static inline void Main_BeginHubSystems(struct GameTracker *gGT)
{
	Chaos_BeginHub(gGT);
}

static inline void Main_BeginRaceSystems(struct GameTracker *gGT)
{
	CAM_ResetDemoCamera();
	Chaos_BeginRace(gGT);
	if (gGT->boolDemoMode && g_config.customTrackDemos && !NativeBench_Active() && gGT->levelID >= NATIVE_TRACK_CUSTOM_ID_BASE)
	{
		CAM_PrepareDemoCamera(gGT->level1);
	}
}

#endif
