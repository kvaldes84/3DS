# Vehicle asset pipeline

This repository separates editable source assets, conversion tools, and files packaged into the 3DS application's RomFS. Blender and interchange files are never loaded directly by the game.

## Directory contract

```text
assets/
└── source/
    └── vehicles/
        └── nsx/
            ├── README.md
            ├── asset.json
            ├── LICENSE.md
            ├── model.blend
            ├── model.glb
            ├── model.fbx
            ├── model.obj
            └── textures/
                └── ...
tools/
├── blender/                 # Existing Blender authoring/generation scripts
└── asset_pipeline/          # Validation, conversion, baking, and export tools
romfs/
├── models/
│   └── vehicles/
│       └── nsx/             # Runtime mesh data and material metadata
└── textures/
    └── vehicles/
        └── nsx/             # Runtime texture resources
```

## Source asset rules

- Keep the downloaded/original files unchanged in `assets/source/vehicles/nsx/`.
- Keep all supplied texture images and any required sidecar files in its `textures/` directory.
- `model.blend` is the editable authoring master when it is supplied. GLB/FBX/OBJ are retained as interchange/fallback copies, not treated as separate game assets.
- Record the original download page, creator, license name, license URL, required attribution, and any modifications in `LICENSE.md` and `asset.json`.
- Do not add a model to the runtime build until its license and attribution terms have been checked.
- Do not overwrite source files during optimization. Generated/modified exports belong in build output or RomFS.

## Runtime asset rules

The game loads only compact, explicitly supported runtime resources from RomFS. The initial conversion target is a project-owned mesh format (binary vertex/index data plus material/mesh metadata) consumed by the Citro3D renderer. Runtime textures will use the 3DS texture pipeline (for example, tex3ds-generated T3X resources) where appropriate.

Exact binary layout, vertex attributes, texture formats, material mapping, and LOD packaging must be defined by the converter and renderer together. Do not assume that GLB, FBX, OBJ, Blender PBR materials, or arbitrary image files can be loaded directly by the game.

## Conversion stages

1. Preserve and audit the source model, license, textures, transforms, UVs, normals, materials, object names, and wheel pivots.
2. Produce a visually faithful game mesh; optimize topology without damaging the silhouette or wheel arches.
3. Separate animated parts and establish consistent local pivots.
4. Bake or simplify material detail for PICA200-compatible rendering.
5. Export runtime mesh/material data and converted textures into the corresponding `romfs/` directories.
6. Validate asset dimensions, counts, file sizes, references, and license manifest.
7. Build and test the actual `.3dsx` in Azahar; CI success alone does not validate appearance or runtime behavior.

## Current implementation status

This document defines the repository layout only. The generic source-model importer, runtime mesh format, texture converter, and RomFS loader are not yet implemented. The existing Blender-generated NSX header path remains in place until a replacement is built and validated.
