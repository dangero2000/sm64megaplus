#pragma once
#include <stdbool.h>

// All Prism usage lives behind this interface. Nothing else includes prism.h.
void speech_init(void);
void speech_shutdown(void);
void speech_say(const char* text, bool interrupt);
void speech_stop(void);
bool speech_screen_reader_detected(void);

// True only while the first-launch accessibility prompt is open, so it can
// narrate itself before the user has opted in.
extern bool gA11ySpeechForced;
