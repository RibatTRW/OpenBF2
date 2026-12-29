# walk: a soldier's movement and collisions in Blood

`walk` reads `.collisionmesh` files, finds a soldier's contacts with placed objects and the ground, and
moves the soldier: walk, sprint, crouch, prone, jump, fall, swim, slide along walls, climb ladders, and push
other soldiers. It follows the C++ client in `Code/BF2/Physics` (`CollisionMesh*.cpp`, `SoldierPhysicsNode.cpp`,
`SoldierResponse.cpp`, `ResponsePhysicsManager.cpp`), its object grid and the soldier and ladder code that drive
them, in single precision and in the same order of operations, at the engine's physics step of 1/30 second (`TICK`).

## Use

```
let mesh = read_mesh(bytes)?                         // fails { BadMesh }, with the reason and the byte
let layer = soldier_layer(mesh)                      // .None: the object never stops a soldier
map_surfaces(mut layer, surface_ids)                 // the object template's material numbers
let land = new_land(1024.0, 3)                       // three by three height maps of 1,024 m
lay(mut land, read_field(size, step, rise, bits, heights, surfaces)?, 0, 0)     // the middle one
let world = new_world(move land, -14.73, 17.5)       // gravity and the water's height
place_solid(mut world, solid)                        // in the order the level places its objects
level_loaded(mut world)                              // once, after the last of them
let all: Vec<Soldier> = [new_soldier(move kind, place, yaw)]     // place is 1 m above the feet
world.camera = translation(all[0].body.at)
step(mut world, mut all, [.Keys(input)], TICK)
```

- `Solid` places a layer: `placed` holds its matrix and the inverse, `reach` the radius of the mesh's first
  layer, `ladder` whether touching it can mount the soldier. Matrices are 16 `f32` in the engine's order.
- `all[0]` is the player's own soldier. Each soldier has one `Word` per tick: `.Keys` moves it by input, `.Place`
  puts it where the network says, and then it still pushes others. Others far from `world.camera` touch nothing.
- `take_over` prepares a soldier the player has just got into: its facing is read back from its body.
- After a step, with `s` one of `all`, `s.body.at` holds the place, `s.body.speed` the speed, `s.facing` the yaw
  in degrees, `s.pose` the pose, `s.body.grounded` whether something carries the soldier, and `eye_of(s)` the eyes.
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
writes them as scene files. `check/engine.cpp` moves the C++ engine's own soldiers through the same files, with
the engine's own object grid, height maps and ladders. `check/paths` keeps every tenth tick of its answers. With
`engine` the run also makes 330 scenes from fixed random numbers, listed below. Both ways it opens every mesh
gaza_2 uses, and has to refuse a mesh cut in half and notice a scene whose walls are gone. No game file is kept
here.

## Results

Largest difference between Blood and the C++ client code (`DEDICATED=0`), over every tick:

| scene | ticks | walked | largest difference |
| --- | --- | --- | --- |
| flat ground | 399 | 33.80 m | 0 |
| slope | 350 | 43.91 m | 0 |
| wall | 290 | 12.87 m | 0 |
| stairs | 310 | 29.69 m | 0 |
| jump | 266 | 31.74 m | 0 |

Place, speed, facing, pose and ground contact are the same on every tick, to the last bit. So are:

| scenes | how many | soldier ticks |
| --- | --- | --- |
| random walks of 20 seconds, from places all over the map, with every key | 200 | 120,000 |
| falls from 12 to 90 m up | 20 | 8,000 |
| two soldiers meeting, in half of them one that follows the network | 20 | 16,522 |
| crowds of five, one following the network and one far away | 20 | 35,415 |
| ladders from the foot and from the top, a fifth of them leaning | 45 | 27,014 |
| ladders with something in the way, quick looks, jumps on and off | 25 | 16,508 |

All 403 collision meshes gaza_2 uses open; 391 of them have a layer that stops a soldier.

Limits of the comparison:

- The stand-ins in `engine.cpp` and `absent.cpp` replace the game rules, sound and animation.
- The scenes hold no moving object but soldiers. In the game a vehicle can also stop a climber, or take the
  room a soldier needs to get on or off.
- The soldiers carry nothing. The engine files a soldier by a radius that takes in what it carries, so a big
  weapon or kit could change the order in which others meet it.
- No scene with a ladder has a second soldier.
- The stairs' layer for soldiers is a ramp. No mesh with real steps was found among those placed on gaza_2.
- No material in the game is barbed wire, so that branch never ran.
- The line that finds a ladder's foot does not look for a water surface's material.
- The dedicated server calculates with 80-bit numbers and was not compared.

## Not here

Moving objects and vehicles, ropes, parachutes, other players on ladders, damage from falls and crushing,
projectile hits, what a weapon does to movement (recoil, walking while aiming, mouse speed), sitting in a
vehicle, ragdolls.
