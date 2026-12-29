#!/usr/bin/env bash
# Build the C++ comparison harness against the real projectile components and compare it with
# the Blood driver on every scenario. Run from anywhere; $WORK/$OUT are optional.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
blood_root="$(cd "$here/../../../../../.." && pwd)"
repo_root="$(cd "$blood_root/.." && pwd)"
src="$repo_root/Code/BF2"
build="${WORK:-$(mktemp -d)}"
mkdir -p "$build/obj" "$build/out"
blood_bin="${BLOOD:-blood}"

sources=(
  Game/Objects/Projectiles/GenericProjectile.cpp
  Game/Objects/Projectiles/GenericProjectileTemplate.cpp
  Game/Objects/Projectiles/IProjectileObject.cpp
  Game/Objects/Projectiles/CollisionComponents/DefaultCollisionComp.cpp
  Game/Objects/Projectiles/CollisionComponents/StickyCollisionComp.cpp
  Game/Objects/Projectiles/CollisionComponents/ReplenishCollisionComp.cpp
  Game/Objects/Projectiles/CollisionComponents/ResurrectCollisionComp.cpp
  Game/Objects/Projectiles/DetonationComponents/DefaultDetonationComp.cpp
  Game/Objects/Projectiles/DetonationComponents/ReplenishDetonationComp.cpp
  Game/Objects/Projectiles/FollowComponents/DefaultFollowComp.cpp
  Game/Objects/Projectiles/FollowComponents/PreDestinedFollowComp.cpp
  Game/Objects/Projectiles/SeekComponents/FixedTargetComp.cpp
  Game/Objects/Projectiles/SeekComponents/SeekClosestTargetComp.cpp
  Game/Objects/Projectiles/RicochetComponents/DefaultRicochetComp.cpp
  Game/Objects/Projectiles/PenetrateComponents/DefaultPenetrateComp.cpp
  Game/Objects/Projectiles/SoundComponents/DefaultProjectileSoundComp.cpp
  Game/Objects/Base/Bundle.cpp
  Game/Objects/Base/BundleTemplate.cpp
  Game/Objects/Base/SimpleObject.cpp
  Game/Objects/Base/SimpleObjectTemplate.cpp
  Game/Objects/ObjectTemplate.cpp
  Game/Objects/PerClassTemplateBodies.cpp
  Game/Objects/IObject.cpp
  Game/Objects/IObjectComponent.cpp
  Game/Objects/IObjectTemplate.cpp
  Game/Objects/WeaponComp.cpp
  Game/Common/GameEvent.cpp
  Game/GameEvents/StickyProjectileEvent.cpp
  Game/Objects/Game/StickyProjectileManager.cpp
  Scene/Object/Object.cpp
  Scene/Object/ObjectPredicator.cpp
  Scene/Object/ObjectUtil.cpp
  Physics/IPhysicsNode.cpp
  Physics/MaterialManager.cpp
  Math/Mat4.cpp
  Math/Vec3.cpp
  Core/Debug.cpp
  Core/Globals.cpp
  Core/StringUtil.cpp
  Core/System.cpp
  Game/Utility/Vars.cpp
)

cxxflags=(
  -std=gnu++14 -O1 -w -fno-access-control -fno-strict-aliasing -fwrapv
  -fno-devirtualize-speculatively -ffunction-sections -fdata-sections
  -DDEDICATED=0 -DBF2_STATIC_PLUGINS -D_ITERATOR_DEBUG_LEVEL=0
  -fpermissive -fms-extensions -pthread
  -include"$src/Core/PlatformCompat.h" -include"$src/Core/BuildConfig.h"
  -I"$src" -I"$here"
)

objects=()
for rel in "${sources[@]}"; do
  obj="$build/obj/${rel//\//_}.o"
  g++ "${cxxflags[@]}" -c "$src/$rel" -o "$obj"
  objects+=("$obj")
done
g++ "${cxxflags[@]}" -c "$here/check.cpp" -o "$build/obj/check.o"
objects+=("$build/obj/check.o")
g++ -no-pie "${objects[@]}" -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -pthread -o "$build/out/check"

rm -rf "$blood_root/apps/check_parts"
cp -r "$here" "$blood_root/apps/check_parts"
cleanup() { rm -rf "$blood_root/apps/check_parts"; }
trap cleanup EXIT

status=0
for scenario in "$here"/scenarios/*.txt; do
  name="$(basename "$scenario")"
  "$build/out/check" "$scenario" > "$build/out/$name.cpp"
  (cd "$blood_root" && "$blood_bin" run check_parts.main -- "$scenario") > "$build/out/$name.blood"
  if diff -u "$build/out/$name.cpp" "$build/out/$name.blood" > "$build/out/$name.diff"; then
    echo "ok $name"
  else
    echo "DIFF $name"
    cat "$build/out/$name.diff"
    status=1
  fi
done
if [ -n "${OUT:-}" ]; then
  cp "$build"/out/*.cpp "$build"/out/*.blood "$build"/out/*.diff "${OUT:-.}/" 2>/dev/null || true
fi
exit "$status"
