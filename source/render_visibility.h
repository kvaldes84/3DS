#ifndef ARCADRACER_RENDER_VISIBILITY_H
#define ARCADRACER_RENDER_VISIBILITY_H

#include <stdbool.h>

#include "track.h"

bool render_visibility_npc(const TrackPose* player_pose,
                           const TrackPose* npc_pose,
                           float relative_distance);

#endif
