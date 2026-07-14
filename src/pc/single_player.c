#include "single_player.h"
#include "pc/configfile.h"
#include "pc/network/network.h"

bool gSinglePlayerSession = false;

static unsigned int sPrevAmountOfPlayers = 0;
static unsigned int sPrevNetworkSystem = 0;

extern void djui_panel_do_host(bool reconnecting, bool playSound);

void single_player_begin(void) {
    if (!gSinglePlayerSession) {
        sPrevAmountOfPlayers = configAmountOfPlayers;
        sPrevNetworkSystem = configNetworkSystem;
    }
    gSinglePlayerSession = true;
    configAmountOfPlayers = 1;
    configNetworkSystem = NS_SOCKET;

    network_reset_reconnect_and_rehost();
    djui_panel_do_host(false, true);
}

void single_player_end(void) {
    if (!gSinglePlayerSession) { return; }
    gSinglePlayerSession = false;
    configAmountOfPlayers = sPrevAmountOfPlayers;
    configNetworkSystem = sPrevNetworkSystem;
}
