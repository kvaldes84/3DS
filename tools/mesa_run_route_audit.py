#!/usr/bin/env python3
"""Acceptance checks for the original Mesa Run desert circuit."""
from pathlib import Path
import math
from track_route_pipeline import validate_route

root = Path(__file__).resolve().parents[1]
route = root / "data" / "tracks" / "mesa-run-desert-route.json"
data, points, report = validate_route(route)
inside_line = report["length_m"] - math.pi * float(data["road_width_m"])
start_straight = math.dist(points[0][::2], points[2][::2])

if inside_line < 3218.688:
    raise SystemExit(f"Inside-line estimate below 2 miles: {inside_line:.1f}m")
if report["min_radius_m"] < 100.0:
    raise SystemExit(f"Desert route has an overly tight radius: {report['min_radius_m']:.1f}m")
if report["max_grade"] > 0.20:
    raise SystemExit(f"Desert route grade exceeds 20%: {report['max_grade']:.3f}")
if start_straight < 250.0:
    raise SystemExit(f"Start straight is too short: {start_straight:.1f}m")

print(f"Mesa Run route audit passed: {report['length_m']:.1f}m centreline, "
      f"{inside_line:.1f}m inside-line estimate, {start_straight:.1f}m start "
      f"straight, {report['min_radius_m']:.1f}m minimum radius, "
      f"{report['max_grade']:.3f} maximum grade.")
