#ifndef CTR_NATIVE_RB_CHAOS_RUNTIME_H
#define CTR_NATIVE_RB_CHAOS_RUNTIME_H

#include <stdbool.h>
#include <chaos/chaos_effect.h>

struct Driver;
struct GameTracker;
struct ChaosPlayerRuntime;

// Race-pool queries shared by the Chaos implementation modules.
int Chaos_PlayerPoolCount(void);
bool Chaos_IsOnGrid(const struct GameTracker *gGT);
const struct ChaosPlayerRuntime *Chaos_HumanPoolForDriver(const struct Driver *driver);
bool Chaos_HasEnabledPlayer(void);
bool Chaos_PlayerCanReceive(int player);
// False while the effect is active for the player's targets or still cooling down.
bool Chaos_IsEffectReady(ChaosEffectId effect, int player);
bool Chaos_ActivateForPlayer(ChaosEffectId effect, int durationMS, int player);
// Unlike gameplay activation queries, this retains immunity while paused.
bool Chaos_PlayerHasTimeStop(int player);
// Includes effects retained while gameplay is paused.
bool Chaos_HasEffectForDriver(ChaosEffectId effect, const struct Driver *driver);
bool Chaos_ActivationTargetsDriver(ChaosEffectId effect, int player, const struct Driver *driver);

#endif
