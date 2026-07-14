#pragma once
#include "djui_base.h"

// Blindness accessibility narration for DJUI. Watches the focused/hovered
// widget each frame and speaks its description when it changes; panels
// announce their title and caption text when shown.
void djui_a11y_update(void);
void djui_a11y_on_panel_shown(struct DjuiBase* panelBase);
