#pragma once

// Blindness accessibility narration for DJUI. Watches the focused/hovered
// widget each frame and speaks its description when it changes.
void djui_a11y_update(void);
void djui_a11y_announce_panel(const char* headerText);
