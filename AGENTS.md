# Archolos Native — контекст для следующего ИИ-агента

Снимок на 26 декабря 2026 года. Общайся с владельцем по-русски. Перед изменениями сверь этот снимок с текущей веткой, файлами и свежим игровым журналом. Приоритет имеют последняя задача пользователя и фактическое состояние проекта.

## С чего продолжить

[Этапы 1–8](docs/archolos-native/ARCHITECTURE_MIGRATION.md) выполнены. Работай только в основном каталоге `~/Developer/ArcholosNative` на `integration/upstream-20261224`. Хуки мода разобраны, [последняя партия](docs/archolos-native/PROJECT_STATUS.md#hooks-8). [Урон](docs/archolos-native/PROJECT_STATUS.md#hooks-2) и [список NPC](docs/archolos-native/PROJECT_STATUS.md#npc-list) и [призванные существа](docs/archolos-native/PROJECT_STATUS.md#summoned) и [квестовые события со сценами](docs/archolos-native/PROJECT_STATUS.md#quest-events) и [бой, предметы, замки, меню](docs/archolos-native/PROJECT_STATUS.md#hooks-3) и [диалоги с выбором и крафт](docs/archolos-native/PROJECT_STATUS.md#hooks-4) и [клавиши мода и колчаны](docs/archolos-native/PROJECT_STATUS.md#hooks-5) и [INIT_GLOBAL при загрузке](docs/archolos-native/PROJECT_STATUS.md#init-on-load) и [мосты с восстановлением здоровья](docs/archolos-native/PROJECT_STATUS.md#morph-vobs) и [броня, жесты и скорость NPC](docs/archolos-native/PROJECT_STATUS.md#npc-fields) и [консоль, итоговые картины и ныряние](docs/archolos-native/PROJECT_STATUS.md#hooks-6) и [инвентарь](docs/archolos-native/PROJECT_STATUS.md#hooks-7) и [меню, журнал, полосы, настройки и сохранения](docs/archolos-native/PROJECT_STATUS.md#hooks-8) сделаны, хуков без реализации в журнале нет. [Геймпад](docs/archolos-native/GAMEPAD.md) сделан, с [панелью быстрых предметов, вибрацией, подсветкой и переназначением кнопок](docs/archolos-native/PROJECT_STATUS.md#gamepad-panel), [плавание и ближний бой на 360°](docs/archolos-native/GAMEPAD.md#плавание-и-ближний-бой) написаны и ждут проверки владельцем, с настоящим устройством [не проверен](docs/archolos-native/KNOWN_ISSUES.md#gamepad). [Приложение](docs/archolos-native/PROJECT_STATUS.md#macos-app) `outputs/Archolos.app` собирает `tools/make_app.command`. [Жесты NPC, остановка флейты и столкновения заклинаний](docs/archolos-native/PROJECT_STATUS.md#npc-gestures) сделаны. [Дождь для скриптов и правки `50a049`, `5d5028`, `74ff78`](docs/archolos-native/PROJECT_STATUS.md#rain) разобраны, [видимый дождь со звуком](docs/archolos-native/PROJECT_STATUS.md#rain-view) сделан, [молнии и гром](docs/archolos-native/PROJECT_STATUS.md#lightning) сделаны. [Инвентарь для геймпада](docs/archolos-native/PROJECT_STATUS.md#modern-inventory) сделан. [Субтитры и пропуск реплик вне диалога](docs/archolos-native/PROJECT_STATUS.md#scene-speech) и [жесты в разговорах втроём](docs/archolos-native/PROJECT_STATUS.md#trialogue) сделаны. [Мимика](docs/archolos-native/PROJECT_STATUS.md#face-anims) и [моргание](docs/archolos-native/PROJECT_STATUS.md#blink) сделаны. [Отложенные вызовы `CALL SI` и `CALL IS`](docs/archolos-native/PROJECT_STATUS.md#queued-calls) сделаны. [Исправления форка 9, 29, 33 и 39](docs/archolos-native/PROJECT_STATUS.md#fork-fixes) проверены на 2.0. [Телекинез, `Wld_RemoveItem` и записи анимаций](docs/archolos-native/PROJECT_STATUS.md#telekinesis) сделаны. [Сбой внешних функций при уроне без нападавшего](docs/archolos-native/PROJECT_STATUS.md#failed-external) исправлен. [Часы и дождь в скриптах](docs/archolos-native/PROJECT_STATUS.md#clock) сверены с оригиналом. [Проверка сцен](docs/archolos-native/PROJECT_STATUS.md#scene-check) закончена: запущены все 203, до конца дошли 164, исправлено пять ошибок, [остальное](docs/archolos-native/KNOWN_ISSUES.md#scene-check) проверяется обычной игрой. [Сохранения и переходы между мирами](docs/archolos-native/PROJECT_STATUS.md#save-check) проверены. [Текст на Retina](docs/archolos-native/PROJECT_STATUS.md#retina-text) сделан чётким. [FPS измерен](docs/archolos-native/PROJECT_STATUS.md#fps): [отрисовка ускорена](docs/archolos-native/PROJECT_STATUS.md#draw-culling), днём стало 80–118 вместо 50–59 на M4 Pro. [Рывки при загрузке моделей убраны, пауза при скачке времени сокращена](docs/archolos-native/PROJECT_STATUS.md#hitches). [Групповая отрисовка и лучи](docs/archolos-native/PROJECT_STATUS.md#ray-tracing) ускорены и работают с `-bl 1 -rt 1`, [свет огней считается в половинном размере](docs/archolos-native/PROJECT_STATUS.md#half-res-lights), групповая отрисовка включена по умолчанию, лучи включает [пункт в настройках видео](docs/archolos-native/PROJECT_STATUS.md#ray-tracing-option). [Затенение и сглаживание](docs/archolos-native/PROJECT_STATUS.md#ambient-occlusion) исправлены, включены по умолчанию и есть в меню. [Камера в разговорах и у плиты, NPC у стен](docs/archolos-native/PROJECT_STATUS.md#talk-camera) исправлены. [Чтение документов из инвентаря и подсказки для L1](docs/archolos-native/PROJECT_STATUS.md#read-documents) сделаны. [Удержание кнопок геймпада и ✕ с оружием](docs/archolos-native/PROJECT_STATUS.md#gamepad-hold) сделаны. [Движения сидящих NPC и ограничение 60 FPS](docs/archolos-native/PROJECT_STATUS.md#sit-anims) сделаны, для замеров FPS ставь `zMaxFps=0` в `[ENGINE]`. [Hardcore и бой противников](docs/archolos-native/PROJECT_STATUS.md#hardcore-ai) проверены, удары зверей и реакция боссов на попадания исправлены. [Обучение и прокачка](docs/archolos-native/PROJECT_STATUS.md#skills) проверены. Дальше замер бега по миру, затем этап 9. Контрольный журнал — `work/logs/stage6/font-smoke/run.log`. [Этап 8](docs/archolos-native/PROJECT_STATUS.md#stage-8) и [ограничения](docs/archolos-native/KNOWN_ISSUES.md#stage-8). При другой задаче следуй запросу пользователя.

Цель — полное прохождение The Chronicles of Myrtana: Archolos 2.0 Mod of the Decade Edition с русской локализацией на Apple Silicon. Движок OpenGothic, C++, ARM64, Metal. Без Wine, CrossOver, Rosetta, DXVK и DXMT. Цель 60+ FPS днём достигнута в проверенных местах. В дальнейшем нужны Retina, полноэкранный режим, DualSense и упаковка в приложение macOS. World.swift остаётся диагностическим просмотрщиком геометрии.

## Репозиторий

- Ветка `refactor/compat-core` сохранена на `e29778de`. Каталоги `work/stage6-integration` и `../ArcholosNative-compat` оставлены для сравнения на `aa94f40f` и `7710c7c8`. Не дублируй там правки. Сравнить код можно через `git diff e29778de HEAD`.
- Базовая ревизия Lu2cz/OpenGothic — `67293f4d` из `archolos/performance-v092`. Результаты для 1.2.11 нельзя переносить на 2.0 без проверки. [Прежние правила проекта](docs/archolos/project-instructions.md) и [окружение](docs/archolos/environment.md) описывают исходный форк 1.2.11.
- Прочти [инструкции по запуску](docs/archolos-native/README.md), [статус](docs/archolos-native/PROJECT_STATUS.md) и [проблемы](docs/archolos-native/KNOWN_ISSUES.md). Проверь ветку и адреса репозиториев. Не публикуй новые коммиты, PR и сообщения без согласия владельца.
- Если есть локальный файл `work/archolos-notes.md`, сверь его с текущей задачей и последним игровым журналом.

## Безопасность данных и сборка

Steam читаем только из `~/Library/Application Support/Steam/steamapps/common/TheChroniclesOfMyrtana/`. Лаунчер готовит `work/native-ru/`, использует отдельные профили `work/session/` и `work/session-hardcore/`. При наличии DLC Hardcore включён по умолчанию. Не удаляй и не заменяй сохранения. Для экспериментов используй отдельные слоты или копии профиля. Не коммить ресурсы, сохранения, логи, бинарники и персональные данные.

Команды для Fish из корня проекта. Встроенные скрипты запускай напрямую по их shebang. После переноса требуется новая сборка из-за абсолютных путей CMake.

```fish
git status -sb
git remote -v
git submodule status --recursive
git -C lib/ZenKit diff --stat
git -C lib/Tempest diff --stat
./Archolos.command --build
./tools/check_native.command
./Archolos.command --run
python3 tools/check_session.py
```

Проверяй код возврата каждого шага. Для диагностики Metal есть `./Archolos.command --metal`. Для обычного профиля используй `env ARCHOLOS_HARDCORE=0 ./Archolos.command --run`. Сравнивай одинаковые профили и игровые действия. При отсутствии устройства Metal в среде агента отдельно отметь, что визуальный тест не выполнен.

Лаунчер собирает Release arm64 с Metal без Vulkan, проверяет архитектуру и зависимости `work/build/opengothic/Gothic2Notr`. Параметры запуска — `-g <абсолютный путь к work/native-ru> -game:TheChroniclesOfMyrtana.ini -window`. Текущие параметры старта — `ARCHOLOS_MAINLAND.ZEN`, `PC_HERO`.

Сохраняй закреплённые версии Tempest и ZenKit. Не используй `submodule update --remote`. Лаунчер применяет к `lib/ZenKit` четыре патча `patches/zenkit-*.patch`, к `lib/Tempest` — четыре патча `patches/tempest-*.patch`. Оба подмодуля после сборки отмечены как изменённые. Сверь diff до правок. Не сбрасывай чужие изменения. Изменения зависимости оформляй воспроизводимым патчем и тестом в движке.

## Проверка

Пользователь подтвердил старт на корабле, управление и разговоры с NPC. Полное прохождение, сохранения и переходы между мирами требуют дальнейшей проверки. Для ошибок Cpu32 смотри `common/game/compatibility/` и тесты `tests/archolos_*.cpp`.

## Завершение задачи

Сравни один и тот же сценарий до и после. Не скрывай ошибки заглушками. Ноль предупреждений не доказывает правильное поведение. При падении сохрани журнал и стек LLDB. Обнови PROJECT_STATUS.md и KNOWN_ISSUES.md в docs/archolos-native/, укажи проверенную ревизию, профиль, команды, результаты и непроверенные пункты. Делай небольшие локальные коммиты в текущей ветке. Обновляй в этом файле ближайшую задачу и важные изменения контекста.
