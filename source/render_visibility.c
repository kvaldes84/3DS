#include "render_visibility.h"

#include <math.h>

#define NPC_RENDER_REAR_DISTANCE 36.0f
#define NPC_RENDER_FORWARD_DISTANCE 220.0f
#define CAMERA_REAR_OFFSET 9.0f
#define CAMERA_NEAR_DEPTH -2.0f
#define CAMERA_FAR_DEPTH 240.0f
#define CAMERA_HORIZONTAL_TANGENT 0.92f
#define CAMERA_FRUSTUM_MARGIN 18.0f

bool render_visibility_npc(const TrackPose* player_pose,
                           const TrackPose* npc_pose,
                           float relative_distance)
{
    if (player_pose == NULL || npc_pose == NULL ||
        !isfinite(relative_distance) ||
        relative_distance < -NPC_RENDER_REAR_DISTANCE ||
        relative_distance > NPC_RENDER_FORWARD_DISTANCE)
        return false;

    const float dx = npc_pose->position[0] - player_pose->position[0];
    const float dy = npc_pose->position[1] - player_pose->position[1];
    const float dz = npc_pose->position[2] - player_pose->position[2];

    /* Approximate the chase-camera origin behind the player and project
       the candidate into the player's track-aligned camera frame. The
       margin deliberately absorbs camera smoothing and road elevation. */
    const float depth = dx * player_pose->forward[0] +
                        dy * player_pose->forward[1] +
                        dz * player_pose->forward[2] +
                        CAMERA_REAR_OFFSET;
    if (!isfinite(depth) || depth < CAMERA_NEAR_DEPTH ||
        depth > CAMERA_FAR_DEPTH)
        return false;

    const float lateral = dx * player_pose->right[0] +
                          dy * player_pose->right[1] +
                          dz * player_pose->right[2];
    if (!isfinite(lateral))
        return false;

    const float half_width =
        fmaxf(depth, 0.0f) * CAMERA_HORIZONTAL_TANGENT +
        CAMERA_FRUSTUM_MARGIN;
    return fabsf(lateral) <= half_width;
}
