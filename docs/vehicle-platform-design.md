# Vehicle Platform — Stage 6

## Initial roster

| Vehicle | Character | Top speed | Acceleration | Cornering |
|---|---|---:|---:|---:|
| NSX | Balanced mid-engine GT | 45 m/s | 16.5 m/s² | 13.0 m/s² |
| Aero GT | Faster, longer grand tourer | 47 m/s | 15.8 m/s² | 12.5 m/s² |
| Rally Compact | Shorter, more responsive hatchback | 42 m/s | 18.0 m/s² | 14.0 m/s² |

Values are tuning inputs, not measured top-speed guarantees. The initial NSX tuning retains the existing baseline.

## Architecture

- `VehicleModelId` selects a data-driven `VehicleDefinition` for handling and collision dimensions.
- `VehicleModelMesh` describes full and shadow-LOD geometry, index buffers, shared part roles and wheel animation.
- The existing NSX remains the original imported model. Aero GT and Rally Compact are original procedural meshes generated deterministically by `tools/asset_pipeline/generate_original_vehicle_models.py`.
- All three models use the same body, tail-lamp, headlight and four-wheel part ordering. The player renderer selects a mesh at startup; NPC rendering remains on the existing NSX data and colour variants.
- Player collision extents now come from the selected vehicle definition. NPC collision extents remain on their established NSX dimensions.
- The menu flow is circuit selection → vehicle selection → paint selection → race.
- Five existing paint colours are available for each model.

## Build and verification

The generated headers are build products and are ignored by Git. `make` regenerates them before compiling; CI also generates them before host mesh tests. This keeps the two original models reproducible from source without storing duplicated generated arrays in the repository.

Host tests cover selection persistence through race-grid initialization, model mesh index/part integrity, LOD presence, and model-specific acceleration. Workflow #53262043803 passed the host tests, all existing audits/regression tests, and clean devkitPro .3dsx/package build. Artifacts are recorded in `04-current-state.md`. Emulator visual quality and handling balance remain part of the final consolidated owner verification.
