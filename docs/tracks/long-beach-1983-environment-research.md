# Long Beach 1983 — city environment and route accuracy research

> Research pass: 2027-01-01. The circuit remains a provisional approximation until its spline is rebuilt against the 1983 map.

## Current implementation findings

The owner's Azahar inspection identified two environment defects:

1. The scene had no continuous land surface. The road and isolated structures were drawn, but there was no city ground mesh beneath the wider environment.
2. The skyline used repeated box volumes with a dark band as a window substitute. These read as blockout geometry rather than buildings.

The first correction adds a continuous urban parcel surface, street grid, waterfront apron, seawall, harbor water, piers, palms and small craft. The skyline now has an asset-conversion path for detailed building meshes.

## 1983 route references

### Primary contemporary evidence

- **1983 AROSC newsletter map**, February 1983, page 5: labels Ocean Blvd., Seaside Way, Garage, Arena-Expo, Pits, Start, Finish and Paddock Club. It is a period event map and should be used to distinguish the 1983 configuration from later layouts.
  - https://www.arosc.org/newsletters/1983/Feb1983.pdf#page=5
- **Denis Jenkinson, Motor Sport Magazine, 1983 United States Grand Prix West report**: describes the circuit as fully on the lower level, turning through a large enclosed car park and tight S-bend onto Seaside Way; pits moved to the Shoreline Drive dual carriageway.
  - https://www.motorsportmagazine.com/archive/article/may-1983/35/the-united-states-grand-prixwest/
- **Official Grand Prix of Long Beach 2023 Media Guide**, pages 11–12: confirms the 1983 layout was 2.035 miles and removed Ocean Boulevard from the racing route. Its tracking-evolution page contains a dedicated 1983 inset.
  - https://grand-prix-lb.s3.amazonaws.com/2023%20Media%20Guide%20-Spread.pdf#page=12
- **FIA Formula E historical overview**: confirms the 1983 removal of the Ocean Boulevard back straight and the move to Seaside Way.
  - https://www.fiaformulae.com/en/news/races/insight-the-history-of-racing-at-long-beach

### Route map and archive cross-check

- **RacingCircuits.info — 1983 map**: an explicit diagram of the 1983 course with Shoreline Drive, Bridgestone, Pine Avenue, Michelob, Seaside Way, Le Gasomet and Indy Left.
  - https://www.racingcircuits.info/assets/images/maps/North%20America/USA/Long%20Beach/LongBeach-83.png
- **Guido de Carli circuit archive**: records clockwise direction, 3,275 m and the named sequence Shoreline Drive, Camus Bridge, Toyota Corner, turns 2–4, Michelob Corner/Bridge, turn 5, Pine Avenue, turn 6, Hyatt Hotel, turns 7–8, Convention Center, Seaside Way, turn 9, Marlboro Bridge and turns 10–12.
  - https://gdecarli.it/php2/circuit.php?var1=834&var2=2
- **Race Archive**: independently lists the 1983 version as a 3.275 km clockwise circuit with 18 steering events. The 12-corner and 18-turn counts use different naming/counting conventions; compound bends can be represented by multiple spline segments.
  - https://www.racearchive.net/circuits/long-beach

## Required route correction

The existing 33-point spline was designed as a length-matched gameplay loop. It was not digitized from the 1983 map and its topology does not reproduce the map's distinctive proportions. Matching 3,275 m alone is insufficient.

Rebuild the route from the map trace in clockwise order, with these recognizable sectors:

1. Shoreline Drive front straight and relocated pit complex.
2. Bridgestone Bend and the long sweeping Shoreline Drive section.
3. West-end hairpin/Indy Left complex.
4. Pine Avenue and Michelob corner section.
5. Hyatt garage section and the compound bends through the Convention Center.
6. Seaside Way back straight.
7. East-end Le Gasomet hairpin and the return to Shoreline Drive.

The new spline must preserve the characteristic long lower Shoreline sweep and upper Seaside Way straight, not merely the total lap length. Route control points should be digitized from the 1983 diagram, then uniformly scaled to the 3,275 m target. Keep the 1983 AROSC map as the contemporary check and do not use the 1982, 1984–86, 1999 or modern layouts as substitutes.

The following details remain estimates until a dimensioned period survey or higher-resolution period map is found:
- exact street-centreline coordinates and corner radii;
- exact Hyatt garage and Convention Center underpass path/clearance;
- exact elevation transitions;
- pit-lane entry/exit and the period barrier arrangement.

## Period city and waterfront layout

The 1981 California State Lands Commission site plan for the Convention Center/Hotel-Boardwalk project is a useful near-contemporary planning document. It identifies the Convention Exhibit Hall, Arena, Auditorium, Hyatt hotel lease site, lagoon, Pine Avenue, Seaside Way, Shoreline, boardwalk bridge, pedestrian bridge, service tunnel and landscaped areas.
- https://slcprdwordpressstorage.blob.core.windows.net/wordpressdata/Meeting_Summaries/1981_Documents/04-07-81/Items/040781R17.pdf#page=6

Environment priorities:
- Shoreline Drive and the period pit/paddock complex.
- Downtown street grid, office blocks and parking structures.
- Hyatt Regency hotel and its garage route.
- Convention Exhibit Hall and Long Beach Arena, including the underpass/service tunnel.
- Seaside Way back straight.
- Waterfront seawall, boardwalk, piers, marina and small boats.
- Temporary 1983 bridges, concrete barriers, catch fencing, marshal posts, grandstands, event signs and spectators.

Do not include the Aquarium of the Pacific, Pike Outlets, modern marina arrangements, modern track signage or later IndyCar-era track furniture. The Aquarium opened later and the Pike redevelopment is not a 1983 scene feature.

A Long Beach Public Library photograph titled “Downtown skyline in the 1980's” is dated circa 1982 and is useful for period skyline composition only. Its record states that image rights must be checked before reuse; do not copy it into the game.
- https://lbpl.contentdm.oclc.org/digital/collection/p17164coll3/id/6830/

## Asset sourcing and licensing

### Selected building source

**Kenney — City Kit (Commercial)** is the primary reusable building source. The pack is published under CC0 1.0, includes commercial buildings and skyscrapers, and provides lower-detail variants suitable for distance LOD. Selected source models are retained unchanged under:

`assets/source/environment/kenney-city-kit-commercial/`

Original pack and license:
- https://kenney.nl/assets/city-kit-commercial
- https://creativecommons.org/publicdomain/zero/1.0/

The selected GLB files embed a colormap PNG. The 3DS runtime does not load GLB or PBR materials. `tools/asset_pipeline/convert_kenney_city.py` converts the GLB geometry and samples the embedded PNG offline, baking colour into per-vertex RGBA for PICA200. The game receives only compact triangle meshes and does not need a runtime asset loader.

The current selected models include:
- Building A and F for nearer commercial blocks.
- Skyscraper A for a taller skyline silhouette.
- Low-detail Building A and F for narrow background structures.
- Low-detail Building Wide A for broad background blocks.

### Additional candidate asset packs

These are candidates for the next prop pass, not yet integrated:
- Kenney City Kit (Roads): street lights, signs, benches and road furniture.
  - https://kenney.nl/assets/city-kit-roads
- Kenney Nature Kit: palm-adjacent vegetation, shrubs and landscaping props; use selectively so the scene still reads as Southern California.
  - https://kenney.nl/assets/nature-kit
- Kenney Watercraft Kit: small boats for the marina.
  - https://kenney.nl/assets/watercraft-kit
- Poly Haven CC0 textures: concrete, pavement and asphalt reference/source textures. Any texture used in the 3DS runtime must be downscaled and converted to a PICA200-supported format; full PBR map sets are not appropriate for the target renderer.
  - https://polyhaven.com/license
  - https://polyhaven.com/a/concrete_pavement
  - https://polyhaven.com/a/clean_asphalt

All imported assets must retain their source URL, creator and license in the repository. Do not use ripped game assets or reference photographs without a reuse license.

## 3DS implementation constraints

- The road and the environment must use the same selected track coordinate system.
- Ground, roads, waterfront and building bases must share a common ground-height definition.
- Use one shared mesh per unique building model and reuse it where practical; avoid duplicating high-detail geometry unnecessarily.
- Use detailed building meshes near the track and low-detail models for distant skyline blocks.
- Bake materials to vertex colours where possible. Avoid runtime PBR, transparency-heavy facades and large texture sets.
- Measure full-scene vertex count, linear memory, frame time and stereo rendering after the scene is populated.
- Preserve North Ridge unchanged.
