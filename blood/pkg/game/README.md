# game: everything the client knows about the running game

One value, `game.World`, holds it all: a field per system, each with its own folder and its own `State`. There are no
globals. A function that changes something takes `mut w: game.World` and the ids of what it is about, and calls the
others in the order the C++ client does. It follows the client build only; what the server decides is not here.

| Folder | Holds |
| --- | --- |
| `world.blood`, `matrix.blood` | `World`; places and turns in the engine's order |
| `events.blood` | what happened, who hears it and when |
| `objects/` | templates, objects, parents and children, ticks, deleting, the pool |
| `network/` | the look-up from the server's id to the object |
| `network/ghosts/`, `network/soldier/`, `network/simple/` | what the server says of objects between events, and the guess between two messages; see `network/ghosts/README.md` |
| `rules/`, `rules/players/` | the round; players, what a player does, the server's updates (`update.blood`) and events (`events.blood`) |
| `rules/players/squads/` | the teams' squads, their orders and commanders |
| `rules/players/teams/` | each team's tickets and rounds won, and who won the round |
| `weapons/` | ammunition: the example of a class with virtual functions |
| `movement/`, `damage/`, `vehicles/`, `camera/`, `recordings/` | to be filled |
| `rules/{voices,rounds,commander}/`, `network/*/`, `weapons/*/`, `objects/templates/` | to be filled; the first lines of each `state.blood` say with what |
| `check.blood` | what the comparison with the C++ looks at; off in play |

## Shapes

- **Ids.** `ObjectId`, `PlayerId` and `GunId` are a place in a list and a generation. Once the thing is deleted its id finds
  nothing, also after the place is used again. Ask `is_there(w, id)`; `get` stops the program for a deleted one.
- **A base class with subclasses** is one struct with the base's fields and an enum with a case for each subclass, which
  holds the fields only that one has (`objects/state.blood`: `Object`, `Kind`; `weapons/ammo.blood`: `Ammo`, `Kind`).
- **A virtual function** is one function that matches on the enum. No `_ =>`, so the compiler names every function that has
  to answer for a new case.
- **A component** is a case of `game.objects.What`, put on an object with `set_part`.
- **A listener** is a case of `game.events.Listener`, answered in `tell`.
- **A list being walked** while a call may change it: `next_in(list, number)`, chosen before the call.
- Sums that wrap around in C++ say `@overflow(wrap)`. Faults of the shipped game stay, with a comment.

## Adding to it

Write in your own folder. Put fields in its `State`, with their first value in `State.new`: the folder above it, `World` and
`package.blood` already know every folder. What an object of yours needs beyond `Object` goes into your `State` too, with the
object's id beside it.

A class of its own, such as `Kind.Projectile` or `Kind.FireArm`, gets its functions from the object core: `init`, `destroy`,
`sleep` and the others ask your folder, and your function calls `base_init` and so on where the C++ calls the class above.

A case of `Kind`, `Class`, `What`, `Listener` or `About`, a field in `Template` and a `Dep` are for one person to add, so that
two parts never change `objects/state.blood`, `events.blood` or `package.blood` at the same time.

```
let w = game.World.new()
let crate = game.objects.add_template(mut w, game.objects.Template { name: "crate", number: 1, class: .Simple, kind: .Simple })
let id = game.objects.create(mut w, crate, 0, .None)
game.objects.update_objects(mut w, 0.033, 0)
```

## What others can build on

Settled:

- `World` and its fields, `State.new`, `Vec3`, `Mat4` and its functions.
- `ObjectId`, `WeakId`, `PlayerId`, `GunId`; `is_there`, `get`, `at`, `number_of`, `weak`, `find_weak`.
- `Object`, `Template`, `Entry`, `Class`, `Kind`, `Part`, `What` and the flags: fields and cases are added, not renamed.
- Objects: `add_template`, `find_template`, `add_entry`, `create`, `destroy`, `destroy_object`, `add_child`, `remove_child`, `placement`,
  `position`, `way_back`, `placement_within` and their `set_` twins, `update_flags`, `root_of`, `set_part`, `part_of`, `set_node`,
  `set_response`, `set_mesh`, `set_net`, `handle_message`, `post_message`, `update_objects`, `update_frames`, `find_name`, `find`.
- Events: `listen`, `stop_listening`, `post`, `post_next`, `update`, `forget`. Network: `object_of`, `add_object`, `remove`.
- Players: `Player`, `Score`, `make`, `create`, `add`, `remove`, `delete`, `rename`, `from_number`, `from_name`, `in_team`, `in_squad`.
  `alive` means that the place in the list is used; whether the soldier lives is `living`.
- From the server to players: `FromServer` and `hear` for events, `Bits`, `Update`, `read_update` and `follow` for each tick's update.
  `teams.follow` for the update of the scores, `teams.score` to read them, `teams.set_result` when a round ends.
  To the server: `ToServer` values in `players.outbox`, which whoever sends them empties.
- `players.time`, `players.clock`, `Player.vehicle` and `Player.soldier` are set from outside, before `update_all`;
  `players.night_vision_works` when a map is loaded, as the renderer is told; `players.playing_demo` by the recordings.
  Whoever fires for the other players asks `take_firing` and `take_reload` once a tick. The map clears `Player.from_above`
  while it shows itself instead of the commander's picture.
- The names and arguments of the functions in `movement/state.blood`. The objects call them; their bodies are to be filled, and
  each keeps its `game.check.note`, which the comparison reads.

May still change:

- `Test` and the searches in `objects/tree.blood`; `seen_radius`, `hit_radius`, `update_grid`, `Spot` and `List`.
- The functions that only the object core calls: `sleep`, `wake`, `renumber`, `take_apart`, `unregister`, `set_cache_id`.
- The functions at the end of `rules/players/player.blood`, which other systems fill. Their names and arguments stay.
- `damage/state.blood` and `vehicles/state.blood`: one stand-in function each. `game.check`.

## Check

```
blood test pkg/game                                     # from blood/; needs no game files
BLOOD=<blood tool> checks/parity.py --only objects,ammunition
```

The second one plays the same random scripts on the C++ classes and on this folder. After every step both print each call that
was made and every field, and all lines have to be the same. The C++ side stands in for what is not here yet: physics nodes,
collision meshes and components are tables of functions that print their name. So it shows that they are called, in what order and
with what, not what they do. What firearms and projectiles do differently from a bundle is compared by the parts that fill them.

A system that is filled in later keeps its `game.check.note` lines, or this check no longer sees the calls to it. When it needs
fields of its own compared, print them in `checks/cpp/objects.cpp` and in `checks/programs/check_objects`.

Not here, although the C++ classes have it: line tests, cullers and portals, latency compensation, bounding boxes, decals,
console output, and everything that only runs on the server. Two gaps that a later part has to close:

- A child whose template names a part of its parent's collision mesh (`collision_part`) does not get that part as its mesh. The
  C++ does this at the end of `Bundle::init`.
- When the server gives an id that another object still has, `game.network.add_object` gives 0 and goes on. The C++ reports an
  error that ends the game.
