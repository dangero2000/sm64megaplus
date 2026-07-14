#pragma once
#include <stdbool.h>

// A single-player session is a private local coop session of one:
// socket networking, player cap 1, no lobby.
extern bool gSinglePlayerSession;

void single_player_begin(void);
void single_player_end(void);
