#ifndef NATIVE_LIVESPLIT_CLIENT_H
#define NATIVE_LIVESPLIT_CLIENT_H

#include <stdbool.h>
#include <stdint.h>

// Connection to the LiveSplit TCP server on this computer. No call here waits:
// a slow or missing LiveSplit must not hold up the game.

enum { LIVESPLIT_DEFAULT_PORT = 16834 };

// Connects, retries and notices a closed connection. Call once per frame.
void NativeLiveSplitClient_Update(uint16_t port, uint64_t nowMS);
bool NativeLiveSplitClient_IsConnected(void);
// Sends one command without its line end. Dropped when not connected.
void NativeLiveSplitClient_Send(const char *command);
void NativeLiveSplitClient_Close(void);

#endif
