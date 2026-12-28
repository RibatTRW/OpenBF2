# Projectile parts comparison harness

`check.cpp` drives the C++ projectile component classes directly on a real `GenericProjectile`
and prints their state after every scripted call. `check_parts.blood` drives the Blood
`game.weapons.projectiles.parts` operations with the same script and prints the same line format.
`scenarios/` holds the scripts used for both sides.

## Running

Copy the package under `blood/apps/check_parts` and run the Blood driver on a scenario:

```
cp -r blood/pkg/game/weapons/projectiles/parts/check blood/apps/check_parts
blood run check_parts.main -- parts/check/scenarios/collision.txt
```

Build `check.cpp` together with the C++ sources it calls:

- `Game/Objects/Projectiles/GenericProjectile.cpp`, `GenericProjectileTemplate.cpp`,
  `IProjectileObject.cpp`, every `CollisionComponents/*.cpp`, `DetonationComponents/*.cpp`,
  `FollowComponents/*.cpp`, `SeekComponents/*.cpp`, `RicochetComponents/*.cpp`,
  `PenetrateComponents/*.cpp`, `SoundComponents/*.cpp`
- `Game/Objects/Base/Bundle.cpp`, `SimpleObject.cpp`, `SimpleObjectTemplate.cpp`,
  `Game/Objects/ObjectTemplate.cpp`, `PerClassTemplateBodies.cpp`, `Game/Objects/IObject.cpp`,
  `IObjectComponent.cpp`, `IObjectTemplate.cpp`, `WeaponComp.cpp`
- `Game/Common/GameEvent.cpp`, `Game/GameEvents/StickyProjectileEvent.cpp`,
  `Game/Objects/Game/StickyProjectileManager.cpp`, `Game/Objects/ObjectPredicator.cpp`
- `Physics/IPhysicsNode.cpp`, `Physics/MaterialManager.cpp`, `Math/Mat4.cpp`, `Math/Vec3.cpp`,
  `Core/System.cpp`, `Core/Globals.cpp`, `Core/Debug.cpp`, `Core/StringUtil.cpp`,
  `Scene/Object/Object.cpp`, `Scene/Object/ObjectUtil.cpp`, `Game/Utility/Vars.cpp`

Use the Blood checks C++ flags plus `-fno-access-control -fpermissive -fms-extensions` (the
harness reads private members and compiles without MSVC). Link the objects with
`-Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -pthread`; the fake tables in `check.cpp`
stand in for the object, physics and material managers and for `gameLogic`.

## Scenarios and damage checks

`collision.txt`, `detonation.txt`, `follow_seek.txt` and `ricochet_penetrate.txt` were run on both
sides with zero differing lines. Perturbing one body at a time in the Blood implementation (and
restoring it afterwards) made the matching scenario differ, so each compared arm is sensitive to
the component it covers.
