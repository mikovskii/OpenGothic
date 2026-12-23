#!/bin/zsh
set -euo pipefail
cd "${0:A:h}/.."
build="${1:-work/build}"
cmake --build "$build" --config Release --target archolos_native_tests --parallel 4
cd "$build"
ctest -C Release -L '^archolos$' -V
