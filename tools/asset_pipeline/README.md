# Asset pipeline tools

## Supplied NSX conversion

- `audit_nsx.py` — read-only Blender audit of the supplied BLEND, GLB, FBX and OBJ files. Reports object counts, world transforms, mesh/triangle counts, material assignments, UV layers, material properties and packed images.
- `preview_nsx_source.py` — renders inspection views of the original Blender master without saving or modifying it.
- `convert_nsx_source.py` — the active runtime converter. Opens `assets/source/vehicles/nsx/nsx.blend`, adds non-destructive geometry-reduction modifiers, converts source coordinates and normals to the game's coordinate system, samples source material colors/textures, and writes the C vertex arrays in `source/nsx_asset.h`. It also writes a JSON report and three converted-model preview images.

The source master is never overwritten. The Makefile and GitHub Actions use the converter to generate the player-car mesh. The devkitPro build job consumes the generated header; it does not need Blender or the large source files.

## Current limits

The converter targets the existing Citro3D renderer's position/normal/color vertex format. It groups paint, glass and matte surfaces. It does not yet export a separate runtime texture or animate wheel meshes independently. These are later refinements; they are not prerequisites for rendering the converted NSX.

Future work may add additional LODs, optimized indexed mesh formats, runtime texture resources, and validation for other vehicle source assets. Keep all source assets unchanged and place generated outputs outside the source directory.
