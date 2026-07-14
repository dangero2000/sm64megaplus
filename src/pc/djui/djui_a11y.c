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
static int sForcedPanelsShown = 0;

// Gather the readable text of a panel: every visible text element that is not
// part of an interactable widget (those narrate themselves on focus).
static void djui_a11y_collect_text(struct DjuiBase* base, bool insideInteractable, char* out, int outSize) {
    if (!base || !base->visible) { return; }
    bool inside = insideInteractable || (base->interactable != NULL);
    if (!inside && base->a11y_describe) {
        char piece[512] = "";
        base->a11y_describe(base, piece, sizeof(piece));
        if (piece[0]) {
            int len = (int)strlen(out);
            snprintf(out + len, outSize - len, "%s%s", len ? ". " : "", piece);
        }
        return;
    }
    for (struct DjuiBaseChild* child = base->child; child != NULL; child = child->next) {
        djui_a11y_collect_text(child->base, inside, out, outSize);
    }
}

void djui_a11y_on_panel_shown(struct DjuiBase* panelBase) {
    // the first-launch prompt is the only panel that narrates pre-opt-in;
    // any panel after it means the prompt was answered or dismissed
    if (gA11ySpeechForced) {
        sForcedPanelsShown++;
        if (sForcedPanelsShown > 1) { gA11ySpeechForced = false; }
    }
    if (!configBlindAccess && !gA11ySpeechForced) { return; }
    if (!panelBase) { return; }

    char out[1024] = "";
    djui_a11y_collect_text(panelBase, false, out, sizeof(out));
    djui_text_remove_colors(out);
    if (out[0] == '\0') { return; }

    speech_say(out, true);
    sPanelJustAnnounced = true;
    // force the focused widget to re-announce (queued) after the panel text
    sLastTarget = NULL;
    sLastDescription[0] = '\0';
}

void djui_a11y_update(void) {
    if (!configBlindAccess && !gA11ySpeechForced) { return; }

    struct DjuiBase* target = gInteractableFocus ? gInteractableFocus : gDjuiHovered;
    if (!target) {
        sLastTarget = NULL;
        sLastDescription[0] = '\0';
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
    if (!changed) { return; }

    // If the same widget's text only grew at the end (typing into an
    // inputbox), speak just the newly added characters.
    const char* toSpeak = desc;
    size_t oldLen = strlen(sLastDescription);
    if (target == sLastTarget && oldLen > 0
        && strncmp(desc, sLastDescription, oldLen) == 0 && desc[oldLen] != '\0') {
        toSpeak = desc + oldLen;
    }

    // Queue instead of interrupting while a panel announcement is playing.
    speech_say(toSpeak, !sPanelJustAnnounced);
    sPanelJustAnnounced = false;
    sLastTarget = target;
    snprintf(sLastDescription, sizeof(sLastDescription), "%s", desc);
}
