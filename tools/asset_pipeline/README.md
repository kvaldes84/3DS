# Asset pipeline tools

Place general-purpose source validation and runtime conversion tools here.

Planned responsibilities:

- Inspect Blender/GLB/FBX/OBJ source assets and report mesh, material, UV, transform, and texture information.
- Validate `assets/source/**/asset.json` and license-record completeness.
- Generate optimized mesh data and LODs without modifying source files.
- Convert/bake materials and textures for PICA200/Citro3D.
- Export only runtime-ready resources into `romfs/models/` and `romfs/textures/`.

The existing NSX authoring script remains in `tools/blender/build_nsx.py`. Do not duplicate or replace that working path until a new converter is implemented and validated.
