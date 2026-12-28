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

In each frame: `setMovingCars()` and `setEye()`, then the `ShadowCaster`'s
`draw()`, `setShadow()` and `draw()`.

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
  in the mesh is still the one that shows from afar.
- **Nothing shimmers.** Noise is read from the mip level that fits the pixel, lines
  thinner than a pixel keep their average darkness, and the noise of single slabs
  fades out before a slab is as small as a pixel.
- **Strips on the ground.** The granite along a sidewalk and the gutter beside it
  lie exactly on the surface below them, and the depth test sees them 6 mm higher.
  That is less than road paint, so paint covers a gutter. From afar both take on the
  colour of the surface below.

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
