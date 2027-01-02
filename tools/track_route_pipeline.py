#!/usr/bin/env python3
"""Validate route JSON and generate the C control-point arrays used at runtime."""
from __future__ import annotations

import argparse
import json
import math
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ROUTES = (
    ("data/tracks/north-ridge-circuit-route.json", "track_control_points"),
    ("data/tracks/long-beach-1983-route.json", "long_beach_control_points"),
    ("data/tracks/laguna-seca-1987-route.json", "laguna_seca_control_points"),
    ("data/tracks/mesa-run-desert-route.json", "mesa_run_control_points"),
    ("data/tracks/silverpine-mountain-pass-route.json", "silverpine_pass_control_points"),
)
OUTPUT = ROOT / "source" / "generated_track_routes.h"
SAMPLES_PER_SPAN_LIMIT = 8.0


def catmull(a: float, b: float, c: float, d: float, t: float) -> float:
    t2, t3 = t * t, t * t * t
    return 0.5 * (2.0 * b + (-a + c) * t
        + (2.0 * a - 5.0 * b + 4.0 * c - d) * t2
        + (-a + 3.0 * b - 3.0 * c + d) * t3)


def derivative(a: float, b: float, c: float, d: float, t: float) -> float:
    return 0.5 * ((-a + c)
        + 2.0 * (2.0 * a - 5.0 * b + 4.0 * c - d) * t
        + 3.0 * (-a + 3.0 * b - 3.0 * c + d) * t * t)


def second_derivative(a: float, b: float, c: float, d: float, t: float) -> float:
    return 0.5 * (2.0 * (2.0 * a - 5.0 * b + 4.0 * c - d)
        + 6.0 * (-a + 3.0 * b - 3.0 * c + d) * t)


def orient(a, b, c):
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def intersects(a, b, c, d, eps=1.0e-7):
    if (max(a[0], b[0]) < min(c[0], d[0]) - eps or
        max(c[0], d[0]) < min(a[0], b[0]) - eps or
        max(a[1], b[1]) < min(c[1], d[1]) - eps or
        max(c[1], d[1]) < min(a[1], b[1]) - eps):
        return False
    o1, o2 = orient(a, b, c), orient(a, b, d)
    o3, o4 = orient(c, d, a), orient(c, d, b)
    if o1 * o2 < -eps and o3 * o4 < -eps:
        return True
    def on_segment(p, q, r):
        return (min(p[0], q[0]) - eps <= r[0] <= max(p[0], q[0]) + eps and
                min(p[1], q[1]) - eps <= r[1] <= max(p[1], q[1]) + eps)
    return ((abs(o1) <= eps and on_segment(a, b, c)) or
            (abs(o2) <= eps and on_segment(a, b, d)) or
            (abs(o3) <= eps and on_segment(c, d, a)) or
            (abs(o4) <= eps and on_segment(c, d, b)))


def validate_route(path: Path):
    data = json.loads(path.read_text(encoding="utf-8"))
    required = ("track_id", "name", "units", "coordinate_convention",
                "direction", "road_width_m", "shoulder_width_m",
                "samples_per_span", "target_length_m", "length_tolerance_m",
                "control_points", "control_points_3d")
    missing = [key for key in required if key not in data]
    if missing:
        raise ValueError(f"{path}: missing fields {missing}")
    if data["units"] != "m" or data["coordinate_convention"] != "x-east-z-north":
        raise ValueError(f"{path}: route units or coordinate convention invalid")
    points = [tuple(map(float, p)) for p in data["control_points_3d"]]
    map_points = [tuple(map(float, p)) for p in data["control_points"]]
    if len(points) < 8 or len(points) != len(map_points):
        raise ValueError(f"{path}: need at least eight matching 2D/3D control points")
    if any(len(p) != 3 for p in points) or any(len(p) != 2 for p in map_points):
        raise ValueError(f"{path}: invalid control point dimensions")
    if any(not math.isfinite(v) for p in points for v in p):
        raise ValueError(f"{path}: non-finite 3D coordinate")
    for p3, p2 in zip(points, map_points):
        if abs(p3[0] - p2[0]) > 0.001 or abs(p3[2] - p2[1]) > 0.001:
            raise ValueError(f"{path}: 2D map points do not match 3D runtime points")
    if len({(p[0], p[2]) for p in points}) != len(points):
        raise ValueError(f"{path}: duplicate X/Z control point")
    if data["road_width_m"] < 12.0 or data["shoulder_width_m"] < 1.0:
        raise ValueError(f"{path}: road or shoulder width below project minimum")
    steps = int(data["samples_per_span"])
    if steps < 32 or steps > 96:
        raise ValueError(f"{path}: samples_per_span must be 32–96")

    area = 0.5 * sum(
        points[i][0] * points[(i + 1) % len(points)][2]
        - points[(i + 1) % len(points)][0] * points[i][2]
        for i in range(len(points)))
    direction = "clockwise" if area < 0.0 else "counterclockwise"
    if direction != data["direction"]:
        raise ValueError(f"{path}: winding is {direction}, expected {data['direction']}")

    samples = []
    min_radius = float("inf")
    max_grade = 0.0
    for span in range(len(points)):
        p0, p1 = points[(span - 1) % len(points)], points[span]
        p2, p3 = points[(span + 1) % len(points)], points[(span + 2) % len(points)]
        for step in range(steps):
            t = step / steps
            xyz = tuple(catmull(p0[k], p1[k], p2[k], p3[k], t) for k in range(3))
            samples.append(xyz)
            dx = derivative(p0[0], p1[0], p2[0], p3[0], t)
            dy = derivative(p0[1], p1[1], p2[1], p3[1], t)
            dz = derivative(p0[2], p1[2], p2[2], p3[2], t)
            ddx = second_derivative(p0[0], p1[0], p2[0], p3[0], t)
            ddz = second_derivative(p0[2], p1[2], p2[2], p3[2], t)
            horizontal_speed = math.hypot(dx, dz)
            if horizontal_speed < 1.0e-5:
                raise ValueError(f"{path}: degenerate tangent at span {span}, t={t:.3f}")
            curvature = abs(dx * ddz - dz * ddx) / horizontal_speed ** 3
            if curvature > 1.0e-9:
                min_radius = min(min_radius, 1.0 / curvature)
            max_grade = max(max_grade, abs(dy) / horizontal_speed)

    gaps = [math.dist(samples[i][::2], samples[(i + 1) % len(samples)][::2])
            for i in range(len(samples))]
    length = sum(math.dist(samples[i][::2], samples[(i + 1) % len(samples)][::2])
                 for i in range(len(samples)))
    max_gap = max(gaps)
    target = float(data["target_length_m"])
    tolerance = float(data["length_tolerance_m"])
    if abs(length - target) > tolerance:
        raise ValueError(f"{path}: spline length {length:.1f}m outside {target:.1f}±{tolerance:.1f}m")
    if max_gap > SAMPLES_PER_SPAN_LIMIT:
        raise ValueError(f"{path}: maximum runtime sample gap {max_gap:.2f}m exceeds {SAMPLES_PER_SPAN_LIMIT:.1f}m")
    grade_limit = float(data.get("max_grade_limit", 0.40))
    if max_grade > grade_limit:
        raise ValueError(f"{path}: grade {max_grade:.3f} exceeds limit {grade_limit:.3f}")

    segments = list(zip(samples, samples[1:] + samples[:1]))
    for i, (a3, b3) in enumerate(segments):
        a, b = (a3[0], a3[2]), (b3[0], b3[2])
        for j in range(i + 2, len(segments)):
            if i == 0 and j == len(segments) - 1:
                continue
            c3, d3 = segments[j]
            if intersects(a, b, (c3[0], c3[2]), (d3[0], d3[2])):
                raise ValueError(f"{path}: self-intersection at sampled segments {i} and {j}")

    return data, points, {
        "points": len(points), "length_m": length, "max_gap_m": max_gap,
        "min_radius_m": min_radius, "max_grade": max_grade,
        "direction": direction
    }


def render_header(routes) -> str:
    lines = [
        "/* Generated from the project track route JSON sources. */",
        "#pragma once",
        ""
    ]
    for array_name, data, points, report in routes:
        lines.append(f"static const TrackControlPoint {array_name}[] =")
        lines.append("{")
        for x, y, z in points:
            lines.append(f"    {{ {x:.6f}f, {y:.6f}f, {z:.6f}f }},")
        lines.extend(["};", ""])
    return "\n".join(lines)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--generate", action="store_true",
                        help="validate routes and write the generated C header")
    parser.add_argument("--check", action="store_true",
                        help="validate routes and compare the generated header")
    args = parser.parse_args()
    routes = []
    for path_text, array_name in ROUTES:
        path = ROOT / path_text
        data, points, report = validate_route(path)
        routes.append((array_name, data, points, report))
        print(f"{data['name']}: {report['points']} points, "
              f"{report['length_m']:.1f}m, max sample gap "
              f"{report['max_gap_m']:.2f}m, min radius "
              f"{report['min_radius_m']:.1f}m, max grade {report['max_grade']:.3f}")
    output = render_header(routes)
    if args.check:
        if not OUTPUT.exists() or OUTPUT.read_text(encoding="utf-8") != output:
            raise SystemExit("Generated track header is missing or stale")
    else:
        OUTPUT.write_text(output, encoding="utf-8")
    print(f"PASS: validated {len(routes)} track routes; "
          f"{'checked' if args.check else 'generated'} {OUTPUT.relative_to(ROOT)}")


if __name__ == "__main__":
    main()
