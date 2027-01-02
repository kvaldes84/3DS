#include "vehicle.h"
#include "vehicle_models.h"
#include "track.h"

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

float track_get_length(void) { return 1000.0f; }
float track_get_road_width(void) { return 12.0f; }
float track_get_shoulder_width(void) { return 2.0f; }

bool track_sample(float distance, float lateral_offset, TrackPose* pose)
{
    (void)distance;
    (void)lateral_offset;
    if (pose == NULL)
        return false;
    memset(pose, 0, sizeof(*pose));
    pose->forward[2] = 1.0f;
    pose->right[0] = 1.0f;
    pose->up[1] = 1.0f;
    return true;
}

static float run_acceleration_test(VehicleModelId model_id)
{
    InputState input;
    memset(&input, 0, sizeof(input));
    input.accelerate = true;
    assert(vehicle_set_selected_model(model_id));
    vehicle_init();
    for (unsigned i = 0u; i < 10u; i++)
        vehicle_update(&input, 0.1f);
    return vehicle_get_state()->speed;
}

static void test_vehicle_definitions_and_selection(void)
{
    const VehicleDefinition* nsx = vehicle_get_definition(VEHICLE_MODEL_NSX);
    const VehicleDefinition* aero = vehicle_get_definition(VEHICLE_MODEL_AERO_GT);
    const VehicleDefinition* rally = vehicle_get_definition(VEHICLE_MODEL_RALLY_COMPACT);
    const VehicleDefinition* v8 =
        vehicle_get_definition(VEHICLE_MODEL_V8_GRAND_TOURER);

    assert(strcmp(nsx->name, "NSX") == 0);
    assert(strcmp(aero->name, "AERO GT") == 0);
    assert(strcmp(rally->name, "RALLY COMPACT") == 0);
    assert(strcmp(v8->name, "V8 GRAND TOURER") == 0);
    assert(aero->max_speed > nsx->max_speed);
    assert(rally->max_lateral_acceleration > nsx->max_lateral_acceleration);
    assert(aero->half_length > nsx->half_length);
    assert(rally->half_length < nsx->half_length);
    assert(v8->half_length > aero->half_length);
    assert(v8->wheelbase > nsx->wheelbase);

    assert(vehicle_set_selected_model(VEHICLE_MODEL_AERO_GT));
    vehicle_init();
    assert(vehicle_get_state()->model_id == VEHICLE_MODEL_AERO_GT);
    vehicle_set_grid_position(12.0f, 0.5f);
    assert(vehicle_get_state()->model_id == VEHICLE_MODEL_AERO_GT);
    assert(fabsf(vehicle_get_state()->distance - 12.0f) < 0.001f);

    assert(vehicle_set_selected_model(VEHICLE_MODEL_RALLY_COMPACT));
    vehicle_init();
    assert(vehicle_get_state()->model_id == VEHICLE_MODEL_RALLY_COMPACT);
    assert(!vehicle_set_selected_model((VehicleModelId)99));
    assert(vehicle_get_selected_model() == VEHICLE_MODEL_RALLY_COMPACT);
    assert(vehicle_set_selected_model(VEHICLE_MODEL_V8_GRAND_TOURER));
    vehicle_init();
    assert(vehicle_get_state()->model_id == VEHICLE_MODEL_V8_GRAND_TOURER);
}

static void test_model_mesh_registry(void)
{
    assert(vehicle_model_get_mesh(VEHICLE_MODEL_NSX) == NULL);

    for (VehicleModelId id = VEHICLE_MODEL_AERO_GT;
         id < VEHICLE_MODEL_COUNT; id++)
    {
        const VehicleModelMesh* mesh = vehicle_model_get_mesh(id);
        assert(mesh != NULL);
        assert(mesh->vertex_count > 0u);
        assert(mesh->index_count > 0u);
        assert((mesh->index_count % 3u) == 0u);
        assert(mesh->part_count == NSX_PART_COUNT);
        assert(mesh->lod_vertex_count > 0u);
        assert(mesh->lod_vertex_count < mesh->vertex_count);
        assert(mesh->lod_index_count > 0u);
        assert(mesh->lod_part_count == NSX_PART_COUNT);
        assert(mesh->wheel_radius > 0.0f);

        for (size_t i = 0u; i < mesh->index_count; i++)
            assert(mesh->indices[i] < mesh->vertex_count);
        for (size_t i = 0u; i < mesh->lod_index_count; i++)
            assert(mesh->lod_indices[i] < mesh->lod_vertex_count);
        for (size_t part = 0u; part < mesh->part_count; part++)
            assert((size_t)mesh->parts[part].first +
                   mesh->parts[part].count <= mesh->index_count);
    }
}

static void test_model_specific_handling(void)
{
    const float nsx_speed = run_acceleration_test(VEHICLE_MODEL_NSX);
    const float aero_speed = run_acceleration_test(VEHICLE_MODEL_AERO_GT);
    const float rally_speed = run_acceleration_test(VEHICLE_MODEL_RALLY_COMPACT);
    const float v8_speed =
        run_acceleration_test(VEHICLE_MODEL_V8_GRAND_TOURER);
    assert(rally_speed > v8_speed);
    assert(v8_speed > nsx_speed);
    assert(nsx_speed > aero_speed);
}

int main(void)
{
    test_vehicle_definitions_and_selection();
    test_model_mesh_registry();
    test_model_specific_handling();
    puts("Vehicle platform tests passed.");
    return 0;
}
