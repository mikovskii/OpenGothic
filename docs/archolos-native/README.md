# Archolos 2.0 RU на Apple Silicon

Установите Xcode с инструментами Metal, Python 3 и Steam-версию игры с русским текстом и польской озвучкой. Лаунчер читает ресурсы из `~/Library/Application Support/Steam/steamapps/common/TheChroniclesOfMyrtana/`. Для сборки нужны CMake и glslang. Если они отсутствуют, лаунчер попробует установить их через Homebrew.

## Локальная разработка

Основной каталог — `~/Developer/ArcholosNative`, рабочая ветка — `integration/upstream-20261224`. Здесь находятся Git, подмодули, лаунчер, тесты и журналы в `work/logs/stage1/` – `stage6/`. Для сравнения с версией до рефакторинга используйте `git diff 7710c7c8 HEAD`. Для сравнения с версией до обновления upstream используйте `git diff e29778de HEAD`. Каталоги `ArcholosNative-compat` и `work/stage6-integration` для разработки не нужны.

## Первая сборка

Команда ниже получает опубликованную ветку. Локальные коммиты рефакторинга в неё не входят. Для новой установки выберите каталог, в котором ещё нет папки `ArcholosNative`.

```sh
git clone --branch archolos/native-2-ru --recurse-submodules https://github.com/mikovskii/OpenGothic.git ArcholosNative
cd ArcholosNative
```

Из корня проекта выполните команды по очереди.

```sh
./Archolos.command --build
./tools/check_native.command
./Archolos.command --run
```

Сборка создаёт локальную копию игровых ресурсов в `work/native-ru/`, формирует INI и исправляет дату копии архива шрифтов. Затем лаунчер инициализирует закреплённые подмодули, применяет три патча к ZenKit и три к Tempest из `patches/` и собирает Release arm64 с Metal. Бинарник находится в `work/build/opengothic/Gothic2Notr`. После сборки `git status` показывает локальные изменения в `lib/ZenKit` и `lib/Tempest`. Проверить их можно через `git -C lib/ZenKit diff` и `git -C lib/Tempest diff`.

## Приложение macOS

`./tools/make_app.command` собирает движок и `outputs/Archolos.app` (около 32 МБ). С `--no-build` берёт готовую сборку. Приложение можно перенести в `/Applications`, от папки проекта оно не зависит.

- Файлы игры внутрь не входят. При запуске приложение берёт их из папки Steam и держит копии в `~/Library/Application Support/Archolos/Game`. На APFS это клоны, места они почти не занимают. Изменённые в Steam архивы обновляются сами.
- Сохранения, настройки и `log.txt` лежат там же, в `Profile Hardcore` или `Profile`. Профили лаунчера в `work/` отдельные.
- С DLC включён Hardcore. Обычный режим: `defaults write org.archolos.native Hardcore -bool NO`.
- Подпись локальная, без сертификата разработчика. На другом Mac система потребует подтвердить запуск. Нужна macOS не старее той, где собирали.

Иконку рисует `packaging/macos/icon.swift`, картинки игры не используются. Запуск — `packaging/macos/launcher.mm`.

## Запуск и профили

- `./Archolos.command --run` запускает готовый движок. При установленном DLC Hardcore используется `work/session-hardcore/`.
- `env ARCHOLOS_HARDCORE=0 ./Archolos.command --run` запускает обычный режим с профилем `work/session/`.
- `./Archolos.command` сначала обновляет сборку, затем запускает игру.

Git исключает `work/` из истории. Храните резервные копии профилей и сохранений отдельно. Перенос сохранений между профилями не проверен. Не копируйте в них сохранения Steam. После обновления игры подготовьте свежую копию ресурсов, предварительно сохранив прежнюю.

## Проверки

- `./Archolos.command --prepare` готовит и проверяет локальные ресурсы без сборки.
- `python3 -B tools/test_assets.py` запускает тесты разбора скриптов.
- `./Archolos.command --metal` проверяет GPU и компиляцию шейдера.
- `./tools/check_native.command` собирает и запускает девять проверок CTest. Cpu32 и адаптер движка работают на синтетических данных. Для меню, Hardcore, миров, скриптов, медиаресурсов, субтитров и анимаций нужны архивы из `work/native-ru/Data`. Можно передать каталог сборки первым аргументом.
- `python3 tools/check_session.py` анализирует последний игровой журнал из `work/logs/`. Для сравнения передайте пути к журналам одинаковых игровых сцен.

См. [результаты проверок](PROJECT_STATUS.md) и [известные проблемы](KNOWN_ISSUES.md).

### Русские скрипты и Hardcore

`python3 -B tools/check_assets.py` проверяет подготовленные архивы, русское меню и шрифты. После сборки тестов командой `./tools/check_native.command` можно отдельно проверить сценарии меню.

```sh
ctest --test-dir work/build -R '^archolos_(ru_menu|hardcore)$' --output-on-failure
```

[Тест Hardcore](../../tests/archolos_hardcore.cpp) сам переключает оба режима внутри тестового процесса. В обычном режиме проверяет стандартные экраны и прямой переход к подтверждению новой игры. С DLC проверяет выбор сложности и восемь страниц пользовательских настроек. Правила находятся в [модуле Archolos](../../game/game/compatibility/archolos/).

### Отдельная проверка Cpu32 и адаптера на macOS

Из корня проекта с инициализированными подмодулями можно проверить декодер и адаптер без Steam, игровых архивов и запуска окна. Для первой конфигурации требуются те же инструменты сборки, что для движка. Если каталог `work/build` уже настроен для этой версии исходников, начните со второй команды.

```sh
cmake -S . -B work/build -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DTEMPEST_BUILD_METAL=ON -DTEMPEST_BUILD_VULKAN=OFF
cmake --build work/build --target archolos_cpu32 --parallel 4
(cd work/build && ctest -R '^archolos_cpu32$' --output-on-failure)
```

[Тест](../../tests/archolos_cpu32.cpp) запускает одну программу на массиве из восьми байтов и на штатном Mem32. Он сверяет регистры, стек, запись в память и аргументы внешних функций. Отдельно проверяет вложенный вызов, повтор после ошибки, обрезанные инструкции, границы блоков, освобождённый адрес, обработчики памяти и строки ZenGin.

Сценарий корабля по-прежнему ожидает два сообщения о неподдержанных инструкциях и остановку на смещении 3. При исправлении декодера потребуется изменить ожидания и проверить результат исполнения. См. [исходную трассировку](PROJECT_STATUS.md#stage-2) и [результаты изоляции Cpu32](PROJECT_STATUS.md#stage-3).

[Тест адаптера](../../tests/archolos_adapter.cpp) проверяет флаги, WayNet, временные объекты, слоты и собеседника при смене мира с повторным использованием адресов. После той же настройки CMake выполните

```sh
cmake --build work/build --target archolos_adapter --parallel 4
ctest --test-dir work/build -R '^archolos_adapter$' --output-on-failure
```

[Проверка с сохранениями](PROJECT_STATUS.md#stage-4) использует отдельные каталоги и обычный режим Archolos 2.0 RU.

## Просмотр статической геометрии

    swiftc -O World.swift -o World
    ./World --check
    ./World island
    ./World mainland

Допустимы также sewers, silvermine, endgame, ulryk, volfzacke. Используются исходные KM_Worlds.mod только для чтения, SceneKit и Metal. Нет текстур, объектов, персонажей и сценариев. Для просмотра нужен доступ к GPU. Проверены компиляция и проверка семи сеток на локальной установке 2.0.
