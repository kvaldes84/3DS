#!/usr/bin/env python3
"""Generate original, deterministic arcade-racer vehicle meshes.

The generated headers use the shared NsxVertex/NsxPart layout so the
Citro3D renderer can animate wheels and lamps through one vehicle interface.
No external assets or third-party geometry are used.
"""
from __future__ import annotations

import argparse
import math
from pathlib import Path
from typing import Iterable

RED = (190, 8, 16, 255)
DARK_RED = (105, 8, 14, 255)
GLASS = (17, 30, 43, 255)
UNDERBODY = (24, 27, 31, 255)
TIRE = (18, 20, 23, 255)
RIM = (126, 137, 148, 255)
RIM_DARK = (55, 62, 70, 255)
LAMP = (225, 48, 34, 255)
HEADLIGHT = (230, 225, 197, 255)
HOUSING = (34, 39, 45, 255)

PART_NAMES = (
    "BODY", "TAILLAMP", "POD_L", "LENS_L", "POD_R",
    "LENS_R", "WHEEL_FL", "WHEEL_FR", "WHEEL_RL", "WHEEL_RR",
)


def add(a, b):
    return tuple(a[i] + b[i] for i in range(3))


def sub(a, b):
    return tuple(a[i] - b[i] for i in range(3))


def cross(a, b):
    return (
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    )


def normalize(v):
    length = math.sqrt(sum(x * x for x in v))
    if length < 1.0e-8:
        return (0.0, 1.0, 0.0)
    return tuple(x / length for x in v)


class MeshBuilder:
    def __init__(self):
        self.vertices = []
        self.indices = []
        self.parts = []

    def begin_part(self):
        return len(self.indices)

    def triangle(self, a, b, c, color):
        normal = normalize(cross(sub(b, a), sub(c, a)))
        for position in (a, b, c):
            self.vertices.append((position, normal, color))
            self.indices.append(len(self.vertices) - 1)

    def quad(self, a, b, c, d, color):
        self.triangle(a, b, c, color)
        self.triangle(a, c, d, color)

    def box(self, minimum, maximum, color):
        x0, y0, z0 = minimum
        x1, y1, z1 = maximum
        p = {
            "000": (x0, y0, z0), "100": (x1, y0, z0),
            "110": (x1, y1, z0), "010": (x0, y1, z0),
            "001": (x0, y0, z1), "101": (x1, y0, z1),
            "111": (x1, y1, z1), "011": (x0, y1, z1),
        }
        self.quad(p["001"], p["101"], p["111"], p["011"], color)
        self.quad(p["100"], p["000"], p["010"], p["110"], color)
        self.quad(p["000"], p["001"], p["011"], p["010"], color)
        self.quad(p["101"], p["100"], p["110"], p["111"], color)
        self.quad(p["010"], p["011"], p["111"], p["110"], color)
        self.quad(p["000"], p["100"], p["101"], p["001"], color)

    def cylinder_x(self, center, radius, width, segments):
        cx, cy, cz = center
        x0 = cx - width * 0.5
        x1 = cx + width * 0.5
        for segment in range(segments):
            a0 = segment * math.tau / segments
            a1 = (segment + 1) * math.tau / segments
            y0, z0 = cy + math.cos(a0) * radius, cz + math.sin(a0) * radius
            y1, z1 = cy + math.cos(a1) * radius, cz + math.sin(a1) * radius
            self.quad((x0, y0, z0), (x0, y1, z1),
                      (x1, y1, z1), (x1, y0, z0), TIRE)
            self.triangle((x1, cy, cz), (x1, y0, z0),
                          (x1, y1, z1), RIM_DARK)
            self.triangle((x0, cy, cz), (x0, y1, z1),
                          (x0, y0, z0), RIM_DARK)

        # A shallow metallic hub remains visible at both wheel faces.
        hub_radius = radius * 0.48
        for side_x in (x0 - 0.001, x1 + 0.001):
            for segment in range(segments):
                a0 = segment * math.tau / segments
                a1 = (segment + 1) * math.tau / segments
                p0 = (side_x, cy + math.cos(a0) * hub_radius,
                      cz + math.sin(a0) * hub_radius)
                p1 = (side_x, cy + math.cos(a1) * hub_radius,
                      cz + math.sin(a1) * hub_radius)
                self.triangle((side_x, cy, cz), p0, p1, RIM)

    def end_part(self, first, pivot=(0.0, 0.0, 0.0)):
        self.parts.append((first, len(self.indices) - first, pivot))


AERO_STATIONS = [
    (-2.20, 0.73, 0.18, 0.54, 0.43, 0.70),
    (-1.72, 0.88, 0.18, 0.64, 0.54, 0.99),
    (-1.12, 0.94, 0.18, 0.68, 0.50, 1.20),
    (-0.48, 0.94, 0.18, 0.67, 0.42, 1.17),
    ( 0.30, 0.90, 0.18, 0.62, 0.43, 0.83),
    ( 1.02, 0.82, 0.18, 0.56, 0.45, 0.69),
    ( 1.78, 0.70, 0.18, 0.49, 0.39, 0.57),
    ( 2.20, 0.58, 0.18, 0.43, 0.31, 0.50),
]

RALLY_STATIONS = [
    (-1.98, 0.76, 0.19, 0.60, 0.64, 1.34),
    (-1.48, 0.88, 0.19, 0.69, 0.72, 1.48),
    (-0.78, 0.93, 0.19, 0.70, 0.72, 1.50),
    ( 0.02, 0.92, 0.19, 0.67, 0.63, 1.44),
    ( 0.76, 0.87, 0.19, 0.60, 0.49, 1.02),
    ( 1.42, 0.80, 0.19, 0.54, 0.43, 0.73),
    ( 1.96, 0.66, 0.19, 0.47, 0.34, 0.57),
]

V8_GT_STATIONS = [
    (-2.35, 0.82, 0.18, 0.50, 0.48, 0.76),
    (-1.85, 0.95, 0.18, 0.64, 0.56, 1.10),
    (-1.20, 1.00, 0.18, 0.70, 0.62, 1.32),
    (-0.45, 0.98, 0.18, 0.70, 0.55, 1.28),
    ( 0.25, 0.92, 0.18, 0.64, 0.50, 0.92),
    ( 0.95, 0.86, 0.18, 0.58, 0.46, 0.72),
    ( 1.70, 0.74, 0.18, 0.50, 0.40, 0.58),
    ( 2.35, 0.65, 0.18, 0.44, 0.34, 0.50),
]


def body_mesh(builder, stations, cabin_range, roof_color, lod):
    rings = []
    for z, width, bottom, belt, roof_width, roof_y in stations:
        rings.append([
            (-width, bottom, z), (width, bottom, z),
            (width, belt, z), (roof_width, roof_y, z),
            (-roof_width, roof_y, z), (-width, belt, z),
        ])

    first = builder.begin_part()
    for segment in range(len(rings) - 1):
        z_mid = (stations[segment][0] + stations[segment + 1][0]) * 0.5
        in_cabin = cabin_range[0] <= z_mid <= cabin_range[1]
        for edge in range(6):
            nxt = (edge + 1) % 6
            if edge == 0:
                color = UNDERBODY
            elif edge in (1, 5):
                color = RED if edge == 1 else DARK_RED
            elif edge in (2, 4):
                color = GLASS if in_cabin else RED
            else:
                color = roof_color
            builder.quad(
                rings[segment][edge], rings[segment][nxt],
                rings[segment + 1][nxt], rings[segment + 1][edge],
                color,
            )

    # Close the rear and nose with outward-facing end caps.
    rear_center = (0.0, 0.46, stations[0][0])
    for edge in range(6):
        builder.triangle(
            rear_center, rings[0][(edge + 1) % 6], rings[0][edge], DARK_RED)
    front_center = (0.0, 0.40, stations[-1][0])
    for edge in range(6):
        builder.triangle(
            front_center, rings[-1][edge], rings[-1][(edge + 1) % 6], RED)

    if not lod:
        # Distinctive lower side skirts and rear aero detail.
        builder.box((-0.94, 0.20, -1.20), (-0.82, 0.28, 0.95), UNDERBODY)
        builder.box((0.82, 0.20, -1.20), (0.94, 0.28, 0.95), UNDERBODY)
        if cabin_range[0] < -1.5:
            builder.box((-0.76, 1.43, -1.45), (0.76, 1.49, -1.05), UNDERBODY)
            builder.box((-0.78, 1.35, -1.48), (-0.70, 1.47, -1.42), RIM)
            builder.box((0.70, 1.35, -1.48), (0.78, 1.47, -1.42), RIM)
        else:
            builder.box((-0.80, 0.78, -2.13), (0.80, 0.84, -1.96), UNDERBODY)
            builder.box((-0.88, 0.73, -2.08), (-0.78, 0.88, -2.02), RIM)
            builder.box((0.78, 0.73, -2.08), (0.88, 0.88, -2.02), RIM)
    builder.end_part(first)


def make_model(kind, lod=False):
    builder = MeshBuilder()
    if kind == "aero_gt":
        stations = AERO_STATIONS
        cabin_range = (-1.55, 0.10)
        wheel_x, wheel_z, wheel_y = 0.82, 1.24, 0.35
        half_width, half_length = 0.98, 2.25
        roof_color = RED
    elif kind == "v8_gt":
        stations = V8_GT_STATIONS
        cabin_range = (-1.12, 0.48)
        wheel_x, wheel_z, wheel_y = 0.84, 1.38, 0.35
        half_width, half_length = 1.02, 2.40
        roof_color = DARK_RED
    else:
        stations = RALLY_STATIONS
        cabin_range = (-1.68, 0.60)
        wheel_x, wheel_z, wheel_y = 0.80, 1.08, 0.35
        half_width, half_length = 0.92, 1.98
        roof_color = DARK_RED

    if lod:
        stations = stations[::2] + ([stations[-1]] if stations[-1] != stations[::2][-1] else [])
    body_mesh(builder, stations, cabin_range, roof_color, lod)
    if kind == "v8_gt" and not lod:
        # Raised bonnet scoop and a broad front grille distinguish the
        # front-engine grand tourer from the existing mid-engine silhouettes.
        builder.box((-0.20, 0.64, 0.88), (0.20, 0.72, 1.35), HOUSING)
        builder.box((-0.46, 0.30, 2.34), (0.46, 0.50, 2.39), UNDERBODY)
        body_first, _, body_pivot = builder.parts[0]
        builder.parts[0] = (
            body_first, len(builder.indices) - body_first, body_pivot)

    # Shared part order: body, tail, left pod/lens, right pod/lens, four wheels.
    first = builder.begin_part()
    builder.box((-0.70, 0.48, -half_length), (-0.34, 0.65, -half_length + 0.07), LAMP)
    builder.box((0.34, 0.48, -half_length), (0.70, 0.65, -half_length + 0.07), LAMP)
    builder.end_part(first)

    for side, pod_part, lens_part in ((1.0, 2, 3), (-1.0, 4, 5)):
        pod_center = (side * 0.48, 0.55, half_length - 0.12)
        first = builder.begin_part()
        builder.box((pod_center[0] - 0.18, pod_center[1] - 0.06, pod_center[2] - 0.05),
                    (pod_center[0] + 0.18, pod_center[1] + 0.06, pod_center[2] + 0.02),
                    HOUSING)
        builder.end_part(first)

        first = builder.begin_part()
        builder.box((pod_center[0] - 0.13, pod_center[1] - 0.035, pod_center[2] + 0.021),
                    (pod_center[0] + 0.13, pod_center[1] + 0.035, pod_center[2] + 0.035),
                    HEADLIGHT)
        builder.end_part(first)

    wheel_positions = (
        (wheel_x, wheel_y, wheel_z),
        (-wheel_x, wheel_y, wheel_z),
        (wheel_x, wheel_y, -wheel_z),
        (-wheel_x, wheel_y, -wheel_z),
    )
    segments = 6 if lod else 12
    for center in wheel_positions:
        first = builder.begin_part()
        builder.cylinder_x(center, 0.34, 0.22, segments)
        builder.end_part(first, center)

    if len(builder.parts) != len(PART_NAMES):
        raise RuntimeError(f"{kind}: generated {len(builder.parts)} parts")

    return {
        "vertices": builder.vertices,
        "indices": builder.indices,
        "parts": builder.parts,
        "half_width": half_width,
        "half_length": half_length,
    }


def f(value):
    return f"{value:.5f}f"


def emit_array(name, values, formatter, per_line=6):
    lines = [f"static const {name[0]} {name[1]}[{len(values)}] = {{"]
    for start in range(0, len(values), per_line):
        lines.append("  " + ", ".join(formatter(v) for v in values[start:start + per_line]) + ",")
    lines.append("};")
    return "\n".join(lines)


def write_model(path, kind):
    full = make_model(kind, lod=False)
    lod = make_model(kind, lod=True)
    prefix = kind.upper()
    stem = kind
    lines = [
        f"/* Generated by tools/asset_pipeline/generate_original_vehicle_models.py. */",
        "#pragma once",
        '#include "../vehicle_model_types.h"',
        f"#define {prefix}_VERTEX_COUNT {len(full['vertices'])}u",
        f"#define {prefix}_INDEX_COUNT {len(full['indices'])}u",
        f"#define {prefix}_PART_COUNT {len(full['parts'])}u",
    ]

    def part_format(part):
        first, count, pivot = part
        return "{ %du, %du, {%s,%s,%s} }" % (
            first, count, f(pivot[0]), f(pivot[1]), f(pivot[2]))

    def vertex_format(vertex):
        position, normal, color = vertex
        return "{{%s,%s,%s},{%s,%s,%s},{%u,%u,%u,%u}}" % (
            f(position[0]), f(position[1]), f(position[2]),
            f(normal[0]), f(normal[1]), f(normal[2]),
            color[0], color[1], color[2], color[3])

    lines.append(emit_array(("NsxPart", f"{stem}_parts"), full["parts"], part_format, 1))
    lines.append(emit_array(("uint16_t", f"{stem}_indices"), full["indices"], lambda v: f"{v}u", 12))
    lines.append(emit_array(("NsxVertex", f"{stem}_vertices"), full["vertices"], vertex_format, 1))
    lines.extend([
        f"#define {prefix}_LOD_VERTEX_COUNT {len(lod['vertices'])}u",
        f"#define {prefix}_LOD_INDEX_COUNT {len(lod['indices'])}u",
    ])
    lines.append(emit_array(("NsxPart", f"{stem}_lod_parts"), lod["parts"], part_format, 1))
    lines.append(emit_array(("uint16_t", f"{stem}_lod_indices"), lod["indices"], lambda v: f"{v}u", 12))
    lines.append(emit_array(("NsxVertex", f"{stem}_lod_vertices"), lod["vertices"], vertex_format, 1))
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text("\n\n".join(lines) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--output-root", type=Path,
                        default=Path(__file__).resolve().parents[2])
    args = parser.parse_args()
    root = args.output_root.resolve()
    write_model(root / "assets/source/vehicles/aero_gt/aero_gt_model.h", "aero_gt")
    write_model(root / "assets/source/vehicles/rally_compact/rally_compact_model.h",
                "rally_compact")
    write_model(root / "assets/source/vehicles/v8_grand_tourer/v8_grand_tourer_model.h",
                "v8_gt")
    print("Generated original Aero GT, Rally Compact and V8 Grand Tourer meshes.")


if __name__ == "__main__":
    main()
