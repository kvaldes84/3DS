# Vehicle asset pipeline

The supplied NSX Blender project is the editable source master. Blender runs offline in the asset-generation job; the 3DS application receives a compact C mesh generated for its existing Citro3D renderer. Original source files are not modified by conversion.

## Source and runtime layout

- `assets/source/vehicles/nsx/`: original Blender, GLB, FBX and OBJ files.
- `tools/asset_pipeline/`: source audit, source preview and Blender-to-Citro3D conversion.
- `source/nsx_asset.h`: generated C vertex arrays consumed by the existing renderer.
- `romfs/models/vehicles/nsx/` and `romfs/textures/vehicles/nsx/`: reserved for future separately packaged runtime resources where needed.

The source filenames are preserved as uploaded: `nsx.blend`, `.glb.glb`, `fbx.fbx`, and `obj.obj`. The Blender file is the authoritative authoring master. The other formats remain retained fallbacks and are not required for the current conversion.

## Conversion path

1. Open the original `nsx.blend` without saving over it.
2. Evaluate object transforms and modifiers and reduce source geometry with material-boundary-aware decimation.
3. Convert source coordinates to the game's X-right, Y-up, Z-forward convention. The source car faces Blender -Y.
4. Normalize the car to the 1991 NSX factory dimensions: 1.810 m wide, 1.170 m high and 4.405 m long. Axis-specific scale factors align the source model with the vehicle scale used by the game while retaining the source's overall design.
5. Export triangle positions, transformed normals and per-corner material colors into `source/nsx_asset.h`. The converter samples connected source image textures where the material graph exposes a direct image-to-base-color connection.
6. Group body paint, glass and remaining parts so the existing renderer can apply its paint/glass response and matte pass.
7. Generate converted-model preview images and a JSON conversion report as CI artifacts.
8. Compile the `.3dsx` using the generated header.

The first geometry budget targets approximately 12,000 triangles before per-object minimums, with a hard 52,000-vertex export limit. The scene vertex buffer has 81,920 entries to accommodate the detailed car alongside the existing environment. This is a starting budget for New Nintendo 3DS hardware, not a permanent ceiling; visual and performance testing will determine later adjustments.

## Material and renderer limitations

The current Citro3D renderer uses vertex colors and its existing 64×64 paint matcap. The converter preserves source base colors and samples connected image textures into vertex colors. This is a pragmatic first runtime path, not a full PBR material port. It does not yet package the original 1024×512 image as a runtime texture, reproduce Blender shader nodes exactly, or provide animated wheel transforms.

## Source preservation and rights

Keep the supplied source files unchanged. The owner has confirmed the rights needed to use the model. The source license metadata template is retained for attribution and provenance records; incomplete metadata is not treated as a reason to stop conversion.

## Validation

CI verifies Blender conversion, generated C header integrity, compilation and `.3dsx` packaging. It cannot prove visual correctness on hardware. Final acceptance requires inspection in Azahar and, when available, the New Nintendo 3DS XL, including silhouette, orientation, wheel placement, materials, memory use and frame pacing.