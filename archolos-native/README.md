From a new empty directory containing this checkout named OpenGothic on branch archolos/native-2-ru, run
```sh
cp -R OpenGothic/archolos-native/. .
./Archolos.command --build
./tools/check_native.command
./Archolos.command --run
```
Requires Apple Silicon, Xcode with Metal tools, CMake, glslang, Python 3 and a local Russian Archolos 2.0 Steam installation. The launcher applies the two ZenKit patches to the pinned submodule. Keep local game data and saves outside the checkout.
