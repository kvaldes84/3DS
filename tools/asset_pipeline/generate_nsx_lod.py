#!/usr/bin/env python3
"""Generate the distant NSX mesh by deterministic per-part vertex clustering."""
from __future__ import annotations

import argparse
import math
import pathlib
import re

ROOT = pathlib.Path(__file__).resolve().parents[2]
ASSET_DIR = ROOT / "assets" / "source" / "vehicles" / "nsx"
SOURCE = ASSET_DIR / "nsx_model.h"
OUTPUT = ASSET_DIR / "nsx_lod.h"
CELL_SIZE = 0.09


def array_body(source: str, declaration: str) -> str:
    match = re.search(
        re.escape(declaration) + r"\s*=\s*\{(.*?)^\};",
        source,
        re.S | re.M,
    )
    if not match:
        raise SystemExit("Could not parse " + declaration)
    return match.group(1)


def numbers(text: str, integer: bool = False) -> list[float] | list[int]:
    tokens = re.findall(r"-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?", text)
    return [int(token) for token in tokens] if integer else [
        float(token) for token in tokens
    ]


def parse_source(source: str):
    vertex_body = array_body(
        source,
        "static const NsxVertex nsx_vertices[NSX_VERTEX_COUNT]",
    )
    index_body = array_body(
        source,
        "static const uint16_t nsx_indices[NSX_INDEX_COUNT]",
    )
    part_body = array_body(
        source,
        "static const NsxPart nsx_parts[NSX_PART_COUNT]",
    )

    vertex_pattern = re.compile(
        r"\{\{([^{}]+)\},\s*\{([^{}]+)\},\s*\{([^{}]+)\}\}"
    )
    vertices = []
    for position, normal, color in vertex_pattern.findall(vertex_body):
        p = numbers(position)
        n = numbers(normal)
        c = numbers(color, True)
        if len(p) != 3 or len(n) != 3 or len(c) != 4:
            raise SystemExit("Malformed source NSX vertex")
        vertices.append({"p": p, "n": n, "c": c})

    indices = list(numbers(index_body, True))
    part_pattern = re.compile(
        r"\{\s*(\d+)\s*,\s*(\d+)\s*,\s*\{([^{}]+)\}\s*\}"
    )
    parts = [
        {"first": int(first), "count": int(count), "pivot": numbers(pivot)}
        for first, count, pivot in part_pattern.findall(part_body)
    ]
    return vertices, indices, parts


def cluster_mesh(vertices, indices, parts):
    lod_vertices = []
    lod_indices = []
    lod_parts = []
    vertex_first = []
    vertex_count = []

    for part in parts:
        cluster_ids = {}
        old_to_new = {}
        accumulators = []

        for old_index in indices[part["first"]:part["first"] + part["count"]]:
            vertex = vertices[old_index]
            key = (
                tuple(math.floor(value / CELL_SIZE + 0.5)
                      for value in vertex["p"])
                + tuple(math.floor(value + 0.5) for value in vertex["n"])
            )
            local_index = cluster_ids.get(key)
            if local_index is None:
                local_index = len(accumulators)
                cluster_ids[key] = local_index
                accumulators.append({
                    "p": [0.0, 0.0, 0.0],
                    "n": [0.0, 0.0, 0.0],
                    "c": [0.0, 0.0, 0.0, 0.0],
                    "count": 0,
                })
            accumulator = accumulators[local_index]
            for axis in range(3):
                accumulator["p"][axis] += vertex["p"][axis]
                accumulator["n"][axis] += vertex["n"][axis]
            for channel in range(4):
                accumulator["c"][channel] += vertex["c"][channel]
            accumulator["count"] += 1
            old_to_new[old_index] = local_index

        cluster_vertices = []
        for accumulator in accumulators:
            count = accumulator["count"]
            normal = accumulator["n"]
            length = math.sqrt(sum(value * value for value in normal))
            if length < 0.0001:
                # Opposing face normals can cancel when nearby vertices are
                # clustered. Use a stable upward fallback instead of emitting
                # a zero-length normal into the runtime lighting calculation.
                normal = [0.0, 1.0, 0.0]
                length = 1.0
            cluster_vertices.append({
                "p": [value / count for value in accumulator["p"]],
                "n": [value / length for value in normal],
                "c": [
                    max(0, min(255, math.floor(value / count + 0.5)))
                    for value in accumulator["c"]
                ],
            })

        local_triangles = []
        seen_triangles = set()
        used_clusters = []
        used_set = set()
        part_end = part["first"] + part["count"]
        for offset in range(part["first"], part_end, 3):
            triangle = [
                old_to_new[indices[offset + corner]]
                for corner in range(3)
            ]
            if len(set(triangle)) != 3:
                continue
            key = tuple(sorted(triangle))
            if key in seen_triangles:
                continue
            seen_triangles.add(key)
            local_triangles.append(triangle)
            for cluster_index in triangle:
                if cluster_index not in used_set:
                    used_set.add(cluster_index)
                    used_clusters.append(cluster_index)

        base_vertex = len(lod_vertices)
        vertex_first.append(base_vertex)
        vertex_count.append(len(used_clusters))
        compact_index = {
            old_index: new_index
            for new_index, old_index in enumerate(used_clusters)
        }
        for cluster_index in used_clusters:
            lod_vertices.append(cluster_vertices[cluster_index])

        first_index = len(lod_indices)
        for triangle in local_triangles:
            lod_indices.extend(
                base_vertex + compact_index[index] for index in triangle
            )

        lod_parts.append({
            "first": first_index,
            "count": len(lod_indices) - first_index,
            "pivot": part["pivot"],
        })

    return lod_vertices, lod_indices, lod_parts, vertex_first, vertex_count


def format_float(value: float) -> str:
    result = f"{value:.5f}"
    if result == "-0.00000":
        result = "0.00000"
    return result + "f"


def render_header(vertices, indices, parts, vertex_first, vertex_count) -> str:
    output = (
        "/* Generated from nsx_model.h by deterministic 0.09-unit vertex clustering. */\n"
        "#pragma once\n"
        f"#define NSX_LOD_VERTEX_COUNT {len(vertices)}u\n"
        f"#define NSX_LOD_INDEX_COUNT {len(indices)}u\n"
        "static const NsxPart nsx_lod_parts[NSX_PART_COUNT] = {\n"
    )
    for part in parts:
        pivot = ",".join(format_float(value) for value in part["pivot"])
        output += (
            f"  {{ {part['first']}, {part['count']}, {{{pivot}}} }},\n"
        )
    output += "};\n"
    output += (
        "static const uint16_t nsx_lod_vertex_first[NSX_PART_COUNT] = { "
        + ", ".join(str(value) for value in vertex_first)
        + " };\n"
    )
    output += (
        "static const uint16_t nsx_lod_vertex_count[NSX_PART_COUNT] = { "
        + ", ".join(str(value) for value in vertex_count)
        + " };\n"
    )
    output += "static const NsxVertex nsx_lod_vertices[NSX_LOD_VERTEX_COUNT] = {\n"
    for vertex in vertices:
        position = ",".join(format_float(value) for value in vertex["p"])
        normal = ",".join(format_float(value) for value in vertex["n"])
        color = ",".join(str(value) for value in vertex["c"])
        output += f"  {{{{{position}}}, {{{normal}}}, {{{color}}}}},\n"
    output += "};\n"
    output += "static const uint16_t nsx_lod_indices[NSX_LOD_INDEX_COUNT] = {\n"
    for offset in range(0, len(indices), 18):
        output += "  " + ", ".join(
            str(value) for value in indices[offset:offset + 18]
        ) + ",\n"
    output += "};\n"
    return output


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--check",
        action="store_true",
        help="fail if the checked-in LOD header is not reproducible",
    )
    args = parser.parse_args()

    source = SOURCE.read_text(encoding="utf-8")
    vertices, indices, parts = parse_source(source)
    lod_vertices, lod_indices, lod_parts, vertex_first, vertex_count = (
        cluster_mesh(vertices, indices, parts)
    )
    generated = render_header(
        lod_vertices, lod_indices, lod_parts, vertex_first, vertex_count
    )

    if args.check:
        if not OUTPUT.exists():
            raise SystemExit("Generated NSX LOD header is missing")
        existing = OUTPUT.read_text(encoding="utf-8")
        if existing != generated:
            expected_lines = generated.splitlines()
            existing_lines = existing.splitlines()
            for line_number, (expected, actual) in enumerate(
                    zip(expected_lines, existing_lines), start=1):
                if expected != actual:
                    print(f"First mismatch at generated-header line {line_number}:")
                    print(f"  expected: {expected!r}")
                    print(f"  actual:   {actual!r}")
                    break
            else:
                print(
                    "Generated and checked-in headers differ in line count: "
                    f"{len(expected_lines)} vs {len(existing_lines)}"
                )
            raise SystemExit(
                "Generated NSX LOD header is stale; run "
                "python3 tools/asset_pipeline/generate_nsx_lod.py"
            )
        print(
            f"NSX LOD generation check passed: {len(lod_vertices)} vertices, "
            f"{len(lod_indices) // 3} triangles."
        )
    else:
        OUTPUT.write_text(generated, encoding="utf-8")
        print(
            f"Wrote {OUTPUT}: {len(lod_vertices)} vertices, "
            f"{len(lod_indices) // 3} triangles."
        )


if __name__ == "__main__":
    main()
