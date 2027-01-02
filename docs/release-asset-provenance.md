# Release Asset Provenance and Licensing Audit

> Audit date: 2027-01-02
> Status: TECHNICAL PROVENANCE DOCUMENTED — DISTRIBUTION RIGHTS REVIEW OPEN

## Asset inventory

| Asset group | Current source | Provenance assessment | Release action |
|---|---|---|---|
| NSX runtime model | `assets/source/vehicles/nsx/nsx_model.h`, `nsx_lowpoly.obj`, `nsx.blend`, GLB/FBX/OBJ references | The asset pipeline describes this as a supplied model and preserves its source files. The repository does not currently record a creator, license or redistribution grant. | Owner must confirm ownership/permission and provide attribution or a license before public distribution. |
| Aero GT | `tools/asset_pipeline/generate_original_vehicle_models.py` | Procedurally generated from project-authored geometry definitions. | Retain generator and source in repository; no external asset identified. |
| Rally Compact | `tools/asset_pipeline/generate_original_vehicle_models.py` | Procedurally generated from project-authored geometry definitions. | Retain generator and source in repository; no external asset identified. |
| V8 Grand Tourer | `tools/asset_pipeline/generate_original_vehicle_models.py` | Procedurally generated from project-authored geometry definitions. | Retain generator and source in repository; no external asset identified. |
| Circuit routes and scenery | `data/tracks`, `docs/tracks`, `source/environment.c` and route/asset pipeline tools | Route data and procedural environment content are stored in the project. No external texture/model package is currently identified in the active runtime asset folders. | Preserve source data and generated-content provenance. |
| Music and effects | `source/audio.c` | Synth music, engine/effects and rain ambience are generated procedurally at runtime. No third-party recording is identified in the active audio path. | Retain source implementation; no external audio credit identified. |
| Fonts and system libraries | devkitPro, libctru, Citro3D/Citro2D and system-provided font assets | Third-party development/runtime dependencies. | Preserve upstream notices and comply with each dependency's license when packaging or redistributing. |

## Repository license status

There is currently no root `LICENSE` file in the repository. This audit does not choose a license or grant rights on the owner's behalf.

Before a public release, the owner must decide the source-code license and confirm the NSX model's redistribution rights. A source-code license cannot grant rights to third-party assets that the project does not own.

## Release gate

- [x] Active procedural vehicle generators are retained in source.
- [x] Active procedural audio is generated from project code.
- [x] Current asset folders and pipeline documentation have been inspected.
- [ ] NSX model ownership/redistribution permission is confirmed and recorded.
- [ ] Source-code license is selected and added.
- [ ] Third-party dependency notices are reviewed and included as required.
- [ ] Final release package is checked to ensure it contains only permitted assets.

Until the unchecked rights/licensing items are resolved, the project can be technically release-tested but must not be described as fully licensing-certified for public redistribution.
