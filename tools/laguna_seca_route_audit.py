#!/usr/bin/env python3
"""Geometry checks for the pre-1988 Laguna Seca arcade reconstruction."""

from __future__ import annotations

import math
import pathlib
import re
import sys


def catmull(p0: float, p1: float, p2: float, p3: float, t: float) -> float:
    t2 = t * t
    t3 = t2 * t
    return 0.5 * (
        2.0 * p1
        + (-p0 + p2) * t
        + (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2
        + (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3
    )


def catmull_d1(p0: float, p1: float, p2: float, p3: float, t: float) -> float:
    return 0.5 * (
        (-p0 + p2)
        + 2.0 * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t
        + 3.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t * t
    )


def catmull_d2(p0: float, p1: float, p2: float, p3: float, t: float) -> float:
    return 0.5 * (
        2.0 * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3)
        + 6.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t
    )


def orient(a, b, c) -> float:
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def on_segment(a, b, p, eps=1.0e-6) -> bool:
    return (
        min(a[0], b[0]) - eps <= p[0] <= max(a[0], b[0]) + eps
        and min(a[1], b[1]) - eps <= p[1] <= max(a[1], b[1]) + eps
    )


def segments_intersect(a, b, c, d) -> bool:
    eps = 1.0e-6
    o1, o2 = orient(a, b, c), orient(a, b, d)
    o3, o4 = orient(c, d, a), orient(c, d, b)
    if ((o1 > eps and o2 < -eps) or (o1 < -eps and o2 > eps)) and (
        (o3 > eps and o4 < -eps) or (o3 < -eps and o4 > eps)
    ):
        return True
    return (
        (abs(o1) <= eps and on_segment(a, b, c))
        or (abs(o2) <= eps and on_segment(a, b, d))
        or (abs(o3) <= eps and on_segment(c, d, a))
        or (abs(o4) <= eps and on_segment(c, d, b))
    )


def assert_no_polyline_intersections(points, label: str, allow_adjacent=True) -> None:
    count = len(points)
    for i in range(count):
        a, b = points[i], points[(i + 1) % count]
        for j in range(i + 1, count):
            if allow_adjacent and (
                j == i + 1 or (i == 0 and j == count - 1)
            ):
                continue
            c, d = points[j], points[(j + 1) % count]
            if segments_intersect(a, b, c, d):
                raise SystemExit(
                    f"{label} intersection between sampled segments {i} and {j}"
                )


def main() -> int:
    path = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else "source/track.c")
    source = path.read_text(encoding="utf-8")
    match = re.search(
        r"static const TrackControlPoint laguna_seca_control_points\[\] =\s*\{(.*?)^\};",
        source,
        re.S | re.M,
    )
    if not match:
        raise SystemExit("Laguna Seca control-point array was not found")

    points = [
        tuple(float(value) for value in row)
        for row in re.findall(
            r"\{\s*(-?[0-9.]+),\s*(-?[0-9.]+),\s*(-?[0-9.]+)\s*\}",
            match.group(1),
        )
    ]
    if len(points) < 20:
        raise SystemExit(f"Too few Laguna control points: {len(points)}")

    # TrackControlPoint order is X, elevation, Z.
    xz = [(point[0], point[2]) for point in points]
    elevations = [point[1] for point in points]
    area = 0.5 * sum(
        xz[i][0] * xz[(i + 1) % len(xz)][1]
        - xz[(i + 1) % len(xz)][0] * xz[i][1]
        for i in range(len(xz))
    )
    if area >= 0.0:
        raise SystemExit("Route direction is not clockwise in the project X/Z convention")

    steps = 96
    samples = []
    left_edge = []
    right_edge = []
    radii = []
    grades = []
    for i in range(len(points)):
        p0, p1 = points[(i - 1) % len(points)], points[i]
        p2, p3 = points[(i + 1) % len(points)], points[(i + 2) % len(points)]
        for step in range(steps):
            t = step / steps
            x = catmull(p0[0], p1[0], p2[0], p3[0], t)
            y = catmull(p0[1], p1[1], p2[1], p3[1], t)
            z = catmull(p0[2], p1[2], p2[2], p3[2], t)
            dx = catmull_d1(p0[0], p1[0], p2[0], p3[0], t)
            dz = catmull_d1(p0[2], p1[2], p2[2], p3[2], t)
            ddx = catmull_d2(p0[0], p1[0], p2[0], p3[0], t)
            ddz = catmull_d2(p0[2], p1[2], p2[2], p3[2], t)
            tangent = math.hypot(dx, dz)
            if tangent < 1.0e-4:
                raise SystemExit(f"Degenerate route tangent at control span {i}, t={t:.3f}")
            curvature = abs(dx * ddz - dz * ddx) / (tangent ** 3)
            radii.append(float("inf") if curvature < 1.0e-9 else 1.0 / curvature)
            nx, nz = -dz / tangent, dx / tangent
            samples.append((x, z))
            left_edge.append((x + nx * 6.0, z + nz * 6.0))
            right_edge.append((x - nx * 6.0, z - nz * 6.0))

    # Measure centreline and 3D grade at a high sampling density.
    length = 0.0
    max_grade = 0.0
    for i, point in enumerate(samples):
        nxt = samples[(i + 1) % len(samples)]
        length += math.hypot(nxt[0] - point[0], nxt[1] - point[1])
        span = (i // steps)
        step = i % steps
        t0, t1 = step / steps, (step + 1) / steps
        p0, p1 = points[(span - 1) % len(points)], points[span]
        p2, p3 = points[(span + 1) % len(points)], points[(span + 2) % len(points)]
        y0 = catmull(p0[1], p1[1], p2[1], p3[1], t0)
        if step + 1 < steps:
            y1 = catmull(p0[1], p1[1], p2[1], p3[1], t1)
        else:
            y1 = catmull(
                points[span][1],
                points[(span + 1) % len(points)][1],
                points[(span + 2) % len(points)][1],
                points[(span + 3) % len(points)][1],
                0.0,
            )
        horizontal = math.hypot(nxt[0] - point[0], nxt[1] - point[1])
        max_grade = max(max_grade, abs(y1 - y0) / max(horizontal, 1.0e-6))

    if not 2980.0 <= length <= 3135.0:
        raise SystemExit(f"Historic route length outside 2,980–3,135 m: {length:.1f} m")
    minimum_radius = min(radii)
    if minimum_radius < 20.0:
        raise SystemExit(
            f"Corner radius too tight for a 12 m road: {minimum_radius:.1f} m"
        )
    if max_grade > 0.18:
        raise SystemExit(f"Road grade exceeds 18 percent: {max_grade * 100.0:.1f}%")

    assert_no_polyline_intersections(samples, "Centreline")
    assert_no_polyline_intersections(left_edge, "Left road edge")
    assert_no_polyline_intersections(right_edge, "Right road edge")

    elevation_range = max(elevations) - min(elevations)
    # Control points 16–18 bracket the original-layout left-right
    # Corkscrew sequence; the highest overall approach crest is earlier.
    corkscrew_drop = elevations[16] - elevations[18]
    full_corkscrew_to_exit_drop = elevations[16] - elevations[20]
    if elevation_range < 38.0:
        raise SystemExit("Elevation profile lacks a substantial climb/descent")
    if not 16.0 <= corkscrew_drop <= 24.0:
        raise SystemExit(
            f"Corkscrew drop should be approximately 18 m: {corkscrew_drop:.1f} m"
        )
    if not 28.0 <= full_corkscrew_to_exit_drop <= 38.0:
        raise SystemExit(
            "Corkscrew-to-old-T9 descent should be approximately 33 m: "
            f"{full_corkscrew_to_exit_drop:.1f} m"
        )

    print(
        "Laguna Seca 1987 route audit passed: "
        f"{len(points)} control points, {length:.1f} m centreline, "
        f"minimum radius {minimum_radius:.1f} m, "
        f"maximum grade {max_grade * 100.0:.1f}%, "
        f"{elevation_range:.1f} m elevation range; "
        "centreline and road edges do not self-intersect."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
