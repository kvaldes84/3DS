#include "npc.h"

#include <math.h>
#include <string.h>

#include "track.h"
#include "vehicle.h"

#define NPC_LATERAL_LIMIT 3.85f
#define NPC_LANE_CHANGE_RATE 2.0f
#define NPC_PASSING_GAP 13.0f
#define NPC_PASSING_CLEARANCE 2.55f
#define NPC_COLLISION_GAP 6.0f
#define NPC_CORNER_APEX_OFFSET 0.65f

typedef struct
{
    float max_speed;
    float acceleration;
    float braking;
    float lateral_acceleration;
    float preferred_lane;
} NpcTuning;

static const NpcTuning npc_tuning[NPC_OPPONENT_COUNT] =
{
    { 44.5f, 18.0f, 27.0f, 13.0f, -2.55f },
    { 45.2f, 17.4f, 26.0f, 12.5f,  2.55f },
    { 45.8f, 18.5f, 28.0f, 13.5f, -0.95f },
    { 44.0f, 17.0f, 25.0f, 12.0f,  0.95f },
    { 46.5f, 19.0f, 29.0f, 14.0f,  0.00f },
    { 45.0f, 17.8f, 26.5f, 12.5f, -2.45f },
    { 46.0f, 18.2f, 27.5f, 13.2f,  2.45f }
};

static const NpcColor npc_colors[NPC_OPPONENT_COUNT] =
{
    NPC_COLOR_YELLOW,
    NPC_COLOR_BLUE,
    NPC_COLOR_BLACK,
    NPC_COLOR_WHITE,
    NPC_COLOR_RED,
    NPC_COLOR_YELLOW,
    NPC_COLOR_BLUE
};

static const float grid_distance[NPC_OPPONENT_COUNT] =
{
     8.0f,  8.0f, -8.0f, -8.0f, -16.0f, -16.0f, -24.0f
};

static const float grid_lateral[NPC_OPPONENT_COUNT] =
{
    -2.55f, 2.55f, -2.55f, 2.55f, -2.55f, 2.55f, 0.0f
};

static NpcState opponents[NPC_OPPONENT_COUNT];
static bool npc_ready;

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static bool lane_is_clear(float distance, float lateral,
                          float candidate, size_t self_index)
{
    const VehicleState* player = vehicle_get_state();
    const float player_gap = player->distance - distance;
    if (player_gap > -NPC_PASSING_GAP &&
        player_gap < NPC_PASSING_GAP &&
        fabsf(player->lateral_offset - candidate) < NPC_PASSING_CLEARANCE)
        return false;

    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        if (i == self_index)
            continue;

        const float gap = opponents[i].distance - distance;
        if (gap > -NPC_PASSING_GAP && gap < NPC_PASSING_GAP &&
            fabsf(opponents[i].lateral_offset - candidate) <
                NPC_PASSING_CLEARANCE)
            return false;
    }

    (void)lateral;
    return true;
}

static float calculate_target_speed(size_t index, float distance,
                                    float lateral, float speed)
{
    const NpcTuning* tuning = &npc_tuning[index];
    /* Sample the upcoming road at several distances. The safe speed at
       the current point includes the braking distance, so the cars slow
       before a corner rather than reacting only when already in it. */
    static const float lookahead_distances[] =
        { 4.0f, 12.0f, 24.0f, 40.0f, 58.0f };
    float target_speed = tuning->max_speed;

    for (size_t sample = 0;
         sample < sizeof(lookahead_distances) / sizeof(lookahead_distances[0]);
         sample++)
    {
        const float ahead = lookahead_distances[sample];
        TrackPose lookahead_pose;
        if (!track_sample(distance + ahead, lateral, &lookahead_pose))
            continue;

        const float curvature = fabsf(lookahead_pose.curvature);
        if (curvature <= 0.0005f)
            continue;

        const float curve_speed = sqrtf(
            tuning->lateral_acceleration / curvature);
        const float braking_speed = sqrtf(
            curve_speed * curve_speed + 2.0f * tuning->braking *
            fmaxf(0.0f, ahead - 3.0f));
        if (braking_speed < target_speed)
            target_speed = braking_speed;
    }

    (void)speed;
    return clampf(target_speed, 10.0f, tuning->max_speed);
}

static float choose_target_lane(size_t index, float distance,
                                float lateral, float curvature,
                                float* speed_limit)
{
    const NpcTuning* tuning = &npc_tuning[index];
    float target = tuning->preferred_lane;

    /* A small apex bias gives the field more than one identical path. */
    if (curvature > 0.003f)
        target -= NPC_CORNER_APEX_OFFSET;
    else if (curvature < -0.003f)
        target += NPC_CORNER_APEX_OFFSET;

    for (size_t i = 0; i < NPC_OPPONENT_COUNT + 1u; i++)
    {
        float other_distance;
        float other_lateral;
        float other_speed;

        if (i == NPC_OPPONENT_COUNT)
        {
            const VehicleState* player = vehicle_get_state();
            other_distance = player->distance;
            other_lateral = player->lateral_offset;
            other_speed = player->speed;
        }
        else
        {
            if (i == index)
                continue;
            other_distance = opponents[i].distance;
            other_lateral = opponents[i].lateral_offset;
            other_speed = opponents[i].speed;
        }

        const float gap = other_distance - distance;
        if (gap <= 0.5f || gap >= NPC_PASSING_GAP ||
            fabsf(other_lateral - lateral) >= NPC_PASSING_CLEARANCE)
            continue;

        const float left_candidate = clampf(
            target - 2.35f, -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
        const float right_candidate = clampf(
            target + 2.35f, -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
        const bool left_clear = lane_is_clear(
            distance, lateral, left_candidate, index);
        const bool right_clear = lane_is_clear(
            distance, lateral, right_candidate, index);

        if (left_clear && right_clear)
            target = (index & 1u) ? right_candidate : left_candidate;
        else if (left_clear)
            target = left_candidate;
        else if (right_clear)
            target = right_candidate;
        else if (gap < NPC_COLLISION_GAP && other_speed < *speed_limit)
            *speed_limit = fmaxf(10.0f, other_speed - 1.5f);
    }

    return clampf(target, -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
}

static void apply_following_limit(size_t index, float target_lane,
                                 float* speed_limit)
{
    const NpcState* self = &opponents[index];
    float nearest_gap = 1000.0f;
    float lead_speed = npc_tuning[index].max_speed;

    const VehicleState* player = vehicle_get_state();
    const float player_gap = player->distance - self->distance;
    if (player_gap > 0.0f && player_gap < nearest_gap &&
        fabsf(player->lateral_offset - target_lane) < 2.45f)
    {
        nearest_gap = player_gap;
        lead_speed = player->speed;
    }

    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        if (i == index)
            continue;
        const float gap = opponents[i].distance - self->distance;
        if (gap > 0.0f && gap < nearest_gap &&
            fabsf(opponents[i].lateral_offset - target_lane) < 2.45f)
        {
            nearest_gap = gap;
            lead_speed = opponents[i].speed;
        }
    }

    if (nearest_gap < 1000.0f)
    {
        const float desired_gap = 4.5f + self->speed * 0.36f;
        const float correction = (nearest_gap - desired_gap) * 1.15f;
        const float safe_speed = fmaxf(0.0f, lead_speed + correction);
        if (safe_speed < *speed_limit)
            *speed_limit = safe_speed;
    }
}

void npc_init(void)
{
    memset(opponents, 0, sizeof(opponents));
    const float track_length = track_get_length();
    if (track_length <= 0.0f)
    {
        npc_ready = false;
        return;
    }

    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        opponents[i].distance = grid_distance[i];
        opponents[i].lateral_offset = grid_lateral[i];
        opponents[i].speed = 0.0f;
        opponents[i].steering = 0.0f;
        opponents[i].braking = false;
        opponents[i].color = npc_colors[i];
    }

    npc_ready = true;
}

void npc_update(float delta_time)
{
    if (!npc_ready || !isfinite(delta_time) ||
        delta_time <= 0.0f || delta_time > 0.1f)
        return;

    float target_speeds[NPC_OPPONENT_COUNT];
    float target_lanes[NPC_OPPONENT_COUNT];

    /* Read all opponents before integrating any of them. This avoids
       update-order bias in passing and collision-avoidance decisions. */
    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        TrackPose pose;
        float curvature = 0.0f;
        if (track_sample(opponents[i].distance, 0.0f, &pose))
            curvature = pose.curvature;

        target_speeds[i] = calculate_target_speed(
            i, opponents[i].distance, opponents[i].lateral_offset,
            opponents[i].speed);
        target_lanes[i] = choose_target_lane(
            i, opponents[i].distance, opponents[i].lateral_offset,
            curvature, &target_speeds[i]);
        apply_following_limit(i, target_lanes[i], &target_speeds[i]);
    }

    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        const NpcTuning* tuning = &npc_tuning[i];
        NpcState* npc = &opponents[i];
        const float speed_error = target_speeds[i] - npc->speed;
        npc->braking = speed_error < -0.35f;

        if (npc->braking)
            npc->speed -= tuning->braking * delta_time;
        else
            npc->speed += tuning->acceleration * delta_time;

        npc->speed = clampf(npc->speed, 0.0f, tuning->max_speed);

        const float lateral_error = target_lanes[i] - npc->lateral_offset;
        const float max_lane_step = NPC_LANE_CHANGE_RATE *
            (0.65f + npc->speed / 45.0f * 0.35f) * delta_time;
        const float lane_step = clampf(
            lateral_error, -max_lane_step, max_lane_step);
        npc->lateral_offset = clampf(
            npc->lateral_offset + lane_step,
            -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);

        npc->steering = clampf(
            lateral_error * 0.55f, -1.0f, 1.0f);
        npc->distance += npc->speed * delta_time;
    }
}

void npc_exit(void)
{
    npc_ready = false;
    memset(opponents, 0, sizeof(opponents));
}

const NpcState* npc_get_states(void)
{
    return npc_ready ? opponents : NULL;
}

size_t npc_get_count(void)
{
    return npc_ready ? NPC_OPPONENT_COUNT : 0u;
}

unsigned npc_get_player_position(void)
{
    if (!npc_ready)
        return 1u;

    const VehicleState* player = vehicle_get_state();
    unsigned position = 1u;
    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        if (opponents[i].distance > player->distance)
            position++;
    }
    return position;
}
