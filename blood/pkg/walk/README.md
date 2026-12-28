# walk: a soldier's movement and collisions in Blood

`walk` reads `.collisionmesh` files, finds a soldier's contacts with placed objects and the ground, and
moves the soldier: walk, sprint, crouch, prone, jump, fall, swim, slide along walls, climb ladders. It
follows the C++ client in `Code/BF2/Physics` (`CollisionMesh*.cpp`, `SoldierPhysicsNode.cpp`,
`SoldierResponse.cpp`) and the soldier code that drives it, in single precision and in the same order of
operations, at the engine's physics step of 1/30 second (`TICK`).

## Use

```
let mesh = read_mesh(bytes)?                         // fails { BadMesh }, with the reason and the byte
let layer = soldier_layer(mesh)                      // .None: the object never stops a soldier
map_surfaces(mut layer, surface_ids)                 // the object template's material numbers
let world = World { layers, solids, materials, gravity: -14.73, water: 17.5 }
let s = new_soldier(move kind, place, yaw)           // place is 1 m above the feet
step(world, |x, z| ground_at(field, x, z), mut s, input, TICK)
```

- `Solid` places a layer: `placed` holds its matrix and the inverse, `reach` the radius of the mesh's first
  layer, `ladder` whether touching it can mount the soldier. Matrices are 16 `f32` in the engine's order.
- The ground is any function from (x, z) to a height, a normal and a material number. `ground_at` with
  `read_field` answers for a raw heightmap.
- After a step, `s.body.at` holds the place, `s.body.speed` the speed, `s.facing` the yaw in degrees,
  `s.pose` the pose, `s.body.grounded` whether something carries the soldier, and `eye_of(s)` the eyes.
- `Input` takes the engine's values: `forward` and `strafe` from -1 to 1, `look_x` and `look_y` as mouse
  movement for the tick, and keys that are true while held.

`walk replay <scene>` prints one line per tick: tick, place, speed, yaw, pose (0 standing, 1 crouched,
2 prone, 3 swimming), on the ground. `walk open <folder>` reads every collision mesh in a folder.

## Check

```
blood test                                 # from blood/; needs no game files
BF2_BLOOD_DATA=<game folder> pkg/walk/check/run.sh           # against the kept C++ paths
BF2_BLOOD_DATA=<game folder> pkg/walk/check/run.sh engine    # builds the C++ side and compares every tick
```

`check/make_scenes.py` takes five places on gaza_2 with every object placed within 60 m and typed input, and
writes them as scene files. `check/engine.cpp` moves the C++ engine's own soldier through the same files.
`check/paths` keeps every tenth tick of its answers. With `engine` the run also makes 60 random walks: 20
seconds each, from places all over the map, with every key. Both ways it opens every mesh gaza_2 uses, and has
to refuse a mesh cut in half and notice a scene whose walls are gone. No game file is kept here.

## Results

Largest difference between Blood and the C++ client code (`DEDICATED=0`), over every tick:

| scene | ticks | walked | largest difference |
| --- | --- | --- | --- |
| flat ground | 399 | 33.80 m | 0 |
| slope | 350 | 43.91 m | 0 |
| wall | 290 | 12.87 m | 0 |
| stairs | 310 | 29.51 m | 0 |
| jump | 266 | 31.74 m | 0 |

Place, speed, facing, pose and ground contact are the same on every tick, to the last bit. So are 200 random
walks (120,000 ticks, 10.8 km, swimming and falls included). All 403 collision meshes gaza_2 uses open; 391
of them have a layer that stops a soldier. All 2,176 placed objects at once give the same five paths, and a
tick then takes at most 0.05 ms.

Limits of the comparison:

- The stand-ins in `engine.cpp` and `absent.cpp` replace the object grid, game rules, player, sound and
  animation.
- Both sides try the objects a soldier touches in placement order. The game's grid gives another order, which
  also depends on the size of the drawn meshes. Trying them in reverse changes 17 of the 200 random walks, by
  at most 1.12 m, and the stairs scene by at most 0.20 m.
- Ladders are left out of it. In Blood alone a soldier who walks at each of gaza_2's 18 placed ladders from
  1.2 m in front climbs 14. Three of the others hang too high, and at the last an object seems to be in the way.
- Both sides read only the central heightmap. The game has eight more around it.
- The stairs' layer for soldiers is a ramp. No mesh with real steps was found among those placed on gaza_2.
- No material in the game is barbed wire, so that branch never ran.
- The dedicated server calculates with 80-bit numbers and was not compared.

## Not here

Soldier against soldier, moving objects and vehicles, damage from falls and crushing, projectile hits, what a
weapon does to movement (recoil, walking while aiming, mouse speed), sitting in a vehicle, ragdolls.
