#include "vehicle_models.h"
#include "../assets/source/vehicles/aero_gt/aero_gt_model.h"
#include "../assets/source/vehicles/rally_compact/rally_compact_model.h"
#include "../assets/source/vehicles/v8_grand_tourer/v8_grand_tourer_model.h"
static const VehicleModelMesh vehicle_meshes[VEHICLE_MODEL_COUNT] =
{
    { NULL, 0u, NULL, 0u, NULL, 0u, NULL, 0u, NULL, 0u, NULL, 0u, 0.0f, 0.0f },
    { aero_gt_vertices, AERO_GT_VERTEX_COUNT, aero_gt_indices, AERO_GT_INDEX_COUNT,
      aero_gt_parts, AERO_GT_PART_COUNT, aero_gt_lod_vertices, AERO_GT_LOD_VERTEX_COUNT,
      aero_gt_lod_indices, AERO_GT_LOD_INDEX_COUNT, aero_gt_lod_parts,
      AERO_GT_PART_COUNT, 0.34f, 0.0f },
    { rally_compact_vertices, RALLY_COMPACT_VERTEX_COUNT, rally_compact_indices,
      RALLY_COMPACT_INDEX_COUNT, rally_compact_parts, RALLY_COMPACT_PART_COUNT,
      rally_compact_lod_vertices, RALLY_COMPACT_LOD_VERTEX_COUNT,
      rally_compact_lod_indices, RALLY_COMPACT_LOD_INDEX_COUNT,
      rally_compact_lod_parts, RALLY_COMPACT_PART_COUNT, 0.34f, 0.0f },
    { v8_gt_vertices, V8_GT_VERTEX_COUNT, v8_gt_indices, V8_GT_INDEX_COUNT,
      v8_gt_parts, V8_GT_PART_COUNT, v8_gt_lod_vertices,
      V8_GT_LOD_VERTEX_COUNT, v8_gt_lod_indices, V8_GT_LOD_INDEX_COUNT,
      v8_gt_lod_parts, V8_GT_PART_COUNT, 0.34f, 0.0f }
};
const VehicleModelMesh* vehicle_model_get_mesh(VehicleModelId model_id)
{
    if ((unsigned)model_id >= VEHICLE_MODEL_COUNT || model_id == VEHICLE_MODEL_NSX)
        return NULL;
    return &vehicle_meshes[model_id];
}
