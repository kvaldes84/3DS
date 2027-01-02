from pathlib import Path

render = Path("source/render.c").read_text(encoding="utf-8")
render_h = Path("source/render.h").read_text(encoding="utf-8")
stats_h = Path("source/render_stats.h").read_text(encoding="utf-8")
diag = Path("source/diagnostics.c").read_text(encoding="utf-8")
diag_h = Path("source/diagnostics.h").read_text(encoding="utf-8")

for token in ("RENDER_DRAW_ARRAYS(", "RENDER_DRAW_ELEMENTS(",
              "render_stats.draw_calls++", "render_stats.triangles +=",
              "render_stats.visible_npcs++", "render_stats.stereo_eyes++",
              "diagnostics_set_render_stats(&render_stats)"):
    if token not in render:
        raise SystemExit(f"Render telemetry missing: {token}")
if render.count("C3D_DrawArrays(") != 1 or render.count("C3D_DrawElements(") != 1:
    raise SystemExit("Some renderer draw calls bypass the telemetry wrappers")
for token in ("environment_vertices", "track_vertices", "full_detail_npcs",
              "lod_npcs", "shadow_map_updates", "shadow_casters"):
    if token not in stats_h:
        raise SystemExit(f"RenderStats field missing: {token}")
for token in ("osGetMemRegionFree(MEMREGION_APPLICATION)", "linearSpaceFree()",
              "snapshot.frame_count % 60u"):
    if token not in diag:
        raise SystemExit(f"Memory telemetry missing: {token}")
if "application_free_bytes" not in diag_h or "linear_free_bytes" not in diag_h:
    raise SystemExit("Diagnostics snapshot lacks memory measurements")
if "render_get_stats(void)" not in render_h:
    raise SystemExit("Renderer statistics accessor missing")
print("Render and memory telemetry audit passed.")
