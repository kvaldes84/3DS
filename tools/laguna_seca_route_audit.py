#!/usr/bin/env python3
"""Geometry audit for the provisional 1987-era Laguna Seca route."""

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


def orient(a, b, c) -> float:
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def segments_intersect(a, b, c, d) -> bool:
    o1 = orient(a, b, c)
    o2 = orient(a, b, d)
    o3 = orient(c, d, a)
    o4 = orient(c, d, b)
    return o1 * o2 < -1.0e-7 and o3 * o4 < -1.0e-7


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
            r"\{\s*(-?[0-9.]+)f,\s*(-?[0-9.]+)f,\s*(-?[0-9.]+)f\s*\}",
            match.group(1),
        )
    ]
    if len(points) < 16:
        raise SystemExit(f"Too few Laguna control points: {len(points)}")

    # TrackControlPoint order is X, elevation, Z.
    xz = [(point[0], point[2]) for point in points]
    elevations = [point[1] for point in points]
    samples = []
    steps = 44
    for i in range(len(points)):
        p0 = points[(i - 1) % len(points)]
        p1 = points[i]
        p2 = points[(i + 1) % len(points)]
        p3 = points[(i + 2) % len(points)]
        for step in range(steps):
            t = step / steps
            samples.append((
                catmull(p0[0], p1[0], p2[0], p3[0], t),
                catmull(p0[2], p1[2], p2[2], p3[2], t),
            ))

    area = sum(
        xz[i][0] * xz[(i + 1) % len(xz)][1]
        - xz[(i + 1) % len(xz)][0] * xz[i][1]
        for i in range(len(xz))
    ) * 0.5
    if area >= 0.0:
        raise SystemExit("Route direction is not clockwise in the project X/Z convention")

    length = 0.0
    for i, point in enumerate(samples):
        following = samples[(i + 1) % len(samples)]
        length += math.hypot(following[0] - point[0], following[1] - point[1])
    if not 3000.0 <= length <= 3120.0:
        raise SystemExit(f"Historic route length outside 3,000–3,120 m: {length:.1f} m")

    # Non-adjacent sampled road segments must not cross.
    count = len(samples)
    for i in range(count):
        a, b = samples[i], samples[(i + 1) % count]
        for j in range(i + 2, count):
            if (j + 1) % count == i:
                continue
            if segments_intersect(a, b, samples[j], samples[(j + 1) % count]):
                raise SystemExit(f"Route self-intersection between sampled segments {i} and {j}")

    highest_index = max(range(len(elevations)), key=elevations.__getitem__)
    highest = elevations[highest_index]
    next_section = elevations[highest_index + 1:highest_index + 6]
    if not next_section:
        next_section = elevations[:5]
    corkscrew_drop = highest - min(next_section)
    largest_step_drop = max(
        elevations[i] - elevations[(i + 1) % len(elevations)]
        for i in range(len(elevations))
    )
    if highest - min(elevations) < 38.0:
        raise SystemExit("Elevation profile lacks the required substantial climb/descent")
    if largest_step_drop < 16.0 or corkscrew_drop < 30.0:
        raise SystemExit(
            "Corkscrew profile is too shallow: "
            f"step={largest_step_drop:.1f} m, section={corkscrew_drop:.1f} m"
        )

    print(
        "Laguna Seca 1987 route audit passed: "
        f"{len(points)} control points, {length:.1f} m centreline, "
        f"{highest - min(elevations):.1f} m elevation range, "
        f"{largest_step_drop:.1f} m steepest control-point drop, no self-intersections."
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
