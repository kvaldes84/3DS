from pathlib import Path

def read(path):
    return Path(path).read_text(encoding="utf-8")

vehicle_h = read("source/vehicle.h")
vehicle_c = read("source/vehicle.c")
models_h = read("source/vehicle_models.h")
models_c = read("source/vehicle_models.c")
menu = read("source/menu.c")
game = read("source/game.c")
render = read("source/render.c")
npc_header = read("source/npc.h")
save_header = read("source/save.h")
save_test = read("tests/save_test.c")
collision = read("source/collision.c")
makefile = read("Makefile")
generator = read("tools/asset_pipeline/generate_original_vehicle_models.py")

for token in ("VEHICLE_MODEL_NSX", "VEHICLE_MODEL_AERO_GT",
              "VEHICLE_MODEL_RALLY_COMPACT", "VEHICLE_MODEL_V8_GRAND_TOURER",
              "VehicleDefinition",
              "VehicleModelId model_id"):
    if token not in vehicle_h:
        raise SystemExit(f"Vehicle API missing {token}")

for name in ("NSX", "AERO GT", "RALLY COMPACT", "V8 GRAND TOURER"):
    if f'"{name}"' not in vehicle_c:
        raise SystemExit(f"Vehicle definition missing {name}")

if "MENU_PAGE_VEHICLE" not in menu or "UP/DOWN CHANGE CAR" not in menu:
    raise SystemExit("Vehicle selection is not exposed by the menu")
if "vehicle_set_selected_model(selected_vehicle)" not in game:
    raise SystemExit("Selected model is not applied before renderer startup")
if "vehicle_model_get_mesh" not in render or "player_car_index_buffer" not in render:
    raise SystemExit("Player rendering is not using the selected model mesh")
if "npc_vertex_part" not in render:
    raise SystemExit("NPC NSX render data is not isolated from player model data")
if "player_definition->half_length" not in collision:
    raise SystemExit("Player collision bounds do not use selected vehicle dimensions")
if "generate-vehicle-models" not in makefile or "generate_original_vehicle_models.py" not in generator:
    raise SystemExit("Procedural vehicle mesh generation is not integrated into builds")
if "vehicle_model_get_mesh" not in models_c or "VehicleModelMesh" not in models_h:
    raise SystemExit("Reusable vehicle mesh registry is incomplete")
if "v8_grand_tourer_model.h" not in models_c or \
   "V8_GT_STATIONS" not in generator or \
   "v8_grand_tourer_model.h" not in generator:
    raise SystemExit("V8 Grand Tourer original mesh generation is incomplete")
if "V8_GT_VERTEX_COUNT" not in models_c:
    raise SystemExit("V8 Grand Tourer is missing from the runtime mesh registry")

if "NPC_COLOR_PURPLE" not in npc_header or "SAVE_PAINT_COUNT 6u" not in save_header:
    raise SystemExit("Expanded paint selection is not represented in NPC and save data")
if '"MIDNIGHT PURPLE"' not in menu or "{ 96, 54, 151 }" not in menu:
    raise SystemExit("Midnight Purple paint is missing from the menu")
if render.count("{ 96.0f / 255.0f, 54.0f / 255.0f, 151.0f / 255.0f }") != 3:
    raise SystemExit("Midnight Purple is not present in player, NPC and LOD palettes")
if "save_unlock_paint(2u, 5u)" not in save_test:
    raise SystemExit("Save-data test does not cover the sixth paint")

print("Vehicle platform audit passed: model selection, six paint finishes, rendering and collision bounds.")
