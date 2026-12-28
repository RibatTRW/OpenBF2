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
  `look_from_free_camera` and `set_view` call this folder, and `overhead` on `camera.blood` is set by the
  commander's own `set_overhead`; the player's `set_overhead` does not yet call it.
- Target and area object triggerables: `State.triggerables` takes whatever other systems register by trigger id.

## Check

```
blood test pkg/game     # from blood/; needs no game files
```
