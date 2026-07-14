#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_gameplay.h"
#include "pc/configfile.h"

// Plus gameplay options (host-controlled; sync to clients like all server settings).
// Checkboxes are appended by feature commits in batch order.
void djui_panel_gameplay_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("Plus Gameplay", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        djui_checkbox_create(body, "Disable fall damage", &configPlusDisableFallDamage, NULL);
        djui_checkbox_create(body, "Improved swimming", &configPlusImprovedSwimming, NULL);
        djui_checkbox_create(body, "Improved hanging", &configPlusImprovedHanging, NULL);
        djui_checkbox_create(body, "Bounce on enemies with A", &configPlusEnemyBouncing, NULL);
        djui_checkbox_create(body, "Easier NPC talking", &configPlusTalkNPCs, NULL);
        djui_checkbox_create(body, "Improved controls", &configPlusImprovedControls, NULL);
        djui_checkbox_create(body, "Full air control", &configPlusFullAirControl, NULL);
        djui_checkbox_create(body, "Improved powerups", &configPlusBetterPowerups, NULL);
        djui_checkbox_create(body, "Respawn certain items", &configPlusRespawnItems, NULL);
        djui_checkbox_create(body, "Improved enemies", &configPlusBetterEnemies, NULL);
        djui_checkbox_create(body, "Improved Blast Away the Wall", &configPlusBetterBATW, NULL);
        djui_checkbox_create(body, "MIPS returns at 120 stars", &configPlusBringMipsBack, NULL);
        djui_checkbox_create(body, "Remove inconvenient warps", &configPlusRemoveAnnoyingWarps, NULL);

        djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);
    }
    djui_panel_add(caller, panel, NULL);
}
