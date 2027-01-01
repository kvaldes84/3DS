# NSX vehicle asset pipeline

## Active runtime asset

The current player vehicle is the supplied Python-generated nsx_model.h conversion. It is checked into the repository and built directly; the build no longer invokes Blender or regenerates the model.

- Runtime header: assets/source/vehicles/nsx/nsx_model.h
- Geometry reference: assets/source/vehicles/nsx/nsx_lowpoly.obj
- Editable/reference files: nsx.blend, .glb.glb, fbx.fbx, and obj.obj
- Build output: ArcadeRacer.3dsx

The source assets remain unchanged. The header embeds its vertex colors, so no MTL file or runtime texture is required for this model.

## Mesh structure

The accepted conversion contains:

- 10,010 unique vertices
- 20,847 16-bit indices
- 6,949 triangles per eye (13,898 triangle submissions when stereoscopic rendering draws both eyes)
- 10 independently transformable parts: BODY, TAILLAMP, left/right headlight pods and lenses, and all four wheels

The model axes are +X car-left, +Y up, and +Z forward. Its origin is at ground level near the middle of the wheelbase. The color values include Formula Red (R77) approximations and a black roof; they are not a factory paint measurement.

CI audits vertex/index counts, index bounds, contiguous triangle-aligned part ranges, and unique vertex ownership between animated parts. The renderer keeps the 10,010-vertex layout and draws each part with an indexed Citro3D draw. The index buffer is copied into linear memory for the GPU.

## Runtime behavior

- All four wheels rotate from accumulated vehicle distance.
- The front wheels steer with the vehicle, up to approximately 25 degrees.
- X toggles the pop-up headlights. The closed position rotates the pods and lenses by 26 degrees.
- B applies the brake-lamp brightness level; the headlight toggle selects the normal tail-lamp level.
- Vertex colors receive a small baked directional-light treatment. The game enables libctru's New Nintendo 3DS speedup.

## Build and validation

The Makefile consumes the checked-in header directly. GitHub Actions performs a clean devkitPro build and uploads the .3dsx, .smdh, and .elf files. The CI build has passed.

A successful compile does not prove runtime correctness. Emulator/hardware acceptance is still required for model orientation, pop-up movement, steering clearance, wheel alignment, brake-light appearance, frame pacing, and full-scene memory/performance. The supplied model's wheel pivots are not perfectly mirrored; that source asymmetry has been retained pending visual inspection.

## Retained tools and source preservation

The Blender audit, source preview, and previous Blender conversion scripts remain available for inspection and future asset work. They are not part of the active build path. Keep the supplied source files unchanged and do not overwrite them with generated output.
