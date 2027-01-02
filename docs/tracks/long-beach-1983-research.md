# Long Beach 1983 — historical route specification

> Status: Phase 1 research baseline. This document is not a claim that the in-game route geometry is complete or dimensionally verified.
> Target layout: 1983 United States Grand Prix West, clockwise, 3,275 m (2.035 mi).

## Scope and identity

Build the **1983** Long Beach Grand Prix course as a separate selectable track. Preserve North Ridge Circuit as an independent selectable track. Do not substitute the 1975–81 Ocean Boulevard layout, the 1982 layout, or a later CART/IndyCar/modern layout.

The official Grand Prix of Long Beach media guide records:
- 1975–81: 2.02 mi original configuration.
- 1982: 2.129 mi after the Queen's Hairpin was replaced for Hyatt construction.
- 1983: 2.035 mi after further construction changes removed Ocean Boulevard from the racing route for the first time.

The official 1983 results identify the circuit as 2.035 miles. The target metric length is therefore 3,275 m (rounded from 2.035 mi).

## Confirmed route characteristics

- Direction: clockwise.
- Start/finish and relocated pits: Shoreline Drive.
- The 1983 layout no longer uses Ocean Boulevard as its racing straight.
- The 1983 route uses the new section through/around the Hyatt hotel garage and Convention Center underpass, then Seaside Way.
- The back straight is Seaside Way.
- The 1983 course has a named sequence of 12 numbered turns in the circuit archive's description. Another database labels the same layout as 18 turns, likely counting individual direction changes within compound sections. For this project, use the historically published 12-corner naming scheme as the route's primary turn identity, while retaining the ability to represent compound bends as multiple spline segments.

## Landmark sequence for route reconstruction

Use this sequence as the route-topology checklist, not as a substitute for the period map:

1. Shoreline Drive start/finish and pit complex.
2. Camus Bridge.
3. Turn 1 — Toyota Corner.
4. Turns 2, 3 and 4.
5. Michelob Corner.
6. Michelob Bridge.
7. Turn 5.
8. Pine Avenue.
9. Turn 6.
10. Hyatt Hotel garage section.
11. Turns 7 and 8.
12. Convention Center underpass.
13. Seaside Way back straight.
14. Turn 9.
15. Marlboro Bridge.
16. Turns 10, 11 and 12.
17. Bridgestone Bridge and modified Turn 12 pit entry returning to Shoreline Drive.

The exact centreline, turn radii, road widths, bridge dimensions and elevation profile must be digitized/calibrated against the 1983 map and period imagery before they are treated as verified measurements.

## Historical environment constraints

### Include

- 1983 Shoreline Drive street/pit straight and temporary pit facilities.
- Period-correct Hyatt Hotel and Convention Center surroundings.
- The Hyatt garage route and Convention Center underpass.
- Seaside Way and the period street/parking structures.
- Camus, Michelob, Marlboro and Bridgestone bridge structures as supported by period references.
- Concrete barriers, catch fencing, marshal posts, tire protection and temporary event infrastructure.
- Period-appropriate downtown Long Beach skyline, harbour and marina context.
- Period spectators, grandstands and event operations.

### Exclude

- Aquarium of the Pacific (opened later).
- The modern Pike Outlets and later marina/track developments.
- The 1975–81 Ocean Boulevard race straight and its old pit/paddock arrangement.
- The 1982 track configuration.
- 1984–86 and later CART/IndyCar configurations.
- Modern sponsor branding, modern grandstand placements or modern track furniture unless independently shown to have existed in 1983.

## Geometry and implementation rules

- Keep the route in metre-scale world coordinates.
- Store the Long Beach control points as a separate immutable TrackDefinition; do not overwrite North Ridge's points.
- Keep route generation, track mesh, collision sampling and environment placement driven by the same selected TrackDefinition.
- Add a selectable track ID/name rather than hardcoding a different circuit in the renderer.
- Treat road width as a measured/estimated property until period documentation supports a precise value. Do not silently copy North Ridge's 12 m road width.
- Place the pit lane on Shoreline Drive, not on Ocean Boulevard.
- Represent the garage and underpass as geometry/environment structures with correct road clearance; do not fake them as flat road markings.
- Preserve deterministic geometry and fixed sampling for repeatable CI audits.

## Required route audit before scenery

The dedicated audit should check:
- Closed centreline and no non-adjacent self-intersections.
- Clockwise direction in the chosen coordinate convention.
- Measured centreline length against 3,275 m, with a documented tolerance.
- Runtime spline sampling gap and road-mesh continuity.
- Road width and minimum inside/outside radii.
- Correct ordering of the landmark/corner markers.
- Pit entry and exit connect to the Shoreline Drive pit lane.
- The garage and underpass sections have clearance and continuous collision.

A route-length match alone is not proof of historical accuracy. Geometry must also agree with the 1983 map and period photos.

## Source register

1. **Official Grand Prix of Long Beach 2023 Media Guide**, “Race Circuit Has Changed Nine Times Since First Race in 1975” and “Tracking Evolution”; includes a dedicated 1983 inset map and the 1975–81 / 1982 / 1983 length history.
   - https://grand-prix-lb.s3.amazonaws.com/2023%20Media%20Guide%20-Spread.pdf
2. **Official 1983 race results**, same media guide; records 2.035 miles, 75 laps and the March 25–27, 1983 event.
   - https://grand-prix-lb.s3.amazonaws.com/2023%20Media%20Guide%20-Spread.pdf
3. **FIA Formula E, “The history of racing at Long Beach”**; confirms the 1983 removal of the Ocean Boulevard back stretch and routing down Seaside Way.
   - https://www.fiaformulae.com/en/news/races/insight-the-history-of-racing-at-long-beach
4. **Denis Jenkinson, Motor Sport Magazine, 1983 United States Grand Prix West race report**; contemporary description of the 1983 road course, the Shoreline Drive pit relocation, Seaside Way, the garage/underpass section and road-surface bumps.
   - https://www.motorsportmagazine.com/archive/article/may-1983/35/the-united-states-grand-prixwest/
5. **Guido de Carli circuit archive, Long Beach 1983**; records clockwise direction, 3,275 m, named landmarks and the 12-corner sequence.
   - https://gdecarli.it/php2/circuit.php?var1=834&var2=2
6. **1983 AROSC newsletter**, February 1983; contains an event map with Shoreline/Ocean/Seaside, garage, Arena-Expo, pits, start/finish and paddock club labels. Use the map as an additional period reference, not as sole geometric evidence.
   - https://www.arosc.org/newsletters/1983/Feb1983.pdf

## Known uncertainties to resolve before route code is accepted

- Exact corner coordinates and radii.
- Precise course centreline through the garage and Convention Center underpass.
- Exact pit-lane entry/exit geometry at Turn 12.
- Whether all 12 named turns should be split into more than 12 steering events for gameplay. The geometry can contain compound bends without changing the historic corner labels.
- Period road width, barrier offsets, bridge clearances and elevation changes.
- Exact 1983 grandstand and crowd locations.
