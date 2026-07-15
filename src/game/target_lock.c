#include <stdio.h>
#include <math.h>
#include <string.h>
#include "target_lock.h"
#include "sm64.h"
#include "behavior_data.h"
#include "game_init.h"
#include "level_update.h"
#include "camera.h"
#include "object_list_processor.h"
#include "paintings.h"
#include "locked_camera.h"
#include "nav_cues.h"
#include "engine/math_util.h"
#include "pc/configfile.h"
#include "pc/accessibility/speech.h"

enum TargetKind { TARGET_NONE, TARGET_OBJECT, TARGET_PAINTING, TARGET_NORTH };

struct LockTarget {
    u8 kind;
    struct Object *obj;          // TARGET_OBJECT
    struct Painting *painting;   // TARGET_PAINTING (virtual pointer)
    const char *name;
};

static struct LockTarget sTarget = { TARGET_NONE, NULL, NULL, NULL };
static bool sArrivedAnnounced = false;

#define TARGET_MAX_CANDIDATES 24
#define TARGET_MAX_RANGE      15000.0f
#define TARGET_ARRIVE_DIST    300.0f

struct TargetCandidate {
    u8 kind;
    struct Object *obj;
    struct Painting *painting;
    const char *name;
    f32 distSq;
};

static struct TargetCandidate sCandidates[TARGET_MAX_CANDIDATES];
static s32 sCandidateCount = 0;

static bool target_get_world_pos(struct LockTarget *t, Vec3f out) {
    if (t->kind == TARGET_OBJECT && t->obj != NULL) {
        if (t->obj->activeFlags == ACTIVE_FLAG_DEACTIVATED) { return false; }
        vec3f_set(out, t->obj->oPosX, t->obj->oPosY, t->obj->oPosZ);
        return true;
    }
    if (t->kind == TARGET_PAINTING && t->painting != NULL) {
        vec3f_set(out, t->painting->posX, t->painting->posY, t->painting->posZ);
        return true;
    }
    return false;
}

static f32 target_dist_sq_to_mario(Vec3f pos) {
    struct MarioState *m = &gMarioStates[0];
    f32 dx = pos[0] - m->pos[0];
    f32 dy = pos[1] - m->pos[1];
    f32 dz = pos[2] - m->pos[2];
    return dx * dx + dy * dy + dz * dz;
}

static void target_candidate_add(u8 kind, struct Object *obj, struct Painting *painting,
                                 const char *name, f32 distSq) {
    if (sCandidateCount >= TARGET_MAX_CANDIDATES) {
        // replace the farthest entry if this one is nearer
        s32 farthest = 0;
        for (s32 i = 1; i < sCandidateCount; i++) {
            if (sCandidates[i].distSq > sCandidates[farthest].distSq) { farthest = i; }
        }
        if (sCandidates[farthest].distSq <= distSq) { return; }
        sCandidates[farthest] = (struct TargetCandidate){ kind, obj, painting, name, distSq };
        return;
    }
    sCandidates[sCandidateCount++] = (struct TargetCandidate){ kind, obj, painting, name, distSq };
}

static void target_gather_candidates(void) {
    sCandidateCount = 0;

    static const struct { const BehaviorScript *beh; const char *name; } sObjectKinds[] = {
        { bhvDoor,        "door" },
        { bhvDoorWarp,    "door" },
        { bhvStarDoor,    "locked star door" },
        { bhvStar,        "star" },
        { bhvSpawnedStar, "star" },
        { bhvRedCoin,     "red coin" },
    };

    for (u32 k = 0; k < sizeof(sObjectKinds) / sizeof(sObjectKinds[0]); k++) {
        const BehaviorScript *beh = segmented_to_virtual(sObjectKinds[k].beh);
        for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
            struct Object *o = &gObjectPool[i];
            if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) { continue; }
            if (o->behavior != beh) { continue; }
            Vec3f pos = { o->oPosX, o->oPosY, o->oPosZ };
            f32 distSq = target_dist_sq_to_mario(pos);
            if (distSq > TARGET_MAX_RANGE * TARGET_MAX_RANGE) { continue; }
            if (nav_cue_occluded(pos)) { continue; }
            target_candidate_add(TARGET_OBJECT, o, NULL, sObjectKinds[k].name, distSq);
        }
    }

    struct Painting **group = get_active_painting_group();
    if (group != NULL) {
        for (s32 i = 0; group[i] != NULL; i++) {
            struct Painting *painting = segmented_to_virtual(group[i]);
            Vec3f pos = { painting->posX, painting->posY, painting->posZ };
            f32 distSq = target_dist_sq_to_mario(pos);
            if (distSq > TARGET_MAX_RANGE * TARGET_MAX_RANGE) { continue; }
            if (nav_cue_occluded(pos)) { continue; }
            target_candidate_add(TARGET_PAINTING, NULL, painting, "painting", distSq);
        }
    }

    // sort nearest first (insertion sort; the list is tiny)
    for (s32 i = 1; i < sCandidateCount; i++) {
        struct TargetCandidate key = sCandidates[i];
        s32 j = i - 1;
        while (j >= 0 && sCandidates[j].distSq > key.distSq) {
            sCandidates[j + 1] = sCandidates[j];
            j--;
        }
        sCandidates[j + 1] = key;
    }

    // "north lock" is always the last entry, so there is always a way to
    // simply travel and get closer to out-of-range targets
    if (sCandidateCount < TARGET_MAX_CANDIDATES) {
        sCandidates[sCandidateCount++] =
            (struct TargetCandidate){ TARGET_NORTH, NULL, NULL, "north lock", 0.0f };
    }
}

static void target_announce_current(const char *prefix) {
    if (sTarget.kind == TARGET_NORTH) {
        speech_say("north lock", true);
        return;
    }
    Vec3f pos;
    if (!target_get_world_pos(&sTarget, pos)) {
        speech_say("no target", true);
        return;
    }
    s32 meters = (s32)(sqrtf(target_dist_sq_to_mario(pos)) / 100.0f + 0.5f);
    char spoken[128];
    snprintf(spoken, sizeof(spoken), "%s%s, %d meters ahead", prefix, sTarget.name, meters);
    speech_say(spoken, true);
}

static void target_set_from_candidate(struct TargetCandidate *c, const char *prefix) {
    sTarget.kind = c->kind;
    sTarget.obj = c->obj;
    sTarget.painting = c->painting;
    sTarget.name = c->name;
    sArrivedAnnounced = false;
    target_announce_current(prefix);
}

static void target_cycle(s32 dir) {
    target_gather_candidates();

    s32 current = -1;
    for (s32 i = 0; i < sCandidateCount; i++) {
        if (sCandidates[i].kind == sTarget.kind
            && sCandidates[i].obj == sTarget.obj
            && sCandidates[i].painting == sTarget.painting) {
            current = i;
            break;
        }
    }

    s32 next = (current < 0)
        ? (dir > 0 ? 0 : sCandidateCount - 1)
        : (current + dir + sCandidateCount) % sCandidateCount;
    target_set_from_candidate(&sCandidates[next], "");
}

void target_lock_objective(void) {
    if (configPlusDefaultCamera != PLUS_CAM_TARGET_LOCK) {
        speech_say("target lock camera not active", true);
        return;
    }
    target_gather_candidates();

    // v1 objective heuristic: a visible star beats a painting beats a door,
    // nearest of the best kind wins (the list is already nearest-first)
    const char *kindOrder[] = { "star", "painting", "door", "locked star door", "red coin" };
    for (u32 k = 0; k < sizeof(kindOrder) / sizeof(kindOrder[0]); k++) {
        for (s32 i = 0; i < sCandidateCount; i++) {
            if (sCandidates[i].name == kindOrder[k] || strcmp(sCandidates[i].name, kindOrder[k]) == 0) {
                target_set_from_candidate(&sCandidates[i], "objective: ");
                return;
            }
        }
    }
    speech_say("no objective found", true);
}

void target_lock_announce(void) {
    if (configPlusDefaultCamera != PLUS_CAM_TARGET_LOCK) {
        speech_say("target lock camera not active", true);
        return;
    }
    target_announce_current("");
}

void target_lock_frame(void) {
    struct MarioState *m = &gMarioStates[0];

    // cycle targets with the camera left/right keys
    if (m->controller->buttonPressed & L_CBUTTONS) { target_cycle(-1); }
    else if (m->controller->buttonPressed & R_CBUTTONS) { target_cycle(1); }

    Vec3f pos;
    if (sTarget.kind != TARGET_NONE && sTarget.kind != TARGET_NORTH) {
        if (!target_get_world_pos(&sTarget, pos)) {
            sTarget.kind = TARGET_NONE;
            speech_say("target gone", true);
        } else if (!sArrivedAnnounced && target_dist_sq_to_mario(pos) < TARGET_ARRIVE_DIST * TARGET_ARRIVE_DIST) {
            sArrivedAnnounced = true;
            speech_say("arrived", true);
        }
    }
}

s16 target_lock_camera_yaw(struct MarioState *m, u8 *hasTarget) {
    if (sTarget.kind == TARGET_NORTH) {
        *hasTarget = TRUE;
        return 0; // world north
    }
    Vec3f pos;
    if (target_get_world_pos(&sTarget, pos)) {
        f32 dx = pos[0] - m->pos[0];
        f32 dz = pos[2] - m->pos[2];
        if (dx * dx + dz * dz > 1.0f) {
            *hasTarget = TRUE;
            return atan2s(dz, dx);
        }
    }
    *hasTarget = FALSE;
    return m->faceAngle[1];
}
