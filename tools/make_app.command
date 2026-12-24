#!/bin/zsh
# Builds outputs/Archolos.app. Game files are not included, the application takes them from Steam.
set -euo pipefail
cd "${0:A:h}/.."
root=$PWD
[[ "${1:-}" == --no-build ]] || ./Archolos.command --build
engine="$root/work/build/opengothic/Gothic2Notr"
[[ -x "$engine" ]] || { echo "Нет сборки движка, запустите без --no-build"; exit 1; }
minos=$(vtool -show-build "$engine" | awk '/minos/ {print $2; exit}')

tmp=$(mktemp -d "$root/work/app.XXXXXX")
trap 'rm -rf "$tmp"' EXIT
icon="$tmp/Archolos.icon"
app="$tmp/Archolos.app"
mkdir -p "$icon/Assets" "$app/Contents/MacOS" "$app/Contents/Resources" outputs

xcrun swift packaging/macos/icon.swift "$icon/Assets"
cp packaging/macos/icon.json "$icon/icon.json"
xcrun actool "$icon" --compile "$app/Contents/Resources" --platform macosx --minimum-deployment-target "$minos" \
  --app-icon Archolos --output-partial-info-plist "$tmp/icon.plist" --errors --warnings > "$tmp/actool.log" || { cat "$tmp/actool.log"; exit 1; }
[[ -s "$app/Contents/Resources/Assets.car" && -s "$app/Contents/Resources/Archolos.icns" ]] || { cat "$tmp/actool.log"; exit 1; }

xcrun clang++ -arch arm64 -mmacosx-version-min="$minos" -std=c++20 -O2 -Wall -Wextra -fobjc-arc -framework AppKit \
  packaging/macos/launcher.mm -o "$app/Contents/MacOS/Archolos"
cp "$engine" "$app/Contents/MacOS/ArcholosEngine"
cp packaging/macos/Info.plist "$app/Contents/Info.plist"
cp LICENSE "$app/Contents/Resources/"
plutil -replace LSMinimumSystemVersion -string "$minos" "$app/Contents/Info.plist"
plutil -replace CFBundleVersion -string "$(git rev-list --count HEAD)" "$app/Contents/Info.plist"

# Local signature, without a developer certificate
codesign --force --sign - "$app/Contents/MacOS/ArcholosEngine"
codesign --force --sign - "$app"
codesign --verify --deep --strict "$app"

rm -rf outputs/Archolos.app
mv "$app" outputs/
echo "Готово: $root/outputs/Archolos.app"
