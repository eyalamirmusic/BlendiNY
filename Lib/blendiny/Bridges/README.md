# Bridges

The bridges over the rivers, to be looked at: nobody walks or drives on them. So far
Williamsburg, Queensboro and George Washington have their decks, paths, columns and
anchorages, towers, trusses, rails and lamps, and the two suspension bridges their
cables and hangers.

## Where things are

A place on a bridge is a **station** along its axis, in metres away from Manhattan, an
**offset** across it, to the right for someone leaving Manhattan, and a height above sea
level. `Bridge::at()` turns them into the local space of a `Landmarks::Solid`.

`RoadLine::heightAt()` is the height of the lower road, and `Bridge::upperRoadAt()` that
of the upper one. `Bridge::Ends` has the stations of the towers and anchorages.

## Files

- `Williamsburg.cpp`, `Queensboro.cpp`, `GeorgeWashington.cpp`: the numbers of each
  bridge, and the parts that only it has.
- `WilliamsburgTowers.h`: that bridge's towers and side bents.
- `GeorgeWashingtonTowers.h`: its two towers of open steel.
- `QueensboroTowers.h`: Queensboro's four towers on their stone piers.
- `QueensboroTrusses.h`: the trusses that hang from those towers' heads.
- `Decks.h`, `Rails.h`, `Lamps.h` and `Supports.h`: the parts they share. `addDecks()`
  adds the rails and lamps.
- `Suspension.h`: the numbers of the two suspension bridges for `StiffeningTrusses.h`
  and `Cables.h`.
- `Brooklyn.cpp`, `BrooklynDecks.cpp`, `BrooklynSupports.cpp`, `BrooklynTowers.cpp`:
  Brooklyn Bridge, whose parts are its own. It has its road, promenade, columns, vaults,
  anchorages and towers. Its road stands on solid walls up to station 78.
  `brooklynPromenadeAt()` and `brooklynPromenadeHalfWidthAt()` in `Brooklyn.h` say where
  the promenade is, for the parts beside it.
- `BrooklynTrusses.cpp`, `BrooklynCables.cpp`, `BrooklynRails.cpp`: its thin parts. The
  cables pass over the towers at 83.36 m, and the fans of diagonal stays end .4 m inside
  the towers' faces, 77.57 to 80.68 m high.
- `BrooklynLamps.cpp`: lamps on alternate sides of the promenade, just outside it.
- `BrooklynRamps.h`: its five ramps in Manhattan. `BrooklynRampLines.cpp` has their
  lines and `BrooklynRamps.cpp` their surfaces, walls and columns.
- `BrooklynPlaza.cpp`: railings, hedges and benches between those ramps. The city's data
  has the paving and the trees, and `Landmarks/CityHallKiosks.cpp` the two kiosks.
- `Bridges.h`: all of them, for the city.

## Adding a part

Write `void addSomething(Bridge& bridge)` in a file of its own, and call it in the
bridge's file after `cutIntoPieces()`.

- `Bridge::add(station, solid)` puts a solid into the piece of the bridge around that
  station. A piece is one mesh, which is drawn or left out as a whole, so a part much
  longer than 30 m should be split. `addStone()` adds a box of masonry.
- `Bridge::addBar(bar)` does the same for a `Landmarks::ThinBar`. See below.
- What stands on the ground also goes into `Bridge::footprints`: players and cars are
  kept out of it, and a test checks that it is on no traffic lane. `addPier()` does so.
  Where a pier has to stand on a lane, `World::embeddedAvenueLanes()` closes the lane.
- `Pedestrians::keepOffObstacles()` leads the sidewalk routes round all footprints and all
  `Landmarks::Deck`s without headroom, or removes them. Its test lists those routes.
- Decks end at `Bridge::deckStations()`. Whatever runs along them should use the same
  stations where it has to touch them.

## Brooklyn's ramps

- The streets' asphalt is .15 m below the terrain: `brooklynStreetAt()`. The city's data
  already has the ramps as flat asphalt, so a ramp's own surface starts where it is .04 m
  above that. Before that there are only its walls.
- A ramp is solid down to the ground until it is 2.6 m high, and a deck on columns from
  there on. `Footprint::heading` turns the footprints of its bends.
- The ramps to and from the FDR Drive are missing. In the original they end 5.4 m above
  the street, on ramps of the elevated FDR Drive (`districts/seaportDrive.js`), which is
  not drawn here either.

## Thin parts

Whatever is thinner than about a metre and seen from afar should be a `ThinBar`: a
cable, a hanger, a rail, a lamp's post, a bar of a lattice. As a solid it would break up
into moving dots, since it is thinner than a pixel. A bar costs 36 bytes and 8 triangles.

- **The way to the screen.** `Bridge::addBar()` puts it into a piece, `City::rodsOf()`
  moves a piece's bars into the world, and `CityMeshes::rods` holds one group for each
  piece. `CityView` gives every group to its `RodRenderer` and need not change for new
  ones. A landmark lists its bars in `Landmark::thinBars`, around the same axis as its
  solids, and becomes a group of its own.
- **Far away.** `farThickness` is what a bar's thickness eases to between 190 and 665 m.
  Use 0 for small bars among larger ones: they are not drawn at all beyond that. Of two
  cables side by side the outer one becomes 1.48 m thick there and the inner one
  disappears, as in the original.
- **Ends are open**, so put them inside something: hangers end inside a cable and inside
  a bracket. Bars that cross in one plane need offsets of some centimetres, as in
  `StiffeningTrusses.cpp`, or their faces flicker.
- **Facing.** A square bar that is not level should say which way one side faces: across
  the bridge is `{1, 0, 0}`.
- **Shadows.** Bars of .3 m or more cast them, but for those that disappear.

The cables pass over the towers at `CablePlan::heightAtTowers`, 90.64 m on Williamsburg
and 180.56 m on George Washington, so the saddles have to be around that height at both
cables' offsets. The chords that a deck would hide are left out of the trusses.

## Brooklyn's tower tops

For the cables and stays, measured from a tower's middle along the axis:

- The four cables cross at 83.36 m, at offsets ±2.16 and ±14.36. That is inside the stone
  blocks on the tower's head, whose tops are at 83.93 m, and inside the saddles on
  them, which hide the inner cables beside the middle block. The cables come out of
  the head's faces about 4.7 m from the middle, near 81.8 m.
- The stays meet the tower 4.79 m from the middle, at offsets ±1.84 and ±14.68 and from
  77.57 to 80.68 m, and run on to 4.40 m. The stone's face is at 4.55 m or further out at
  all of these heights, so they end inside it.
