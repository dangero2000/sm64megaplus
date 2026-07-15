#include "djui.h"
#include "djui_panel.h"
#include "djui_panel_menu.h"
#include "djui_panel_accessibility.h"
#include "pc/configfile.h"

void djui_panel_accessibility_create(struct DjuiBase* caller) {
    struct DjuiThreePanel* panel = djui_panel_menu_create("Accessibility", false);
    struct DjuiBase* body = djui_three_panel_get_body(panel);
    {
        djui_checkbox_create(body, "Blindness accessibility (speech)", &configBlindAccess, NULL);

        djui_checkbox_create(body, "Navigation cues", &configPlusNavCues, NULL);
        djui_slider_create(body, "Cue volume", &configPlusCueVolumePct, 10, 100, NULL);
        djui_checkbox_create(body, "Door cues", &configPlusCueDoors, NULL);
        djui_checkbox_create(body, "Painting cues", &configPlusCuePaintings, NULL);
        djui_checkbox_create(body, "Star cues", &configPlusCueStars, NULL);
        djui_checkbox_create(body, "Red coin cues", &configPlusCueRedCoins, NULL);
        djui_checkbox_create(body, "Yellow coin cues", &configPlusCueYellowCoins, NULL);
        djui_checkbox_create(body, "Water edge cues", &configPlusCueWater, NULL);
        djui_checkbox_create(body, "Wall contact cues", &configPlusCueWalls, NULL);
        djui_checkbox_create(body, "Opening cues", &configPlusCueOpenings, NULL);
        djui_checkbox_create(body, "Camera follows steering in water", &configPlusCameraFollowSteering, NULL);

        djui_button_create(body, DLANG(MENU, BACK), DJUI_BUTTON_STYLE_BACK, djui_panel_menu_back);
    }

    djui_panel_add(caller, panel, NULL);
}
