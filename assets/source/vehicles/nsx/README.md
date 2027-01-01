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
