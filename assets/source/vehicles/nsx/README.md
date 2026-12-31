# NSX source model

Place the original downloaded model files in this directory, unchanged:

- `model.blend` — editable Blender project/master, if provided.
- `model.glb` — glTF binary interchange copy.
- `model.fbx` — FBX interchange/fallback copy.
- `model.obj` — OBJ geometry fallback, with its matching MTL file if supplied.
- `asset.json` — source and license metadata.
- `LICENSE.md` — full license text or the exact license terms and attribution requirements.
- `textures/` — every supplied texture and sidecar resource, preserving filenames.

The filenames above are the target naming convention. Rename the downloaded model files to these names only if doing so does not break references inside the Blender project or material files; otherwise keep the original names and record them in `asset.json`.

Do not put optimized game exports here. Do not edit or replace the original files during conversion. Keep the source model and textures intact so future LODs or re-exports can be generated.
