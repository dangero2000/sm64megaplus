#ifndef NAV_CUES_H
#define NAV_CUES_H

#include "types.h"

// Accessibility navigation cues: important silent objects emit periodic
// positional sounds so they can be located by ear. Nothing steers the
// player; things simply hum where they stand.
void nav_cues_update(void);

// True when level geometry blocks the straight line from Mario's ears to
// the given world position (shared with the target lock camera).
bool nav_cue_occluded(Vec3f worldPos);

#endif // NAV_CUES_H
