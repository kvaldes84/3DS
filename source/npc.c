#include "npc.h"

#include <math.h>
#include <string.h>

#include "track.h"
#include "vehicle.h"

#define NPC_LATERAL_LIMIT 3.85f
#define NPC_PASSING_GAP 13.0f
#define NPC_PASSING_CLEARANCE 2.55f
#define NPC_COLLISION_GAP 6.0f
#define NPC_CORNER_APEX_OFFSET 0.65f
#define NPC_PLAYER_CONTACT_LONGITUDINAL 4.4f
#define NPC_PLAYER_CONTACT_LATERAL 1.9f

typedef struct
{
    float max_speed;
    float acceleration;
    float braking;
    float lane_change_rate;
    float preferred_lane;
    float pace_variation;
    float pace_phase;
    float mistake_period;
    float mistake_duration;
    float mistake_speed_loss;
    float mistake_line_error;
} NpcTuning;

typedef struct
{
    float mistake_clock;
    float mistake_remaining;
    float mistake_direction;
} NpcBehaviorState;

/* Pace classes are calibrated against the player's 45 m/s speed cap.
   One lead rival is a near-equal benchmark; the midfield and rear pack
   are progressively slower, so clean driving can gain positions without
   relying on catch-up boosts or changing player physics. Small, deterministic
   pace variation gives each rival a less mechanical rhythm. */
static const NpcTuning npc_tuning[NPC_OPPONENT_COUNT] =
{
    /* Two front-runners, a mixed midfield and a more error-prone rear group.
       All remain below the player's 45 m/s cap; no rubberband speed is used. */
    { 44.0f, 16.5f, 26.0f, 2.05f, -2.55f, 0.38f, 0.0f, 31.0f, 0.70f, 1.8f, 0.18f },
    { 44.4f, 16.8f, 26.0f, 2.10f,  2.55f, 0.34f, 1.3f, 28.0f, 0.75f, 2.0f, 0.20f },
    { 43.4f, 15.8f, 24.0f, 1.90f, -0.95f, 0.52f, 2.1f, 23.0f, 0.95f, 2.5f, 0.28f },
    { 43.0f, 15.6f, 24.0f, 1.85f,  0.95f, 0.60f, 3.4f, 21.0f, 1.05f, 2.8f, 0.32f },
    { 44.8f, 17.2f, 27.0f, 2.20f,  0.00f, 0.30f, 4.2f, 35.0f, 0.60f, 1.5f, 0.15f },
    { 43.6f, 16.1f, 24.5f, 1.95f, -2.45f, 0.48f, 5.1f, 24.0f, 0.90f, 2.4f, 0.26f },
    { 44.2f, 16.7f, 25.5f, 2.05f,  2.45f, 0.40f, 5.9f, 27.0f, 0.80f, 2.1f, 0.22f }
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
static NpcBehaviorState npc_behavior[NPC_OPPONENT_COUNT];
static bool npc_player_contact[NPC_OPPONENT_COUNT];
static bool player_collision_pending;
static float player_collision_intensity;
static float player_collision_pan;
static bool npc_ready;

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static void update_player_contact_events(void)
{
    const VehicleState* player = vehicle_get_state();
    const float track_length = track_get_length();
    if (player == NULL || track_length <= 0.0f)
        return;

    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        float relative_distance = opponents[i].distance - player->distance;
        relative_distance = fmodf(relative_distance, track_length);
        if (relative_distance > track_length * 0.5f)
            relative_distance -= track_length;
        else if (relative_distance < -track_length * 0.5f)
            relative_distance += track_length;

        const float lateral_distance =
            opponents[i].lateral_offset - player->lateral_offset;
        const bool was_contact = npc_player_contact[i];
        const float longitudinal_limit = was_contact
            ? NPC_PLAYER_CONTACT_LONGITUDINAL + 0.4f
            : NPC_PLAYER_CONTACT_LONGITUDINAL;
        const float lateral_limit = was_contact
            ? NPC_PLAYER_CONTACT_LATERAL + 0.2f
            : NPC_PLAYER_CONTACT_LATERAL;
        const bool contact =
            fabsf(relative_distance) <= longitudinal_limit &&
            fabsf(lateral_distance) <= lateral_limit;

        if (contact && !was_contact)
        {
            const float relative_speed =
                fabsf(opponents[i].speed - player->speed);
            const float intensity = clampf(
                0.28f + relative_speed / 30.0f, 0.28f, 0.90f);
            const float pan = clampf(lateral_distance / 4.0f, -1.0f, 1.0f);
            if (!player_collision_pending ||
                intensity > player_collision_intensity)
            {
                player_collision_pending = true;
                player_collision_intensity = intensity;
                player_collision_pan = pan;
            }
        }
        npc_player_contact[i] = contact;
    }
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

    /* If a faster rival is close behind on the same line, hold the
       driver's normal preferred lane instead of making a late, erratic
       apex move. This is a restrained defensive line choice, not a block:
       it never moves toward the following car or changes player physics. */
    const VehicleState* player = vehicle_get_state();
    const float player_closing_gap = distance - player->distance;
    if (player_closing_gap > 0.5f && player_closing_gap < 11.0f &&
        player->speed > opponents[index].speed + 1.0f &&
        fabsf(player->lateral_offset - lateral) < 2.45f &&
        fabsf(target - tuning->preferred_lane) < 1.2f)
    {
        target = tuning->preferred_lane;
    }

    for (size_t i = 0; i < NPC_OPPONENT_COUNT; i++)
    {
        if (i == index)
            continue;
        const float closing_gap = distance - opponents[i].distance;
        if (closing_gap > 0.5f && closing_gap < 9.0f &&
            opponents[i].speed > opponents[index].speed + 1.0f &&
            fabsf(opponents[i].lateral_offset - lateral) < 2.45f &&
            fabsf(target - tuning->preferred_lane) < 1.2f)
        {
            target = tuning->preferred_lane;
            break;
        }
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
    memset(npc_behavior, 0, sizeof(npc_behavior));
    memset(npc_player_contact, 0, sizeof(npc_player_contact));
    player_collision_pending = false;
    player_collision_intensity = 0.0f;
    player_collision_pan = 0.0f;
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
        /* Stagger the first controlled-error opportunity so the field does
           not all lift at the same corner or in the same lap. */
        npc_behavior[i].mistake_clock = 5.0f + (float)i * 3.7f;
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

        /* Cornering alone does not demand braking in the current player
           handling model. Keep rivals at their individual cruise speeds;
           speed reduction is introduced only by a closing collision risk. */
        const NpcTuning* tuning = &npc_tuning[i];
        const float pace_wave = 0.5f + 0.5f * sinf(
            opponents[i].distance * 0.003f + tuning->pace_phase);
        target_speeds[i] = tuning->max_speed -
            tuning->pace_variation * pace_wave;
        target_lanes[i] = choose_target_lane(
            i, opponents[i].distance, opponents[i].lateral_offset,
            curvature, &target_speeds[i]);

        /* A rare, driver-specific corner error produces a short lift and a
           slightly wide line. It is deterministic, bounded and only occurs
           on a real bend; the fastest drivers make fewer/smaller errors. */
        NpcBehaviorState* behavior = &npc_behavior[i];
        behavior->mistake_clock += delta_time;
        if (behavior->mistake_remaining > 0.0f)
        {
            behavior->mistake_remaining -= delta_time;
            if (behavior->mistake_remaining < 0.0f)
                behavior->mistake_remaining = 0.0f;
        }
        else if (behavior->mistake_clock >= tuning->mistake_period &&
                 fabsf(curvature) >= 0.0028f)
        {
            behavior->mistake_clock = 0.0f;
            behavior->mistake_remaining = tuning->mistake_duration;
            behavior->mistake_direction = curvature > 0.0f ? 1.0f : -1.0f;
        }

        if (behavior->mistake_remaining > 0.0f)
        {
            target_speeds[i] = fmaxf(
                10.0f, target_speeds[i] - tuning->mistake_speed_loss);
            const float mistake_lane = clampf(
                target_lanes[i] +
                behavior->mistake_direction * tuning->mistake_line_error,
                -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
            /* Do not let a controlled error steer into a rival or the player. */
            if (lane_is_clear(opponents[i].distance,
                              opponents[i].lateral_offset,
                              mistake_lane, i))
                target_lanes[i] = mistake_lane;
        }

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
        const float max_lane_step = tuning->lane_change_rate *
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

    update_player_contact_events();
}

void npc_exit(void)
{
    npc_ready = false;
    memset(opponents, 0, sizeof(opponents));
    memset(npc_behavior, 0, sizeof(npc_behavior));
    memset(npc_player_contact, 0, sizeof(npc_player_contact));
    player_collision_pending = false;
    player_collision_intensity = 0.0f;
    player_collision_pan = 0.0f;
}

const NpcState* npc_get_states(void)
{
    return npc_ready ? opponents : NULL;
}

bool npc_consume_player_collision_event(float* out_intensity,
                                        float* out_pan)
{
    if (!player_collision_pending)
        return false;

    if (out_intensity != NULL)
        *out_intensity = player_collision_intensity;
    if (out_pan != NULL)
        *out_pan = player_collision_pan;

    player_collision_pending = false;
    player_collision_intensity = 0.0f;
    player_collision_pan = 0.0f;
    return true;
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
