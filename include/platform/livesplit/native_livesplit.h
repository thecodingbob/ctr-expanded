#ifndef NATIVE_LIVESPLIT_H
#define NATIVE_LIVESPLIT_H

#include <stdint.h>

struct GameTracker;

// Times an Any% Adventure run and drives LiveSplit with it. Call once per pass of
// the main loop, also while loading, with the wall clock.
void NativeLiveSplit_Update(const struct GameTracker *gGT, uint64_t nowMS);
// The player loaded a quick state, which ends the run in progress.
void NativeLiveSplit_NoteStateLoad(void);

#endif
