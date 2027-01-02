#!/usr/bin/env python3
"""Audit a provisional Long Beach 1983 centreline JSON file.

Input format:
{
  "units": "m",
  "target_length_m": 3275.0,
  "length_tolerance_m": 35.0,
  "direction": "clockwise",
  "coordinate_convention": "x-east-z-north",
  "control_points": [[x, z], ...]
}

Coordinates are an open list of unique points; closure is implicit. The tool
samples a closed Catmull-Rom spline to approximate the runtime track length,
checks the polygon for self-intersections, and checks winding. It deliberately
does not manufacture route geometry or rescale the route to force a length
match: the input points must be independently traced from historical evidence.
"""
from __future__ import annotations

import json
import math
import pathlib
import sys

SAMPLES_PER_SPAN = 44
MIN_POINTS = 8


def catmull(p0: float, p1: float, p2: float, p3: float, t: float) -> float:
    t2, t3 = t * t, t * t * t
    return 0.5 * (
        2 * p1 + (-p0 + p2) * t
        + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2
        + (-p0 + 3 * p1 - 3 * p2 + p3) * t3
    )


def sample(points: list[tuple[float, float]]) -> list[tuple[float, float]]:
    result = []
    count = len(points)
    for span in range(count):
        p0, p1 = points[(span - 1) % count], points[span]
        p2, p3 = points[(span + 1) % count], points[(span + 2) % count]
        for step in range(SAMPLES_PER_SPAN):
            t = step / SAMPLES_PER_SPAN
            result.append((
                catmull(p0[0], p1[0], p2[0], p3[0], t),
                catmull(p0[1], p1[1], p2[1], p3[1], t),
            ))
    return result


def cross(a, b, c):
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def on_segment(a, b, p, eps=1e-7):
    return (min(a[0], b[0]) - eps <= p[0] <= max(a[0], b[0]) + eps
            and min(a[1], b[1]) - eps <= p[1] <= max(a[1], b[1]) + eps)


def intersects(a, b, c, d):
    o1, o2, o3, o4 = cross(a, b, c), cross(a, b, d), cross(c, d, a), cross(c, d, b)
    if ((o1 > 1e-7 and o2 < -1e-7) or (o1 < -1e-7 and o2 > 1e-7)) and \
       ((o3 > 1e-7 and o4 < -1e-7) or (o3 < -1e-7 and o4 > 1e-7)):
        return True
    return ((abs(o1) <= 1e-7 and on_segment(a, b, c))
            or (abs(o2) <= 1e-7 and on_segment(a, b, d))
            or (abs(o3) <= 1e-7 and on_segment(c, d, a))
            or (abs(o4) <= 1e-7 and on_segment(c, d, b)))


def signed_area(points):
    return 0.5 * sum(
        points[i][0] * points[(i + 1) % len(points)][1]
        - points[(i + 1) % len(points)][0] * points[i][1]
        for i in range(len(points))
    )


def main(path: str) -> int:
    data = json.loads(pathlib.Path(path).read_text(encoding="utf-8"))
    if data.get("units") != "m":
        raise SystemExit("FAIL: route coordinates must use metres")
    points = [tuple(map(float, p)) for p in data.get("control_points", [])]
    if len(points) < MIN_POINTS:
        raise SystemExit(f"FAIL: need at least {MIN_POINTS} traced control points")
    if len(set(points)) != len(points):
        raise SystemExit("FAIL: duplicate control points")
    runtime_points = [tuple(map(float, p))
                      for p in data.get("control_points_3d", [])]
    if len(runtime_points) != len(points):
        raise SystemExit("FAIL: runtime 3D points do not match the map route")
    if any(abs(p3[0] - p2[0]) > 0.001 or
           abs(p3[2] - p2[1]) > 0.001
           for p3, p2 in zip(runtime_points, points)):
        raise SystemExit("FAIL: map route and runtime 3D route coordinates differ")
    if data.get("road_width_m", 0.0) < 12.0:
        raise SystemExit("FAIL: road width is below 12 m")
    if data.get("samples_per_span", 0) < 32:
        raise SystemExit("FAIL: runtime spline sampling density is too low")
    if any(not math.isfinite(v) for p in points for v in p):
        raise SystemExit("FAIL: non-finite route coordinate")

    sampled = sample(points)
    length = sum(math.dist(sampled[i], sampled[(i + 1) % len(sampled)])
                 for i in range(len(sampled)))
    area = signed_area(points)
    convention = data.get("coordinate_convention")
    direction = data.get("direction")
    if convention != "x-east-z-north":
        raise SystemExit("FAIL: coordinate_convention must be x-east-z-north")
    # With X east and Z north, negative shoelace area is clockwise on a north-up map.
    actual_direction = "clockwise" if area < 0 else "counterclockwise"
    if direction != actual_direction:
        raise SystemExit(f"FAIL: winding is {actual_direction}, expected {direction}")

    segments = list(zip(sampled, sampled[1:] + sampled[:1]))
    n = len(segments)
    crossings = []
    for i, (a, b) in enumerate(segments):
        for j in range(i + 1, n):
            if j == i or j == i + 1 or (i == 0 and j == n - 1):
                continue
            c, d = segments[j]
            if intersects(a, b, c, d):
                crossings.append((i, j))
                if len(crossings) >= 5:
                    break
        if crossings:
            break
    if crossings:
        raise SystemExit(f"FAIL: non-adjacent spline segments intersect: {crossings[0]}")

    target = float(data.get("target_length_m", 3275.0))
    tolerance = float(data.get("length_tolerance_m", 35.0))
    max_gap = max(math.dist(sampled[i], sampled[(i + 1) % len(sampled)])
                  for i in range(len(sampled)))
    print(f"Sampled centreline: {length:.2f} m")
    print(f"Target: {target:.2f} m (±{tolerance:.2f} m)")
    print(f"Control points: {len(points)}; spline samples: {len(sampled)}")
    print(f"Winding: {actual_direction}; maximum sample gap: {max_gap:.2f} m")
    if abs(length - target) > tolerance:
        raise SystemExit("FAIL: centreline length outside tolerance")
    if max_gap > 8.0:
        raise SystemExit("FAIL: spline sampling gap exceeds 8 m")
    print("PASS: Long Beach route geometry audit")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        raise SystemExit("Usage: long_beach_route_audit.py route.json")
    raise SystemExit(main(sys.argv[1]))
