# Mesa Run Desert Circuit

## Identity

An original high-speed desert circuit through a stylized mesa landscape. The route is not a real-world circuit reconstruction.

## Layout

- 20 control points, clockwise.
- 3,576.9m sampled horizontal centreline.
- 12m road width and 2m shoulders.
- 44 Catmull-Rom samples per control-point span.
- Long southern start/finish straight.
- Broad west and east sweepers, climbing plateau section and descending return.
- Control-point elevation rises to 98m relative to the terrain baseline.

## Environment

- Sand-coloured adaptive terrain with distant layered mesa silhouettes.
- Rock formations outside the safety-barrier line.
- Sparse desert scrub and cactus-like silhouettes near the verge.
- Gravel runoff, safety barriers, pit/paddock, start/finish and marshal signage.
- Elevated desert ground profile is separate from Laguna Seca's bowl/rolling terrain.

## Engineering checks

The shared route pipeline validates winding, route length, sample spacing, non-adjacent intersections and grade. The Mesa-specific audit also checks the two-mile inside-line estimate, start-straight length and minimum radius. The host track/environment integration test builds the full environment mesh for every circuit and checks that it remains within the runtime allocation budget.

Emulator appearance, collision feel, camera framing and full-scene frame pacing remain to be verified in the final consolidated test pass.


## CI result

The Mesa route audit and static environment integration audit passed. The host integration test generated the full Mesa environment at 30,006 vertices and registered shadow casters. The clean devkitPro build and package passed in workflow #53264475398. Visual appearance, collision feel, camera framing and frame pacing remain for emulator verification.
