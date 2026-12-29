# BlendiNY plan

A native C++ port of [Blendi's Manhattan](https://patch.gg/games/blendi/manhattan)
on eacp, EACPModels and MakeASound.

Paths such as `city/geometry.js:373` are in Blendi's repository at the pinned
commit `969d71ba`. Line counts are rough estimates of the C++ and shader code to
write. Items marked **(check)** are inferred, not confirmed.

## Status

| Step | State |
|---|---|
| Repository, eacp layout, CPM, ResEmbed, tests | Done |
| 1. Load the world data | Done |
| 2. Build the shapes | Done |
| 3. Draw the island with a flying camera | Done; nobody has tried the controls |
| 4. Sun, sky, shadows, fog, tone mapping | Done for 14:30, clear, with clouds and sun highlights. Other times and weather later |
| 5. Streaming, level of detail, far skyline | Streaming not needed so far on an M4 Max. Land and buildings across the rivers in the app |
| 6. Building facades | Items 1 to 10 in the app, and glass reflections. The sill shadow and fine cornice detail are left out |
| 7. Roofs, streets and pavement materials | Roof colours, parapets, water tanks, road markings with symbols, paving slabs, kerbs and wear in the app. Scanned cobbles, asphalt, concrete, SoHo stone, grass, brick and stone, and manhole covers since `d0fe792` |
| 8. Water, parks, trees, street furniture | The river, ponds, leafy trees and all ten kinds of street furniture, sports courts, ball fields and playgrounds in the app |
| 9. Post-processing and baked light | The high look is in the app, on by default (`Lens.md` 1 to 6). Items 7 to 9 are not started and add little |
| 10. Walking, driving and other gameplay | Walking, driving, traffic, parked cars and pedestrians in the app; nobody has tried them. Cars change lanes where streets merge |
| 11. Sound | City sound and footsteps in the app, M mutes; nobody has listened |
| 12. SoHo, landmarks and bridges | SoHo has streets, traffic, people and all road markings. The four large bridges, 15 towers and 13 landmarks in the app, some of them unfinished |
| 13. Shipping | |

## Stopping point (29 December 2026)

Work stopped at the user's request. No agent, worktree or build-machine folder is left.

**Committed with this file:** the original's start view, mouse look, wheel zoom, flight,
driving camera and car keys; steering that eases onto the street, and SoHo's stone grip;
busier crossings and shopping streets; see-through car windows. 262 of 262 on macOS
(debug), Linux (release, unity) and Windows. Nobody has tried it by hand.

**Saved but not merged.** Each is a tree under `refs/worktree-snapshots/`, in the main
checkout on the user's MacBook only. They are not pushed. To continue one:
`git worktree add --detach ../<name> d0fe792`, then
`git -C ../<name> read-tree -u --reset refs/worktree-snapshots/<name>`.
Merge with `git merge-tree --write-tree --merge-base=<base> <ours> <theirs>`.

| Snapshot | What it holds | State |
|---|---|---|
| `BlendiNY-contact` | Shadows under cars; cars roll with the road | Finished, 258 of 258 on macOS |
| `BlendiNY-cabin` | Car seats, dashboards, drivers | Finished, 257 of 257 on Linux |
| `BlendiNY-plates` | The two above being merged, for plates and lettering | Stopped part way: no conflict markers are left, but it was never built. Check `CarShader.cpp` and `THIRD_PARTY.md`, or merge the two again with `2af34659` as base |
| `BlendiNY-torso`, `BlendiNY-hair`, `BlendiNY-limbs` | Tailored torsos; 14 head shapes; hands, legs and shoes | Finished one by one. Common base: `BlendiNY-people` |
| `BlendiNY-bodies` | Those three merged and fitted together | Stopped part way, no report; check shoulders, neck and hips |
| `BlendiNY-cloth` | Weave, folds, hair and skin shading | Finished, 257 of 257 on Linux; not merged with the bodies |
| `BlendiNY-patterns` | Clothing patterns, on top of `BlendiNY-cloth` | Stopped part way: it compiled, tests not seen |
| `BlendiNY-feet` | Shadows under people, on top of `BlendiNY-contact` | Stopped part way |
| `BlendiNY-sidestep` | People step aside at crossings, on top of the committed crowds | Stopped while testing |
| `BlendiNY-hud` | Street label and compass, on top of the new controls | Stopped while testing |
| `BlendiNY-exported` | The exported Greene Street block, `--exported <folder>` | Finished |
| `BlendiNY-shopglass` | See-through shop glass and upper windows for that block | Looks done in pictures; stopped while measuring, no report |

The trees that agents did not finish have not been reviewed: read them before use.

**Next, in this order:**

1. Try the committed version by hand: walking, driving, flying, mouse and wheel feel.
   One wheel notch is taken as 100 browser pixels, which is a guess.
2. Finish `BlendiNY-shopglass`: tests, GPU time and memory. Then port the brick, stone
   and paint wear. Then the user decides about the other buildings.
3. Merge the cars: contact, cabin, then plates, dirt, wheels and lamps.
4. Merge the people: bodies, cloth, patterns, feet, sidestep, then faces, bags and
   waiting poses.
5. Finish the street label, then key hints, menus, quick travel, gamepad and maps.

**Before building again:** the build machines' caches were deleted, with Blendi's source
in them, so the first configure on each downloads everything again. Agents read the
original from that cache on `linux`.

## Current goal: look like the original (28 December 2026)

Pictures of the original from our own camera positions show that ours looks far plainer,
even next to its *balanced* setting. The cause is missing content, not render settings.
No new landmarks or features until the start view and the midtown view match.

| # | Step | State |
|---|---|---|
| 1 | Ground and walls: cobbles, asphalt, sidewalks, brick and stone, from the scans (`Surfaces.md` 4 and 5, `Facades.md` 11 and 12) | Ground done, committed in `d0fe792`. Left on walls: relief, grit, runoff and party-wall dirt (on hold until the export is decided). Small ground leftovers are listed below |
| 2 | Export trial: one Greene Street block's finished buildings, taken from the original in a browser and drawn in our app (see "The export trial" below) | **In progress, paused.** The user approved the one-block trial on 29 December 2026. All 21 buildings are exported to `~/Code/BlendiNY-export-trial` and drawn with `--exported <folder>` (not merged): shapes, signs, colours and shop interiors match the original closely (`exported-1a-glass.png` in the app screenshots). Before the glass it took 3.2 ms and about 150 MB more GPU memory; with it, not measured. Next: brick, stone and paint wear. Rough size for all 29,300 buildings: 1.4 GB compressed for full detail, without textures. Whether to go beyond this block is the user's decision |
| 3 | Windows: lit shops, offices and homes behind the glass, better reflections | Waits for step 2, which decides how much is built by hand |
| 4 | Midtown building styles: bring in the original's hand-written buildings, or their colours and closest styles | Waits for step 2. The cause is known (below) |
| 5 | The Greene Street start block: its real fronts, fire escapes, signs, awnings and lamps, then the rest of SoHo | Waits for step 2 |
| 6 | Cars and people: see-through windows with seats, reflections, plates, textured clothes | See-through windows committed; the rest is saved, see the stopping point. Items in `Docs/Port/Gaps.md` |
| 7 | Behave like the original: start view, look, zoom, cameras and keys first, then missing systems such as labels, menus and the map | Start view, look, zoom, cameras, keys, steering help and crowds committed; suspension, brake assist and the missing systems are left. Items in `Docs/Port/Gaps.md` |

- **Done when**, for every step: a picture from the same camera is compared with the
  original's, and the differences left are listed here.
- The original's pictures and their camera data are in
  `~/Code/BlendiNY-original-screenshots` (`notes.md`). `1a-start-matched-high.png` is
  our start view and `2-midtown.png` our midtown view.
- **Why buildings differ (steps 2, 4 and 5):** the style table is ported and right. But the original
  hides the generic building for about 29,300 of 44,837 and draws hand-written ones from
  `districts/*.js` (about 650,000 lines). Another 13,400 or so have the right style but
  lack close-up trim, shop fronts and rooms. The counts come from reading the source, not
  from running it.
- Tests on `d0fe792` (29 December 2026), without the shared caches: 255 of 255 on Linux,
  macOS and Windows.
- Ground leftovers, all small: sidewalk splash marks, runoff and foot wear (need distance
  from the kerb in the mesh), more gum in shopping streets, SoHo's own crossing patches,
  kerbside drain grates, sidewalk hatches, mown grass blades. The ground shader now uses
  all 16 texture slots, so anything new there must share one.
- Roads are still 15 to 25% darker and bluer than the original's.
- MSVC 14.52 generates wrong code when a function returns a named local on one path and
  a braced temporary on another. On Direct3D, eacp needs `setPipeline` before
  `setVertexBuffer`. Both broke the app on Windows only.
- The shared CPM caches on all three machines still hold a NanoTest older than #5, so
  ctest passes test programs that were never built. Override it with `ea1ea95f` or later.
- To take more: the user allowed running the original in a browser on a build machine.
  Serve a temporary copy as static files with our own script, which also writes the
  `modules.json` and `tiles/` its server would generate. Never run its server or scripts.

### The export trial (step 2, approved for one block)

**Why:** the hand-written buildings are far too much code to port by hand. The original
builds their finished shapes in the browser, so we could take those instead.

**What it does:**

1. Load the original in a browser on a build machine, as for the pictures.
2. Export the buildings of one block: Greene Street from Broome to Spring, which is our
   start view. Take shapes, colours, materials and the textures they use.
3. Draw them in our app in place of our own buildings there, from files outside the
   repository. Nothing exported is committed or embedded.
4. Take our start view picture again and compare it with `1a-start-matched-high.png`.

**What it must answer:**

- How close does the block look?
- How large are the files, and what would all 29,300 buildings come to?
- What do they cost in GPU time and memory? The start view now takes about 3.3 ms on
  Windows.
- Do the wall, glass and room effects come across? They are shader code in the original,
  so they may need porting separately.
- Can distant versions be exported too, or must we make them?

**If it works:** decide with the user how the files would be made, stored and credited,
since the rules say never to copy Blendi's data files into this repository. Then go
district by district, SoHo and midtown first.

**If it fails, or the user declines:** give the hand-written buildings their right colours
and closest existing styles, then add generic lit rooms and shop fronts.

1. The look table for Second Avenue (904 rows, `secondAve.js:9-14` and `:3254-3261`).
2. Yorkville, Lenox Hill, the East Side, Midtown South and Carnegie Hill (7,162).
3. Office relief for types 4, 6 and 7 (`offices.js:1127-1300`).
4. Six Sixth Avenue towers (`fortySecond.js:2174-2215` and from `:3960`).
5. The other districts.

`lookOf` must accept an RGB colour for this.

## Where work stood (27 and 28 December 2026)

Everything described as "staged" below is committed and pushed as `5f5d1dd`. The work
since then is in `d0fe792`, described above.

`154dad3` passes its full suite on macOS and Windows. On Linux 216 of 218 pass, with
software Vulkan: `BouncedLight/shaderMatchesTheTableAndTheReference` and
`Water/staysDarkAndCalmAtTheHorizon` fail. Only software rendering fails them: tree
`83e2e9c0` passes 235 of 235 on the box's real GPU (28 December). Staged on top:

- Tree `29b44ce3`, 224 of 224 on macOS in release and unity, not checked on Windows or
  Linux: the Guggenheim, the finished statue on her pedestal, bright sign panels, the
  Met's rear, Grand Central, the Public Library's front, and people kept out of the
  landmarks (only route 2413 at Grand Central had to close).
- Tree `a5cbd60a`, 228 of 229 on Windows: the same with Times Square (T1), landmark
  walls that stop cars, Natural History (Q1), Radio City, and the compiler warnings
  cleared. `DrivingAtLandmarks/onlyThreeStandOnARoad` failed, because Natural History's
  walls stand on two private drives in its block. That is right, so the next tree's test
  expects it. GPU times are as at `154dad3`.
- Tree `010b805c`, macOS release and unity: 233 of 233 in both. It is the same with the library's other sides and
  steps, Rockefeller Center's gardens, the thin antennas, the credits screen, Times
  Square's other signs (T2) and Natural History's park front (Q2).
- Tree `4d6b1533`, 235 of 235 on macOS (release and unity) and Windows, 233 of 235 on
  Linux (the same two as above): the same with 100STYLE walking,
  Brooklyn Bridge's ramps, the Rose and Gilder Centers (Q3), the amenities, the app icon,
  the GitHub workflow and SoHo's merging lanes.
- Tree `7a16cf90`, everything staged now apart from one renamed test variable (28 December):
  235 of 235 on macOS (release and unity), Windows and Linux (real GPU), with eacp
  `3cbca9dd` and NanoTest `ea1ea95f`. It is `83e2e9c0` with the library's lions, the
  playgrounds' benches, climbing frames and towers, windows beside the Gilder Center,
  `parkedLook`, loading in batches, the edge colours of metal and trees, and no GCC
  warnings. GPU on Windows: 3.5 ms start, 3.7 midtown, 3.4 park, as before.
- Tree `83e2e9c0`, 235 of 235 on macOS and Windows in release, 233
  of 235 on Linux (the same two): the same with SoHo's parked cars and the horizon fix.
  GPU on Windows: 3.5 ms start, 3.7 midtown, 3.4 park, the same without that fix.

The GPU driver on `linux` hung on 27 December (asahi "Job timed out"). It works since the
box was restarted on 28 December: a full suite ran on it without a timeout.

**Loading in batches** is merged. On the Mac Studio the memory peak falls from 2,231 to
1,769 MB, and the app settles at 1,768 instead of 1,720 MB: freed memory that malloc keeps.
Loading the tiles once instead of twice (`LoadedCity::embedded` and `findCrossings`)
would probably remove the rest. No unfinished piece is left in a worktree.

**In this folder:**

- Look: shadows, window frames and glass with reflections, shop fronts, facade trim,
  parapets, water tanks, the river, ponds, road markings, paving, kerbs, clouds, sun
  highlights and the horizon fade. Walls stay matt, as in the original.
- The high look: grading, contact shading, sky light and bounced light. `--no-lens`
  gives the old look.
- Trees: branches and leaf cards to about 200 m. They change to a solid crown at 190 to
  220 m and to a simpler one at 205 to 240 m. The original keeps simple leaves to 325 m.
- Landmarks: Empire State with its crown; One World Trade with ring and mast (tip 541 m
  above ground); Chrysler with steel crown, eagles and caps; Flatiron with cornices; the
  Bryant court (BIN 1090617) at its right height. There is a metal surface, and window
  strips with colours per landmark.
- 15 box towers with their real tiers: Central Park Tower, 111 W 57th, 432 Park (with
  plaza), 53 W 53rd, One Vanderbilt, 30, 35 and 15 Hudson Yards (and The Shed), 3 and 4
  WTC, The Spiral, 30 Park Place, 125 Greenwich, 220 Central Park South and Citicorp.
- More landmarks (`MoreLandmarks.md`): Washington Square arch, St. Patrick's, Woolworth,
  Madison Square Garden, the Farley building, Penn 2, Grand Central, the Met, the Statue
  of Liberty, the Guggenheim, the Public Library, Times Square, Radio City, Rockefeller
  Center's gardens and Natural History. 30 Rock and the International Building have stone
  piers.
- The Brooklyn, Williamsburg, Queensboro and George Washington bridges with towers,
  cables, trusses, rails and lamps. They are only to look at.
- Shapes for landmarks: `SolidGroup`, `Loft`, `RoofsAndPanels`, `Deck`, `Archway`, and
  `ThinBar` with `RodRenderer` for cables and thin bars.
- Sports courts, ball fields and playgrounds, with solid hoops, fences and walls.
- The Queens-Midtown Tunnel's road no longer lies on the East River.
- Parked cars: 48,680, solid, and pushed when hit. A pushed one goes back to its place
  once it is over 150 m away and out of view.
- Traffic: options `--no-traffic` and `--traffic-seconds N`. It yields to the player's
  car and to people on crossings. Struck cars slide, push others and return to their
  lane. Someone on foot passes through moving cars, as in the original. There are 8,667
  solid traffic light poles, and six detailed car bodies within about 65 m.
- `Traffic.md` items 1 to 13, 15, 16 and 17 are done, and the through streets of 14.
- People on every sidewalk and in SoHo, option `--no-people`. They cross at the lights,
  step round each other, give way when the player bumps into them, avoid the player's
  car, stay out of the bridges, and wear varied outfits. `Pedestrians.md` items 1 to 12
  and 14 are done.
- All street furniture in the tiles, solid. Footsteps, and driving.

**Checked** (the fourth test on all three platforms used tree `65d7caaf`):

| Tree | What | Result |
|---|---|---|
| `65d7caaf` | macOS release and unity | 203 of 203 in both |
| `65d7caaf` | Windows | 189 of 190; `SceneSurface` fails, see below. `BlendiNYTests` did not compile |
| `cb16788f` with the compiler fix | Windows | 203 of 204, only `SceneSurface` fails |
| `65d7caaf` | Linux | **Never ran**: the box was taken for hours. Linux last passed on `8ac3820a`, 188 of 188 |
| `dc03a9c5` | macOS release and unity | 211 of 212 in both; the Washington arch, fixed since |
| `d33f0d09` with the arch's fix | macOS release | 215 of 215 |

- Merged after those and only tested in their own worktrees: the Met's front, and Farley
  with Penn 2.
- `154dad3` passes 218 of 218 on macOS, in release and unity.
- GPU time on Windows (RTX 5070 Ti, 1920x1080): 3.5 ms in the start view, 3.7 ms in
  midtown, 3.3 ms in Washington Square Park.
- The arch failed because Clang on arm64 fuses a multiply and a subtract, so the
  triangulator dropped very thin triangles. `Triangulate.cpp` now gets the sign right.

- `SceneSurface` failed because of an eacp bug in resolving depth on Direct3D. eacp PR
  #662, merged as `3baf405a`, fixes it: `154dad3` passes 218 of 218 on Windows with that
  eacp. CPM caches older than the merge still have the bug.
- Fixed driving situations have replaced the random drive test.
- Debug was last run on Linux, on the much older tree `b5e13c3b`: 139 of 140, and the
  failure is fixed.

**Lane merges** (`Traffic.md` item 10) are merged. The jams came from sources that fed
more cars into streets than their single remaining lane can pass, and from cars entering
a junction without room behind it. In 20 minutes of traffic within 2,200 m, circles 0 to
8 now stand at most 84, 92, 139, 138, 177, 255, 170, 172 and 172 s, against a limit of
264 s, with no jams.

- The change to the sources does nothing at the app's reach of 325 m.
- A car checks for room up to the next stop line. The original stops at 95 m.
- Traces and the tracing tool: `~/Code/w40-scratch`.

**Next, in this order:**

1. Done: the staged merge is built and tested on all three systems (see above).
2. Done, staged: people kept out of the landmarks.
3. Done, staged: the statue.
4. Done, staged: Grand Central's roof, clock and raised road (C2), and landmark walls on
   the road stop cars. The raised road cannot be driven up.
5. Done, staged: the Met's rear roofs, pyramid and Dendur wall (H2).
6. Done, staged: the Guggenheim (G1).
7. Done, staged: the Public Library (L1, L2) with its two lions
   (`districts/librarySculpture.js`), without their claws and stone grain. The library
   has 49,746 triangles of the 50,000 its test allows.
8. Done, staged: bright sign panels (N4), Times Square (T1, T2) and Radio City (R2). The
   square's east side from 45th to 47th Street has no signs; the original's spec has none.
9. Done, staged: Rockefeller Center's gardens (R3), and all of Natural History
   (Q1 to Q3). The faint dark patch on the Rose Center's ball comes from the original's
   sky exposure formula (`Lens.md` 3.5), so it stays. The wall uptown of the Gilder
   Center is blank, as in the original.
10. Done, staged: `ThinBar` for the Empire State's antenna and the Chrysler's needle.
11. Done, staged: Brooklyn Bridge's plaza and five ramps in Manhattan (`Bridges.md` K4).
    Left out unless you want them: its two FDR Drive ramps. They end 5.4 m up, on ramps
    of an elevated FDR Drive 2.45 km long that we do not draw (`seaportDrive.js`). About
    850 lines in four items: the viaduct's deck; its posts and lamps; its Exit 2 ramps 0
    and 1; the bridge's two ramps.
12. Done, staged: the rest of the amenities: swings, volleyball, pools, hockey, 419 park
    benches. The 9/11 Memorial's two pools are plain dark water, without the original's
    swimming lanes. Playgrounds have their benches, climbing frames, second towers and
    bridges. Their swings still lean with the slope.
13. Done, staged: SoHo's lanes that merge (not the bus lane 936xx) and its 417 parked
    cars, 286 from the survey and 131 from the original's `park()` tables. The original's
    restyling of similar neighbours (`parkedLook`) runs citywide, as there: it changes 96
    cars in SoHo and 11,391 elsewhere.
14. Done, staged: 100STYLE walking (`Pedestrians.md` 13).
15. Done, staged: no compiler warnings of our own on macOS, Windows and Linux.
16. Step 13: the credits screen is done, staged (F1). So is the
    app icon; its files are prebuilt, because the `.icns` eacp generated showed noise at 16
    and 32 pixels on macOS 27 (fixed by eacp #666, so eacp could generate them). eacp has no icon support on Linux. The
    GitHub workflow is staged too; its Linux steps pass on our box, and the rest needs a
    first push. It leaves out the two tests that fail on software Vulkan, by name: remove
    them there once the cause is fixed.
17. Done, staged: the magenta strip right of Liberty Island. `MeshShader` read the surface
    colour outside edge-on triangles; it now reads it at the centroid. `MetalShader` and
    `TreeShader` had the same bug and the same fix.

**To try by hand:** walking (mouse lock, F to fly, Shift, Space, Escape, switching
windows), bumping into people, footsteps, driving (E or V to get in and out, W/S, A/D,
Space for the handbrake, C for the camera, X to look back), traffic, the flying camera,
how the city sounds, and M to mute.

**Working in parallel:** each task uses one build machine, the least busy. Only merge
tests run on all three platforms. `Docs/agent-rules.md` holds the rules every agent was
given; update the tree it names first. Trees that pass alone can fail together, so build
after merging.

**Measured** on the Mac Studio (M4 Max) at 1920x1080:

| What | Measured |
|---|---|
| GPU time, start view | 7.5 ms (5.3 before the high look) |
| GPU time, midtown street | 4.3 ms (1.8 before the high look) |
| GPU time, park | 6.2 ms |
| GPU time, densest woods | 5.7 to 6.5 ms |
| App size | 35 MB on macOS |
| Loading | walking possible after about 1 s, everything after about 2 s |
| Memory | peak about 1.77 GB while loading, and about the same afterwards |

Of the 1.75 GB it settled at before loading in batches, about 760 MB is the Metal driver, 450 MB buffers and 220 MB textures.
Simpler shapes far away would save about 150 MB, and so would dropping 4x antialiasing.

Measured before the high look and not repeated: buffers about 374 MB, shadow maps 84 MB
more, first frame about 40 ms, and about 60 fps in a window with rare frames of 38 ms.

**Known flaws:**

Buildings and landmarks
- Left as boxes, as in the original: 50 Hudson Yards and One Manhattan West. Nobody has
  looked into BINs 1091887, 1089694 and 1087268.
- One pixel in One World Trade's ring blinks at 2 km, and its light does not glow, as by
  day in the original. Flatiron and Chrysler lack small ornaments. 15 Hudson Yards has
  pale patches. The Chrysler's crown shows a faint moiré on Windows.
- No steps can be climbed, because walking has no raised ground.
- St. Patrick's side windows are flat black, without the stone bars of the front.
- Woolworth's piers cut across a shop window. The paving under the Washington arch
  stands out from the slabs around it. The Garden's screens are blank.
- Thin light dashes show on the Met's ledges from afar: sunlit edges under a pixel tall.
- 30 Rock's piers also run up its low wings, which the original leaves plain.
- An empty paved block lies west of Fifth Avenue, a few streets south of Rockefeller
  Center. Nobody has looked into it.

Bridges
- Brooklyn's "1875", other ornaments, the cycle crossing, signs and 8 short stays are left
  out, and its cables are faint at 2 km.
- Williamsburg's cables end in mid-air beside its anchorages, as in the original.
- Queensboro has a 0.4 m gap between upper deck and trusses, and its Manhattan anchorage
  rises through a roof. Cars stay off lanes 1749, 3320, 2471, 9936 and 13887.
- Lamp posts cast no shadow, but their heads do.
- The sidewalks of routes 411 and 1108 and two crosswalks are empty, because a bridge
  leaves no room.
- Bridges that are not modelled, such as the RFK and those over the Harlem River, are
  flat roads on the water. So is a strip at (-1650, 3890), probably Ellis Island's.
- One bronze tower has a pale vertical stripe.
- Stacked parts of a building overlap by 5 cm, which could flicker faintly where a blank
  wall meets one with windows. None was seen.
- Roof edges stop at 450 to 600 m, and water tanks at 2,500 m.
- On long sloped walls the uphill end can bury the foot of a door.

Ground, water, trees and sky
- The land across the rivers stops at the edge of its data. The horizon fade hides
  this, except when flying low over water. The sea horizon stays a hard line there.
- From high up the waves show as regular rows, and the glint looks blocky.
- Ponds mirror no trees or buildings. The reservoir's shore has hard corners.
- Fences and nets cast no shadow. On the shortest basketball courts the hoop hangs too
  far in, and play towers stay level on slopes.
- Leafy crowns are 3 to 9% darker than solid ones. Trees speckle where they swap detail,
  and look flat in full shade.
- Some kerbs have no granite: on tile borders, and where the data has no sidewalk.
- The ground has a few cracks of up to 0.5 mm. None showed in seven pictures.
- Some clouds near the sun are hollow rings, clouds stand still, and water does not
  reflect them.
- Very high up, fog hides the island, as the formula says it should.

People
- 138 of 80,705 walkers start inside a building, because some routes cut corners (15089
  by Times Square, 35246 downtown). On 15 routes people vanish at holes in the data.
- People appear about 2 s after loading. SoHo walkers overlap near (35, -160).
- Two crossings, at (-2214, -6028) and (1271, -1372), get about a third fewer people.
- Feet slide up to 1.3 m on midtown route lines, and planted feet by up to 8 mm.
- Pushed people slide without leaning or stepping, and can jump 13 cm at a sprint.
- Outfits change visibly at 16 m. Nobody has long hair.
- While a car blocks a sidewalk the queue keeps growing, and after 40 s people need about
  4 minutes to catch up. People fade out when hit.
- People crossing streets were not checked against the landmarks' walls; those on
  sidewalks stay out. All of route 2413 is empty, also where it is clear.

Cars and traffic
- After hits, 2.2% of struck cars stay held up, mostly behind pushed parked cars. Three
  stay stuck though they are free (seeds 57, 72 and 90). A pile boxed in by parked cars
  or traffic can stay overlapped.
- Traffic cars overlap at the hairpin of lanes 6855 and 6858 at (639, 3467), and where
  lanes 8657 and 15811 start on top of each other.
- With lane merges, circle 5 is only 9 s under the limit, and lane 7900 was passed on red
  7 times in the long test, against once before.
- Eight lanes pass an inner light on red: 4450, 5230, 6291, 15429, 3584, 7704, 9447 and
  15805. Four signal heads face lanes of both axes, so they are wrong for one.
- The first car at a line stops with its nose on the painted line.
- The start in Greene Street is in its only lane, as in the original, so cars queue
  behind the player.
- A road that passes under a building's outline can be driven, as in the original, so
  the car can go through a drawn building there.
- Cars speckle where they swap detail, at 65 to 68 m. Buses can be pushed sideways.
- With `--no-traffic`, parked cars are walls.
- Landing from flight can end inside a moving car.
- Nothing knocks over street furniture, and the subway stairs cannot be entered.

Sound
- Walking steps are about 6 dB under the street sound.
- The river cannot be heard along about 30% of the shore, where the terrain data
  stays above water level.
- The exported WAV files of `rumble` and `rush` peak above 1. `SoundBoard` turns them
  down, and the city mix is as specified.

Build
- FXC warns about `pow` of a negative number in the mesh and metal
  shaders.
- Debug ShapesTests took about 8 minutes on Windows, against 2 s in release. On a busy
  Linux box 21 debug tests took over a minute, `Facade` 443 s.

Pictures are in `~/Code/BlendiNY-app-screenshots`, sounds in
`~/Code/BlendiNY-app-sounds`.

Later steps are specified in `Docs/Port/`, with work items. Where a section below
disagrees with its document, the document is right:

| Document | Steps |
|---|---|
| `LightAndAir.md` | 4 |
| `Facades.md` | 6 |
| `Surfaces.md` | 7, and water and trees of 8 |
| `TileRecords.md` | The tile records of 5, 7, 8 and 10 |
| `Gameplay.md` | 10 |
| `Traffic.md` | Traffic and parked cars of 10 |
| `Pedestrians.md` | Pedestrians of 10 |
| `Lens.md` | 9 |
| `Sound.md` | 11 |
| `Landmarks.md` | Landmarks and bridges of 12 |
| `Bridges.md` | The large bridges of 12 |
| `MoreLandmarks.md` | The next landmarks of 12, as 28 items |

## Facts the plan rests on

- The data has nearly all ordinary buildings: 44,837 in `world.pak` and 330 in
  SoHo (`shell` in `city.json`), which matches the game's own total of 45,167.
- Landmarks, bridges, piers and SoHo's detail are hand-written JavaScript. That
  is most of the game's code: `districts/` alone is about 31 MB.
- Loading the whole city takes about 0.06 s in Release on `studio`, so all the
  data can be loaded at startup. Drawing it all is a separate question (step 3).
- World space is in metres, Y up, right-handed. -Z is uptown (bearing 32.6
  degrees), +X is bearing 122.6. Height 0 is sea level.
- The public source leaves out 33 files of the full game: recorded sounds, voices
  and the detailed player and driver figures. It uses synthesised sounds and a
  procedural player instead.

## 2. Build the shapes

A CPU-only module, tested without a window.

**Buildings** (`city/geometry.js:259-554`)
- Base height is the terrain height at the centre of the footprint's bounding box.
- No roof survey: one prism from the base to the building's height, with courtyards.
- With a survey (23,529 buildings): a main prism from 0 to the lowest top, then
  one prism per higher part whose start is not 0, from its start to its top. The
  highest top replaces the building's height.
- Walls reach down to `min(base - 0.35, ground at the wall's ends - 0.27)`.
- Outer rings are wound consistently; the outward normal is `(-dz, dx) / length`.
  Holes may need reversing.
- The original invents setbacks for some tall buildings with no survey. Ported: 389
  buildings have them.
- SoHo: 397 entries cover only 330 buildings. Merge the repeats or they overlap.
- Roofs need triangulation with holes: our own is in `Shapes/Triangulate`.

**Ground** (`city/geometry.js:73-258`, `city/elevation.js`)
- Height is `terrain + level[surface]`, with a fixed offset per surface type.
- Cut large triangles along the terrain grid (both axes and the diagonals), or
  they pass through hills.
- Add the vertical kerb edges.
- Ponds (surface 6) have special handling. The original also adjusts the terrain
  around Columbia and parts of Central Park. Both can wait.

**Coast**: 36 land outlines at -0.28 m; the water plane is at -0.42 m.

**Vertex data**: keep what step 6 needs (building type, wall width and height,
floors, style, year, colour variant), so the meshes are not redesigned later.

**Done when**: tests cover a plain building, one with a courtyard, one with a
survey, a SoHo building and a sloped ground tile; every building in the city
builds without errors; triangle counts, memory and build time are reported.

## 3. Draw the island

- Flat colours by surface and building type, one simple light, flat water.
- Flying camera with mouse look. Suggested start: (0, 250, 600) looking uptown and
  slightly down **(check)**.
- The original uses a 65 degree view, near 0.09, far 6800 and logarithmic depth.
  Use reversed depth here. The island is about 24 km long, so fog or a longer far
  distance is needed for a whole-city view.
- One mesh per tile, culled by view with EACPModelsBlocks' `Culling/Frustum`.
- Check early that the city is not mirrored and that walls face outwards.
- Measure frame rate and memory with everything loaded. That decides how much of
  step 5 is needed.

**Done when**: a screenshot from the build machine shows a recognisable Manhattan,
and the frame rate is reported.

## 4. Light and air

Source: `main.js:174-222` (200 to 400 lines).

- `main.js` only holds start-up values; `city/daylight.js:270-392` replaces them
  every tick. At the default 14:30 the sun is 4.39 and the hemisphere fill 1.184 on
  the low and balanced settings. The look to aim for is the high setting (`Lens.md`).
- Fog is exponential squared and thins with height: 0.00054 on the street, 0.0002
  at 250 m. Its linear colour is (0.169, 0.206, 0.252).
- ACES tone mapping, exposure 1.10. EACPModelsBlocks' `ToneCurve::Aces` matches
  once light is multiplied by 1.10 / 0.6.
- From EACPModelsBlocks: `Shadows` (cascaded, with `casterReach` near 700 m) and
  `ToneCurve`. Its `Sky` and `Haze` cannot match the original, so write our own.
- **Risk**: matching the original means reproducing Three.js's Lambert lighting,
  its sRGB conversions and its own ACES curve, which includes a 1/0.6 exposure
  scale.
- Later: other times of day, night and weather (`conditions.js`, `night.js`,
  `weather.js`).

## 5. Streaming and distance

Source: `city/world.js:233-450`, `city/skyline.js:504-964` (800 to 1,200 lines).

- The original shows full detail within about 198 m and loads tiles within 475 m.
  Native limits should be much higher; set them from step 3's measurements.
- Far buildings: use `silhouette.bin` and its separate shader, or our own
  simplified meshes.
- `horizon.json` (2 MB) holds the land, buildings and trees across the rivers. Its
  land and 20,259 buildings are drawn. Left out: 4,758 groups of trees, Staten
  Island, Bayonne and the extra land hard-coded in `city/horizon.js`.
- Build tiles on background threads.

## 6. Building facades

Source: `city/walls.js:361-600`, `:1727-2585`, and `style.js` (1,200 to 1,800
lines). This is the biggest part of the city's look.

- Windows and walls are procedural, from one large shader driven by per-building
  data, a 32-colour palette and 10 window schedules.
- Four wall textures: clinker, common, ashlar and mineral, all WebP.
- Also window interiors, glass reflections and lit windows at night. Leave these
  until the base works.
- **Risk**: the original writes exceptions for single buildings into the shader
  text. Turn them into data.

## 7. Roofs, streets and pavement

Source: `roofs.js`, `roofDetail.js`, `pavement.js` (1,500 to 2,500 lines).

- Surface codes 0 to 11: asphalt, flags, land, park, trail, stone, water, playing,
  turf, sand, rail, curb. Code 10 never occurs.
- Code 2 lies under the whole island, and layers are only 7 to 17 mm apart: watch
  for flicker from a distance.
- Road markings: 58,400 records in the tiles, drawn by `markings.js`.
- `roof-color.bin` has surveyed colours for 40,702 roofs (CC BY 4.0).

## 8. Water, parks, trees, street furniture

Source: `water.js`, `parkland.js`, `trees.js`, `canopy.js` (over 2,000 lines).

- EACPModelsBlocks has `Water`, `Wind` and `Instances`.
- `Water` is built for pools: the rivers need our own shader on its wave code.
- Tile records: 141,814 trees, 48,564 pieces of furniture and 1,408 amenities. The
  16,021 "vehicles" are traffic lanes and the 12,849 "people" are sections of
  sidewalk routes: both belong to step 10.
- Shopfronts appear within about 78 m in the original.

## 9. Post-processing and baked light

Source: `lens.js` (500 to 1,000 lines).

- The original does contact shading, long shadows, bloom and colour grading.
  EACPModelsBlocks has `Bloom`, `Grading`, `Exposure`, `Temporal` and `Lens`.
- Optional baked data: `airmap.bin` (sky exposure), `radiance.bin` (light bounced
  off facades), `daylight.bin` (HDR sky image).
- Not needed: `scene-programs.bin` and `direct-programs.bin` are WebGL shader banks.

## 10. Gameplay

Traffic is specified in `Traffic.md` and pedestrians in `Pedestrians.md`. The activities
still need their own investigation.

- Walking needs no new data. SoHo has no ground in its tiles: the original uses a
  street formula there.
- Walking with collision and terrain following (`walk.js`; eye height 1.655 m).
- Driving (`city/motor.js`), cycling and flying.
- Traffic and pedestrians, using the lane and sidewalk records in the tiles.
- Taxi shifts, bike deliveries, trains, ferry, sports, photo mode, map and HUD.
- Keyboard, mouse and gamepad controls.
- The original uses its own simple physics, so no physics library is needed.
- Characters use 100STYLE motion data, embedded in `parts/walkers.js`.

## 11. Sound

- The original computes about a minute of short clips and plays them with changing
  gain, pan and speed. Rain, crowds, voices and some others are silent in the public
  source.
- MakeASound's mixer has no per-sound pan, pitch or handle, so `blendiny-sound` has
  its own processor on MakeASound's `Engine`.

## 12. SoHo, landmarks and bridges

Source: `base.js`, `kit.js`, `parts/`, `districts/`. Very large and optional.

- The original hides some generic buildings where a landmark replaces them. Until
  a landmark is ported, keep its generic building, or there will be a hole.
- Each landmark lists the buildings it replaces in its own `bins`
  (`city/landmarks.js:321-337`).
- Ported by hand, outside shapes only: the landmarks, towers and four large bridges
  listed above. `MoreLandmarks.md` has the rest, ranked by what a visitor would miss.
- The full amount cannot reasonably be translated by hand. A tool could export the
  generated geometry as meshes, but that means running Blendi's code. `Landmarks.md`
  advises against it, and the output must not be committed here.

## 13. Shipping

- **App size**: 35 MB on macOS in Release. `city.json` is trimmed from 15.8 to 0.4 MB at
  build time.
- **Credits screen**: show the embedded notices, including OpenStreetMap (ODbL),
  100STYLE (CC BY 4.0) and the New York and New Jersey data.
- App icon.
- Continuous integration for macOS, Windows and Linux.

## Loose ends

- eacp, EACPModels and MakeASound are unpinned, so an old CPM cache breaks the
  build. The shared caches on all three machines are too old: use
  `CPM_SOURCE_CACHE=$HOME/.cache/CPM-blendiny`, or `C:/Build/CPM-blendiny` on `win`.
  An eacp older than `3baf405a` makes `SceneSurface` fail on Windows (confirmed).
- NanoTest #5 is merged: ctest now fails for a test program that did not build. CPM
  caches and build folders older than the merge still report a pass.
- `rsync -a` keeps old file times, so ninja can skip changed files. Touch the
  sources after syncing.
- The app has only been run by agents: offscreen, and headless in a window. Nobody has
  tried walking, driving, traffic, the flying camera, sound or `SoundBoard` by hand.
- 221 temporary worktrees were removed on 28 December 2026. Their contents are kept as
  local git trees: `git for-each-ref refs/worktree-snapshots` lists them, and
  `git archive refs/worktree-snapshots/<folder name>` gets one back. Delete those refs
  once this folder is reviewed and committed.
- The worktrees of 29 December are kept the same way. Do not delete the refs listed under
  the stopping point until they are merged. `BlendiNY-wall-field` holds unmerged wall
  work from 28 December.
  `~/Code/BlendiNY-unmerged-patches` and
  `~/Code/BlendiNY-lane-merge-results` can go after the review.
- MSVC 14.52 crashes on a `[&]` lambda that uses `constexpr` locals of a function. Make
  such locals `static constexpr`.
- One tree has no ground under it. Nobody has looked into it.
- `Docs/` is not tracked by git: it exists only on the user's MacBook.

## Possible changes to our libraries

| Library | Change | Needed by |
|---|---|---|
| eacp | Public gzip reader; `World` links eacp's private `miniz` for now | Now, as a cleanup |
| eacp | Polygon triangulation with holes; ours could move there | Optional |
| Miro | Skip unwanted JSON members; report type mismatches | Optional |
| MakeASound | Per-sound pan, pitch, looping and handles; spatial audio | Step 11 |
| eacp | WebP decoding, unless the wall textures are converted to PNG at build time | Step 6 |

## Open decisions

1. **Decided and built:** the look is the original's *high* setting, with `--no-lens` for
   the *balanced* look. It costs 2.1 ms of GPU time in the start view and 2.5 ms in
   midtown.
2. **Decided:** no system comes first, because eacp covers all three. A web version is not
   needed yet.
3. Which gameplay matters most after the flying camera?
4. **Bridges, decided by default unless you object:** four are built, only to look at,
   with no walking or driving on them. Is the Manhattan Bridge wanted too?
5. Pin eacp, EACPModels and MakeASound to fixed versions, or keep following the
   latest?
6. Should traffic drive round pushed parked cars? Suggested: no.
7. **Done:** NanoTest's placeholder that let unbuilt tests pass is fixed (NanoTest #5).
8. **Landmarks, decided by default unless you object:** Times Square's signs use our own
   patterns, bright by day; the statue has the original's middle detail; Rockefeller's
   rink is at street level; the Rose Center's cube is clear glass if that is cheap;
   Grand Central's raised road is only to look at; towers that are single boxes fill
   gaps between bigger work.
