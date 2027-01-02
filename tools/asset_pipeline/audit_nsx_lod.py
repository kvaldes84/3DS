#!/usr/bin/env python3
"""Validate the generated far-distance NSX mesh and its animated part ranges."""
from __future__ import annotations

import math
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
ASSET_DIR = ROOT / "assets" / "source" / "vehicles" / "nsx"
FULL_HEADER = ASSET_DIR / "nsx_model.h"
LOD_HEADER = ASSET_DIR / "nsx_lod.h"


def fail(message: str) -> None:
    raise SystemExit("NSX LOD audit failed: " + message)


def read_define(source: str, name: str) -> int:
    match = re.search(
        r"^#define\s+" + re.escape(name) + r"\s+(\d+)", source, re.M
    )
    if not match:
        fail(f"missing {name}")
    return int(match.group(1))


def array_body(source: str, declaration: str) -> str:
    match = re.search(declaration + r"\s*=\s*\{(.*?)\};",
                      source, re.S | re.M)
    if not match:
        fail("could not parse " + declaration)
    return match.group(1)


def values(text: str, integer: bool = False) -> list[float] | list[int]:
    tokens = re.findall(r"-?\d+(?:\.\d+)?(?:[eE][+-]?\d+)?", text)
    return [int(token) for token in tokens] if integer else [
        float(token) for token in tokens
    ]


def parse_vertices(source: str, name: str) -> list[dict]:
    body = array_body(
        source,
        r"static const NsxVertex " + re.escape(name) + r"\[[^]]+\]"
    )
    pattern = re.compile(
        r"\{\{([^{}]+)\}\s*,\s*\{([^{}]+)\}\s*,"
        r"\s*\{([^{}]+)\}\s*\}"
    )
    result = []
    for position, normal, color in pattern.findall(body):
        p, n, c = values(position), values(normal), values(color, True)
        if len(p) != 3 or len(n) != 3 or len(c) != 4:
            fail(f"malformed vertex in {name}")
        result.append({"position": p, "normal": n, "color": c})
    return result


def parse_parts(source: str, name: str) -> list[dict]:
    body = array_body(
        source,
        r"static const NsxPart " + re.escape(name) + r"\[[^]]+\]"
    )
    pattern = re.compile(
        r"\{\s*(\d+)\s*,\s*(\d+)\s*,"
        r"\s*\{([^{}]+)\}\s*\}"
    )
    return [
        {"first": int(first), "count": int(count), "pivot": values(pivot)}
        for first, count, pivot in pattern.findall(body)
    ]


def parse_u16_array(source: str, name: str) -> list[int]:
    return list(values(array_body(
        source,
        r"static const uint16_t " + re.escape(name) + r"\[[^]]+\]"
    ), True))


def parse_part_vertex_ranges(source: str, name: str) -> list[int]:
    body = array_body(
        source,
        r"static const uint16_t " + re.escape(name) + r"\[NSX_PART_COUNT\]"
    )
    return list(values(body, True))


def validate_mesh(label: str, vertex_count: int, index_count: int,
                  vertices: list[dict], indices: list[int],
                  parts: list[dict], vertex_first: list[int] | None = None,
                  vertex_counts: list[int] | None = None) -> int:
    if len(vertices) != vertex_count:
        fail(f"{label} vertex count {len(vertices)} != {vertex_count}")
    if len(indices) != index_count:
        fail(f"{label} index count {len(indices)} != {index_count}")
    if len(indices) % 3:
        fail(f"{label} index count is not triangle-aligned")
    if len(parts) != 10:
        fail(f"{label} must preserve all ten animated parts")
    if not indices or max(indices) >= vertex_count or min(indices) < 0:
        fail(f"{label} has an out-of-range index")

    index_cursor = 0
    used_vertices: set[int] = set()
    for part_index, part in enumerate(parts):
        first, count = part["first"], part["count"]
        if first != index_cursor or count <= 0 or count % 3:
            fail(f"{label} part {part_index} has a non-contiguous index range")
        part_indices = indices[first:first + count]
        if len(part_indices) != count:
            fail(f"{label} part {part_index} exceeds the index buffer")
        local_vertices = set(part_indices)
        if used_vertices.intersection(local_vertices):
            fail(f"{label} shares vertices between animated parts")
        used_vertices.update(local_vertices)

        if vertex_first is not None and vertex_counts is not None:
            vfirst = vertex_first[part_index]
            vcount = vertex_counts[part_index]
            if vfirst != (vertex_first[part_index - 1] +
                          vertex_counts[part_index - 1] if part_index else 0):
                fail(f"{label} part {part_index} vertex range is not contiguous")
            if vcount <= 0 or vfirst + vcount > vertex_count:
                fail(f"{label} part {part_index} has an invalid vertex range")
            if any(index < vfirst or index >= vfirst + vcount
                   for index in part_indices):
                fail(f"{label} part {part_index} references another part's vertices")

        for offset in range(0, count, 3):
            triangle = part_indices[offset:offset + 3]
            if len(set(triangle)) != 3:
                fail(f"{label} contains a degenerate indexed triangle")
        if len(part["pivot"]) != 3 or not all(
                math.isfinite(value) for value in part["pivot"]):
            fail(f"{label} part {part_index} has an invalid pivot")
        index_cursor += count

    if index_cursor != index_count:
        fail(f"{label} part ranges do not cover the index buffer")
    # The full-resolution source mesh must use every vertex. The clustered
    # LOD may retain a small number of now-unreferenced cluster vertices when
    # degenerate/duplicate triangles are removed; those entries remain inside
    # their owning part range and are harmless to the fixed-size transform.
    if vertex_first is None and len(used_vertices) != vertex_count:
        fail(f"{label} contains unreferenced vertices")

    for index, vertex in enumerate(vertices):
        if not all(math.isfinite(value) for value in
                   vertex["position"] + vertex["normal"]):
            fail(f"{label} vertex {index} contains a non-finite value")
        normal_length = math.sqrt(sum(value * value
                                       for value in vertex["normal"]))
        if not 0.80 <= normal_length <= 1.20:
            fail(f"{label} vertex {index} has a non-unit normal")
        if any(value < 0 or value > 255 for value in vertex["color"]):
            fail(f"{label} vertex {index} has an invalid colour")
    return index_count // 3


def main() -> None:
    full_source = FULL_HEADER.read_text(encoding="utf-8")
    lod_source = LOD_HEADER.read_text(encoding="utf-8")

    full_vertices = parse_vertices(full_source, "nsx_vertices")
    full_indices = parse_u16_array(full_source, "nsx_indices")
    full_parts = parse_parts(full_source, "nsx_parts")
    full_vertex_count = read_define(full_source, "NSX_VERTEX_COUNT")
    full_index_count = read_define(full_source, "NSX_INDEX_COUNT")
    full_triangles = validate_mesh(
        "full NSX", full_vertex_count, full_index_count,
        full_vertices, full_indices, full_parts
    )

    lod_vertices = parse_vertices(lod_source, "nsx_lod_vertices")
    lod_indices = parse_u16_array(lod_source, "nsx_lod_indices")
    lod_parts = parse_parts(lod_source, "nsx_lod_parts")
    lod_vertex_first = parse_part_vertex_ranges(
        lod_source, "nsx_lod_vertex_first"
    )
    lod_vertex_counts = parse_part_vertex_ranges(
        lod_source, "nsx_lod_vertex_count"
    )
    lod_vertex_count = read_define(lod_source, "NSX_LOD_VERTEX_COUNT")
    lod_index_count = read_define(lod_source, "NSX_LOD_INDEX_COUNT")
    if len(lod_vertex_first) != 10 or len(lod_vertex_counts) != 10:
        fail("LOD vertex part maps must contain ten entries")
    lod_triangles = validate_mesh(
        "far NSX LOD", lod_vertex_count, lod_index_count,
        lod_vertices, lod_indices, lod_parts,
        lod_vertex_first, lod_vertex_counts
    )

    if lod_vertex_count >= full_vertex_count * 0.35:
        fail("LOD vertex reduction is below the required 65%")
    if lod_triangles >= full_triangles * 0.80:
        fail("LOD triangle reduction is below the required 20%")

    print(
        "NSX LOD audit passed: "
        f"{full_vertex_count} full vertices / {full_triangles} triangles; "
        f"{lod_vertex_count} LOD vertices / {lod_triangles} triangles; "
        "ten animated parts preserved."
    )


if __name__ == "__main__":
    main()
