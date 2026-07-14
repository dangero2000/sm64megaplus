#include <stdio.h>
#include <string.h>
#include "djui.h"
#include "djui_a11y.h"
#include "pc/accessibility/speech.h"
#include "pc/configfile.h"
#include "pc/cliopts.h"

static struct DjuiBase* sLastTarget = NULL;
static char sLastDescription[512] = "";
static bool sPanelJustAnnounced = false;

void djui_a11y_announce_panel(const char* headerText) {
    if (!configBlindAccess && !gA11ySpeechForced) { return; }
    if (!headerText) { return; }
    char clean[256];
    snprintf(clean, sizeof(clean), "%s", headerText);
    djui_text_remove_colors(clean);
    if (clean[0] == '\0') { return; }
    char out[300];
    snprintf(out, sizeof(out), "%s menu", clean);
    speech_say(out, true);
    sPanelJustAnnounced = true;
    // leaving the first-launch prompt for any other panel ends forced narration
    if (gA11ySpeechForced && strcmp(clean, "Accessibility") != 0) {
        gA11ySpeechForced = false;
    }
}

void djui_a11y_update(void) {
    if (!configBlindAccess && !gA11ySpeechForced) { return; }

    struct DjuiBase* target = gInteractableFocus ? gInteractableFocus : gDjuiHovered;
    if (!target) {
        sLastTarget = NULL;
        sLastDescription[0] = '\0';
        sPanelJustAnnounced = false;
        return;
    }

    char desc[512] = "";
    if (target->a11y_describe) {
        target->a11y_describe(target, desc, sizeof(desc));
    } else if (gCLIOpts.speechLog && target != sLastTarget) {
        printf("SPEECH[warn]: focused widget has no a11y_describe\n");
    }
    if (desc[0] == '\0') { sLastTarget = target; return; }
    djui_text_remove_colors(desc);

    bool changed = (target != sLastTarget) || (strcmp(desc, sLastDescription) != 0);
    if (!changed) { sPanelJustAnnounced = false; return; }

    // If the same widget's text only grew at the end (typing into an
    // inputbox), speak just the newly added characters.
    const char* toSpeak = desc;
    size_t oldLen = strlen(sLastDescription);
    if (target == sLastTarget && oldLen > 0
        && strncmp(desc, sLastDescription, oldLen) == 0 && desc[oldLen] != '\0') {
        toSpeak = desc + oldLen;
    }

    // Don't cut off a panel title announced this frame.
    speech_say(toSpeak, !sPanelJustAnnounced);
    sPanelJustAnnounced = false;
    sLastTarget = target;
    snprintf(sLastDescription, sizeof(sLastDescription), "%s", desc);
}
