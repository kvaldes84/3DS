#include "collision.h"

#include <math.h>
#include <string.h>

#include "npc.h"
#include "track.h"
#include "vehicle.h"

#define COLLISION_CAR_HALF_LENGTH 2.15f
#define COLLISION_CAR_HALF_WIDTH 0.95f
#define COLLISION_PLAYER_MASS 1.20f
#define COLLISION_NPC_MASS 1.00f
#define COLLISION_RESTITUTION 0.22f
#define COLLISION_NPC_RESTITUTION 0.15f
#define COLLISION_PENETRATION_SLOP 0.025f
#define COLLISION_POSITION_STRENGTH 0.58f
#define COLLISION_BARRIER_RECOVERY_GAIN 0.035f
#define COLLISION_BARRIER_MAX_RECOVERY 0.18f
#define COLLISION_BARRIER_SPEED_LOSS 0.14f
#define COLLISION_BARRIER_MAX_SPEED_LOSS 4.0f
#define COLLISION_BARRIER_BOUNCE 1.35f
#define COLLISION_BARRIER_MIN_BOUNCE 0.75f
#define COLLISION_BARRIER_MAX_CORRECTION 0.55f
#define COLLISION_PI 3.14159265359f

typedef struct
{
    float x;
    float y;
} CollisionVector;

typedef struct
{
    float penetration;
    CollisionVector normal;
} CollisionManifold;

static bool player_npc_contact[NPC_OPPONENT_COUNT];
static bool npc_pair_contact[NPC_OPPONENT_COUNT][NPC_OPPONENT_COUNT];
static int barrier_contact_side;
static bool collision_event_pending;
static float collision_event_intensity;
static float collision_event_pan;

static float clampf(float value, float minimum, float maximum)
{
    if (value < minimum)
        return minimum;
    if (value > maximum)
        return maximum;
    return value;
}

static float dot(CollisionVector a, CollisionVector b)
{
    return a.x * b.x + a.y * b.y;
}

static float projected_radius(CollisionVector forward,
                              CollisionVector right,
                              CollisionVector axis,
                              float half_length, float half_width)
{
    return half_length * fabsf(dot(forward, axis)) +
           half_width * fabsf(dot(right, axis));
}

static bool obb_overlap(float delta_longitudinal, float delta_lateral,
                        float heading_a, float heading_b,
                        float a_half_length, float a_half_width,
                        float b_half_length, float b_half_width,
                        CollisionManifold* manifold)
{
    const float cos_a = cosf(heading_a);
    const float sin_a = sinf(heading_a);
    const float cos_b = cosf(heading_b);
    const float sin_b = sinf(heading_b);
    const CollisionVector forward_a = { cos_a, sin_a };
    const CollisionVector right_a = { -sin_a, cos_a };
    const CollisionVector forward_b = { cos_b, sin_b };
    const CollisionVector right_b = { -sin_b, cos_b };
    const CollisionVector axes[4] = {
        forward_a, right_a, forward_b, right_b
    };
    const CollisionVector delta = {
        delta_longitudinal, delta_lateral
    };

    float minimum_overlap = 100000.0f;
    CollisionVector minimum_axis = { 1.0f, 0.0f };

    for (unsigned i = 0; i < 4u; i++)
    {
        const CollisionVector axis = axes[i];
        const float radius_a = projected_radius(
            forward_a, right_a, axis, a_half_length, a_half_width);
        const float radius_b = projected_radius(
            forward_b, right_b, axis, b_half_length, b_half_width);
        const float projection = dot(delta, axis);
        const float overlap =
            radius_a + radius_b - fabsf(projection);

        if (overlap <= 0.0f)
            return false;

        if (overlap < minimum_overlap)
        {
            minimum_overlap = overlap;
            const float direction = projection >= 0.0f ? 1.0f : -1.0f;
            minimum_axis.x = axis.x * direction;
            minimum_axis.y = axis.y * direction;
        }
    }

    manifold->penetration = minimum_overlap;
    manifold->normal = minimum_axis;
    return true;
}

static float wrapped_distance(float distance, float track_length)
{
    if (track_length <= 0.0f)
        return distance;

    distance = fmodf(distance, track_length);
    if (distance > track_length * 0.5f)
        distance -= track_length;
    else if (distance < -track_length * 0.5f)
        distance += track_length;
    return distance;
}

static void record_collision_event(float intensity, float pan)
{
    intensity = clampf(intensity, 0.0f, 1.0f);
    pan = clampf(pan, -1.0f, 1.0f);
    if (!collision_event_pending || intensity > collision_event_intensity)
    {
        collision_event_pending = true;
        collision_event_intensity = intensity;
        collision_event_pan = pan;
    }
}

static void resolve_road_edge(float delta_time)
{
    const VehicleState* player = vehicle_get_state();
    const float road_width = track_get_road_width();
    const float shoulder_width = track_get_shoulder_width();
    if (player == NULL || road_width <= 0.0f)
        return;

    const float road_half_width = road_width * 0.5f;
    const float barrier_limit = road_half_width + shoulder_width;
    const float offset = player->lateral_offset;
    const float absolute_offset = fabsf(offset);
    const float side = offset >= 0.0f ? 1.0f : -1.0f;

    /* The shoulder remains drivable, but lateral momentum is gently damped
       toward the road before the hard outer boundary is reached. */
    if (absolute_offset > road_half_width)
    {
        const float outward_speed = player->lateral_speed * side;
        if (outward_speed > 0.0f)
        {
            const float recovery = fminf(
                outward_speed * COLLISION_BARRIER_RECOVERY_GAIN *
                    (delta_time * 60.0f),
                COLLISION_BARRIER_MAX_RECOVERY);
            vehicle_apply_collision(
                0.0f, -side * recovery, 0.0f, 0.0f, 0.0f);
        }
    }

    if (absolute_offset <= barrier_limit - 0.08f)
        barrier_contact_side = 0;

    if (absolute_offset <= barrier_limit)
        return;

    const bool new_contact = barrier_contact_side != (int)side;
    barrier_contact_side = (int)side;

    const float penetration = absolute_offset - barrier_limit;
    const VehicleState* current_player = vehicle_get_state();
    const float outward_speed = current_player->lateral_speed * side;
    const float lateral_impulse = outward_speed > 0.0f
        ? -side * (outward_speed * COLLISION_BARRIER_BOUNCE +
                   COLLISION_BARRIER_MIN_BOUNCE)
        : 0.0f;
    const float forward_impulse = outward_speed > 0.0f
        ? -fminf(current_player->speed * COLLISION_BARRIER_SPEED_LOSS,
                 COLLISION_BARRIER_MAX_SPEED_LOSS)
        : 0.0f;
    const float heading_impulse = outward_speed > 0.0f
        ? -side * 0.045f : 0.0f;
    const float correction = fminf(
        penetration + 0.12f, COLLISION_BARRIER_MAX_CORRECTION);

    vehicle_apply_collision(
        forward_impulse, lateral_impulse, heading_impulse,
        0.0f, -side * correction);

    if (new_contact && outward_speed > 1.0f)
    {
        const float intensity = clampf(
            0.22f + outward_speed / 20.0f, 0.22f, 0.90f);
        record_collision_event(intensity, side);
    }
}

static void resolve_player_npc(size_t index, float track_length)
{
    const VehicleState* player = vehicle_get_state();
    const NpcState* opponents = npc_get_states();
    if (player == NULL || opponents == NULL || index >= npc_get_count())
        return;

    const NpcState* npc = &opponents[index];
    const float relative_distance = wrapped_distance(
        npc->distance - player->distance, track_length);
    const float relative_lateral =
        npc->lateral_offset - player->lateral_offset;
    CollisionManifold manifold;

    const VehicleDefinition* player_definition =
        vehicle_get_definition(player->model_id);
    if (!obb_overlap(relative_distance, relative_lateral,
                     player->heading_angle, 0.0f,
                     player_definition->half_length,
                     player_definition->half_width,
                     COLLISION_CAR_HALF_LENGTH,
                     COLLISION_CAR_HALF_WIDTH, &manifold))
    {
        player_npc_contact[index] = false;
        return;
    }

    const bool new_contact = !player_npc_contact[index];
    player_npc_contact[index] = true;

    const float player_course =
        player->heading_angle - player->slip_angle;
    const CollisionVector player_velocity = {
        player->speed * cosf(player_course),
        player->speed * sinf(player_course)
    };
    const CollisionVector npc_velocity = {
        npc->speed, npc->impact_lateral_speed
    };
    const CollisionVector relative_velocity = {
        npc_velocity.x - player_velocity.x,
        npc_velocity.y - player_velocity.y
    };
    const float normal_speed = dot(relative_velocity, manifold.normal);

    const float inverse_player_mass = 1.0f / COLLISION_PLAYER_MASS;
    const float inverse_npc_mass = 1.0f / COLLISION_NPC_MASS;
    const float inverse_mass_sum =
        inverse_player_mass + inverse_npc_mass;
    float impulse = 0.0f;
    if (normal_speed < -0.25f)
    {
        impulse = -(1.0f + COLLISION_RESTITUTION) *
                  normal_speed / inverse_mass_sum;
    }

    const CollisionVector player_delta_velocity = {
        -impulse * inverse_player_mass * manifold.normal.x,
        -impulse * inverse_player_mass * manifold.normal.y
    };
    const CollisionVector npc_delta_velocity = {
        impulse * inverse_npc_mass * manifold.normal.x,
        impulse * inverse_npc_mass * manifold.normal.y
    };
    const float correction = fmaxf(
        manifold.penetration - COLLISION_PENETRATION_SLOP, 0.0f) *
        COLLISION_POSITION_STRENGTH / inverse_mass_sum;
    const CollisionVector player_correction = {
        -correction * inverse_player_mass * manifold.normal.x,
        -correction * inverse_player_mass * manifold.normal.y
    };
    const CollisionVector npc_correction = {
        correction * inverse_npc_mass * manifold.normal.x,
        correction * inverse_npc_mass * manifold.normal.y
    };
    const float heading_impulse =
        -manifold.normal.y * impulse * 0.003f;

    vehicle_apply_collision(
        player_delta_velocity.x, player_delta_velocity.y,
        heading_impulse,
        player_correction.x, player_correction.y);
    npc_apply_collision(
        index, npc_delta_velocity.x, npc_delta_velocity.y,
        npc_correction.x, npc_correction.y);

    if (new_contact && normal_speed < -1.0f)
    {
        const float intensity = clampf(
            0.22f + -normal_speed / 22.0f +
                manifold.penetration * 0.04f,
            0.22f, 0.95f);
        record_collision_event(intensity, manifold.normal.y);
    }
}

static void resolve_npc_pair(size_t first, size_t second,
                             float track_length)
{
    const NpcState* opponents = npc_get_states();
    if (opponents == NULL || first >= npc_get_count() ||
        second >= npc_get_count())
        return;

    const NpcState* a = &opponents[first];
    const NpcState* b = &opponents[second];
    const float relative_distance = wrapped_distance(
        b->distance - a->distance, track_length);
    const float relative_lateral = b->lateral_offset - a->lateral_offset;
    CollisionManifold manifold;

    if (!obb_overlap(relative_distance, relative_lateral,
                     0.0f, 0.0f,
                     COLLISION_CAR_HALF_LENGTH,
                     COLLISION_CAR_HALF_WIDTH,
                     COLLISION_CAR_HALF_LENGTH,
                     COLLISION_CAR_HALF_WIDTH, &manifold))
    {
        npc_pair_contact[first][second] = false;
        return;
    }

    npc_pair_contact[first][second] = true;
    const CollisionVector relative_velocity = {
        b->speed - a->speed,
        b->impact_lateral_speed - a->impact_lateral_speed
    };
    const float normal_speed = dot(relative_velocity, manifold.normal);
    float impulse = 0.0f;
    if (normal_speed < -0.25f)
        impulse = -(1.0f + COLLISION_NPC_RESTITUTION) *
                  normal_speed * 0.5f;

    const CollisionVector delta_a = {
        -impulse * manifold.normal.x,
        -impulse * manifold.normal.y
    };
    const CollisionVector delta_b = {
        impulse * manifold.normal.x,
        impulse * manifold.normal.y
    };
    const float correction = fmaxf(
        manifold.penetration - COLLISION_PENETRATION_SLOP, 0.0f) *
        COLLISION_POSITION_STRENGTH * 0.5f;
    const CollisionVector correction_a = {
        -correction * manifold.normal.x,
        -correction * manifold.normal.y
    };
    const CollisionVector correction_b = {
        correction * manifold.normal.x,
        correction * manifold.normal.y
    };

    npc_apply_collision(first, delta_a.x, delta_a.y,
                        correction_a.x, correction_a.y);
    npc_apply_collision(second, delta_b.x, delta_b.y,
                        correction_b.x, correction_b.y);
}

void collision_init(void)
{
    memset(player_npc_contact, 0, sizeof(player_npc_contact));
    memset(npc_pair_contact, 0, sizeof(npc_pair_contact));
    barrier_contact_side = 0;
    collision_event_pending = false;
    collision_event_intensity = 0.0f;
    collision_event_pan = 0.0f;
}

void collision_update(float delta_time)
{
    if (!isfinite(delta_time) || delta_time <= 0.0f ||
        delta_time > 0.1f)
        return;

    const float track_length = track_get_length();
    if (track_length <= 0.0f)
        return;

    resolve_road_edge(delta_time);

    const size_t count = npc_get_count();
    for (size_t i = 0; i < count; i++)
        resolve_player_npc(i, track_length);

    for (size_t i = 0; i < count; i++)
    {
        for (size_t j = i + 1u; j < count; j++)
            resolve_npc_pair(i, j, track_length);
    }
}

bool collision_consume_event(float* out_intensity, float* out_pan)
{
    if (!collision_event_pending)
        return false;

    if (out_intensity != NULL)
        *out_intensity = collision_event_intensity;
    if (out_pan != NULL)
        *out_pan = collision_event_pan;

    collision_event_pending = false;
    collision_event_intensity = 0.0f;
    collision_event_pan = 0.0f;
    return true;
}

void collision_exit(void)
{
    collision_init();
}
