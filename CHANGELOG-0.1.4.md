# 0.1.4 — in development, not released

Status words: **tested** = automated tests outside Unreal; **unverified** = written and syntax-checked against small stand-ins, never compiled or played in Unreal.

## Added
- Real street network from Hussein Dey to Les Sablettes at 1:1 scale: 129 km of roads, one-ways, 17 banned turns, bridges, 2,575 building outlines (tested; the drawing in Unreal is unverified)
- GPS for driving and for walking that never touches the controls (tested)
- Twenty cars, DZ01 to DZ20. A new profile owns DZ03 only (tested)
- Earned dinars with receipts, buying and selling cars, unique plates (tested)
- Chapter 01 “الخبز يبرد!” and the bakery's stock, prices and hours (rules tested; scene unverified)
- Walking, first and third person, leaving and entering the car, free look, seated driver (unverified)
- Indicators and hazards with self-cancelling (rules tested; lamps unverified)
- Safety message, Missions and Free exploration, garage market, store preview, FPS counter, ZQSD option (unverified)

## Changed
- Algiers (16) is the only playable wilaya. Bouira is archived in `Data/archive` and `Source/Core/Archive`
- Graphics presets use the names from the 0.1.4 brief
- Saves are version 3. The first save keeps the old file as `droub.sav.v2`

## Fixed
- Rivals braked for a corner that did not exist at the end of a course

## Not in this build yet
- The Bouira race and the other legacy events have no place in Algiers yet; their data is kept
- Saves from the published Godot versions (0.1.1, 0.1.2) cannot be imported yet
- Everything in the brief that is not listed above
