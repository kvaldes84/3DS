# NSX source and runtime model

The supplied source files are preserved unchanged in this directory:

- nsx.blend — editable Blender master and material/reference source.
- nsx_lowpoly.obj — supplied low-triangle geometry candidate.
- nsx_model.h — Python-generated indexed Citro3D conversion currently used by the game.
- .glb.glb — GLB interchange copy.
- fbx.fbx — FBX interchange copy.
- obj.obj — original OBJ fallback stored through Git LFS.
- asset.json — source and conversion metadata.
- LICENSE.md — owner-confirmed rights record; exact upstream attribution details remain unrecorded.
- textures/ — location for separately supplied source textures.

The runtime header contains 10,010 vertices, 20,847 indices, 6,949 triangles per eye, and ten animated parts. Its Formula Red and other color values are embedded in the header; they are approximations rather than a verified factory paint match. No separate MTL file is present.

The active build consumes nsx_model.h directly. The other Blender/OBJ conversion scripts are retained for inspection and future asset work, not for the current build. Do not overwrite the original source files.


## Distant-opponent LOD

- `nsx_lod.h` is a generated far-distance derivative of the active runtime mesh.
- It uses deterministic 0.09-unit vertex clustering with coarse normal-direction grouping and preserves the ten animated part ranges and pivots.
- Full mesh: 10,010 vertices / 6,949 triangles. Far LOD: 3,499 vertices / 3,591 triangles.
- Opponents switch to LOD beyond 105 m and return to the full mesh below 85 m. The player always uses the full mesh.
- Do not edit the generated LOD header manually. After changing `nsx_model.h`, regenerate it with `python3 tools/asset_pipeline/generate_nsx_lod.py`, then run `python3 tools/asset_pipeline/audit_nsx_lod.py`. CI also checks that the generated file is reproducible.


## Baked paint highlight

The runtime car mesh receives a restrained chase-camera-biased clearcoat highlight in its vertex colours during initialization. The same highlight is applied to player paint variants, NPC paint variants and the distant LOD. It is a deliberate retro-style approximation, not a dynamic reflection or extra PICA200 render pass; it adds no per-frame rendering cost.
