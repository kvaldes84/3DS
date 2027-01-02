#!/usr/bin/env python3
"""Ensure fixed integer lighting powers avoid expensive generic powf calls."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")

if "powf(" in source:
    raise SystemExit("Renderer still uses generic powf for fixed integer lighting powers")

if "static float pow3_nonnegative(float value)" not in source or \
   "return squared * value;" not in source:
    raise SystemExit("Cube helper is missing or incorrect")
if "static float pow6_nonnegative(float value)" not in source or \
   "return squared * squared * squared;" not in source:
    raise SystemExit("Sixth-power helper is missing or incorrect")

for function in (
    "static void add_triangle(",
    "static bool build_player_car(",
    "static void build_npc_color_variants(",
    "static void build_npc_lod_color_variants(",
):
    start = source.find(function)
    if start < 0:
        raise SystemExit(f"Could not locate {function}")
    next_function = source.find("\nstatic ", start + len(function))
    body = source[start: next_function if next_function >= 0 else len(source)]
    if "pow3_nonnegative(" not in body and "pow6_nonnegative(" not in body:
        raise SystemExit(f"{function} does not use the fixed-power helpers")

print("Fixed integer-power audit passed: renderer geometry and vehicle lighting no longer call generic powf.")
