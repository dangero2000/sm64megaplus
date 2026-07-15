#include <stdio.h>
#include "locked_camera.h"
#include "sm64.h"
#include "camera.h"
#include "first_person_cam.h"
#include "bettercamera.h"
#include "game_init.h"
#include "level_update.h"
#include "engine/math_util.h"
#include "pc/configfile.h"
#include "pc/accessibility/speech.h"
#include "target_lock.h"

// the world direction that pressing forward moves you toward, for the
// world-locked modes; snapped in 90 degree steps by the camera keys
static s16 sLockedYaw = 0;

// true while the camera is temporarily following Mario's heading through a
// steering state (swimming, flying, shell riding)
static bool sFollowingSteering = false;

// steering states rotate Mario directly with the stick, so a world-locked
// camera would leave the player's ears disagreeing with their heading
static bool locked_camera_in_steering_state(struct MarioState *m) {
    if (m->action & ACT_FLAG_SWIMMING) { return true; }
    if (m->action == ACT_FLYING) { return true; }
    if (m->action & ACT_FLAG_RIDING_SHELL) { return true; }
    return false;
}

static const char* locked_camera_compass_name(s16 yaw) {
    // 0 = north by convention; announce the nearest cardinal
    u16 quadrant = ((u16)(yaw + 0x2000)) >> 14;
    switch (quadrant) {
        case 0:  return "north";
        case 1:  return "east";
        case 2:  return "south";
        default: return "west";
    }
}

static void locked_camera_handle_snap_keys(void) {
    if (gPlayer1Controller->buttonPressed & L_CBUTTONS) {
        sLockedYaw += 0x4000;
    } else if (gPlayer1Controller->buttonPressed & R_CBUTTONS) {
        sLockedYaw -= 0x4000;
    } else {
        return;
    }
    char spoken[64];
    snprintf(spoken, sizeof(spoken), "camera facing %s", locked_camera_compass_name(sLockedYaw));
    speech_say(spoken, true);
}

bool locked_camera_update(struct Camera *c) {
    if (!c) { return false; }
    struct MarioState *m = &gMarioStates[0];
    if (!m->marioObj) { return false; }

    Vec3f marioPos;
    vec3f_copy(marioPos, m->pos);

    switch (configPlusDefaultCamera) {
        case PLUS_CAM_CHASE: {
            s16 yaw = m->faceAngle[1];
            c->pos[0] = marioPos[0] - sins(yaw) * 800.0f;
            c->pos[2] = marioPos[2] - coss(yaw) * 800.0f;
            c->pos[1] = marioPos[1] + 350.0f;
            vec3f_set(c->focus, marioPos[0], marioPos[1] + 150.0f, marioPos[2]);
            c->yaw = c->nextYaw = yaw + 0x8000;
            break;
        }
        case PLUS_CAM_TARGET_LOCK: {
            target_lock_frame();
            u8 hasTarget = FALSE;
            s16 yaw = target_lock_camera_yaw(m, &hasTarget);
            c->pos[0] = marioPos[0] - sins(yaw) * 900.0f;
            c->pos[2] = marioPos[2] - coss(yaw) * 900.0f;
            c->pos[1] = marioPos[1] + 400.0f;
            vec3f_set(c->focus, marioPos[0], marioPos[1] + 150.0f, marioPos[2]);
            c->yaw = c->nextYaw = yaw + 0x8000;
            break;
        }
        case PLUS_CAM_OVERHEAD:
        case PLUS_CAM_NORTH_LOCK: {
            locked_camera_handle_snap_keys();

            // in steering states the camera follows Mario's heading so the
            // ears agree with the direction of travel; the compass lock is
            // restored (and announced) as soon as the steering state ends
            s16 yaw = sLockedYaw;
            bool steering = configPlusCameraFollowSteering && locked_camera_in_steering_state(m);
            if (steering) {
                yaw = m->faceAngle[1];
                sFollowingSteering = true;
            } else if (sFollowingSteering) {
                sFollowingSteering = false;
                char spoken[64];
                snprintf(spoken, sizeof(spoken), "camera facing %s", locked_camera_compass_name(sLockedYaw));
                speech_say(spoken, true);
            }

            if (configPlusDefaultCamera == PLUS_CAM_OVERHEAD) {
                // slight offset opposite the movement direction avoids looking
                // straight down (which would make yaw undefined)
                c->pos[0] = marioPos[0] - sins(yaw) * 250.0f;
                c->pos[2] = marioPos[2] - coss(yaw) * 250.0f;
                c->pos[1] = marioPos[1] + 1300.0f;
                vec3f_set(c->focus, marioPos[0], marioPos[1] + 100.0f, marioPos[2]);
            } else {
                c->pos[0] = marioPos[0] - sins(yaw) * 900.0f;
                c->pos[2] = marioPos[2] - coss(yaw) * 900.0f;
                c->pos[1] = marioPos[1] + 400.0f;
                vec3f_set(c->focus, marioPos[0], marioPos[1] + 150.0f, marioPos[2]);
            }
            c->yaw = c->nextYaw = yaw + 0x8000;
            break;
        }
        default:
            return false;
    }

    update_lakitu(c);
    // keep the control yaw exactly locked; update_lakitu may smooth it
    gLakituState.yaw = c->yaw;
    gLakituState.nextYaw = c->nextYaw;
    return true;
}

static const char* locked_camera_mode_name(unsigned int mode) {
    switch (mode) {
        case PLUS_CAM_LAKITU:       return "Lakitu camera";
        case PLUS_CAM_FIRST_PERSON: return "first person camera";
        case PLUS_CAM_CHASE:        return "chase camera";
        case PLUS_CAM_OVERHEAD:     return "overhead camera";
        case PLUS_CAM_NORTH_LOCK:   return "fixed angle camera";
        case PLUS_CAM_FREE:         return "free camera";
        case PLUS_CAM_ROMHACK:      return "romhack camera";
        case PLUS_CAM_TARGET_LOCK:  return "target lock camera";
        default:                    return "camera";
    }
}

void locked_camera_apply_default(bool announce) {
    if (configPlusDefaultCamera >= PLUS_CAM_MODE_COUNT) {
        configPlusDefaultCamera = PLUS_CAM_LAKITU;
    }

    set_first_person_enabled(configPlusDefaultCamera == PLUS_CAM_FIRST_PERSON);

    bool wantFree = (configPlusDefaultCamera == PLUS_CAM_FREE);
    if (wantFree != (configEnableFreeCamera != 0)) {
        configEnableFreeCamera = wantFree;
        newcam_init_settings();
    }

    // romhack selector: 0 automatic, 1 on, 2 off (matches the camera panel)
    if (configPlusDefaultCamera == PLUS_CAM_ROMHACK) {
        configEnableRomhackCamera = 1;
        romhack_camera_init_settings();
    } else if (configEnableRomhackCamera == 1) {
        configEnableRomhackCamera = 0;
        romhack_camera_init_settings();
    }

    if (announce) {
        speech_say(locked_camera_mode_name(configPlusDefaultCamera), true);
    }
}
