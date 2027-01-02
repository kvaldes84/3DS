#!/usr/bin/env python3
"""Validate the generated distance-LOD NSX mesh and animated part layout."""
from pathlib import Path
import re

path = Path("assets/source/vehicles/nsx/nsx_lod.h")
source = path.read_text(encoding="utf-8")


def define(name: str) -> int:
    match = re.search(
        r"^#define\\s+" + re.escape(name) + r"\\s+(\\d+)",
        source,
        re.M,
    )
    if not match:
        raise SystemExit(f"Missing {name}")
    return int(match.group(1))


def array_body(name: str, declaration: str) -> str:
    match = re.search(
        re.escape(declaration) + r"\\s*\\{(.*?)^\\};",
        source,
        re.S | re.M,
    )
    if not match:
        raise SystemExit(f"Could not parse {name}")
    return match.group(1)


vertex_count = define("NSX_LOD_VERTEX_COUNT")
index_count = define("NSX_LOD_INDEX_COUNT")
vertex_body = array_body(
    "vertices",
    "static const NsxVertex nsx_lod_vertices[NSX_LOD_VERTEX_COUNT] =",
)
index_body = array_body(
    "indices",
    "static const uint16_t nsx_lod_indices[NSX_LOD_INDEX_COUNT] =",
)
part_body = array_body(
    "parts",
    "static const NsxPart nsx_lod_parts[NSX_PART_COUNT] =",
)

vertices = re.findall(
    r"^\\s*\\{\\{[^{}]+\\}, \\{[^{}]+\\}, \\{[^{}]+\\}\\},?\\s*$",
    vertex_body,
    re.M,
)
indices = [int(value) for value in re.findall(r"\\d+", index_body)]
parts = [
    (int(first), int(count))
    for first, count in re.findall(
        r"\\{\\s*(\\d+)\\s*,\\s*(\\d+)\\s*,\\s*\\{[^}]+\\}\\s*\\}",
        part_body,
    )
]

first_match = re.search(
    r"static const uint16_t nsx_lod_vertex_first\\[NSX_PART_COUNT\\] = \\{([^}]+)\\};",
    source,
)
count_match = re.search(
    r"static const uint16_t nsx_lod_vertex_count\\[NSX_PART_COUNT\\] = \\{([^}]+)\\};",
    source,
)
if not first_match or not count_match:
    raise SystemExit("Missing per-part LOD vertex ranges")
vertex_first = [int(v) for v in re.findall(r"\\d+", first_match.group(1))]
vertex_counts = [int(v) for v in re.findall(r"\\d+", count_match.group(1))]

if len(vertices) != vertex_count:
    raise SystemExit(f"LOD vertex count mismatch: {len(vertices)} != {vertex_count}")
if len(indices) != index_count:
    raise SystemExit(f"LOD index count mismatch: {len(indices)} != {index_count}")
if index_count == 0 or index_count % 3:
    raise SystemExit("LOD index count must contain complete triangles")
if len(parts) != 10 or len(vertex_first) != 10 or len(vertex_counts) != 10:
    raise SystemExit("LOD must define ten matching animated part ranges")

index_cursor = 0
vertex_cursor = 0
for part_index, ((first, count), vertex_start, part_vertices) in enumerate(
    zip(parts, vertex_first, vertex_counts)
):
    if first != index_cursor or count == 0 or count % 3:
        raise SystemExit(f"LOD part {part_index} has an invalid index range")
    if vertex_start != vertex_cursor or part_vertices == 0:
        raise SystemExit(f"LOD part {part_index} has an invalid vertex range")
    part_indices = indices[first:first + count]
    if min(part_indices) < vertex_start or max(part_indices) >= vertex_start + part_vertices:
        raise SystemExit(f"LOD part {part_index} references vertices outside its range")
    index_cursor += count
    vertex_cursor += part_vertices

if index_cursor != index_count:
    raise SystemExit("LOD part index ranges do not cover the index buffer")
if vertex_cursor != vertex_count:
    raise SystemExit("LOD part vertex ranges do not cover the vertex buffer")
if min(indices) < 0 or max(indices) >= vertex_count:
    raise SystemExit("LOD index references a vertex outside the mesh")

print(
    f"NSX LOD audit passed: {vertex_count} vertices, "
    f"{index_count // 3} triangles, {len(parts)} animated parts."
)
