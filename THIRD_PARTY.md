# Third-party work

## Manhattan, by Blendi

<https://patch.gg/games/blendi/manhattan>, fetched from
<https://git.patch.gg/blendi/manhattan.git> at configure time and not stored in
this repository.

**Built binaries contain Blendi's data.** The build embeds these files, unchanged
except for `data/city.json`, `city/style.base64`, `city/water-tanks.base36` and
`parts/stride-curves.csv`, in the app and in the test executables:

- `data/world.pak` and `data/world-index.json`: the game's packed world data.
- `data/relief.bin`: ground heights, from New York City and State survey data.
- `data/roof-color.bin`: roof colours by building, derived from
  [NYC Orthos 2024](https://nyc.maps.arcgis.com/home/item.html?id=423f15185bd04f8dad8d99fba736772f),
  © City of New York, NYC Office of Technology and Innovation, under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/), and from NYC Open
  Data building footprints. Blendi masked the roofs, averaged their colours per
  building and corrected them for shadow.
- `data/avenue-lanes.bin` and `data/curb-fleet.bin`: traffic lanes with their
  turns, and parked cars, derived from NYC Open Data and from bus routes and stops
  of the Metropolitan Transportation Authority (MTA). Blendi's notices list the MTA
  data under Open NY's terms: nonexclusive, revocable use, subject to those terms
  and to notices on each item.
- `data/daylight.bin`: the clouds, from the photograph
  [Kloofendal 48d Partly Cloudy (Pure Sky)](https://polyhaven.com/a/kloofendal_48d_partly_cloudy_puresky)
  by Greg Zaal, with sky edits by Jarod Guest, from Poly Haven under
  [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Blendi took the
  upper half of the 2K HDR image and encoded the logarithm of its radiance.
- `data/greene-street-pave.jpg`, `data/greene-street-normal.jpg` and
  `data/greene-street-aoh.jpg`: the colours, the normals, and the ambient occlusion,
  roughness and height of cobbles, from the scan
  [Cobblestone Square](https://polyhaven.com/a/cobblestone_square) by Rob Tuytel,
  from Poly Haven under
  [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Blendi used
  1024 x 1024 JPEGs and put the height into the blue channel of the third.
- `data/greene-street-slab.jpg`: the colours of concrete, from the scan
  [Gravel Concrete](https://polyhaven.com/a/gravel_concrete) by Dario Barresi
  (processing) and Charlotte Baglioni (photography), from Poly Haven under
  [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
- `data/wall-clinker.webp`, `data/wall-common.webp`, `data/wall-ashlar.webp` and
  `data/wall-mineral.webp`: the relief, normals and stains of walls, the first two
  with a mask of the joints in alpha. They are derived from the colours, normals and
  ambient occlusion of these scans, from Poly Haven under
  [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/):
  - [Brick Wall 006](https://polyhaven.com/a/brick_wall_006) by Jan Burghardt, for
    `wall-clinker.webp`.
  - [Red Brick](https://polyhaven.com/a/red_brick) by Rob Tuytel, for
    `wall-common.webp`.
  - [Sandstone Blocks 08](https://polyhaven.com/a/sandstone_blocks_08) by Rob
    Tuytel, for `wall-ashlar.webp`.
  - [Concrete Floor 02](https://polyhaven.com/a/concrete_floor_02) by Rob Tuytel,
    for `wall-mineral.webp`.
- `data/city-pave-asphalt-diff.webp` and `data/city-pave-asphalt-nor_gl.webp`: the
  colours and normals of the scan [Asphalt 04](https://polyhaven.com/a/asphalt_04)
  by Jenelle van Heerden (processing) and Sergej Majboroda (photography), from Poly
  Haven under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). Blendi
  converted them to WebP and halved the normals to 512 x 512.
- `data/city-pave-grass-diff.webp` and `data/city-pave-grass-nor_gl.webp`: the same
  of the scan [Grass Ground](https://polyhaven.com/a/grass_ground) by Charlotte
  Baglioni, from Poly Haven under
  [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).
- `data/airmap.bin` and `data/radiance.bin`: ground and roof heights, and sunlight
  reflected by walls, both estimated by Blendi on a grid. Blendi's notices list these
  sources:
  - Building footprints and the
    [3-D Building Model](https://data.cityofnewyork.us/d/tnru-abg2) of 2014 (NYC
    Office of Technology and Innovation), from NYC Open Data.
  - [NYC 1 m bare-earth terrain](https://elevation.its.ny.gov/arcgis/rest/services/NYC_TopoBathymetric_2017_1_meter/ImageServer)
    of 2017 (NYS Office of Information Technology Services, Geospatial Services),
    marked "No use limitation listed in service metadata".
  - For `radiance.bin` also
    [PLUTO](https://data.cityofnewyork.us/d/64uk-42ks) (NYC Department of City
    Planning) and the
    [Individual Landmark and Historic District Building Database](https://data.cityofnewyork.us/d/gpmc-yuvp)
    (NYC Landmarks Preservation Commission), from NYC Open Data.
- `data/wearing.bin`: how old and worn the asphalt is every 10 m, which Blendi
  estimated from New York City's
  [Street Pavement Ratings](https://data.cityofnewyork.us/d/6yyb-pb25) and
  [In-house Street Resurfacing Projects](https://data.cityofnewyork.us/d/ffaf-8mrv)
  (both NYC Department of Transportation) and
  [Street Centerline](https://data.cityofnewyork.us/d/inkn-q76z) (NYC Office of
  Technology and Innovation), from NYC Open Data. Blendi's review note asks to keep
  the Department of Transportation's notices.
- `data/city.json` and `data/soho.json`: the shoreline, street names and SoHo
  buildings, mostly from New York City open data. `city.json` is embedded in
  reduced form: the build removes its `places` member and reformats the rest,
  whose values stay the same.
- `data/horizon.json`: the land, buildings and trees across the rivers. Blendi made
  it from these sources, and says that no agency endorses it:
  - Building footprints (NYC Office of Technology and Innovation) and borough
    boundaries (NYC Department of City Planning), from NYC Open Data.
  - The clipped coast of New Jersey's municipalities, from the New Jersey Office of
    Information Technology, Office of GIS, with the NJDEP shoreline. Its
    [terms](https://geoapps.nj.gov/njgin/documents/NJGIN_Disclaimer.pdf#page=1) ask
    for a credit and metadata on derivatives. Blendi clipped and simplified it.
  - [USA Structures](https://www.arcgis.com/home/item.html?id=0ec8512ad21e4bb987d7e848d14e7e24),
    Oak Ridge National Laboratory and FEMA Geospatial Response Office, under
    [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Blendi selected
    outlines near the water and estimated their heights and finishes.
  - Heights checked against Wikipedia's list of Jersey City's tallest buildings,
    marked "Numerical reference only. Verify facts independently before reusing."

  Blendi's own review note is still open: the USA Structures snapshot and its
  credits are to be verified, and its acquisition date is unknown.
- `city/style.base64`: the string on the last line of `city/style.js`, a table of
  building styles that the build extracts without running the script. That file
  says it comes from New York City Landmarks Preservation Commission records.
  Blendi's notices do not list it.
- `city/water-tanks.base36`: the first list of numbers in `city/roofs.js`, which
  says how many water tanks each building has. The build extracts it without
  running the script. That file says it comes from the tank inspections that
  building owners report to the New York City Health Department.
- `parts/stride-curves.csv`: how people's bodies move as they walk, from
  [The 100STYLE Dataset](https://www.ianxmason.com/100style/) by Ian Mason, under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Changes: Blendi took
  the Neutral, Rushed and HandsInPockets forward walks and the Neutral forward run,
  aligned and averaged their straight strides, and fitted four harmonics to each of
  17 movements. This build extracts those numbers from `parts/walkers.js` without
  running the script, and the app blends the first two walks with a computed one.
- `LICENSE`, `NOTICES.md` and `ASSET_NOTICES.json`: Blendi's licence and notices,
  so that they travel with the data. F1 in the app shows the first two whole, and the
  authors and titles that the third names for the embedded files.

A source added here also belongs in `Lib/blendiny/Credits/Credits.cpp`, which that
page is made from.

Blendi's original code, documentation and project-owned art are under the MIT
License, Copyright (c) 2026 Blendi. Copies and substantial portions, including
code ported from it, must keep that copyright and permission notice.

Code ported from it is under that licence and notice:

- `Lib/blendiny/Movement/Boarding.cpp`, from `city/motor.js`.
- `Lib/blendiny/Movement/Car.cpp` and `CarContact.cpp`, from `city/motor.js`.
- `Lib/blendiny/Movement/Body.cpp`, from `city/motor.js` and `city/traffic.js`.
- `Lib/blendiny/Movement/CollisionWorld.cpp`, from `city/world.js`, `walk.js` and
  `city/motor.js`.
- `Lib/blendiny/Bridges/Bridge.cpp`, `Decks.cpp`, `RoadLine.cpp`, `Supports.cpp`,
  `GeorgeWashington.cpp`, `GeorgeWashingtonTowers.cpp`, `Queensboro.cpp`,
  `QueensboroTowers.cpp`, `QueensboroTrusses.cpp`, `Williamsburg.cpp`,
  `WilliamsburgTowers.cpp`, `Cables.cpp`, `Lamps.cpp`, `Rails.cpp`,
  `StiffeningTrusses.cpp` and `Suspension.cpp`, from `districts/bridges.js`.
- `Lib/blendiny/Bridges/Brooklyn.cpp`, `BrooklynDecks.cpp`, `BrooklynSupports.cpp` and
  `BrooklynTowers.cpp`, from `districts/brooklyn.js` and `brooklynApproach.js`.
- `Lib/blendiny/Bridges/BrooklynCables.cpp`, `BrooklynLamps.cpp`, `BrooklynRails.cpp`
  and `BrooklynTrusses.cpp`, from `districts/brooklyn.js`.
- `Lib/blendiny/Bridges/BrooklynPlaza.cpp`, `BrooklynRampLines.cpp` and
  `BrooklynRamps.cpp`, and `Lib/blendiny/Landmarks/CityHallKiosks.cpp`, from
  `districts/brooklynApproach.js`.
- `Lib/blendiny/City/FarLandMeshes.cpp`, `Lib/blendiny/Shapes/FarBuildings.cpp` and
  `Lib/blendiny/World/FarLand.cpp`, from `city/horizon.js`.
- `Lib/blendiny/City/ParkedCars.cpp` and `ParkedLooks.cpp`, from `city/traffic.js`.
- `Lib/blendiny/City/Ponds.cpp`, whose shares of tannin are from `city/ponds.js`.
- `Lib/blendiny/City/SportsGrounds.cpp`, and the basketball hoop and playground
  equipment in `Lib/blendiny/Render/StreetObjectShapes.cpp`, from `city/amenities.js`.
  The park benches' colours are from `city/benches.js`.
- `Lib/blendiny/City/StonePiers.cpp`, from `districts/rockefeller.js`.
- `Lib/blendiny/Landmarks/BoxTowers.cpp`, whose sizes are from
  `districts/billionaires.js`, `fortySecond.js`, `hudson.js` and `wallSouth.js`.
- `Lib/blendiny/Landmarks/Bridgemarket.cpp`, whose height is from
  `districts/sutton.js`.
- `Lib/blendiny/Landmarks/BryantCourt.cpp`, whose size is from
  `districts/fortySecond.js`.
- `Lib/blendiny/Landmarks/Chrysler.cpp`, `ChryslerCrown.cpp` and
  `ChryslerEagles.cpp`, from `districts/chrysler.js`.
- `Lib/blendiny/Landmarks/EmpireState.cpp`, `EmpireStateCrown.cpp`,
  `LandmarkShape.cpp` and `SteppedTier.cpp`, from `districts/empire.js`.
- `Lib/blendiny/Landmarks/Flatiron.cpp` and `FlatironOrnament.cpp`, from
  `districts/flatiron.js`.
- `Lib/blendiny/Landmarks/FortWood.cpp`, `HuntPedestal.cpp` and `HuntPedestal.h`,
  from `districts/liberty.js`.
- `Lib/blendiny/Landmarks/GrandCentral.h`, `GrandCentral.cpp`,
  `GrandCentralClock.cpp`, `GrandCentralFronts.cpp`, `GrandCentralRoof.cpp` and
  `GrandCentralViaduct.cpp`, from `districts/central.js`.
- `Lib/blendiny/Landmarks/Guggenheim.h`, `Guggenheim.cpp`,
  `GuggenheimLoggia.cpp` and `GuggenheimRotundas.cpp`, from
  `districts/guggenheim.js`.
- `Lib/blendiny/Landmarks/LibertyFigure.h`, `LibertyCrown.cpp`, `LibertyHead.cpp`,
  `LibertyRobe.cpp`, `LibertySculpt.cpp`, `LibertySculpt.h`, `LibertyTablet.cpp` and
  `LibertyTorch.cpp`, from `districts/liberty.js`.
- `Lib/blendiny/Landmarks/Metropolitan.h`, `Metropolitan.cpp`,
  `MetropolitanPavilion.cpp`, `MetropolitanPlaza.cpp` and
  `MetropolitanWings.cpp`, from `districts/met.js`.
- `Lib/blendiny/Landmarks/MetropolitanRear.cpp`, from `districts/met.js`, and
  `MetropolitanDendur.cpp`, from `districts/metDendur.js`.
- `Lib/blendiny/Landmarks/MadisonSquareGarden.cpp`, `MadisonSquareGardenWings.cpp`,
  `Farley.cpp`, `PennTwo.cpp` and `PennSite.h`, from `districts/penn.js`.
- `Lib/blendiny/Landmarks/NaturalHistory.h`, `NaturalHistory.cpp`,
  `NaturalHistoryForecourt.cpp`, `NaturalHistoryGilder.cpp`,
  `NaturalHistoryMemorial.cpp`, `NaturalHistoryParkWings.cpp`,
  `NaturalHistoryPorch.cpp`, `NaturalHistoryRose.cpp` and
  `NaturalHistorySouth.cpp`, from `districts/amnh.js`.
- `Lib/blendiny/Landmarks/OneTimesSquare.cpp`, `TwoTimesSquare.cpp` and
  `TicketBooth.cpp`, whose sizes are from `districts/times.js` and `duffy.js`.
- `Lib/blendiny/Landmarks/ParamountClock.cpp`, `TimesSquareEast.cpp` and
  `TimesSquareWest.cpp`, whose sizes are from `districts/times.js`, `duffy.js`
  and `duffyMarquis.js`.
- `Lib/blendiny/Landmarks/OneWorldTrade.cpp` and `OneWorldTradeMast.cpp`, from
  `districts/oneworld.js`.
- `Lib/blendiny/Landmarks/PublicLibrary.h`, `PublicLibrary.cpp`,
  `PublicLibraryPortico.cpp`, `PublicLibraryRoof.cpp` and
  `PublicLibraryWings.cpp`, from `districts/library.js`.
- `Lib/blendiny/Landmarks/PublicLibraryLions.cpp`, `LionBody.cpp`,
  `LionCarving.h`, `LionCarving.cpp`, `LionHead.cpp` and `LionMane.cpp`, from
  `districts/librarySculpture.js`.
- `Lib/blendiny/Landmarks/RadioCity.cpp` and `SignLetters.cpp`, from
  `districts/rockefeller.js`.
- `Lib/blendiny/Landmarks/RockefellerGardens.h`, `RockefellerGardens.cpp`,
  `RockefellerFlags.cpp`, `Prometheus.cpp`, `PrometheusFigure.cpp`, `GoldCasting.h`
  and `GoldCasting.cpp`, from `districts/rockefeller.js`.
- `Lib/blendiny/Landmarks/SetbackTowers.cpp`, from `districts/billionaires.js`,
  `hudson.js`, `skylineTerraces.js`, `skylineTowers.js` and `wallSouth.js`.
- `Lib/blendiny/Landmarks/WashingtonArch.cpp`, from `districts/washington.js`.
- `Lib/blendiny/Landmarks/StPatrick.h`, `StPatrick.cpp`, `StPatrickBody.cpp`,
  `StPatrickEastEnd.cpp`, `StPatrickFront.cpp` and `StPatrickTowers.cpp`, from
  `districts/patrick.js`.
- `Lib/blendiny/Landmarks/Woolworth.cpp`, from `districts/civic.js`.
- `Lib/blendiny/Movement/GroundLevels.cpp`, from `city/geometry.js`.
- `Lib/blendiny/Movement/ParkedBodies.cpp`, whose push is from `city/traffic.js`.
- `Lib/blendiny/Movement/Posts.cpp`, whose push is from `walk.js`.
- `Lib/blendiny/Movement/StandingPlace.cpp`, from `walk.js` and `city/world.js`.
- `Lib/blendiny/Movement/StruckBodies.cpp`, from `city/traffic.js`.
- `Lib/blendiny/Movement/Walker.cpp`, from `walk.js`.
- `Lib/blendiny/Pedestrians/CarInTheWay.cpp`, from `city/crosswalks.js` and
  `city/walkers.js`.
- `Lib/blendiny/Pedestrians/CrossingDemand.cpp`, `CrossingPath.cpp`,
  `CrossingWalkers.cpp`, `Crossings.cpp`, `CrosswalkSpans.cpp` and `WalkSignal.cpp`,
  from `city/crosswalks.js` and `city/sohoWalk.js`.
- `Lib/blendiny/Pedestrians/PersonHash.cpp`, `SidewalkRoute.cpp`,
  `WalkerMotion.cpp` and `WalkerSpacing.cpp`, from `city/walkers.js`.
- `Lib/blendiny/Pedestrians/PersonPose.cpp`, `PersonShape.cpp`,
  `PersonSkeleton.cpp`, `RecordedStride.cpp` and `Wardrobe.cpp`, from
  `parts/walkers.js`.
- `Lib/blendiny/Pedestrians/PushedPeople.cpp`, from `city/roadActors.js`.
- `Lib/blendiny/Pedestrians/SohoLoops.cpp`, from `parts/walkers.js` and
  `city/walkers.js`.
- `Lib/blendiny/Pedestrians/StepsAside.cpp`, from `city/crosswalks.js` and
  `city/walkers.js`.
- `Lib/blendiny/Render/CarShader.cpp` and `CarShapes.cpp`, from `city/traffic.js`. The
  reflections in `CarShader.cpp` are from `parts/cars.js`.
- `Lib/blendiny/Render/CarBodywork.cpp`, `CarGlass.cpp`, `CarGlassShader.cpp`,
  `CarReflection.cpp`, `PassengerCarBody.cpp` and `TruckBody.cpp`, and
  `Tests/Render/CarGlassTests.cpp`, from `parts/cars.js`.
- `Lib/blendiny/Render/Cobbles.cpp` and `SohoStone.cpp`, and
  `Tests/Render/CobblesReference.cpp` and `SohoStoneReference.cpp`, from
  `parts/street.js`.
- `Lib/blendiny/Render/Cornice.cpp`, `Facade.cpp`, `Glass.cpp`, `Trim.cpp`,
  `Window.cpp`, `WallField.cpp`, `WallMaterial.cpp`, `WallScans.cpp` and
  `WallShader.cpp`, and `Tests/Render/WallMaterialTests.cpp` and
  `WallScansTests.cpp`, from `city/walls.js`. The glass of One World
  Trade Center in `Glass.cpp` is from `districts/oneworld.js`.
- `Lib/blendiny/Render/CoverPlates.cpp` and `CoverShader.cpp`, from `parts/street.js`.
- `Lib/blendiny/Render/CityCastings.cpp`, `CutCells.cpp`, `GroundNoise.cpp`,
  `GroundNoiseTaps.cpp`, `GroundPatterns.cpp`, `GroundScans.cpp`, `RoadCovers.cpp`,
  `RoadCut.cpp`, `RoadWear.cpp`, `RoadWearMap.cpp` and `SidewalkStains.cpp`,
  `Lib/blendiny/City/CityCovers.cpp` and `LaneGuides.cpp`,
  `Lib/blendiny/World/PavementSurvey.cpp`, and `Tests/Render/RoadCoverReference.cpp`,
  `RoadWearReference.cpp` and `SidewalkReference.cpp`, from `city/pavement.js`.
- `Lib/blendiny/Render/BouncedLight.cpp`, `ColourResponse.cpp`, `ContactShade.cpp`,
  `ContactShader.cpp`, `LensCurves.cpp`, `LensShader.cpp`, `LightMeter.cpp`,
  `SceneSurface.cpp` and `SkyExposure.cpp`, and
  `Tests/Render/ColourResponseReference.cpp` and `SkyExposureReference.cpp`, from
  `lens.js` and `city/daylight.js`.
- `Lib/blendiny/Render/Light.cpp`, `SkyDome.cpp` and `SkyUniforms.cpp`, from
  `main.js` and `city/daylight.js`.
- `Lib/blendiny/Render/MetalShader.cpp`, from `districts/chrysler.js`.
- `Lib/blendiny/Render/PersonBody.cpp`, whose clothes and bags are from
  `parts/walkers.js`.
- `Lib/blendiny/Render/RoadPaintSymbols.cpp`, whose bicycle, arrow and chevrons are
  from `city/markings.js`.
- `Lib/blendiny/Render/SignalShader.cpp`, `SignalShapes.cpp` and
  `StreetObjectShapes.cpp`, and `Lib/blendiny/City/MastArms.cpp`,
  `StreetFurniture.cpp` and `TrafficSignals.cpp`, from `city/furniture.js`.
- `Lib/blendiny/Render/WaterShader.cpp`, from `city/water.js` and `city/ponds.js`.
- `Lib/blendiny/Render/WindowStrips.cpp` and `WindowStrips.h`, whose sizes and colours
  are from `districts/empire.js` and `districts/chrysler.js`.
- `Lib/blendiny/Shapes/BuildingLook.cpp`, from `city/walls.js`, `city/style.js` and
  `city/geometry.js`.
- `Lib/blendiny/Shapes/RoadMarkingMesh.cpp`, from `city/markings.js`.
- `Lib/blendiny/Shapes/Parapets.cpp`, `RoofDetails.cpp`, `RoofFrame.cpp` and
  `WaterTanks.cpp`, from `city/roofs.js`.
- `Lib/blendiny/Shapes/TreeShapes.cpp`, from `city/trees.js` and `city/canopy.js`.
- `Lib/blendiny/Shapes/TreeCrowns.cpp`, whose trunk radii are from `city/trees.js`.
- `Lib/blendiny/Shapes/LeafyTrees.cpp`, whose number and spacing of limbs are from
  `city/trees.js`.
- `Lib/blendiny/Shapes/BuildingMesh.cpp`, `BuildingPrisms.cpp`,
  `GroundedStoreys.cpp` and `WallRecords.cpp`, from `city/geometry.js`.
- `Lib/blendiny/Shapes/GroundMesh.cpp`, from `city/elevation.js` and
  `city/geometry.js`.
- `Lib/blendiny/Shapes/SohoBuildings.cpp`, from `city/world.js` and
  `city/geometry.js`.
- `Lib/blendiny/Shapes/SohoGround.cpp`, whose street rule is from `walk.js`.
- `Lib/blendiny/Shapes/SohoBlocks.cpp` and `SohoCovers.cpp`, from `parts/street.js`.
- `Lib/blendiny/Shapes/SohoSlabs.cpp`, from `parts/street.js` and `crossing.js`.
- `Lib/blendiny/Sound/`: `Ambience.cpp`, `Buses.cpp`, `CityEvents.cpp`,
  `ClipBank.cpp`, `ClipTools.cpp`, `Listener.cpp`, `ParkClips.cpp`,
  `RideClips.cpp`, `StreetClips.cpp`, `VehicleClips.cpp` and `WalkingSteps.cpp`,
  and the glide and voice limits in `Voice.cpp` and `Mixer.cpp`, from `sound.js`.
- `Apps/BlendiNY/CitySound.cpp`, whose update interval and rule for jumps are from
  `sound.js`.
- `Lib/blendiny/Surroundings/CitySurroundings.cpp`, from `sound.js` and
  `city/recordings.js`.
- `Lib/blendiny/Traffic/CrossingInUse.cpp`, from `city/crosswalks.js`.
- `Lib/blendiny/Traffic/`, from `city/traffic.js`, and its vehicle sizes from
  `parts/cars.js`.
- `Lib/blendiny/View/CarCamera.cpp`, from `city/motor.js`.
- `Lib/blendiny/View/Driver.cpp`, whose rules for a parked car are from `walk.js` and
  `city/motor.js`.
- `Lib/blendiny/View/Flight.cpp`, from `walk.js`.
- `Lib/blendiny/View/FlyingCamera.cpp`, whose look and zoom are from `walk.js`.
- `Lib/blendiny/View/Player.cpp`, whose take-off and landing are from `walk.js`.
- `Lib/blendiny/World/BakedMap.cpp`, whose headers are from `main.js`.
- `Lib/blendiny/World/CurbFleet.cpp`, from `city/parking.js`.
- `Lib/blendiny/World/SkyPhoto.cpp`, from `city/daylight.js`.
- `Lib/blendiny/World/Soho.cpp`, whose cobbled Wooster Street is from
  `parts/street.js`.
- `Lib/blendiny/World/SohoLanes.cpp`, from `districts/sohoTraffic.js`, with its lane
  positions. That file says they come from New York City's street centre lines
  (CSCL), the 2024 orthoimagery and MTA stops.
- `Lib/blendiny/World/SohoMarkings.cpp`, from `crossing.js` and
  `districts/sohoStreet.js`.
- `Lib/blendiny/World/SohoSignals.cpp`, from `districts/sohoStreet.js`.
- `Lib/blendiny/World/SohoStalls.cpp`, from `districts/sohoTraffic.js`, with the
  positions of its parked cars.
- `Lib/blendiny/World/Tree.cpp`, whose species groups are from `city/trees.js`.

The noise in `Lib/blendiny/City/FarLandMeshes.cpp`, `Lib/blendiny/Render/Glass.cpp` and
`Lib/blendiny/Render/ScreenShader.cpp` is a variation of
[Hash without Sine](https://www.shadertoy.com/view/4djSRW), Copyright (c) 2014 David
Hoskins, under the MIT License. Its notice is in
`Lib/blendiny/Credits/NoiseNotice.cpp`.

The MIT License does not cover everything in that repository. It also has
third-party data, art and code under their own terms, among them:

- [OpenStreetMap](https://www.openstreetmap.org/copyright) data, © OpenStreetMap
  contributors, under the
  [ODbL 1.0](https://opendatacommons.org/licenses/odbl/1-0/).
- Motion data from Ian Mason's
  [100STYLE](https://www.ianxmason.com/100style/), under
  [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). Blendi aligned,
  averaged and blended the strides.
- New York City open data and other public records, whose sources ask for their
  own credits and disclaimers.

The full terms are in the fetched repository:

- `LICENSE`: the MIT License.
- `NOTICES.md`: what it covers, and what must travel with the game.
- `ASSET_NOTICES.json`: the sources, licences and changes of each data file.
- `credits.html`: the credits the game shows, which `NOTICES.md` refers to.

Read them before distributing a built binary, or anything else that contains
Blendi's files or data made from them. `credits.html` is not embedded. Some entries
there have unknown or unconfirmed terms.

## Libraries

[CPM.cmake](https://github.com/cpm-cmake/CPM.cmake) is included as
`CMake/CPM.cmake` under the MIT License, whose notice is in the file. eacp,
MakeASound and EACPModels are fetched at configure time, with what they depend
on, and carry their own licences.

[libwebp](https://chromium.googlesource.com/webm/libwebp) 1.6.0 is fetched at
configure time too, and built binaries contain its decoder. It is Copyright (c) 2010
Google Inc., under the BSD 3-Clause License, with an additional patent grant that
ends for anyone who starts patent litigation over it. Its `COPYING` and `PATENTS`
have the texts. Binaries must reproduce the licence, so the app's credits show both,
from `Lib/blendiny/Credits/WebPNotice.cpp`.
