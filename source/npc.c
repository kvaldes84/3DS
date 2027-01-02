#include "npc.h"
#include "environment_state.h"

#include <math.h>
#include <string.h>

#include "track.h"
#include "vehicle.h"

#define NPC_LATERAL_LIMIT 3.85f
#define NPC_PASSING_GAP 13.0f
#define NPC_PASSING_CLEARANCE 2.55f
#define NPC_OVERTAKE_OFFSET 2.80f
#define NPC_CORNER_CURVATURE_THRESHOLD 0.0025f
#define NPC_COLLISION_GAP 6.0f
#define NPC_MIN_CORNER_SPEED 10.0f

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
    float corner_lateral_acceleration;
    float racing_line_offset;
    float overtake_aggression;
    float defend_strength;
    float recovery_strength;
} NpcTuning;

typedef struct
{
    float mistake_clock;
    float mistake_remaining;
    float mistake_direction;
} NpcBehaviorState;

typedef struct
{
    float current;
    float near;
    float middle;
    float far;
    float lookahead;
} NpcCornerProfile;

/* Each opponent has a distinct pace, cornering limit, line preference,
   passing willingness, defensive tendency and recovery response. No
   rubberbanding or player-physics changes are used. */
static const NpcTuning npc_tuning[NPC_OPPONENT_COUNT] =
{
    /* Front-runner: quick, high-grip, decisive passing, light defence. */
    { 44.0f, 16.5f, 26.0f, 2.05f, -2.55f, 0.38f, 0.0f,
      31.0f, 0.70f, 1.8f, 0.18f, 11.5f, 0.65f, 0.92f, 0.25f, 1.25f },
    /* Smooth rival: consistent pace and clean, measured overtakes. */
    { 44.4f, 16.8f, 26.0f, 2.10f,  2.55f, 0.34f, 1.3f,
      28.0f, 0.75f, 2.0f, 0.20f, 11.2f, 0.55f, 0.72f, 0.55f, 1.15f },
    /* Midfield: balanced corner speed and opportunistic passing. */
    { 43.4f, 15.8f, 24.0f, 1.90f, -0.95f, 0.52f, 2.1f,
      23.0f, 0.95f, 2.5f, 0.28f, 10.0f, 0.80f, 0.68f, 0.45f, 1.30f },
    /* Defensive rival: protects its line and leaves more margin. */
    { 43.0f, 15.6f, 24.0f, 1.85f,  0.95f, 0.60f, 3.4f,
      21.0f, 1.05f, 2.8f, 0.32f,  9.6f, 0.75f, 0.45f, 0.85f, 1.45f },
    /* Fast attacker: highest pace and strongest passing intent. */
    { 44.8f, 17.2f, 27.0f, 2.20f,  0.00f, 0.30f, 4.2f,
      35.0f, 0.60f, 1.5f, 0.15f, 12.0f, 0.50f, 0.95f, 0.20f, 1.10f },
    /* Cautious rival: lower cornering limit, stronger recovery. */
    { 43.6f, 16.1f, 24.5f, 1.95f, -2.45f, 0.48f, 5.1f,
      24.0f, 0.90f, 2.4f, 0.26f,  9.4f, 0.90f, 0.55f, 0.60f, 1.55f },
    /* Steady rival: balanced pace and moderate defensive driving. */
    { 44.2f, 16.7f, 25.5f, 2.05f,  2.45f, 0.40f, 5.9f,
      27.0f, 0.80f, 2.1f, 0.22f, 10.5f, 0.70f, 0.62f, 0.50f, 1.35f }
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
static bool npc_ready;
static size_t npc_active_count;

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static bool lane_is_clear(float distance, float candidate,
                          size_t self_index)
{
    const VehicleState* player = vehicle_get_state();
    if (player != NULL)
    {
        const float player_gap = player->distance - distance;
        if (player_gap > -NPC_PASSING_GAP &&
            player_gap < NPC_PASSING_GAP &&
            fabsf(player->lateral_offset - candidate) <
                NPC_PASSING_CLEARANCE)
            return false;
    }

    for (size_t i = 0; i < npc_active_count; i++)
    {
        if (i == self_index)
            continue;

        const float gap = opponents[i].distance - distance;
        if (gap > -NPC_PASSING_GAP && gap < NPC_PASSING_GAP &&
            fabsf(opponents[i].lateral_offset - candidate) <
                NPC_PASSING_CLEARANCE)
            return false;
    }

    return true;
}

static NpcCornerProfile sample_corner_profile(
    float distance, float speed, float current_curvature)
{
    NpcCornerProfile profile = {0};
    profile.current = current_curvature;
    profile.lookahead = clampf(22.0f + speed * 0.75f, 22.0f, 55.0f);

    (void)track_sample_curvature(
        distance + profile.lookahead * 0.15f, &profile.near);
    (void)track_sample_curvature(
        distance + profile.lookahead * 0.45f, &profile.middle);
    (void)track_sample_curvature(
        distance + profile.lookahead, &profile.far);
    return profile;
}

static float calculate_racing_line_bias(
    const NpcTuning* tuning, const NpcCornerProfile* profile)
{
    const float current_abs = fabsf(profile->current);
    const float near_abs = fabsf(profile->near);
    const float middle_abs = fabsf(profile->middle);
    const float far_abs = fabsf(profile->far);
    float peak = current_abs;
    float turn_curvature = profile->current;

    if (near_abs > peak)
    {
        peak = near_abs;
        turn_curvature = profile->near;
    }
    if (middle_abs > peak)
    {
        peak = middle_abs;
        turn_curvature = profile->middle;
    }
    if (far_abs > peak)
    {
        peak = far_abs;
        turn_curvature = profile->far;
    }

    if (peak < NPC_CORNER_CURVATURE_THRESHOLD)
        return 0.0f;

    /* Positive curvature historically biases the inside line toward
       negative lateral offset in this track coordinate system. */
    const float inside_direction =
        turn_curvature > 0.0f ? -1.0f : 1.0f;
    const float outside_direction = -inside_direction;

    const bool turn_approaching =
        current_abs < NPC_CORNER_CURVATURE_THRESHOLD &&
        (near_abs >= NPC_CORNER_CURVATURE_THRESHOLD ||
         middle_abs >= NPC_CORNER_CURVATURE_THRESHOLD ||
         far_abs >= NPC_CORNER_CURVATURE_THRESHOLD);
    const bool turn_exiting =
        current_abs >= NPC_CORNER_CURVATURE_THRESHOLD &&
        middle_abs < current_abs * 0.90f &&
        far_abs < current_abs * 0.65f;

    if (turn_approaching)
        return outside_direction * tuning->racing_line_offset * 0.60f;
    if (turn_exiting)
        return outside_direction * tuning->racing_line_offset * 0.45f;

    return inside_direction * tuning->racing_line_offset;
}

static float calculate_corner_speed_limit(
    const NpcTuning* tuning, float current_speed, float cruise_speed,
    const NpcCornerProfile* profile, bool* corner_braking)
{
    const float offsets[4] = {
        0.0f,
        profile->lookahead * 0.15f,
        profile->lookahead * 0.45f,
        profile->lookahead
    };
    const float curvatures[4] = {
        profile->current, profile->near,
        profile->middle, profile->far
    };
    float target_speed = cruise_speed;

    for (unsigned i = 0; i < 4u; i++)
    {
        const float curvature = fabsf(curvatures[i]);
        if (curvature < NPC_CORNER_CURVATURE_THRESHOLD)
            continue;

        const float wet_grip =
            environment_state_get_wet_grip_multiplier();
        const float corner_speed = sqrtf(
            tuning->corner_lateral_acceleration * wet_grip / curvature);
        const float reachable_speed = sqrtf(
            corner_speed * corner_speed +
            2.0f * tuning->braking * offsets[i]);
        if (reachable_speed < target_speed)
            target_speed = reachable_speed;
    }

    target_speed = clampf(
        target_speed, NPC_MIN_CORNER_SPEED, tuning->max_speed);
    *corner_braking = target_speed < cruise_speed - 0.5f;

    (void)current_speed;
    return target_speed;
}

static float choose_target_lane(size_t index, float distance,
                                float lateral, float racing_line_target,
                                float* speed_limit, bool* overtaking,
                                bool* defending)
{
    const NpcTuning* tuning = &npc_tuning[opponents[index].profile_id];
    const NpcState* self = &opponents[index];
    float target = racing_line_target;
    float lead_gap = NPC_PASSING_GAP;
    float lead_speed = tuning->max_speed;
    bool lead_found = false;

    for (size_t i = 0; i <= npc_active_count; i++)
    {
        float other_distance;
        float other_lateral;
        float other_speed;

        if (i == npc_active_count)
        {
            const VehicleState* player = vehicle_get_state();
            if (player == NULL)
                continue;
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
        if (gap > 0.5f && gap < lead_gap &&
            fabsf(other_lateral - lateral) < NPC_PASSING_CLEARANCE)
        {
            lead_gap = gap;
            lead_speed = other_speed;
            lead_found = true;
        }
    }

    if (lead_found)
    {
        const bool can_attack =
            self->speed > lead_speed + 1.0f &&
            tuning->overtake_aggression > 0.45f;
        if (can_attack)
        {
            const float left_candidate = clampf(
                target - NPC_OVERTAKE_OFFSET,
                -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
            const float right_candidate = clampf(
                target + NPC_OVERTAKE_OFFSET,
                -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
            const bool left_clear =
                lane_is_clear(distance, left_candidate, index);
            const bool right_clear =
                lane_is_clear(distance, right_candidate, index);
            const float left_cost =
                fabsf(left_candidate - racing_line_target);
            const float right_cost =
                fabsf(right_candidate - racing_line_target);

            if (left_clear && right_clear)
                target = left_cost <= right_cost
                    ? left_candidate : right_candidate;
            else if (left_clear)
                target = left_candidate;
            else if (right_clear)
                target = right_candidate;
            else
                *speed_limit = fminf(*speed_limit,
                                     fmaxf(0.0f, lead_speed - 1.0f));

            if ((left_clear || right_clear) &&
                fabsf(target - racing_line_target) > 0.5f)
                *overtaking = true;
        }
        else
        {
            const float safe_follow_speed = lead_speed +
                fmaxf(0.0f, lead_gap - 5.0f) * 0.25f;
            *speed_limit = fminf(*speed_limit, safe_follow_speed);
        }
    }

    /* A faster car behind causes a stable defensive line, not a blocking
       manoeuvre. The rival gives up some apex bias rather than swerving. */
    const VehicleState* player = vehicle_get_state();
    if (player != NULL)
    {
        const float player_behind_gap = distance - player->distance;
        if (player_behind_gap > 0.5f && player_behind_gap < 11.0f &&
            player->speed > self->speed + 1.2f)
        {
            target = tuning->preferred_lane +
                (racing_line_target - tuning->preferred_lane) *
                (1.0f - tuning->defend_strength * 0.65f);
            *defending = true;
        }
    }

    for (size_t i = 0; i < npc_active_count; i++)
    {
        if (i == index)
            continue;
        const float closing_gap = distance - opponents[i].distance;
        if (closing_gap > 0.5f && closing_gap < 9.0f &&
            opponents[i].speed > self->speed + 1.2f &&
            fabsf(opponents[i].lateral_offset - lateral) < 2.45f)
        {
            target = tuning->preferred_lane +
                (racing_line_target - tuning->preferred_lane) *
                (1.0f - tuning->defend_strength * 0.65f);
            *defending = true;
            break;
        }
    }

    const float road_half_width = track_get_road_width() * 0.5f;
    const float safe_limit = fminf(
        NPC_LATERAL_LIMIT, fmaxf(1.5f, road_half_width - 1.0f));
    return clampf(target, -safe_limit, safe_limit);
}

static void apply_following_limit(size_t index, float target_lane,
                                  float* speed_limit)
{
    const NpcState* self = &opponents[index];
    float nearest_gap = 1000.0f;
    float lead_speed = npc_tuning[self->profile_id].max_speed;

    const VehicleState* player = vehicle_get_state();
    if (player != NULL)
    {
        const float player_gap = player->distance - self->distance;
        if (player_gap > 0.0f && player_gap < nearest_gap &&
            fabsf(player->lateral_offset - target_lane) < 2.45f)
        {
            nearest_gap = player_gap;
            lead_speed = player->speed;
        }
    }

    for (size_t i = 0; i < npc_active_count; i++)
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
        float safe_speed = fmaxf(0.0f, lead_speed + correction);
        const float closing_speed = self->speed - lead_speed;
        if (closing_speed > 0.1f)
        {
            const float time_to_collision = nearest_gap / closing_speed;
            if (time_to_collision < 1.5f)
                safe_speed = fminf(safe_speed, lead_speed - 1.0f);
        }
        if (safe_speed < *speed_limit)
            *speed_limit = safe_speed;
    }
}

void npc_init_count(size_t opponent_count)
{
    memset(opponents, 0, sizeof(opponents));
    memset(npc_behavior, 0, sizeof(npc_behavior));
    npc_active_count = opponent_count > NPC_OPPONENT_COUNT
        ? NPC_OPPONENT_COUNT : opponent_count;
    if (track_get_length() <= 0.0f)
    {
        npc_ready = false;
        npc_active_count = 0u;
        return;
    }

    for (size_t i = 0; i < npc_active_count; i++)
    {
        opponents[i].racer_id = (uint8_t)(i + 1u);
        opponents[i].profile_id = (uint8_t)i;
        opponents[i].distance = grid_distance[i];
        opponents[i].lateral_offset = grid_lateral[i];
        opponents[i].color = npc_colors[i];
        npc_behavior[i].mistake_clock = 5.0f + (float)i * 3.7f;
    }

    npc_ready = true;
}

void npc_init(void)
{
    npc_init_count(NPC_OPPONENT_COUNT);
}

void npc_set_grid_position(size_t index, float distance,
                           float lateral_offset)
{
    if (!npc_ready || index >= npc_active_count)
        return;

    NpcState* npc = &opponents[index];
    npc->distance = distance;
    npc->lateral_offset = lateral_offset;
    npc->speed = 0.0f;
    npc->steering = 0.0f;
    npc->impact_lateral_speed = 0.0f;
    npc->target_speed = 0.0f;
    npc->target_lateral = lateral_offset;
    npc->braking = false;
    npc->corner_braking = false;
    npc->overtaking = false;
    npc->defending = false;
    npc_behavior[index].mistake_clock = 5.0f + (float)index * 3.7f;
    npc_behavior[index].mistake_remaining = 0.0f;
    npc_behavior[index].mistake_direction = 0.0f;
}

void npc_update(float delta_time)
{
    if (!npc_ready || !isfinite(delta_time) ||
        delta_time <= 0.0f || delta_time > 0.1f)
        return;

    float target_speeds[NPC_OPPONENT_COUNT];
    float target_lanes[NPC_OPPONENT_COUNT];
    bool corner_braking[NPC_OPPONENT_COUNT];
    bool overtaking[NPC_OPPONENT_COUNT];
    bool defending[NPC_OPPONENT_COUNT];

    /* Decide for the whole field before integrating any opponent. */
    for (size_t i = 0; i < npc_active_count; i++)
    {
        const NpcTuning* tuning = &npc_tuning[opponents[i].profile_id];
        const float distance = opponents[i].distance;
        const float speed = opponents[i].speed;
        float current_curvature = 0.0f;
        (void)track_sample_curvature(distance, &current_curvature);

        const NpcCornerProfile profile = sample_corner_profile(
            distance, speed, current_curvature);
        const float pace_wave = 0.5f + 0.5f * sinf(
            distance * 0.003f + tuning->pace_phase);
        const float cruise_speed = tuning->max_speed -
            tuning->pace_variation * pace_wave;

        target_speeds[i] = calculate_corner_speed_limit(
            tuning, speed, cruise_speed, &profile,
            &corner_braking[i]);
        const float racing_line_bias =
            calculate_racing_line_bias(tuning, &profile);
        const float racing_line_target =
            tuning->preferred_lane + racing_line_bias;

        overtaking[i] = false;
        defending[i] = false;
        target_lanes[i] = choose_target_lane(
            i, distance, opponents[i].lateral_offset,
            racing_line_target, &target_speeds[i],
            &overtaking[i], &defending[i]);

        /* A controlled, driver-specific corner error remains rare and
           deterministic. It is suppressed if the wider line is occupied. */
        NpcBehaviorState* behavior = &npc_behavior[i];
        behavior->mistake_clock += delta_time;
        if (behavior->mistake_remaining > 0.0f)
        {
            behavior->mistake_remaining -= delta_time;
            if (behavior->mistake_remaining < 0.0f)
                behavior->mistake_remaining = 0.0f;
        }
        else if (behavior->mistake_clock >= tuning->mistake_period &&
                 fabsf(current_curvature) >=
                     NPC_CORNER_CURVATURE_THRESHOLD)
        {
            behavior->mistake_clock = 0.0f;
            behavior->mistake_remaining = tuning->mistake_duration;
            behavior->mistake_direction =
                current_curvature > 0.0f ? 1.0f : -1.0f;
        }

        if (behavior->mistake_remaining > 0.0f)
        {
            target_speeds[i] = fmaxf(
                NPC_MIN_CORNER_SPEED,
                target_speeds[i] - tuning->mistake_speed_loss);
            const float mistake_lane = clampf(
                target_lanes[i] +
                    behavior->mistake_direction *
                    tuning->mistake_line_error,
                -NPC_LATERAL_LIMIT, NPC_LATERAL_LIMIT);
            if (lane_is_clear(distance, mistake_lane, i))
                target_lanes[i] = mistake_lane;
        }

        apply_following_limit(i, target_lanes[i], &target_speeds[i]);
    }

    for (size_t i = 0; i < npc_active_count; i++)
    {
        const NpcTuning* tuning = &npc_tuning[opponents[i].profile_id];
        NpcState* npc = &opponents[i];
        npc->target_speed = target_speeds[i];
        npc->target_lateral = target_lanes[i];
        npc->corner_braking = corner_braking[i];
        npc->overtaking = overtaking[i];
        npc->defending = defending[i];

        const float speed_error = target_speeds[i] - npc->speed;
        npc->braking = speed_error < -0.35f;
        if (npc->braking)
            npc->speed -= tuning->braking * delta_time;
        else
            npc->speed += tuning->acceleration * delta_time;
        npc->speed = clampf(npc->speed, 0.0f, tuning->max_speed);

        const float road_half_width = track_get_road_width() * 0.5f;
        const float safe_limit = fminf(
            NPC_LATERAL_LIMIT, fmaxf(1.5f, road_half_width - 1.0f));
        const float recovery_amount = clampf(
            (fabsf(npc->lateral_offset) - safe_limit) / 0.8f,
            0.0f, 1.0f);
        const float recovery_multiplier =
            1.0f + recovery_amount * tuning->recovery_strength;
        const float lateral_error =
            target_lanes[i] - npc->lateral_offset;
        const float max_lane_step = tuning->lane_change_rate *
            (0.65f + npc->speed / 45.0f * 0.35f) *
            recovery_multiplier * delta_time;
        const float lane_step = clampf(
            lateral_error, -max_lane_step, max_lane_step);
        const float impact_lateral_step =
            npc->impact_lateral_speed * delta_time;
        npc->impact_lateral_speed *= expf(-5.0f * delta_time);
        npc->lateral_offset = clampf(
            npc->lateral_offset + lane_step + impact_lateral_step,
            -NPC_LATERAL_LIMIT - 0.8f, NPC_LATERAL_LIMIT + 0.8f);

        npc->steering = clampf(lateral_error * 0.55f, -1.0f, 1.0f);
        npc->distance += npc->speed * delta_time;
    }
}

void npc_apply_collision(size_t index,
                         float delta_forward_speed,
                         float delta_lateral_speed,
                         float distance_correction,
                         float lateral_correction)
{
    if (!npc_ready || index >= npc_active_count)
        return;

    NpcState* npc = &opponents[index];
    npc->speed = clampf(npc->speed + delta_forward_speed, 0.0f, 45.0f);
    npc->impact_lateral_speed = clampf(
        npc->impact_lateral_speed + delta_lateral_speed, -18.0f, 18.0f);
    npc->distance += distance_correction;
    npc->lateral_offset = clampf(
        npc->lateral_offset + lateral_correction,
        -NPC_LATERAL_LIMIT - 0.8f, NPC_LATERAL_LIMIT + 0.8f);
}

bool npc_eliminate_racer(uint8_t racer_id)
{
    if (!npc_ready || racer_id == 0u)
        return false;

    for (size_t i = 0u; i < npc_active_count; i++)
    {
        if (opponents[i].racer_id != racer_id)
            continue;

        const size_t last = npc_active_count - 1u;
        if (i != last)
        {
            opponents[i] = opponents[last];
            npc_behavior[i] = npc_behavior[last];
        }
        memset(&opponents[last], 0, sizeof(opponents[last]));
        memset(&npc_behavior[last], 0, sizeof(npc_behavior[last]));
        npc_active_count--;
        return true;
    }

    return false;
}

void npc_exit(void)
{
    npc_ready = false;
    npc_active_count = 0u;
    memset(opponents, 0, sizeof(opponents));
    memset(npc_behavior, 0, sizeof(npc_behavior));
}

const NpcState* npc_get_states(void)
{
    return npc_ready ? opponents : NULL;
}

size_t npc_get_count(void)
{
    return npc_ready ? npc_active_count : 0u;
}

unsigned npc_get_player_position(void)
{
    if (!npc_ready)
        return 1u;

    const VehicleState* player = vehicle_get_state();
    if (player == NULL)
        return 1u;

    unsigned position = 1u;
    for (size_t i = 0; i < npc_active_count; i++)
    {
        if (opponents[i].distance > player->distance)
            position++;
    }
    return position;
}
