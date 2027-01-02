#!/usr/bin/env python3
"""Track-specific acceptance checks for the original Silverpine mountain pass."""
from pathlib import Path
from track_route_pipeline import validate_route

path = Path("data/tracks/silverpine-mountain-pass-route.json")
data, points, report = validate_route(path)

elevations = [point[1] for point in points]
relief = max(elevations) - min(elevations)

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
if report["min_radius_m"] < 100.0:
    raise SystemExit(f"Mountain corner radius too tight: {report['min_radius_m']:.1f}m")

print(
    "Silverpine route accepted: "
    f"{report['length_m']:.1f}m, {relief:.1f}m elevation relief, "
    f"{report['min_radius_m']:.1f}m minimum radius, "
    f"{report['max_grade']:.3f} maximum grade."
)
