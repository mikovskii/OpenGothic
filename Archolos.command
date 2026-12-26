#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
root=$PWD
export PATH="/opt/homebrew/bin:/usr/local/bin:$PATH"
sourceGame="$HOME/Library/Application Support/Steam/steamapps/common/TheChroniclesOfMyrtana"
game="$root/work/native-ru"
mkdir -p "$game"/{Data,System,_work/Data/Scripts/_compiled,_work/Data/Scripts/Content/Cutscene} work/session
mkdir -p work/logs
log="$root/work/logs/$(date +%Y%m%d-%H%M%S)-$$.log"
exec > >(tee "$log") 2>&1
echo "Журнал $log"
if [[ "${1:-}" == --metal ]]; then
  xcrun clang++ -arch arm64 -std=c++17 -fmodules-cache-path=work/cache -fobjc-arc -framework Foundation -framework Metal tools/metal_probe.mm -o work/metal_probe
  file work/metal_probe
  work/metal_probe
  exit 0
fi
session="$root/work/session"
export OPENGOTHIC_ARCHOLOS_HARDCORE=0
if [[ -s "$sourceGame/Data/KM_Patches_Hardcore.mod" && "${ARCHOLOS_HARDCORE:-1}" == 1 ]]; then
  export OPENGOTHIC_ARCHOLOS_HARDCORE=1
  session="$root/work/session-hardcore"
fi
mkdir -p "$session"
echo "Hardcore=$OPENGOTHIC_ARCHOLOS_HARDCORE, профиль $session"
mods=()
for f in "$sourceGame"/Data/*.{vdf,mod}; do
  case ${f:t} in
    Union.vdf|GD3D11*|KM_Plugins*|KM_Patches*|KM_Gamepad*) continue ;;
  esac
  [[ -f "$game/Data/${f:t}" ]] || cp -cp "$f" "$game/Data/"
  if [[ "$f" == *.mod ]]; then mods+=("${f:t}"); fi
done
for f in KM_ScriptsRU.mod KM_Scripts.mod KM_Worlds.mod; do
  [[ -s "$game/Data/$f" ]] || { echo "Missing $f"; exit 1; }
done
cat > "$game/System/TheChroniclesOfMyrtana.ini" <<INI
[INFO]
Title=Archolos 2.0 RU (native test)
[FILES]
VDF=${(j:  :)mods}
Game=Gothic
OutputUnits=OU
[SETTINGS]
World=ARCHOLOS_MAINLAND.ZEN
Player=PC_HERO
INI
echo "Готовы архивы MOD: ${#mods}"
python3 tools/prepare_fonts.py
python3 tools/check_assets.py "$game"
[[ "${1:-}" != --prepare ]] || exit 0
if [[ "${1:-}" != --run ]]; then
  git submodule update --init --recursive
  for patchFile in "$root"/patches/zenkit-{binary-header,model-tag,archolos-fork,external-failure}.patch; do
    if ! git -C lib/ZenKit apply --reverse --check "$patchFile" 2>/dev/null; then
      git -C lib/ZenKit apply "$patchFile"
    fi
  done
  for patchFile in "$root"/patches/tempest-{profile,keys,gamepad,upload}.patch; do
    if ! git -C lib/Tempest apply --reverse --check "$patchFile" 2>/dev/null; then
      git -C lib/Tempest apply "$patchFile"
    fi
  done
  git log -5 --oneline
  git submodule status --recursive
  if ! command -v cmake >/dev/null; then brew install cmake; fi
  if ! command -v glslangValidator >/dev/null; then brew install glslang; fi
  cmake -S . -B work/build -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DTEMPEST_BUILD_METAL=ON -DTEMPEST_BUILD_VULKAN=OFF
  cmake --build work/build --target Gothic2Notr --parallel 4
fi
binary="$root/work/build/opengothic/Gothic2Notr"
file "$binary"
lipo -verify_arch arm64 "$binary"
otool -L "$binary"
[[ "${1:-}" != --build ]] || exit 0
cd "$session"
"$binary" -g "$game" -game:TheChroniclesOfMyrtana.ini -window -rt 0 -gi 0 -bl 0
