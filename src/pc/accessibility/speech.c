#include <stdio.h>
#include <string.h>
#include "speech.h"
#include "pc/configfile.h"
#include "pc/cliopts.h"

bool gA11ySpeechForced = false;

#ifdef ACCESSIBILITY
#include "prism.h"

static PrismContext* sCtx = NULL;
static PrismBackend* sBackend = NULL;
static bool sScreenReaderDetected = false;

static void speech_classify_backend(void) {
    sScreenReaderDetected = false;
    if (!sCtx || !sBackend) { return; }
    const char* name = prism_backend_name(sBackend);
    if (!name) { return; }
    PrismBackendId id = prism_registry_id(sCtx, name);
    sScreenReaderDetected = (id != PRISM_BACKEND_INVALID)
                         && (id != PRISM_BACKEND_SAPI)
                         && (id != PRISM_BACKEND_ONE_CORE)
                         && (id != PRISM_BACKEND_UIA);
    printf("speech: backend '%s', screen reader: %s\n", name, sScreenReaderDetected ? "yes" : "no");
}

static void PRISM_CALL speech_prism_log(void* userdata, PrismLogLevel level,
                                        const char* source, const char* message) {
    (void)userdata;
    if (level >= PRISM_LOG_LEVEL_WARN) {
        printf("speech: prism [%s]: %s\n", source ? source : "?", message ? message : "");
    }
}

void speech_init(void) {
    if (gCLIOpts.speechLog) {
        PrismLogHandler handler = { speech_prism_log, NULL };
        (void)prism_set_log_handler(handler);
        (void)prism_set_log_level(PRISM_LOG_LEVEL_WARN);
    }

    PrismConfig cfg = prism_config_init();
    sCtx = prism_init(&cfg);
    if (!sCtx) { printf("speech: prism_init failed, speech disabled\n"); return; }

    sBackend = prism_registry_acquire_best(sCtx);
    if (sBackend && prism_backend_initialize(sBackend) != PRISM_OK) {
        printf("speech: best backend '%s' failed to initialize, trying others\n",
               prism_backend_name(sBackend) ? prism_backend_name(sBackend) : "?");
        prism_backend_free(sBackend);
        sBackend = NULL;
    }

    // Fall back through the registry in priority order until one initializes.
    if (!sBackend) {
        enum { MAX_BACKENDS = 64 };
        PrismBackendId ids[MAX_BACKENDS];
        size_t count = prism_registry_count(sCtx);
        if (count > MAX_BACKENDS) { count = MAX_BACKENDS; }
        for (size_t i = 0; i < count; i++) { ids[i] = prism_registry_id_at(sCtx, i); }
        // selection sort by descending priority
        for (size_t i = 0; i + 1 < count; i++) {
            size_t best = i;
            for (size_t j = i + 1; j < count; j++) {
                if (prism_registry_priority(sCtx, ids[j]) > prism_registry_priority(sCtx, ids[best])) {
                    best = j;
                }
            }
            PrismBackendId tmp = ids[i]; ids[i] = ids[best]; ids[best] = tmp;
        }
        for (size_t i = 0; i < count && !sBackend; i++) {
            if (ids[i] == PRISM_BACKEND_INVALID) { continue; }
            PrismBackend* candidate = prism_registry_acquire(sCtx, ids[i]);
            if (!candidate) { continue; }
            if (prism_backend_initialize(candidate) == PRISM_OK) {
                sBackend = candidate;
            } else {
                prism_backend_free(candidate);
            }
        }
    }

    if (!sBackend) {
        printf("speech: no speech backend could be initialized, speech disabled\n");
        return;
    }
    speech_classify_backend();
}

void speech_shutdown(void) {
    if (sBackend) { prism_backend_free(sBackend); sBackend = NULL; }
    if (sCtx) { prism_shutdown(sCtx); sCtx = NULL; }
}

static void speech_speak_raw(const char* text, bool interrupt) {
    if (!sBackend) { return; }
    if (prism_backend_speak(sBackend, text, interrupt) != PRISM_OK) {
        // Backend may have vanished (e.g. screen reader closed): re-acquire once.
        prism_backend_free(sBackend);
        sBackend = prism_registry_acquire_best(sCtx);
        if (sBackend && prism_backend_initialize(sBackend) == PRISM_OK) {
            speech_classify_backend();
            (void)prism_backend_speak(sBackend, text, interrupt);
        } else if (sBackend) {
            prism_backend_free(sBackend);
            sBackend = NULL;
        }
    }
}

void speech_say(const char* text, bool interrupt) {
    if (!text || !text[0]) { return; }
    bool enabled = configBlindAccess || gA11ySpeechForced;
    if (gCLIOpts.speechLog) {
        printf("SPEECH[%c%s]: %s\n", interrupt ? 'I' : 'q', enabled ? "" : ",gated", text);
        fflush(stdout);
    }
    if (!enabled) { return; }
    speech_speak_raw(text, interrupt);
}

void speech_stop(void) {
    if (sBackend) { (void)prism_backend_stop(sBackend); }
}

bool speech_screen_reader_detected(void) {
    return sScreenReaderDetected;
}

#else // !ACCESSIBILITY — stubs so all call sites compile unchanged

void speech_init(void) {}
void speech_shutdown(void) {}
void speech_say(const char* text, bool interrupt) { (void)text; (void)interrupt; }
void speech_stop(void) {}
bool speech_screen_reader_detected(void) { return false; }

#endif
