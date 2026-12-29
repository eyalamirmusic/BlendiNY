# Render

## The sun's highlights

A lit surface shows `LightUniforms::diffuse()`. Ground, roofs, parapets, road paint,
traffic lights and street objects add `sunHighlight()`, with one roughness each; that
of the ground and of roofs comes from `roughnessOf(GroundCover)`. Walls, cars and
trees add none, because the original draws them with a purely matt material. Glass and
water, ponds included, have reflections of their own.

## Contact shading

`ContactPass` draws `ContactShader` between the scene and the lens. Each pixel looks for
nearby surfaces in one of 16 directions, and every 4 x 4 pixels hold all 16.
`ContactShade`, a member of `LensShader`, averages those 4 x 4 pixels, so a still
picture has no grain. It leaves out pixels that lie off the plane of the surface it
shades, which keeps the shade of one thing from spreading over another.

## Metal

`MeshRenderer` draws triangles covered with `GroundCover::Metal` with `MetalShader`: the
original's steel of the Chrysler Building. It mirrors a made-up skyline, dark with
ripples below and sky above, so it reads as metal in the shade too; the sun's glare and
highlight need the sun. The metal comes last in a mesh's uploaded indices, so the ground
keeps its own shader and draw call. A curved part needs smooth normals, and where a
pixel spans several ripples they give way to their average.

## Screens

`ScreenRenderer` draws the bright faces of signs from a `ScreenMesh`, whose vertices
carry the panel's size, its three colours and its `ScreenPattern`. A screen shines by
itself: it knows no sun and no shadow, and writes an alpha of 0 into the `SceneTarget`,
where everything else has 1, so that the lens adds no shade or reflected light either.
Patterns depend on time and place alone, and cells smaller than a pixel give way to
their average. The sign's case is an ordinary mesh and casts its shadow.

## Water

`WaterRenderer` draws the rivers and the ponds with two variants of `WaterShader`.
They share the waves, the sky and the sun's glint. Ponds are calmer, mirror more of
the sky and have a colour that depends on the tannin in each vertex. The tiles
continue the grass under the ponds, 38 mm below the water, so a bank needs no face.

## Facades

The wall shader works out every window from the wall's record; nothing about them is
in the mesh. `Facade` divides the wall into storeys and bays, `Window` gives the
design of the upper windows and says how much of a pixel each part of them covers, and
`GroundStorey` puts shop fronts, homes and an entrance in place of the lowest ones.
`Trim` adds the piers, belts, surrounds, lintels, sills and arches around them, and
`Cornice` the top of the wall.

A wall whose record has an `elevation` is one part of a landmark's face: above the
ground storey, `WindowStrips` replaces all of that with one vertical strip of windows
between blank stone. The `StripStyle` of the building record gives its colours and the
shape of its window frames.

The parts of the trim never overlap: where the original paints one over another,
`Trim` works out what is left of the lower one. So their shares of a pixel add up, and
thin lines fade into the right average.

A pixel draws only the kind of window that its own bay holds. That is exact up close,
because there is always some wall between two openings. A pixel that outgrows its bay
or storey covers several kinds, so their designs are mixed by their shares of the
pixel and nothing shimmers at a distance.

`WallMaterial` lays bricks, or courses of stone, and stains over the wall's colour. It
reads them from `WallField`, one small texture sampled at three sizes whose repeats do
not line up. Its mipmaps turn bricks into their mean at a distance. Trim and window
frames take the stains only, and glass takes nothing. `WallColours::plain` leaves all of
it out, for tests that compare colours.

Up close, `WallScans` lays a scan of real masonry over that: clinker or common brick, or
ashlar on stone. Its courses follow world coordinates, so they go on from one wall to
the next, and it fades out between 5 and 19 cm to a pixel. To hide the repeats, common
brick swaps pairs of bricks and clinker shows some runs shifted. Until the scans have
loaded the walls keep their generated bricks.

`Glass` follows the reflected ray, but mirrors no real buildings. Windows brighten where
the ray nears the sun, and low ones where they face east, since the houses opposite
stand in the afternoon sun. The opaque glass between them goes by the ray's height
alone, as in the original. Finish 8 is the glass of One World Trade Center, whose tint
and strength also depend on the ray's direction and on the pane's lean.

## Cars

`CarRenderer` draws every moving car in one call, whatever its shell. The plain bodies
of all shells have the same number of vertices in the same order, so they share
one index buffer, and the vertex shader fetches the vertex of the instance's own
shell from a storage buffer. A piece that a shell lacks collapses to a point, as
do the sign of a car that is no taxi and a car that is too far away.

Cars near the eye, moving or parked, are drawn a second time with a detailed body.
`formOf()` maps the 16 shells onto six forms. Shells of one form have the same pieces,
so each form takes one draw call. The vertex shader knows the distance, so it collapses
whichever body should not be seen, and in a band between the two each pixel shows one
of them. Nothing in the parked cars' buffer changes for this.

The detailed bodies are built from grids over curved surfaces: `PassengerCarBody.cpp`
and `TruckBody.cpp` describe them, `CarBodywork.h` has what they share, and
`CarSurfaces.h` turns surfaces into vertices.

The windows of the detailed bodies are see-through. `CarDetailShapes` keeps them at the
end of each form's indices, where only the shadow maps draw them, and once more as
triangles that `drawGlass()` blends over the finished scene. `CarGlass.h` has how much
each pixel hides. One call draws the windows of all cars, the farthest car first, and in
each car the far windows before the near ones. Windows turn dark and opaque before the
plain body takes over, whose windows always are.

Back faces are culled, so everything that a window can show has a second surface that
faces into the cabin, in `CarFinishes::lining`. `addCabinWell()` makes the floor, the
insides of the doors and the end walls. `CarGlass/noWindowShowsTheBackOfABody` looks
for gaps.

In each frame: `setMovingCars()` and `setEye()`, then the `ShadowCaster`'s
`draw()`, `setShadow()`, `draw()` and, after everything opaque, the water and the sky,
`drawGlass()`.

Parked cars stay in one buffer. `setMissingParkedCars()` takes the ones that were
pushed away out of it: only their instances are written again, moved so far down
that they collapse. The caller draws them among the moving cars.

## People

`PeopleRenderer` draws everyone who has the same body in one call for each pass.
`makePersonBody()` makes one body for each outfit, and a simpler one of it for people
from `personFarStart` on: closed pieces around the bones, each in one of the 12
colours of a `PersonShape`. `setPeople()` poses those near enough to be seen, and
their bones and colours go to the GPU once in a frame. Each pass then sends only a
small instance for each person in its view, with the number of their bones and
colours. A person has the same body in the shadow maps as in the picture.

The long coat and the skirt hang below the hips as one cloth around both legs. Their
outfits carry no bags, so `HemBones` takes the places of the bones of the bags. The
bones of a bag that a person left at home collapse it.

In each frame: `setPeople()`, then the `ShadowCaster`'s `draw()`, `setShadow()` and
`draw()`.

## Traffic lights

`SignalRenderer` draws every pole with all it holds as one instance of one shape.
The shape has a mast arm, two brackets and two heads; the vertex shader turns each
to its place, and collapses those that the pole lacks. Which lamp is lit comes from
`setPhase()` and the `StreetAxis` of each head, so nothing is uploaded as the
lights change.

## Street objects

`StreetObjectRenderer` draws all street furniture but the traffic lights, and is meant
for every other small thing on the pavement too. All shapes share one vertex and
one index buffer, and all objects one instance buffer, sorted by shape and then by
tile. So each `StreetObjectShape` takes a draw call for every run of neighbouring
tiles in view.

A new kind needs a value in `StreetObjectShape`, its case in `StreetObjectShapes.cpp`
and its records mapped to that shape in `City/StreetFurniture.cpp`. How far away it
dissolves, and which shadow maps it is drawn into, follow from its size.

## Rods

`RodRenderer` draws cables, hangers and thin beams. A rod thinner than a pixel is drawn
a pixel wide and as transparent as it is too wide, so its brightness does not depend on
which samples it hits. Each rod has a solid part, where it is a pixel thick or thicker,
and a thin part. The vertex shader finds the place where they meet, and `drawSolid()`
and `drawThin()` each draw one part. The solid part writes depth, so the lens sees it;
through the thin part it sees what is behind.

- **Four sides.** A square rod shows all of them. A round one is the half of a tube that
  faces the viewer, or the sun in the shadow maps. The ends are open.
- **Light.** Below 6 pixels across, a rod takes on the light averaged over its width,
  or its pixels would hit another part of it at every step along it.
- **Groups.** `add()` makes one group, which is culled whole. Its rods are sorted so that
  those that disappear far away come last, and those that cast shadows first.

## Ground

`MeshShader` lays `GroundPatterns` over the ground's flat colours: patina, slab
joints, kerb stones and gutters. The alpha of a vertex's colour names its pattern
(`GroundCover`); an opaque vertex, as on a roof, has none.

- **The average stays.** Each pattern is divided by its own average, so the colour
  in the mesh is still the one that shows from afar. Asphalt is an exception: its
  age decides how dark it is. So is SoHo's stone, whose colour is a tint.
- **Nothing shimmers.** Noise is read from the mip level that fits the pixel, lines
  thinner than a pixel keep their average darkness, and the noise of single slabs
  fades out before a slab is as small as a pixel.
- **Asphalt and concrete.** `GroundScans` multiplies the patterns of roads, sidewalks,
  the land below them and kerbs by scans from `GroundTextures`, each divided by its
  average. Every flag shows its own part of the scan, and a second, turned copy hides
  the repeats. The upright face of a kerb is folded out into the ground's plane, or
  the scan would show stripes there. Where a pixel is wider than about 5 cm even
  across its short side, the scans fade into their average, because from above their
  repeats would show.
- **Stained sidewalks.** `SidewalkStains` lays dirt along the joints, more of it where
  two pours meet at every third one, and flattened gum over the concrete, by the
  original's formulas. At most one piece of gum lies in each cell of 23 cm, and gum
  fades out where a pixel is a few times its size. The mesh knows neither how far a
  sidewalk's kerb is nor where shops are, so the shader takes what the original takes
  where it finds none: a kerb 4 m away and no shops. That leaves out the original's
  splash marks along the kerb, and there is less gum than the original has in shopping
  streets.
- **SoHo's stone.** `sohoStoneOver()` shades SoHo's sidewalks by the original's
  formula for the slabs of its cast-iron streets: the scan of concrete, greyed, under
  stains, gum, moisture and dirt along the kerb. The kerbs are the `SohoRoad`s in
  `SohoStone.h`, which only fits SoHo. The noise is that of the other sidewalks, so
  single stains are not where the original has them.
- **SoHo's slabs.** Every slab of `Shapes::sohoSlabs()` is a quad of its own tint, lifted
  in depth and drawn before the plain `SohoStone` under it, which hides cracks between
  them and is not shaded. Its vertices carry their corner in place of a normal. From how
  fast that changes, the shader works out the slab's size and so how far each pixel is
  from its joints. The cover names the kind of stone: where slabs are smaller than a
  pixel, they fade into that stone's average, and kerb stones into the granite's.
  The upright face of a kerb stone is a second quad with the same tint, drawn over the
  ground's own kerb. It is shaded as stone right at the kerb, folded out into the
  ground's plane.
- **Worn asphalt.** `RoadWear` darkens, cracks and patches the asphalt by the
  original's formulas. A `RoadWearMap` of the whole city tells it where: a point every
  10 m has the age and the wear from `World::PavementSurvey`, and the number of a block
  of 4 x 4 cells if lanes pass there. A cell of 2.5 m holds the direction of its lane
  and how far its middle lies from the lane's centre, in four bytes. The shader works
  out the distance of each pixel from that, for the four cells around it, and mixes the
  results rather than the distances, so tracks stay sharp and run on across cells and
  tiles. `City::laneGuidesOf()` finds the lanes: between the painted lines where there
  are any, and else along the traffic's paths.
- **Cuts in the road.** `RoadCut` places at most one in every cell of 8.6 x 12.8 m, by
  the noise alone.
- **Iron covers.** `RoadCovers` draws the manhole covers of the asphalt into the road by
  the original's formulas, in the middle of a cut or where a cut would have been.
  `CellCovers` works out on the CPU which cells have one, `City::cityCoversOf()` drops
  those too close to a kerb, a tile's border or a highway's lanes, and a point of the
  `RoadWearMap` keeps the rest: four of its bits, one for each cell that can have its
  middle there. `cityCastingBytes()` draws the relief of four castings, of which roads
  have the sewer's and the electric one, and chalk lines for the utility's marks around
  some of them. Covers wait for the `GroundTextures`, and fade
  out before a pixel is as large as half of one. Paint runs over them.
- **Grass.** Parks and turf mix two copies of one brown scan and tint them green by the
  original's formula, divided by its average. Turf is about half one even green. The
  scan's normals tilt the ground.
- **Texture slots.** The ground's shader uses all 16. Direct3D has samplers in the
  first eight only, so `visit()` names samplers before the scans they read, and
  `visitWithoutSamplers()` comes last, for the two scans of grass, the two textures of
  `RoadWear` and that of `RoadCovers`:

  | Slots | What |
  |---|---|
  | 0 | shadow maps |
  | 1 | noise |
  | 2 | sampler of asphalt, concrete, grass and iron covers |
  | 3 to 5 | concrete, asphalt and its normals |
  | 6 | sampler of cobbles |
  | 7 to 10 | noise and scans of cobbles |
  | 11, 12 | grass and its normals |
  | 13, 14 | `RoadWear` |
  | 15 | `RoadCovers` |
- **Cobbles.** `Cobbles` replaces the colour, normal and roughness of
  `GroundCover::Cobbles` with granite from `GroundTextures`. Stones lie across the
  road and turn along it beside the kerb. Each course is shifted and stretched, so
  the scans are read with the gradients of the unshifted place. Joints fade out
  before a stone is as small as a pixel, and from there on the gradients grow until
  they average the whole scan, or the shifts of the courses would flicker. The pattern finds the road's centre line from
  the x of the place alone, which only fits SoHo's streets.
- **Asphalt in the cobbles.** `Cobbles` fills the original's straight cuts, the last
  40 cm before a crossing and scattered remnants with asphalt. The cuts repeat every
  145 m along a road. On Greene Street's core they lie where the original has them; on
  other blocks the original shifts them by a random distance, which the port does not
  know. A cut narrower than a pixel keeps its share of asphalt. The asphalt's grain
  comes from `GroundScans`' concrete.
- **Strips on the ground.** The granite along a sidewalk and the gutter beside it
  lie exactly on the surface below them, and the depth test sees them 6 mm higher.
  That is less than road paint, so paint covers a gutter. From afar both take on the
  colour of the surface below.

`embeddedScanLevels` reads a scan, JPEG or WebP, and builds its smaller levels. The
WebP files go through `decodeWebP`, because eacp only reads PNG and JPEG on every
platform. Those of walls hold numbers in all four channels, so alpha stays straight.

## SoHo's iron covers

`CoverRenderer` draws SoHo's manhole covers and the small valve covers in its
sidewalks, after the ground and before the road paint. A `CoverMesh` holds discs of iron
and a ring of dark cut with a rough edge around each. They share their corners and lie
exactly on the ground. The depth test sees them 12 mm higher, more than SoHo's slabs,
and they write no depth, so the lens sees the ground there.

`coverPlateBytes()` draws their artwork by the original's formulas and random numbers:
three plates side by side, with letters from `StrokeLetters` in place of Arial. It
blends in whole bytes, so all systems get the same texels. The original's bump map is
left out: its version of Three.js makes it tilt the surface by less than 0.003. The
light that so rough a metal mirrors is taken as the average of the sky.

## Road paint

`RoadPaintRenderer` draws the markings after the ground, blended and without
writing depth. Three things keep them steady:

- **Against the road.** The paint lies millimetres from the road, so the depth
  test treats it as 1 cm higher than it is drawn, plus a hundredth of a pixel
  because the GPU rounds corners to a fraction of one. It works from the eye's
  height above the paint's own plane, so the lift is the same at every angle, and
  a kerb still hides the paint behind it.
- **Against other paint.** Nothing is compared: later pieces in a mesh cover
  earlier ones, so a mesh lists the fills of lanes before the lines on them.
- **Against the pixels.** The vertex shader widens a stroke thinner than a pixel
  to one pixel and lowers its opacity by as much, so its brightness does not
  depend on which samples it hits. Strokes that would need more than 4 times
  their size fade out, and are gone at 8 times. All paint is gone at 1,500 m, and
  tiles beyond that are not drawn.

A stroke is cut only where one flat piece would leave the terrain by more than
2 mm. Each piece is one instance of 48 bytes that holds its four corners relative
to the stroke's centre. Neighbouring pieces round a shared corner in the same way,
so no gap opens between them.

A bicycle or BUS ONLY is one stroke as well. Its piece names a layer of a small mask
texture, which `RoadPaintSymbols` draws when the renderer is made; plain strokes use a
layer that is all paint. The mask is sampled anisotropically, or a driver, who sees it
at a grazing angle, would get it blurred.

## The lens

`SceneTarget` tone maps in one last pass. With `Lens::on` it also keeps the depth,
and `LensShader` draws that pass with a `SceneSurface`, which gives the position and
the normal of what each pixel shows.

The pass first measures the light around the pixel (`lightNear`), as the scene was
drawn. Effects on the light of a surface go next: `SkyExposure` looks up the roofs
around it in eight directions, up to 107 m away, and darkens what they hide from the
sky, up to 500 m from the eye. Its `BouncedLight` adds what sunlit walls reflect onto
the surface, up to 330 m from the eye. Then comes the `ColourResponse`,
which adjusts contrast and colour by brightness, distance, height above the ground and
direction to the sun, and adds a faint halo; a vignette, the tone curve and a grain that
hides banding follow. `ColourResponseReference.cpp` and `SkyExposureReference.cpp` in
`Tests/Render` have the same formulas in plain C++: change both together.

An edge pixel mixes the colours of four samples but has the depth of one, so its
position is that of one side. Where a device cannot read the depth of a target with
several samples, `ToneShader` draws the pass, as it does with `Lens::off`.

## Baked light

`BakedLight` holds two maps of the city from above that Blendi computed in advance,
as textures: how high the roofs are, and how much light sunlit walls reflect. Make its
`BakedLightLevels` on another thread, since they take a while, and the textures from
them on the main thread. After that the levels are of no more use. `FadingBakedLight`
brings the effect in over two seconds, since the city is already seen by then.

The reflected light has three slices side by side, for about 3, 18 and 51 m above the
street. Red is light from all around, green and blue say how much of it travels along
x and z, with half of red for none, and alpha is the part from warm walls. In the middle
slice alpha is the height of the street instead, in units of 100 m.

## Trees

A `TreeForm` has three templates. `Close` has limbs, twigs and leaf cards cut out by
a `LeafImage`, `Near` has solid crowns and `Far` a single one. `Shapes` lays the leaf
cards over the clumps of the solid crowns and gives them the same normals and shades,
so both have the same outline and colour; `TreeLevels` tests compare them.

`Near` and `Far` trees stay in one buffer, and the shader shrinks those of the other
detail to nothing. `Close` trees have too many vertices for that, so the CPU picks them
from the tiles around the eye in every frame. They reach about 200 m, so in the city
`Near` crowns show only for a few metres between the two changes.

A leaf turned from the sun is lit through its crown by `litFromBehind`, or crowns seen
from below would be almost black. Its place in the shadow map is where the sun's ray
leaves the crown, so only other things can take that light away.

With several samples per pixel, leaf edges turn coverage into a sample mask. A cut-out
would leave them jagged. Each smaller level of a `LeafImage` keeps the share of the
card that its leaves cover, so crowns do not thin out with distance.

## Tree shadows

Each cascade picks one template for all its trees by the size of its texels, so a
tree's shadow does not change when the tree swaps `Near` for `Far`. In the cascades
that take `Near`, close trees cast their leaf cards instead, and each changes over
halfway through its swap.
A crown can therefore stand in the shadow map as its other template. To keep that
from shading it, leaves look up the map a little closer to the sun
(`leafShadowGap`).
