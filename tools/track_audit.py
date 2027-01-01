#!/usr/bin/env python3
"""Validate the permanent circuit geometry and its measured lap length."""

from __future__ import annotations

import math
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "source" / "track.c").read_text(encoding="utf-8")
MILE_METRES = 1609.344
MINIMUM_LAP_METRES = 2.0 * MILE_METRES


def macro_float(name: str) -> float:
    match = re.search(
        rf"^#define\s+{re.escape(name)}\s+([0-9]+(?:\.[0-9]+)?)f",
        SOURCE, re.MULTILINE)
    if not match:
        raise SystemExit(f"Missing {name}")
    return float(match.group(1))


def macro_int(name: str) -> int:
    match = re.search(
        rf"^#define\s+{re.escape(name)}\s+([0-9]+)u?",
        SOURCE, re.MULTILINE)
    if not match:
        raise SystemExit(f"Missing {name}")
    return int(match.group(1))


block = re.search(
    r"static const TrackControlPoint track_control_points\[\]\s*=\s*\{(.*?)\};",
    SOURCE, re.DOTALL)
if not block:
    raise SystemExit("Could not find track_control_points")

points = [
    tuple(float(value) for value in match)
    for match in re.findall(
        r"\{\s*([-+]?[0-9]+(?:\.[0-9]+)?)f,\s*"
        r"([-+]?[0-9]+(?:\.[0-9]+)?)f,\s*"
        r"([-+]?[0-9]+(?:\.[0-9]+)?)f\s*\}",
        block.group(1))
]
if len(points) < 8:
    raise SystemExit(f"Too few circuit control points: {len(points)}")

road_width = macro_float("TRACK_ROAD_WIDTH")
samples_per_span = macro_int("TRACK_SAMPLES_PER_SPAN")
if road_width < 12.0:
    raise SystemExit(f"Permanent circuit width is below 12m: {road_width:.2f}m")


def catmull(p0: float, p1: float, p2: float, p3: float, t: float) -> float:
    t2 = t * t
    t3 = t2 * t
    return 0.5 * (
        2.0 * p1 + (-p0 + p2) * t +
        (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t2 +
        (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t3)


def derivative(p0: float, p1: float, p2: float, p3: float, t: float) -> float:
    return 0.5 * (
        (-p0 + p2) +
        2.0 * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) * t +
        3.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t * t)


def second_derivative(
    p0: float, p1: float, p2: float, p3: float, t: float
) -> float:
    return 0.5 * (
        2.0 * (2.0 * p0 - 5.0 * p1 + 4.0 * p2 - p3) +
        6.0 * (-p0 + 3.0 * p1 - 3.0 * p2 + p3) * t)


def terrain_height(x: float, z: float) -> float:
    return (5.0 * math.sin(x * 0.0017) +
            4.0 * math.cos(z * 0.0021) +
            2.2 * math.sin((x + z) * 0.0011))


def sample_point(span: int, t: float) -> tuple[float, float, float]:
    count = len(points)
    p0 = points[(span - 1) % count]
    p1 = points[span % count]
    p2 = points[(span + 1) % count]
    p3 = points[(span + 2) % count]
    x = catmull(p0[0], p1[0], p2[0], p3[0], t)
    z = catmull(p0[2], p1[2], p2[2], p3[2], t)
    return x, terrain_height(x, z) + 0.5, z


def curvature(span: int, t: float) -> float:
    count = len(points)
    p0 = points[(span - 1) % count]
    p1 = points[span % count]
    p2 = points[(span + 1) % count]
    p3 = points[(span + 2) % count]
    dx = derivative(p0[0], p1[0], p2[0], p3[0], t)
    dz = derivative(p0[2], p1[2], p2[2], p3[2], t)
    ddx = second_derivative(p0[0], p1[0], p2[0], p3[0], t)
    ddz = second_derivative(p0[2], p1[2], p2[2], p3[2], t)
    speed = math.hypot(dx, dz)
    if speed < 1e-8:
        return float("inf")
    return (dx * ddz - dz * ddx) / (speed ** 3)


# Reproduce the runtime's actual sampling interval for mesh-spacing validation.
runtime_samples = []
for span in range(len(points)):
    for step in range(samples_per_span):
        runtime_samples.append(sample_point(span, step / samples_per_span))
runtime_samples.append(runtime_samples[0])

runtime_gaps = [
    math.dist(runtime_samples[i], runtime_samples[i + 1])
    for i in range(len(runtime_samples) - 1)
]
max_sample_gap = max(runtime_gaps)

# Higher-resolution samples measure the spline length and curvature profile.
high_resolution = 96
high_samples = []
first_corner_distance = None
minimum_radius = float("inf")
distance = 0.0
previous = None

for span in range(len(points)):
    for step in range(high_resolution):
        t = step / high_resolution
        current = sample_point(span, t)
        if previous is not None:
            distance += math.dist(previous, current)
        previous = current
        high_samples.append((current[0], current[2]))

        curve = abs(curvature(span, t))
        if curve > 1.0 / 300.0 and first_corner_distance is None:
            first_corner_distance = distance
        if curve > 1e-9:
            minimum_radius = min(minimum_radius, 1.0 / curve)

distance += math.dist(
    (high_samples[-1][0], terrain_height(high_samples[-1][0], high_samples[-1][1]) + 0.5,
     high_samples[-1][1]),
    (high_samples[0][0], terrain_height(high_samples[0][0], high_samples[0][1]) + 0.5,
     high_samples[0][1]))
)

# Detect non-adjacent centreline segment crossings without third-party packages.
segments = list(zip(high_samples, high_samples[1:] + high_samples[:1]))


def orient(a, b, c):
    return (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])


def on_segment(a, b, p):
    return (min(a[0], b[0]) - 1e-7 <= p[0] <= max(a[0], b[0]) + 1e-7 and
            min(a[1], b[1]) - 1e-7 <= p[1] <= max(a[1], b[1]) + 1e-7)


def intersects(a, b, c, d):
    if (max(a[0], b[0]) < min(c[0], d[0]) - 1e-7 or
            max(c[0], d[0]) < min(a[0], b[0]) - 1e-7 or
            max(a[1], b[1]) < min(c[1], d[1]) - 1e-7 or
            max(c[1], d[1]) < min(a[1], b[1]) - 1e-7):
        return False
    o1, o2 = orient(a, b, c), orient(a, b, d)
    o3, o4 = orient(c, d, a), orient(c, d, b)
    if o1 * o2 < -1e-9 and o3 * o4 < -1e-9:
        return True
    return ((abs(o1) <= 1e-7 and on_segment(a, b, c)) or
            (abs(o2) <= 1e-7 and on_segment(a, b, d)) or
            (abs(o3) <= 1e-7 and on_segment(c, d, a)) or
            (abs(o4) <= 1e-7 and on_segment(c, d, b)))


crossings = []
segment_count = len(segments)
for i, (a, b) in enumerate(segments):
    for j in range(i + 2, segment_count):
        if i == 0 and j == segment_count - 1:
            continue
        c, d = segments[j]
        if intersects(a, b, c, d):
            crossings.append((i, j))
            break
    if crossings:
        break

# The inward parallel edge is a conservative geometric lap-length check.
# For a simple closed line, its length is centreline - 2*pi*offset.
inside_line_estimate = distance - math.pi * road_width

if crossings:
    raise SystemExit(f"Track centreline self-intersects at segments {crossings[0]}")
if max_sample_gap > 8.5:
    raise SystemExit(f"Runtime mesh sample gap too large: {max_sample_gap:.2f}m")
if minimum_radius < 50.0:
    raise SystemExit(f"Corner radius too tight: {minimum_radius:.1f}m")
if first_corner_distance is None or first_corner_distance < 250.0:
    raise SystemExit(
        f"Start straight is too short: {first_corner_distance!r}m")
if inside_line_estimate < MINIMUM_LAP_METRES:
    raise SystemExit(
        f"Inside-line estimate is below 2 miles: {inside_line_estimate:.1f}m")

print(
    "Track audit passed: "
    f"{distance:.1f}m centreline ({distance / MILE_METRES:.2f}mi), "
    f"{inside_line_estimate:.1f}m conservative inside-line estimate, "
    f"{road_width:.1f}m width, "
    f"{first_corner_distance:.0f}m start straight, "
    f"{minimum_radius:.1f}m minimum radius, "
    f"{max_sample_gap:.2f}m maximum runtime sample gap."
)
