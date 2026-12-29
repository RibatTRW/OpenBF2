# scene

Loads one Battlefield 2 level from a game folder and draws it: the only package that joins `window`,
`archives`, `scripts`, `terrain` and `meshes`. Written for Blood 0.0.26; run on Linux x86-64 only, with
Project Reality's `gaza_2`.

```
let s = scene.load("$game/mods/pr", "gaza_2", "gpm_coop", 16, { line => std.sys.Stdio.eprintln(line) })?
let painter = scene.Renderer.new(s)?
let size = screen.begin_frame(0.7, 0.8, 0.8)?
painter.seconds = clock.seconds()
let counts = painter.frame(s, scene.camera(scene.v3(112.0, 38.0, -36.0), -164.0, 9.0), size)?
```

Before `window.close`, call `painter.free()` and `s.free()`. When `load` or `Renderer.new` fails, it frees what it
had put on the graphics card. `frame` draws nothing into a window without pixels.

`painter.seconds` is the time that smoke and fire show. Any start will do; left alone, they stand still, already
burning. The game's own order for one frame is `frame`, then the program's objects, then `bursts` (smoke, sparks and
trails that something started) and `fliers` (tracers and empty cases).

`load` needs an open window. A level it cannot show is a `scene.Error` with the reason in `why`. A single
picture or mesh that is missing or damaged is listed in `s.assets.missing` or `s.missing_meshes`, and an
object with nothing to draw in `s.undrawn`; the rest of the level still loads. An emitter whose script is
damaged or whose picture is missing is left out, and `load` says how many of them it took.

| File | What it holds |
| --- | --- |
| `math.blood` | Matrices, the camera, the view volume, the choice of detail |
| `load.blood` | The level: ground, roads, placed objects, what the spawners put out, lightmaps, sky |
| `tree.blood` | The templates attached to a template, and which part of a vehicle's mesh each one moves |
| `assets.blood` | Pictures and meshes on the graphics card, each loaded once |
| `shaders.blood` | The six shader programs, in GLSL 3.30 |
| `particles.blood` | Particles in the engine's own steps of 0.01 s: sprites, small meshes such as stones, and flat sprites |
| `trails.blood` | The ribbons that moving emitters leave behind them; tracers and empty cases in flight |
| `marks.blood` | The marks of hits: how a script says one looks, laying it on ground and walls, its age, drawing them |
| `effects.blood` | The emitters' scripts, and drawing smoke, fire, stones and trails |
| `bursts.blood` | Effects that something starts: which one a round makes on which ground, loading and starting them |
| `names.blood` | Names, symbols and distances over things in the world |
| `draw.blood` | One frame: sky, ground, roads, solid objects, water, see-through objects with smoke and fire |

Metres, Y up, left-handed. A rotation is yaw, pitch, roll in degrees; yaw 0 looks along +Z and positive
pitch looks down. A matrix is 16 f32 in row-vector order.

## Where it differs from the C++ client

- Bump pictures are not used: walls and vehicles are lit by their shape alone, and the shine on them is an
  estimate.
- No shadows move. Placed objects and ground take the level's stored shadows; vehicles and crates take none.
- Water is one flat colour with fog, without waves or reflections.
- Leaves stand still in the wind. What counts as leaves is the engine's rule (`is_leaf`), which takes in the
  camouflage nets, because their meshes lie in the game's `vegitation` folder too.
- Edges are not smoothed, so leaves, wires and thin rails look jagged.
- Coarser detail takes over about a tenth nearer, because the C++ client scales the distance by its zoom.
- Not drawn: sun glare, vehicle aerials (skinned meshes), soldiers, and of the
  effects the light they cast around them.
- `frame` draws the placed smoke and fire. What a program starts itself, such as a shot's flash, it draws with
  `Renderer.bursts` after its own objects.
- Particles have the engine's own places, sizes, colours, ages and random numbers: `parity.py --only particles`
  compares them with the C++ classes. This package's own choices are:
  - Smoke is lit as if it stood in the open sun; the engine can also darken it by the light around it.
  - An emitter far away gives off as many particles as a near one.
  - The wind is still, as nothing sets it, and particles meet the ground but no walls.
  - A looping emitter that ends before its own head start is left out. The game has none.
  - Fire is drawn after all smoke, not in order of distance with it.
- A tracer leaves the muzzle towards a point 20 m ahead of the eye and flies straight, without drag or gravity. It ends where the round lands, at the ground, or after 1.5 s.
- An empty case falls, stays lying on the ground and does not bounce.
- Marks on walls and other things share one list of 255 and stay where they were made. The engine has 31 for each
  thing and moves them with it. The ground's list is the engine's: 63, the oldest goes first.
- Vehicles that the game brings later in the round stand on the map from the start. Gaza's big rounds have
  three; its default round has none.
- A spawned vehicle rests with its lowest point on the ground instead of on its springs.
- Where the weights of the close-up ground textures do not add up to one, they are scaled to one.

## Check it

`blood test scene` from `blood/`. The matrix numbers in the tests come from `setRotationZXY` in
`Code/BF2/Math/Mat4.cpp`; the script lines are the game's own.
