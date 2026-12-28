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

`run.sh` builds the harness in `$WORK` (or a temporary directory), runs every script in
`scenarios/` through both sides and fails on the first differing line. It expects `$BLOOD` to name
the Blood tool and `Code/BF2` to sit beside `blood/` in the worktree; on the remote runner call it
as `msi-run p2 -- bash blood/pkg/game/weapons/projectiles/parts/check/run.sh`.

Damaged-copy checks: changing one line at a time in `collision.blood`, `detonation.blood`,
`follow.blood`, `seek.blood`, `ricochet.blood` and `penetrate.blood` made the matching scenario
differ for `default_type`, `default_hit`, `sticky_update`, `sticky_stick`, `sticky_absolute`,
`sticky_reset`, `sticky_hit`, `replenish_hit`, `resurrect_hit`, `detonation_update`,
`detonation_activate`, `detonation_set_target`, `detonation_time_left`, `detonation_done`,
`detonation_set_done`, `detonate_apply`, `default_follow_update`, `default_follow_target`,
`default_follow_activate`, `predestined_update`, `predestined_target`, `predestined_activate`,
`fixed_update`, `fixed_set_target`, `closest_update`, `ricochet_apply` and `penetrate_apply`.

Two written bodies are not exercised by these scenarios: `closest_set_target` (the C++ side needs
a real `TargetObject` and its networkable to enter `lockVehicle`) and `detonation_has_update` (the
scene scripts call `updateComponent`, not the `hasUpdate` predicate). The template property reader
and `makeScript` output for these components do not exist in the Blood tree yet, so they have no
call here to compare.
