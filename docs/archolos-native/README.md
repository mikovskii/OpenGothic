# Archolos 2.0 RU на Apple Silicon

Установите Xcode с инструментами Metal, Python 3 и Steam-версию игры с русским текстом и польской озвучкой. Лаунчер читает ресурсы из `~/Library/Application Support/Steam/steamapps/common/TheChroniclesOfMyrtana/`. Для сборки нужны CMake и glslang. Если они отсутствуют, лаунчер попробует установить их через Homebrew.

## Первая сборка

При новой установке выберите каталог, в котором ещё нет папки `ArcholosNative`.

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

Сборка создаёт локальную копию игровых ресурсов в `work/native-ru/`, формирует INI и исправляет дату копии архива шрифтов. Затем лаунчер инициализирует закреплённые подмодули, применяет два патча из `patches/` к ZenKit и собирает Release arm64 с Metal. Бинарник находится в `work/build/opengothic/Gothic2Notr`. После сборки `git status` показывает локальные изменения в `lib/ZenKit`. Проверить их можно через `git -C lib/ZenKit diff`.

## Запуск и профили

- `./Archolos.command --run` запускает готовый движок. При установленном DLC Hardcore используется `work/session-hardcore/`.
- `env ARCHOLOS_HARDCORE=0 ./Archolos.command --run` запускает обычный режим с профилем `work/session/`.
- `./Archolos.command` сначала обновляет сборку, затем запускает игру.

Git исключает `work/` из истории. Храните резервные копии профилей и сохранений отдельно. Перенос сохранений между профилями не проверен. Не копируйте в них сохранения Steam. После обновления игры подготовьте свежую копию ресурсов, предварительно сохранив прежнюю.

## Проверки

- `./Archolos.command --prepare` готовит и проверяет локальные ресурсы без сборки.
- `python3 -B tools/test_assets.py` запускает тесты разбора скриптов.
- `./Archolos.command --metal` проверяет GPU и компиляцию шейдера.
- `./tools/check_native.command` проверяет меню, Hardcore, миры, скрипты, медиаресурсы, субтитры и анимации после сборки.
- `python3 tools/check_session.py` анализирует последний игровой журнал из `work/logs/`. Для сравнения передайте пути к журналам одинаковых игровых сцен.

См. [результаты проверок](PROJECT_STATUS.md) и [известные проблемы](KNOWN_ISSUES.md).

## Просмотр статической геометрии

    swiftc -O World.swift -o World
    ./World --check
    ./World island
    ./World mainland

Допустимы также sewers, silvermine, endgame, ulryk, volfzacke. Используются исходные KM_Worlds.mod только для чтения, SceneKit и Metal. Нет текстур, объектов, персонажей и сценариев. Для просмотра нужен доступ к GPU. Проверены компиляция и проверка семи сеток на локальной установке 2.0.
