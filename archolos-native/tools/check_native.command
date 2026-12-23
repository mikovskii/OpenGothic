#!/bin/zsh
set -euo pipefail
cd "${0:A:h}/.."
build="${1:-work/build}"
for test in ru_menu hardcore world_load runtime media subtitles model_tags; do
  extra=()
  if [[ "$test" == runtime ]]; then
    extra=("$build/CMakeFiles/Gothic2Notr.dir/game/game/questlog.cpp.o" -Wl,-dead_strip)
  elif [[ "$test" == media || "$test" == world_load ]]; then
    engine="$build/lib/Tempest/Engine"
    extra=(-isystem OpenGothic/lib/Tempest/Engine/include "$engine/libTempest.a"
           "$engine/thirdparty/minivorbis/libminivorbis.a" -Wl,-dead_strip -framework AppKit -framework CoreVideo)
    if [[ "$test" == world_load ]]; then
      obj="$build/CMakeFiles/Gothic2Notr.dir/game"
      extra+=("$obj/game/compatibility/mem32.cpp.o" "$obj/world/waypoint.cpp.o")
    fi
  fi
  clang++ -O2 -std=c++20 -arch arm64 -Wall -Wextra -Werror -DZKNO_REM=1 -D_ZK_WITH_MMAP=1 \
    -IOpenGothic/game -isystem OpenGothic/lib/ZenKit/include "OpenGothic/tests/archolos_$test.cpp" \
    "${extra[@]}" "$build/lib/ZenKit/libzenkit.a" "$build/lib/ZenKit/vendor/libsquish/libsquish.a" -lz -o "work/check-$test"
done
work/check-model_tags work/native-ru/Data/{KM_Anims.mod,Anims.vdf,Anims_Addon.vdf}
work/check-subtitles work/native-ru/Data/KM_Videos.mod work/native-ru/Data/KM_ScriptsRU.mod
work/check-media work/native-ru/Data/KM_Music.mod
work/check-runtime work/native-ru/Data/KM_ScriptsRU.mod
work/check-ru_menu work/native-ru/Data/KM_ScriptsRU.mod
work/check-hardcore work/native-ru/Data/KM_ScriptsRU.mod
work/check-world_load work/native-ru/Data/KM_Worlds.mod work/native-ru/Data/KM_ScriptsRU.mod work/native-ru/Data/KM_Meshes.mod ARCHOLOS_{MAINLAND,ISLAND,SEWERS,SILVERMINE,ULRYK,VOLFZACKE,ENDGAME}.ZEN
