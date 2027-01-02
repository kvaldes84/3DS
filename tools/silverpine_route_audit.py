#!/usr/bin/env python3
"""Track-specific acceptance checks for the original Silverpine mountain pass."""
from pathlib import Path
from track_route_pipeline import (
    catmull,
    derivative,
    second_derivative,
    validate_route,
)

path = Path("data/tracks/silverpine-mountain-pass-route.json")
data, points, report = validate_route(path)

elevations = [point[1] for point in points]
relief = max(elevations) - min(elevations)

# Count only meaningful direction changes. A small curvature dead band avoids
# treating nearly straight samples and floating-point noise as real corners.
curvature_threshold = 0.0015
turn_signs = []
positive_samples = 0
negative_samples = 0
steps = int(data["samples_per_span"])
for span in range(len(points)):
    p0 = points[(span - 1) % len(points)]
    p1 = points[span]
    p2 = points[(span + 1) % len(points)]
    p3 = points[(span + 2) % len(points)]
    for step in range(steps):
        t = step / steps
        dx = derivative(p0[0], p1[0], p2[0], p3[0], t)
        dz = derivative(p0[2], p1[2], p2[2], p3[2], t)
        ddx = second_derivative(p0[0], p1[0], p2[0], p3[0], t)
        ddz = second_derivative(p0[2], p1[2], p2[2], p3[2], t)
        speed = (dx * dx + dz * dz) ** 0.5
        curvature = (dx * ddz - dz * ddx) / (speed ** 3)
        if curvature > curvature_threshold:
            turn_signs.append(1)
            positive_samples += 1
        elif curvature < -curvature_threshold:
            turn_signs.append(-1)
            negative_samples += 1

turn_changes = sum(
    1 for previous, current in zip(turn_signs, turn_signs[1:])
    if previous != current
)

if data["track_id"] != "silverpine_pass":
    raise SystemExit("Silverpine route ID mismatch")
if len(points) < 20:
    raise SystemExit(f"Silverpine route needs at least 20 control points: {len(points)}")
if not 3200.0 <= report["length_m"] <= 3400.0:
    raise SystemExit(f"Silverpine length outside target window: {report['length_m']:.1f}m")
if relief < 100.0:
    raise SystemExit(f"Mountain elevation relief too small: {relief:.1f}m")
if report["max_grade"] > 0.20:
    raise SystemExit(f"Mountain grade exceeds safe route limit: {report['max_grade']:.3f}")
if report["min_radius_m"] < 90.0:
    raise SystemExit(f"Mountain corner radius too tight: {report['min_radius_m']:.1f}m")
if positive_samples < 20 or negative_samples < 200 or turn_changes < 4:
    raise SystemExit(
        "Silverpine needs multiple meaningful left/right transitions: "
        f"{positive_samples} positive, {negative_samples} negative samples, "
        f"{turn_changes} changes"
    )

print(
    "Silverpine route accepted: "
    f"{report['length_m']:.1f}m, {relief:.1f}m elevation relief, "
    f"{report['min_radius_m']:.1f}m minimum radius, "
    f"{report['max_grade']:.3f} maximum grade, "
    f"{turn_changes} meaningful curvature-direction changes."
)
