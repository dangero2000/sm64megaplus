#include <stdio.h>
#include "locked_camera.h"
#include "camera.h"
#include "first_person_cam.h"
#include "bettercamera.h"
#include "game_init.h"
#include "level_update.h"
#include "engine/math_util.h"
#include "pc/configfile.h"
#include "pc/accessibility/speech.h"

// the world direction that pressing forward moves you toward, for the
// world-locked modes; snapped in 90 degree steps by the camera keys
static s16 sLockedYaw = 0;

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
        case PLUS_CAM_OVERHEAD: {
            locked_camera_handle_snap_keys();
            // slight offset opposite the movement direction avoids looking
            // straight down (which would make yaw undefined)
            c->pos[0] = marioPos[0] - sins(sLockedYaw) * 250.0f;
            c->pos[2] = marioPos[2] - coss(sLockedYaw) * 250.0f;
            c->pos[1] = marioPos[1] + 1300.0f;
            vec3f_set(c->focus, marioPos[0], marioPos[1] + 100.0f, marioPos[2]);
            c->yaw = c->nextYaw = sLockedYaw + 0x8000;
            break;
        }
        case PLUS_CAM_NORTH_LOCK: {
            locked_camera_handle_snap_keys();
            c->pos[0] = marioPos[0] - sins(sLockedYaw) * 900.0f;
            c->pos[2] = marioPos[2] - coss(sLockedYaw) * 900.0f;
            c->pos[1] = marioPos[1] + 400.0f;
            vec3f_set(c->focus, marioPos[0], marioPos[1] + 150.0f, marioPos[2]);
            c->yaw = c->nextYaw = sLockedYaw + 0x8000;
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
