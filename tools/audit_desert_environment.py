from pathlib import Path

def read(path):
    return Path(path).read_text(encoding="utf-8")

track = read("source/track.c")
menu = read("source/menu.c")
environment = read("source/environment.c")
pipeline = read("tools/track_route_pipeline.py")
route = read("data/tracks/mesa-run-desert-route.json")
test = read("tests/track_environment_test.c")

checks = {
    "track definition and selection": ("mesa_run_circuit", "mesa_run_desert", "active_track_is_desert"),
    "desert ground profile": ("mesa_ridge", "active_track_is_desert"),
    "desert terrain and rock scenery": ("build_desert_terrain", "build_desert_rock_formations", "build_desert_scrub"),
    "environment selection": ("mesa_run_desert", "build_desert_terrain"),
    "menu selection": ("MESA RUN DESERT", "mesa_run_desert"),
    "route generation": ("mesa-run-desert-route.json", "mesa_run_control_points"),
    "host integration test": ("mesa_run_desert", "environment_init()")
}
sources = {
    "track definition and selection": track,
    "desert ground profile": track,
    "desert terrain and rock scenery": environment,
    "environment selection": environment,
    "menu selection": menu,
    "route generation": pipeline,
    "host integration test": test
}
for label, tokens in checks.items():
    if any(token not in sources[label] for token in tokens):
        raise SystemExit(f"Mesa Run integration incomplete: {label}")
if '"track_id": "mesa_run_desert"' not in route:
    raise SystemExit("Mesa Run route metadata is missing")
print("Mesa Run integration audit passed.")
