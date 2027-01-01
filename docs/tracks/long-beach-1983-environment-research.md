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
- **Guido de Carli circuit archive**: records clockwise direction, 3,275 m and the named sequence Shoreline Drive, Camus Bridge, Toyota Corner, turns 2–4, Michelob Corner/Bridge, turn 5, Pine Avenue, turn 6, Hyatt Hotel, turns 7–8, Convention Center, Seaside Way, turn 9, Marlboro Bridge and turns 10–12. It notes that the first four corners were unchanged from 1982 and describes the new Pine/Hyatt/Convention Center section.
  - https://gdecarli.it/php2/circuit.php?var1=834&var2=2
- **FlyingLap historical layout notes**: identifies the 1983 bypass of the old west hairpin at the end of Shoreline Drive and the kink introduced at Linden Avenue.
  - https://www.flyinglap.com.br/long-beach/
- **Race Archive**: independently lists the 1983 version as a 3.275 km clockwise circuit with 18 steering events. The 12-corner and 18-turn counts use different naming/counting conventions; compound bends can be represented by multiple spline segments.
  - https://www.racearchive.net/circuits/long-beach

## Route trace implementation

The earlier 33-point spline was a length-matched gameplay loop and did not reproduce the 1983 map's distinctive proportions. It has now been replaced by a 36-point trace digitized from the 1983 RacingCircuits map, with the contemporary AROSC map and period race report used as cross-checks.

The archive's 1982 description says Shoreline Drive was broken by a right-left-right chicane about one-third of the straight. Its 1983 description says the start and first four corners were unchanged from 1982, so the early chicane is retained. The new section begins at corner 5 and runs through Pine Avenue, the Hyatt garage, the Convention Center subway and Seaside Way before rejoining the old route at corner 9. The 1983 corner sequence also retains the east-end hairpin and the modified final corner/pit entry.

The new clockwise trace preserves:
1. Shoreline Drive start/finish and relocated pit complex.
2. Camus Bridge, Toyota Corner and the first four corners, including the early Shoreline chicane.
3. The Linden kink and transition to Pine Avenue rather than the old west hairpin.
4. Michelob Corner/Bridge and corner 5 at Pine Avenue.
5. Corner 6 through the Hyatt Hotel garage, followed by corners 7–8 through the Convention Center underpass.
6. Seaside Way back straight and corner 9/Marlboro Bridge.
7. The Le Gasomet hairpin, turns 10–12 and Bridgestone Bridge on the return to Shoreline Drive.

The trace is uniformly scaled to a 3,275 m Catmull-Rom centreline target. The lower Shoreline section now has a right-left-right chicane, the old west hairpin is bypassed with a kink at Linden Avenue, and the east-end Le Gasomet hairpin is retained. It is an arcade approximation from a schematic diagram, not a georeferenced survey. CI verifies winding, continuity, self-intersection, length and sample spacing; Azahar must still verify that the driving line is comfortable.

The following details remain estimates until a dimensioned period survey or higher-resolution period map is found:
- exact street-centreline coordinates and corner radii;
- exact Hyatt garage and Convention Center underpass path/clearance;
- exact elevation transitions;
- pit-lane entry/exit and the period barrier arrangement.

## Period city and waterfront layout

The 1981 California State Lands Commission site plan for the Convention Center/Hotel-Boardwalk project is a useful near-contemporary planning document. It identifies the Convention Exhibit Hall, Arena, Auditorium, Hyatt hotel lease site, lagoon, Pine Avenue, Seaside Way, Shoreline, boardwalk bridge, pedestrian bridge, service tunnel and landscaped areas.
- https://slcprdwordpressstorage.blob.core.windows.net/wordpressdata/Meeting_Summaries/1981_Documents/04-07-81/Items/040781R17.pdf#page=6

Environment priorities, cross-checked against the 1981 California State Lands Commission site plan:
- Hyatt Regency hotel tower and podium, west of the Arena and northwest of the lagoon.
- Convention Exhibit Hall, Auditorium and circular Long Beach Arena.
- Irregular lagoon with island, boardwalk bridge, pedestrian bridge to the Arena, service tunnel, stepped platform, parking lot/service drive, chiller and landscaping.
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

### Additional integrated prop packs

The following Kenney CC0 source models have now been added and converted for runtime use:
- **City Kit (Roads):** curved streetlight and traffic signal.
  - https://kenney.nl/assets/city-kit-roads
  - Source files and license: `assets/source/environment/kenney-city-kit-roads/`
- **Nature Kit:** palm tree.
  - https://kenney.nl/assets/nature-kit
  - Source files and license: `assets/source/environment/kenney-nature-kit/`
- **Watercraft Kit:** speedboat.
  - https://kenney.nl/assets/watercraft-kit
  - Source files and license: `assets/source/environment/kenney-watercraft-kit/`

The models are converted offline with the same GLB converter. Materials with embedded colormaps are baked from their PNG atlas; simple base-colour materials are baked directly. The runtime still uses vertex-colour geometry only.

Poly Haven CC0 textures remain candidates for concrete, pavement and asphalt treatment. Any texture used in the 3DS runtime must be downscaled and converted to a PICA200-supported format; full PBR map sets are not appropriate for the target renderer.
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
