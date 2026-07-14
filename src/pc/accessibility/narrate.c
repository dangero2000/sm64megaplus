#include <stdio.h>
#include "narrate.h"
#include "speech.h"
#include "game/level_update.h"

void narrate_hud_status(void) {
    char buf[160];
    snprintf(buf, sizeof(buf), "%d stars, %d coins, health %d of 8, %d lives",
             gHudDisplay.stars, gHudDisplay.coins, gHudDisplay.wedges, gHudDisplay.lives);
    speech_say(buf, false);
}
