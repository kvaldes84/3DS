#!/usr/bin/env python3
"""Audit the hybrid static-bake and dynamic-car PICA200 shadow pipeline."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
render = (ROOT / "source/render.c").read_text()
road_shader = (ROOT / "source/road.v.pica").read_text()
environment = (ROOT / "source/environment.c").read_text()
environment_h = (ROOT / "source/environment.h").read_text()

required_render = (
    "build_scene_shadow_map",
    "sample_shadow_strength",
    "environment_get_shadow_casters",
    "environment_get_ground_vertex_count",
    "GPU_TEX_SHADOW_2D",
    "C3D_TexInitWithParams",
    "C3D_TexFlush(&road_shadow_texture)",
    "C3D_TexDelete(&road_shadow_texture)",
    "C3D_TexInitShadow",
    "C3D_RenderTargetCreateFromTex",
    "update_car_shadow_map",
    "GPU_FRAGOPMODE_SHADOW",
    "C3D_FragOpShadow",
    "C3D_LightEnvShadowMode",
    "C3D_LightEnvShadowSel(&road_light_env, 0)",
    "C3D_TexBind(0, &shadow_texture)",
    "C3D_TexShadowParams(false, SHADOW_MAP_BIAS)",
    "C3D_TexShadowParams(false, 0.0f)",
    "shadow_matrix_location",
    "environment_get_ground_vertex_count()",
    "sample_shadow_strength(source->position)",
    "sample_shadow_strength(environment_mesh[i].position)",
    "shadow_map_ready",
)
for token in required_render:
    if token not in render:
        raise SystemExit(f"Hybrid shadow renderer is missing: {token}")

if ".out - texcoord0w outtc0.p" not in road_shader or \
   "mov outtc0.p, -r2.zzzz" not in road_shader:
    raise SystemExit("Road shader does not use Picasso's documented texcoord0w output mapping")

required_environment_c = (
    "EnvironmentShadowCaster",
    "MAX_ENVIRONMENT_SHADOW_CASTERS",
    "register_shadow_caster",
    "environment_shadow_caster_count",
    "environment_ground_vertex_count",
    "environment_get_shadow_casters",
    "environment_get_ground_vertex_count",
)
for token in required_environment_c:
    if token not in environment:
        raise SystemExit(f"Static environment caster implementation is missing: {token}")

required_environment_h = (
    "EnvironmentShadowCaster",
    "environment_get_shadow_casters",
    "environment_get_ground_vertex_count",
)
for token in required_environment_h:
    if token not in environment_h:
        raise SystemExit(f"Static environment caster interface is missing: {token}")

if "road_shadow_texture" in render[render.index("static void update_car_shadow_map"):]:
    # The temporary global map is only used during initialization. The dynamic
    # local map is the only shadow texture sampled during the race.
    draw_start = render.index("static void update_car_shadow_map")
    draw_code = render[draw_start:]
    if "C3D_TexBind(0, &road_shadow_texture)" in draw_code:
        raise SystemExit("Temporary static map is still bound during the race")

static_bake_end = render.index("C3D_TexDelete(&road_shadow_texture)")
road_bake = render.index("sample_shadow_strength(source->position)")
ground_bake = render.index("sample_shadow_strength(environment_mesh[i].position)")
if static_bake_end < max(road_bake, ground_bake):
    raise SystemExit("Static map is released before road/ground vertex baking")

render_draw = render[render.index("void render_draw("):]
if render_draw.count("update_car_shadow_map(&pose)") != 1:
    raise SystemExit("Dynamic car shadow map must be generated once per frame")
if render_draw.index("update_car_shadow_map(&pose)") > render_draw.index("render_draw_eye(target_left"):
    raise SystemExit("Dynamic shadow map is updated after the left-eye draw")

exit_start = render.index("void render_exit(void)")
exit_code = render[exit_start:]
for token in ("C3D_TexDelete(&road_shadow_texture)",
              "C3D_RenderTargetDelete(shadow_target)",
              "C3D_TexDelete(&shadow_texture)"):
    if token not in exit_code:
        raise SystemExit(f"Shadow resource cleanup is missing: {token}")

print("Hybrid shadow audit passed: static terrain/road bake, dynamic car shadow pass, Picasso depth output and resource cleanup.")
