# Asset pipeline tools

## Active NSX runtime asset

The active build uses the checked-in assets/source/vehicles/nsx/nsx_model.h file directly. GitHub Actions audits its mesh structure and then builds the application in the devkitPro container. Blender is not required by the current build.

The header contains 10,010 unique vertices, 20,847 16-bit indices, 6,949 triangles per eye, and ten independently animated parts. The runtime renderer uses indexed Citro3D draws and preserves the part pivots for wheel and headlight movement.

## Retained inspection and conversion tools

These scripts are retained for source inspection and future asset experiments. They are not called by the current Makefile or build workflow.

- audit_nsx.py — read-only Blender audit of the supplied BLEND, GLB, FBX and OBJ files.
- inspect_nsx_lowpoly.py — inspect the supplied low-poly OBJ and produce geometry/material reports and preview images.
- preview_nsx_source.py — render inspection views of the original Blender master without saving or modifying it.
- convert_nsx_obj.py and convert_nsx_source.py — previous Blender-to-Citro3D conversion experiments; neither generates the active runtime header.

Do not overwrite the supplied source files. Any future converter change must preserve the original assets and pass the full New Nintendo 3DS runtime budget and visual checks.
