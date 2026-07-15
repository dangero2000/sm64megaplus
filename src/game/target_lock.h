#ifndef TARGET_LOCK_H
#define TARGET_LOCK_H

#include "types.h"

// The accessibility target-lock camera: the camera aims from Mario toward a
// locked target so walking forward always approaches it. Camera left/right
// cycle through nearby targets; dedicated keys re-announce and jump to the
// recommended objective.

// Handles cycle keys, target validity, and arrival announcements; call once
// per frame while the target lock camera mode is active.
void target_lock_frame(void);

// Yaw from Mario toward the current target; falls back to Mario's facing
// (and sets *hasTarget false) when nothing is locked.
s16 target_lock_camera_yaw(struct MarioState *m, u8 *hasTarget);

// Speak the current target and its distance (bindable key).
void target_lock_announce(void);

// Lock onto the recommended objective target (bindable key).
void target_lock_objective(void);

#endif // TARGET_LOCK_H
