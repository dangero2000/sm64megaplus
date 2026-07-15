#ifndef LOCKED_CAMERA_H
#define LOCKED_CAMERA_H

#include "types.h"

// Plus/accessibility camera modes: the selected camera never pans on its own,
// keeping the input-to-world mapping predictable for blind play.
enum PlusCameraMode {
    PLUS_CAM_LAKITU = 0,     // vanilla behavior, no override
    PLUS_CAM_FIRST_PERSON,   // coopdx first person ("camera glasses")
    PLUS_CAM_CHASE,          // locked behind Mario, yaw follows his facing
    PLUS_CAM_OVERHEAD,       // above Mario looking down, world-yaw locked
    PLUS_CAM_NORTH_LOCK,     // third person at a fixed world yaw
    PLUS_CAM_FREE,           // coopdx free camera
    PLUS_CAM_ROMHACK,        // coopdx romhack camera
    PLUS_CAM_TARGET_LOCK,    // accessibility target lock: forward walks toward the target
    PLUS_CAM_MODE_COUNT,
};

struct Camera;

// Fully handles the camera for the locked modes; returns true when it did.
bool locked_camera_update(struct Camera *c);

// Applies configPlusDefaultCamera's side effects (first person / free cam /
// romhack toggles) and announces the active mode. Call at session start and
// whenever the setting changes.
void locked_camera_apply_default(bool announce);

#endif // LOCKED_CAMERA_H
