# commander: the commander's tools, views and the areas the client triggers itself

Client half only, after the C++ client build (`isServer()` false). State lives in `game.rules.commander.State`.
Nothing here draws, sounds or moves objects: what the client asks for goes into `State.events` (effector calls
and ambient effects started, in order) and `State.marks` (artillery, supply, vehicle drop, UAV and scan marks).
Whatever draws takes them from there.

| File | What it is | C++ it follows |
| --- | --- | --- |
| `state.blood` | the state, its lists and its values; the engine's Lehmer `Random` | Game/Objects/Game/Trigger.h, AmbientEffectArea.h, CommanderToolsManager.h, Core/Random.cpp |
| `trigger.blood` | trigger areas, the manager's three-a-tick scan, the active set, events and time checks | Game/Objects/Game/Trigger.cpp, TriggerManager.cpp |
| `ambient.blood` | ambient effect areas: creation, id counter, effect selection, placement, lifetime, play | Game/Objects/Game/AmbientEffectArea.cpp |
| `tools.blood` | UAV and scan timers and readiness, dropped vehicles, the marks the display shows | Game/Objects/Game/CommanderToolsManager.cpp, ArtilleryHandler::reportFire, SupplyDropManager::reportSupplyDrop |
| `camera.blood` | free and overhead camera, top-down view save and restore, view mode | Game/GameLogic/Player.cpp (client arm) |
| `commander_tests.blood` | tests whose expected values are worked out from the C++ bodies | |

## What is left out

- The server halves: `isServer()` / `isDedicated()` true paths, sending network events, spawning objects.
- The world's spatial grid: `checkTriggerArea` reads `State.present`, the objects the grid would find, set by the
  caller. Whether each object carries a living player and its speed are part of `Present`.
- The camera objects and the renderer settings themselves: `CameraState` keeps the values that the C++ `Player`
  saves and restores and the view-mode requests; applying them is the scene's work.
- `Player.cpp`'s `set_overhead` link into the camera: `players/player.blood`'s `look_top_down`,
  `look_from_free_camera` and `set_view` call this folder, while the player's `set_overhead` waits for the
  join that owns the scene's commander camera; `camera.blood`'s `set_overhead` models the C++ body directly.
- Target and area object triggerables: `State.triggerables` takes whatever other systems register by trigger id.

## Check

```
blood test pkg/game     # from blood/; needs no game files
```

## C++ comparison (`check/`)

`check/compare.py` compiles the real client translation units `Trigger.cpp`, `TriggerManager.cpp`,
`AmbientEffectArea.cpp`, `CommanderToolsManager.cpp`, `Random.cpp` and `ParticleTemplate.cpp` with
`DEDICATED=0` from `Code/BF2` on Linux (g++), links them with `check/oracle.cpp` and generated stubs
for unused engine symbols, and runs `check/oracle.cpp` and the Blood driver (`check/main.blood`,
entry `game.rules.commander.main`) on the same made-up inputs. It compares every output row in order,
then repeats with one broken copy of a Blood function at a time (`MUTATIONS`) and fails if any copy
is not caught. Needs Blood 0.0.25 or later, g++ and python3, and no game files:

```
python3 blood/pkg/game/rules/commander/check/compare.py
```

The oracle covers the engine-independent bodies and the client arms reached with fake effectors:
`TriggerTemplate` clamp, `Trigger::isInArea`, `tryRandomTrigger`, `updateOnEvent`'s minimum-time
gate, `handleTrigger`, `executeTrigger`'s plain and ambient effector calls, source, place, index rule
and stamp, `AmbientEffectArea::handleAmbientMessage` dispatch, `updateOnTime`, `TriggerManager`
add/remove/removeAll, scan cursor across passes and after an add, and the null-source event gate,
`AmbientEffectAreaTemplate` defaults, `AmbientEffectArea` id counter and `removeAll` reset,
`Random::getRaw`/`getNormal`, `CommanderToolState` timers/readiness/UAV-active/deviation,
`CommanderToolsManager::handleEvent`'s refused paths (no toys, no local player, foreign category),
and `Player`'s camera flags and free-camera guard. `isDedicated()` is false in the client arms and is
true only while an `AmbientEffectArea` is constructed, because its dedicated early return avoids the
engine base-template lookups that the stubbed base classes do not provide.
It does not call engine-grid bodies (`checkTriggerArea` with a real grid, `findEffectors`,
`handleEvent` with a real source, `AmbientEffectArea::trigger`/`playEffect`, the camera's
top-down save/restore and `getCommanderCameraForPlayer`'s true arm, or the tools' accepted event
arming), which need the object manager, players or templates; those stay covered by
`commander_tests.blood`.

The module tests are checked against broken copies too: `blood test pkg/game` with one broken copy of
each function at a time must fail at least one test. The log of those breaks is kept with the task's
validation record, outside the repository.
