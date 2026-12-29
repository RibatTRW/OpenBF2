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
| `rules/`, `rules/players/` | the round; players and the lists of them |
| `weapons/` | ammunition: the example of a class with virtual functions |
| `movement/`, `damage/`, `vehicles/`, `camera/`, `recordings/` | to be filled |
| `objects/templates/reader/` | the script lines about templates: `read_trace` makes the templates, their children and components |
| `objects/templates/order/` | the networking descriptions, numbered as the server numbers them; `of` finds a template's |
| `rules/{voices,rounds,commander}/`, `network/*/`, `weapons/*/`, `objects/templates/families/` | to be filled; the first lines of each `state.blood` say with what |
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

A class of its own, such as `Kind.Projectile`, gets its functions from the object core: `init`, `destroy`, `sleep` and the
others ask your folder, and your function calls `base_init` and so on where the C++ calls the class above.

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
- The names and arguments of the functions in `movement/state.blood`. The objects call them; their bodies are to be filled, and
  each keeps its `game.check.note`, which the comparison reads.

May still change:

- `Test` and the searches in `objects/tree.blood`; `seen_radius`, `hit_radius`, `update_grid`, `Spot` and `List`.
- The functions that only the object core calls: `sleep`, `wake`, `renumber`, `take_apart`, `unregister`, `set_cache_id`.
- `damage/state.blood` and `vehicles/state.blood`: one stand-in function each. `game.check`.

## Properties of templates

A part whose objects need a property from the scripts writes a `set(mut w, template, property, words)` in its own folder and
adds one line for it to `objects/templates/reader/families.blood`, which says what the arguments mean. The fields go into a
`game.objects.templates.reader.Table` in the part's `State`. Until then a property is refused and counted in
`w.objects.reader.unknown`; its line changes nothing.

## Check

```
blood test pkg/game                                     # from blood/; needs no game files
BLOOD=<blood tool> checks/parity.py --only objects,ammunition,templates
```

The second one plays the same random scripts on the C++ classes and on this folder. After every step both print each call that
was made and every field, and all lines have to be the same. The C++ side stands in for what is not here yet: physics nodes,
collision meshes and components are tables of functions that print their name. So it shows that they are called, in what order and
with what, not what they do.

A system that is filled in later keeps its `game.check.note` lines, or this check no longer sees the calls to it. When it needs
fields of its own compared, print them in `checks/cpp/objects.cpp` and in `checks/programs/check_objects`.

Not here, although the C++ classes have it: line tests, cullers and portals, latency compensation, bounding boxes, decals,
console output, and everything that only runs on the server.
