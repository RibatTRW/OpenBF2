#!/usr/bin/env bash
# Builds the standalone C++ oracle that drives SwiffPlayer.cpp's F3 natives.
# usage: build_oracle.sh OUT_DIR
set -euo pipefail
OUT=${1:?usage: build_oracle.sh OUT_DIR}
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../../../../../.." && pwd)
mkdir -p "$OUT"
CXX=${CXX:-g++}
FLAGS=(-std=gnu++14 -O0 -w -DNDEBUG -fno-strict-aliasing -fwrapv
  -fno-delete-null-pointer-checks -ffp-contract=off -fpermissive -pthread
  -DDEDICATED=0 -DBF2_IMAGE_SWIFFPLAYER=1 -DBF2_PLATFORM_POSIX -D_LINUX
  -DBF2_LINUX_CLIENT=1 -DBF2_NATIVE_X87=1 -DBF2_STATIC_PLUGINS=1
  -D_ITERATOR_DEBUG_LEVEL=0
  -include "$ROOT/Code/BF2/Core/PlatformCompat.h"
  -include "$ROOT/Code/BF2/Core/BuildConfig.h"
  -I "$ROOT/Code/BF2" -I "$ROOT/Code/BF2/External"
  -I "$ROOT/Code/BF2/External/gameswf"
  -I "$ROOT/Code/BF2/External/gameswf/SwiffPlayer"
  -I "$ROOT/Code/BF2/External/gameswf/base"
  -I "$HERE/cpp")
build() { "$CXX" "${FLAGS[@]}" -c "$1" -o "$OUT/$2"; }
build "$ROOT/Code/BF2/External/gameswf/SwiffPlayer/SwiffPlayer.cpp" SwiffPlayer.raw.o
# The F3 natives include anonymous-namespace functions and statics; the oracle calls them by
# their recorded mangled names, so make those local symbols global before linking.
LOCALS=$(nm "$OUT/SwiffPlayer.raw.o" | awk '$2 == "t" || $2 == "b" || $2 == "r" {
  if ($3 ~ /as_general_getListEntries/ || $3 ~ /^_ZZN4dice3hfe2ui12_GLOBAL__N_1L25as_general_getListEntries/ ||
      $3 == "_ZN4dice3hfe2uiL21g_swiffPlayerInstanceE" ||
      $3 == "_ZZN4dice3hfe2ui31as_playerstats_getFavouriteTimeERKN7gameswf7fn_callEE5kTime") print $3 }')
ARGS=()
for s in $LOCALS; do ARGS+=(--globalize-symbol="$s"); done
objcopy "${ARGS[@]}" "$OUT/SwiffPlayer.raw.o" "$OUT/SwiffPlayer.o"
build "$ROOT/Code/BF2/External/gameswf/gameswf_action.cpp" gameswf_action.o
build "$ROOT/Code/BF2/External/gameswf/gameswf_impl.cpp" gameswf_impl.o
build "$ROOT/Code/BF2/External/gameswf/gameswf_string.cpp" gameswf_string.o
build "$ROOT/Code/BF2/External/gameswf/gameswf_log.cpp" gameswf_log.o
build "$ROOT/Code/BF2/External/gameswf/gameswf_types.cpp" gameswf_types.o
build "$ROOT/Code/BF2/External/base/container.cpp" container.o
build "$ROOT/Code/BF2/External/base/tu_random.cpp" tu_random.o
build "$ROOT/Code/BF2/External/base/tu_timer.cpp" tu_timer.o
build "$ROOT/Code/BF2/External/base/utf8.cpp" utf8.o
build "$ROOT/Code/SwiffPlayerAbi/SwiffMemory.cpp" SwiffMemory.o
build "$ROOT/Code/RendDX9Abi/BfMemory.cpp" BfMemory.o
build "$ROOT/Code/RendDX9Abi/Frontier.cpp" Frontier.o
build "$HERE/cpp/oracle.cpp" oracle.o
"$CXX" -no-pie -pthread -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -Wl,--wrap=time -o "$OUT/oracle" \
  "$OUT/oracle.o" "$OUT/SwiffPlayer.o" "$OUT/gameswf_log.o" "$OUT/SwiffMemory.o" \
  "$OUT/BfMemory.o" "$OUT/gameswf_impl.o" "$OUT/Frontier.o" "$OUT/gameswf_action.o" \
  "$OUT/gameswf_string.o" "$OUT/container.o" "$OUT/gameswf_types.o" "$OUT/tu_random.o" \
  "$OUT/tu_timer.o" "$OUT/utf8.o"
echo "$OUT/oracle"
