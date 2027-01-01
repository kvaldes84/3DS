# NSX source model

The original supplied model files are preserved unchanged in this directory:

- `nsx.blend` — editable Blender master and primary conversion source.
- `.glb.glb` — GLB interchange copy.
- `fbx.fbx` — FBX interchange copy; the current Blender audit importer reported an error, so this is retained as a fallback.
- `obj.obj` — OBJ fallback stored through Git LFS.
- `asset.json` — recorded filenames, rights confirmation and conversion metadata.
- `LICENSE.md` — owner-confirmed usage rights and provenance note.
- `textures/` — location for external source textures if any are later found.

The Blender master contains a packed 1024×512 image used by a source material, so that image does not currently require a separate file in the textures directory.

Do not put optimized game exports here. Do not edit or replace the original files during conversion. The conversion script opens the Blender master and generates runtime data separately.
