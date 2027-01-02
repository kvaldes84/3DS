#ifndef ARCADERACER_VEHICLE_MODELS_H
#define ARCADERACER_VEHICLE_MODELS_H
#include <stddef.h>
#include <stdint.h>
#include "vehicle.h"
#include "../assets/source/vehicles/vehicle_model_types.h"
typedef struct
{
    const NsxVertex* vertices;
    size_t vertex_count;
    const uint16_t* indices;
    size_t index_count;
    const NsxPart* parts;
    size_t part_count;
    const NsxVertex* lod_vertices;
    size_t lod_vertex_count;
    const uint16_t* lod_indices;
    size_t lod_index_count;
    const NsxPart* lod_parts;
    size_t lod_part_count;
    float wheel_radius;
    float pod_down_rad;
} VehicleModelMesh;
const VehicleModelMesh* vehicle_model_get_mesh(VehicleModelId model_id);
#endif
