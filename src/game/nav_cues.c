#include "nav_cues.h"
#include "types.h"
#include "sm64.h"
#include "sounds.h"
#include "behavior_data.h"
#include "game_init.h"
#include "level_update.h"
#include "camera.h"
#include "object_list_processor.h"
#include "paintings.h"
#include "audio/external.h"
#include "engine/surface_collision.h"
#include "engine/math_util.h"
#include "pc/configfile.h"
#include "pc/djui/djui.h"

// Cue sounds are discrete and short; the sound system keeps POINTERS to the
// source position until playback ends. Each emission takes a slot holding the
// WORLD position, and every frame all slots' camera-space vectors are
// recomputed — so a playing cue keeps tracking the listener in real time
// instead of freezing where it was emitted.
#define NAV_CUE_POS_SLOTS 32
static Vec3f sCueWorld[NAV_CUE_POS_SLOTS];
static Vec3f sCuePos[NAV_CUE_POS_SLOTS];
static u8 sCuePosIndex = 0;

// world position -> camera-space vector; +x must be the listener's right to
// match the engine's pan convention (verified against mtxf_lookat)
static void nav_cue_world_to_camera(Vec3f worldPos, f32 *out) {
    f32 dx = worldPos[0] - gLakituState.pos[0];
    f32 dy = worldPos[1] - gLakituState.pos[1];
    f32 dz = worldPos[2] - gLakituState.pos[2];
    s16 camYaw = gLakituState.yaw;

    // cue volume control: inflating the apparent distance quiets the sound
    // without changing its direction (pan uses the x/distance ratio)
    f32 quiet = 1.0f;
    if (configPlusCueVolumePct >= 10 && configPlusCueVolumePct < 100) {
        quiet = 100.0f / (f32)configPlusCueVolumePct;
    }

    out[0] = (dx * coss(camYaw) - dz * sins(camYaw)) * quiet;
    out[1] = dy * quiet;
    out[2] = (dx * sins(camYaw) + dz * coss(camYaw)) * quiet;
}

static void nav_cue_track_slots(void) {
    for (s32 i = 0; i < NAV_CUE_POS_SLOTS; i++) {
        nav_cue_world_to_camera(sCueWorld[i], sCuePos[i]);
    }
}

static f32 *nav_cue_alloc_pos(Vec3f worldPos) {
    f32 *slot = sCuePos[sCuePosIndex];
    vec3f_copy(sCueWorld[sCuePosIndex], worldPos);
    nav_cue_world_to_camera(worldPos, slot);
    sCuePosIndex = (sCuePosIndex + 1) % NAV_CUE_POS_SLOTS;
    return slot;
}

// A cue you cannot walk toward in a straight line should not be heard as if
// you could: suppress pulses whose path from Mario's ears is blocked by
// geometry. Hits within arm's reach of the emitter (its own wall or frame)
// do not count as blockage.
bool nav_cue_occluded(Vec3f worldPos) {
    struct MarioState *m = &gMarioStates[0];
    Vec3f orig = { m->pos[0], m->pos[1] + 120.0f, m->pos[2] };
    Vec3f dir = { worldPos[0] - orig[0], worldPos[1] - orig[1], worldPos[2] - orig[2] };
    struct Surface *hit = NULL;
    Vec3f hitPos;

    find_surface_on_ray(orig, dir, &hit, hitPos, 3.0f);
    if (hit == NULL) { return false; }

    f32 dx = hitPos[0] - worldPos[0];
    f32 dy = hitPos[1] - worldPos[1];
    f32 dz = hitPos[2] - worldPos[2];
    return (dx * dx + dy * dy + dz * dz) > 150.0f * 150.0f;
}

static f32 nav_cue_dist_sq(Vec3f worldPos) {
    struct MarioState *m = &gMarioStates[0];
    f32 dx = worldPos[0] - m->pos[0];
    f32 dy = worldPos[1] - m->pos[1];
    f32 dz = worldPos[2] - m->pos[2];
    return dx * dx + dy * dy + dz * dz;
}

struct NavCueType {
    bool *enabled;
    const BehaviorScript *behaviors[3];
    s32 sound;
    f32 reach;       // audible radius in world units (~100 per meter)
    u16 interval;    // frames between pulses
    u16 phase;       // category stagger so cue types do not blur together
    f32 freqScale;   // 1.0 normal pitch; 0.5 = one octave down
};

static struct NavCueType sNavCueTypes[] = {
    // locked (star) doors share the door sound one octave lower, so
    // locked vs unlocked is audible at a distance
    { &configPlusCueDoors,       { bhvDoor, bhvDoorWarp, NULL },    SOUND_GENERAL_DOOR_TURN_KEY, 4000.0f, 60, 0,  1.0f },
    { &configPlusCueDoors,       { bhvStarDoor, NULL, NULL },       SOUND_GENERAL_DOOR_TURN_KEY, 4000.0f, 60, 5,  0.5f },
    { &configPlusCueStars,       { bhvStar, bhvSpawnedStar, NULL }, SOUND_GENERAL_SHORT_STAR,    6000.0f, 60, 20, 1.0f },
    { &configPlusCueRedCoins,    { bhvRedCoin, NULL, NULL },        SOUND_GENERAL_RED_COIN,      2500.0f, 60, 40, 1.0f },
    // yellow coins pulse the coin sound an octave up at double speed: just
    // the high note repeating instead of the full jingle
    { &configPlusCueYellowCoins, { bhvYellowCoin, NULL, NULL },     SOUND_GENERAL_COIN,          1000.0f, 90, 10, 2.0f },
};

static void nav_cues_paintings(void) {
    if (!configPlusCuePaintings) { return; }
    struct Painting **group = get_active_painting_group();
    if (group == NULL) { return; }

    for (s32 i = 0; group[i] != NULL; i++) {
        if ((gGlobalTimer + 10 + (u32)(i * 9)) % 60 != 0) { continue; }
        struct Painting *painting = segmented_to_virtual(group[i]);
        Vec3f pos = { painting->posX, painting->posY, painting->posZ };
        if (nav_cue_dist_sq(pos) > 5000.0f * 5000.0f) { continue; }
        if (nav_cue_occluded(pos)) { continue; }
        play_sound(SOUND_GENERAL_PAINTING_EJECT, nav_cue_alloc_pos(pos));
    }
}

// there is no "stairs" object or surface type in the engine, so stairs are
// detected by probing the floor ahead of Mario's facing for the signature of
// a staircase: successive small rises. While facing stairs, a low ding rings
// from them.
// Is there a wall within reach to the side of Mario, in the given direction?
static bool nav_cue_side_blocked(struct MarioState *m, s16 sideYaw, f32 probeDist) {
    Vec3f orig = { m->pos[0], m->pos[1] + 60.0f, m->pos[2] };
    Vec3f dir = { sins(sideYaw) * probeDist, 0.0f, coss(sideYaw) * probeDist };
    struct Surface *hit = NULL;
    Vec3f hitPos;
    find_surface_on_ray(orig, dir, &hit, hitPos, 3.0f);
    return hit != NULL;
}

// As Mario walks along a wall and it ends (a turn/opening appears), a short
// high whoosh plays once on that side. This is the audible equivalent of
// seeing a gap open up beside you.
static void nav_cues_openings(void) {
    static s32 sLeftBlockedFrames = 0;
    static s32 sRightBlockedFrames = 0;
    if (!configPlusCueOpenings) { sLeftBlockedFrames = sRightBlockedFrames = 0; return; }

    struct MarioState *m = &gMarioStates[0];
    const f32 probeDist = 250.0f; // ~2.5m: a wall this close to the side counts

    s16 leftYaw  = m->faceAngle[1] + 0x4000;
    s16 rightYaw = m->faceAngle[1] - 0x4000;
    bool leftBlocked  = nav_cue_side_blocked(m, leftYaw, probeDist);
    bool rightBlocked = nav_cue_side_blocked(m, rightYaw, probeDist);

    // only announce openings while actually walking forward past them
    bool moving = (m->action & ACT_FLAG_MOVING) && m->forwardVel > 4.0f;

    // left side
    if (leftBlocked) {
        sLeftBlockedFrames++;
    } else {
        bool wasWall = sLeftBlockedFrames >= 6; // debounce: a real wall, not a blip
        sLeftBlockedFrames = 0;
        if (wasWall && moving) {
            Vec3f pos = { m->pos[0] + sins(leftYaw) * probeDist, m->pos[1] + 80.0f,
                          m->pos[2] + coss(leftYaw) * probeDist };
            play_sound_with_freq_scale(SOUND_ENV_WATERFALL2, nav_cue_alloc_pos(pos), 2.0f);
        }
    }

    // right side
    if (rightBlocked) {
        sRightBlockedFrames++;
    } else {
        bool wasWall = sRightBlockedFrames >= 6;
        sRightBlockedFrames = 0;
        if (wasWall && moving) {
            Vec3f pos = { m->pos[0] + sins(rightYaw) * probeDist, m->pos[1] + 80.0f,
                          m->pos[2] + coss(rightYaw) * probeDist };
            play_sound_with_freq_scale(SOUND_ENV_WATERFALL2, nav_cue_alloc_pos(pos), 2.0f);
        }
    }
}

// pushing forward into a wall without making progress bumps softly from the
// wall's direction, so "blocked" is audible instead of silent
static void nav_cues_wall(void) {
    if (!configPlusCueWalls) { return; }
    struct MarioState *m = &gMarioStates[0];

    if (m->wall == NULL) { return; }
    if (!(m->input & INPUT_NONZERO_ANALOG)) { return; }
    if (!(m->action & ACT_FLAG_MOVING)) { return; }
    if (m->forwardVel > 4.0f || m->forwardVel < -4.0f) { return; }
    if (gGlobalTimer % 20 != 0) { return; }

    Vec3f wallPos = {
        m->pos[0] + sins(m->faceAngle[1]) * 100.0f,
        m->pos[1] + 80.0f,
        m->pos[2] + coss(m->faceAngle[1]) * 100.0f,
    };
    play_sound(SOUND_ACTION_BONK, nav_cue_alloc_pos(wallPos));
}

static void nav_cues_water(void) {
    if (!configPlusCueWater) { return; }
    struct MarioState *m = &gMarioStates[0];
    if (m->pos[1] < m->waterLevel) { return; } // already in the water
    if ((gGlobalTimer + 30) % 45 != 0) { return; }

    // probe a ring around Mario for a water surface near his height and
    // splash from the closest wet point
    f32 bestDistSq = 1500.0f * 1500.0f;
    Vec3f best = { 0, 0, 0 };
    bool found = false;
    for (s32 i = 0; i < 8; i++) {
        s16 yaw = (s16)(i * 0x2000);
        f32 px = m->pos[0] + sins(yaw) * 400.0f;
        f32 pz = m->pos[2] + coss(yaw) * 400.0f;
        f32 waterLevel = find_water_level(px, pz);
        if (waterLevel < -10000.0f) { continue; }
        if (waterLevel < m->pos[1] - 500.0f || waterLevel > m->pos[1] + 150.0f) { continue; }
        Vec3f pos = { px, waterLevel, pz };
        f32 distSq = nav_cue_dist_sq(pos);
        if (distSq < bestDistSq) {
            bestDistSq = distSq;
            vec3f_copy(best, pos);
            found = true;
        }
    }
    if (found) {
        play_sound(SOUND_OBJ_DIVING_INTO_WATER, nav_cue_alloc_pos(best));
    }
}

void nav_cues_update(void) {
    if (!configPlusNavCues) { return; }
    if (gDjuiInMainMenu) { return; }
    if (sCurrPlayMode != PLAY_MODE_NORMAL) { return; }

    // keep every playing cue's position live relative to the listener
    nav_cue_track_slots();

    nav_cues_paintings();
    nav_cues_water();
    nav_cues_wall();
    nav_cues_openings();

    for (u32 t = 0; t < sizeof(sNavCueTypes) / sizeof(sNavCueTypes[0]); t++) {
        struct NavCueType *type = &sNavCueTypes[t];
        if (!*type->enabled) { continue; }

        const BehaviorScript *behs[3];
        for (s32 b = 0; b < 3; b++) {
            behs[b] = type->behaviors[b] ? segmented_to_virtual(type->behaviors[b]) : NULL;
        }

        for (s32 i = 0; i < OBJECT_POOL_CAPACITY; i++) {
            struct Object *o = &gObjectPool[i];
            if (o->activeFlags == ACTIVE_FLAG_DEACTIVATED) { continue; }
            if (o->behavior != behs[0] && o->behavior != behs[1] && o->behavior != behs[2]) { continue; }

            // per-object stagger keeps clusters of one type distinguishable
            if ((gGlobalTimer + type->phase + (u32)(i * 7)) % type->interval != 0) { continue; }

            Vec3f worldPos = { o->oPosX, o->oPosY, o->oPosZ };
            if (nav_cue_dist_sq(worldPos) > type->reach * type->reach) { continue; }
            if (nav_cue_occluded(worldPos)) { continue; }

            if (type->freqScale != 1.0f) {
                play_sound_with_freq_scale(type->sound, nav_cue_alloc_pos(worldPos), type->freqScale);
            } else {
                play_sound(type->sound, nav_cue_alloc_pos(worldPos));
            }
        }
    }
}
