# Release Asset Provenance and Licensing Audit

> Audit date: 2027-01-02
> Status: TECHNICAL PROVENANCE DOCUMENTED — DISTRIBUTION RIGHTS REVIEW OPEN

## Asset inventory

| Asset group | Current source | Provenance assessment | Release action |
|---|---|---|---|
| NSX runtime model | `assets/source/vehicles/nsx/nsx_model.h`, `nsx_lowpoly.obj`, `nsx.blend`, GLB/FBX/OBJ references | The owner has explicitly confirmed the project has the rights needed to use the supplied model. The exact original creator, source page, license title/version and attribution wording are not recorded. | Owner-confirmed use rights are recorded in `assets/source/vehicles/nsx/LICENSE.md`. Preserve the source master and add exact upstream attribution details if the original source becomes available. Do not invent a license or attribution. |
| Aero GT | `tools/asset_pipeline/generate_original_vehicle_models.py` | Procedurally generated from project-authored geometry definitions. | Retain generator and source in repository; no external asset identified. |
| Rally Compact | `tools/asset_pipeline/generate_original_vehicle_models.py` | Procedurally generated from project-authored geometry definitions. | Retain generator and source in repository; no external asset identified. |
| V8 Grand Tourer | `tools/asset_pipeline/generate_original_vehicle_models.py` | Procedurally generated from project-authored geometry definitions. | Retain generator and source in repository; no external asset identified. |
| Circuit routes and scenery | `data/tracks`, `docs/tracks`, `source/environment.c` and route/asset pipeline tools | Route data and most environment content are project-authored/procedural. The Long Beach conversion pipeline also uses selected Kenney City Kit Commercial, City Kit Roads, Nature Kit and Watercraft Kit GLB source models. Each pack has a repository-local `LICENSE.md` recording CC0 1.0 Universal and source provenance. The converted game meshes are vertex-colour geometry. | Retain each pack's local CC0 license/provenance record and the conversion source. |
| Music and effects | `source/audio.c` | Synth music, engine/effects and rain ambience are generated procedurally at runtime. No third-party recording is identified in the active audio path. | Retain source implementation; no external audio credit identified. |
| Fonts and system libraries | devkitPro, libctru, Citro3D/Citro2D and system-provided font assets | Third-party development/runtime dependencies. | Preserve upstream notices and comply with each dependency's license when packaging or redistributing. |

## Repository and dependency license status

There is currently no root `LICENSE` file in the repository. This audit does not choose a source-code license or grant rights on the owner's behalf.

The owner has already confirmed that the project has the rights needed to use the supplied NSX model. The exact upstream creator/source/license details remain undocumented, so preserve the owner-confirmation record and do not invent attribution terms.

The four active Kenney source packs record CC0 1.0 Universal in their local license files. The official devkitPro upstream repositories for libctru, Citro3D and Citro2D publish the same permissive Zlib-style license conditions; copyright notices differ and are recorded in `THIRD_PARTY_NOTICES.md`. The final binary package should retain the notices document for clear dependency provenance.

A root source-code license still requires the owner's choice. A project source license cannot grant rights to third-party assets that the project does not own.

## Release gate

- [x] Active procedural vehicle generators are retained in source.
- [x] Active procedural audio is generated from project code.
- [x] Current asset folders and pipeline documentation have been inspected.
- [x] NSX model use rights are owner-confirmed and recorded; exact upstream attribution details remain unavailable.
- [ ] Source-code license is selected and added by the owner.
- [x] Kenney CC0 pack licenses and devkitPro libctru/Citro3D/Citro2D license terms are reviewed and summarized in `THIRD_PARTY_NOTICES.md`.
- [x] Latest CI build and SD package archives are inspected; the package contains only the .3dsx and SMDH outputs.
- [ ] Final public release package includes the dependency notices and any owner-selected source-code license.

Until the unchecked rights/licensing items are resolved, the project can be technically release-tested but must not be described as fully licensing-certified for public redistribution.
