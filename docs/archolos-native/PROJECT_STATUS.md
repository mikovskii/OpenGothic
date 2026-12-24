# Archolos Native • 24 декабря 2026

## Рабочая ветка после этапа 6

24 декабря 2026 года по решению владельца продолжили разработку в `~/Developer/ArcholosNative` на `integration/upstream-20261224`. Проверенная ревизия — `aa94f40f`. Ветка `refactor/compat-core` сохранена на `e29778de`, её сборка — в `work/build-refactor-e29778de/`. Каталог `work/stage6-integration` оставлен для сравнения на `aa94f40f` с отсоединённым HEAD. Прежние команды сравнения двух каталогов ниже описывают состояние до переключения.

После `git submodule sync --recursive` и `git submodule update --init --recursive` сверили изменения Tempest и ZenKit с контрольным каталогом. Патчи совпали побайтно. Чистая сборка CMake Release arm64 с Metal в `work/build/`, `./Archolos.command --build` и `./tools/check_native.command` прошли, 9/9 тестов. SHA-256 Gothic2Notr — `cbe1835db8d54c28ab488d1eaccce6a0e9ec4addf3c222d610d723c05e04c698`. Журналы сборки — `work/logs/integration-main/`.

Отдельный профиль Hardcore, сложность 2, запуск `zsh work/logs/stage6/smoke.sh main`. С контрольным `fixed` совпали 175/175 строк по `python3 work/logs/integration-main/compare.py main` и полный отчёт `python3 tools/check_session.py work/logs/stage6/main/run.log`. HERO = PC_HERO, версия 102, разговор с NPC 86192 завершён. Пользовательские сохранения и переходы между мирами не проверяли. Следующий этап — 7.

<a id="hooks-1"></a>
## Хуки, партия 1

24 декабря 2026 года, поверх `ac0996ab` с незакоммиченными правками меню. Разобраны оставшиеся 109 регистраций HookEngineI. Список исполняемых и покрытых хуков — `common/game/compatibility/archolos/hooks.h`. Всё, чего в нём нет, по-прежнему пишется в журнал.

Теперь исполняются:

| Хук | Что меняется в игре |
|---|---|
| OCNPCINVENTORY__INSERT_HOOK | Вызывается B_ONITEMTAKEN, когда герой получает предмет. От неё зависят шаги Q205, Q402, Q504, Q603, QM303, SQ118, SQ302, SQ424 и другие |
| OCNPC__CHANGEATTRIBUTE_HOOK | NPC с флагом NPC_FLAG_IMPORTANT при смертельном уроне остаются с 1 HP. В новой игре таких 227 |
| OCNPC__OPENDEADNPC_HOOK | Тела, помеченные скриптом как необыскиваемые, нельзя обыскать |
| CREATEFALLDAMAGE_HOOK | Работают зелье и пояс против урона от падения, повторный урон от одного падения не начисляется |
| BREAKLOCKPICKCHANCE_HOOK (2) | Диапазон броска для отмычки 200, с кольцом вора 100, с комплектом 50. Раньше всегда было 100, поэтому без кольца отмычки ломались реже, чем задумано |

- Обработчики предметов могут менять инвентарь героя, поэтому выполняются в ближайшем кадре после операции, а не внутри неё.
- Ещё 13 регистраций убраны из журнала, потому что их эффект уже есть: движок вызывает функцию по имени, тот же результат даёт другой хук или функция мода пуста. Причина для каждой указана в `hooks.h`.
- После загрузки сохранения хуки восстанавливаются по той же таблице.

Временный код в игре проверил все пять событий в новой игре Hardcore (`hooks1-tmp`, `hooks1-tmp2`) и в копии сохранения `stage4/old-city` в обычном режиме (`hooks1-load-tmp`). Например, пакет QM303 после получения обработан, флаг QM303_GOTPACKET_01 установлен.

Контрольный запуск без временного кода: `hooks1` (Hardcore) и `hooks1-load` (загрузка) завершились, отчёт check_session.py совпал с этапом 8. Записей HookEngineI 90 вместо 109. `./tools/check_native.command` — 13/13. SHA-256 Gothic2Notr — `d871e98701c2f1ee414ee12a47e7125da81e9e4f9f843153c75268ba55e0cb02`.

Осталось 90 регистраций:

| Группа | Число | Что в ней |
|---|---:|---|
| Бой, следующая партия | 7 | урон, бонусы оружия и головоломки MG101–MG103, которые срабатывают от попадания заклинания |
| Смерть, экипировка, предметы | 8 | нужны нативные DropAllInHand и EquipWeapon |
| Диалоги с выбором и крафт | 9 | крестики-нолики, парикмахер, обустройство дома, головоломка воина Вольфцаке |
| Замки и торговля | 6 | проверка отмычек, заклинание взлома, продажа важных предметов |
| Катсцены и разрешение меню | 8 | сравнить с нативной обработкой сцен |
| Категории инвентаря | 27 | интерфейс, у движка свой инвентарь |
| Меню, журнал, полосы состояния | 21 | интерфейс, у движка свои меню и сохранения |
| Остальное | 4 | консоль, режим разработчика, плавание |

<a id="stage-8"></a>
## Этап 8. Хук описания предмета и VirtualProtect

24 декабря 2026 года, поверх `af502c5d` с незакоммиченными правками меню.

Скрипты регистрируют 112 функций через HookEngineI. Для первого сценария выбраны три хука INIT_CUSTOMITEMDESCRIPTION: OCITEM__GETDESCRIPTION_HOOK (0x7120e0), OCITEM__INITBYSCRIPT_HOOK (0x711d8f) и OCNPC__PUTININV_HOOK (0x749393). Все три вызывают функцию DESCP_* из поля C_ITEM.MAGIC, которая обновляет текст и числа предмета под героя. Движок этого не делал, поэтому описания были неполными или устаревшими.

- Реестр `common/game/compatibility/scripthooks.h` хранит функции по адресам. Повторная регистрация не добавляет второй вызов, как EVENTPTR_ADDONCEI в LeGo.
- При показе описания в инвентаре движок исполняет исходный хук GetDescription. ECX указывает на предмет, после вызова прежние ECX и ITEM восстанавливаются. Возвращаемого значения у хука нет.
- InitByScript и PutInInv не исполняются. Они делают то же обновление, а поля CHANGE_ATR и CHANGE_VALUE в скриптах никто не читает. Оба хука остаются в журнале как нереализованные.
- Хуки смены мира 0x6c7290 и 0x6c7acb движок уже вызывал в GameSession, поэтому из журнала они убраны.
- После загрузки сохранения INIT_GAMESTART не запускается: в снимке уже установлен `_MOD_INIT`. Теперь движок после загрузки повторно вызывает INIT_CUSTOMITEMDESCRIPTION. Формат сохранений не изменился.
- Соглашения stdcall, thiscall и cdecl проверяет `archolos_cpu32`.
- Все 30 пропущенных вызовов через GetProcAddress относились к VirtualProtect. Для выделенной памяти он возвращает 1, для невыделенной — 0 и пишет адрес в журнал. GameServices_* только ищутся, сами функции достижений уже выполняются нативно.

`archolos_item_description` исполняет регистрацию, хук и DESCP_ITAT_MEATBUGFLESH из установленного GOTHIC.DAT: один вызов после двойной регистрации, значение меняется вместе с навыком и не накапливается, ECX восстановлен. `./tools/check_native.command` — 13/13.

Временный код в игре обновил все 729 предметов с DESCP_*. Повторный вызов ни разу не изменил результат.

| Прогон | Профиль | Изменились описания |
|---|---|---:|
| stage8-tmp, новая игра | Hardcore, сложность 2 | 312 |
| stage8-load-tmp, копия сохранения `stage4/old-city` | обычный | 294 |

Пример для ITBE_ADDON_MANA_7: «до +» стало «до +6 крупиц».

Контрольный запуск без временного кода — `zsh work/logs/stage6/smoke.sh stage8`. Разговор завершён, отчёт check_session.py совпал с этапом 7. Записей HookEngineI 109 вместо 112, безымянных пропусков GetProcAddress 0 вместо 30. SHA-256 Gothic2Notr — `1700cd2516f70816740b42f7ed6bb715c9dbb731fe8ef780470f790333d3a992`.

Следующий шаг — этап 9.

<a id="stage-7"></a>
## Этап 7. Сравнение памяти в Cpu32

24 декабря 2026 года, поверх `5f22b98d` с незакоммиченными правками меню.

Сообщения 96, 13707 и 11436956 создавал один блок из MEM_CompareBytes (Ikarus). Его длина 31 байт: `PUSHAD; MOV ESI,[ptr1]; MOV EDI,[ptr2]; MOV ECX,[byteCount]; CLD; REPE CMPSB; SETZ [ret]; POPAD; RET`. Байт 9C — начало адреса в MOV ESI, инструкции PUSHFD там нет. Раньше исполнение обрывалось на смещении 3, и функция не получала результат. От неё зависят STR_StartsWith, STR_IndexOf и MEM_Compare, а от STR_StartsWith — GETWORLDNAME, B_LOCATIONENTRYCHECK, B_WATERCIRCLECHECK и B_CHECKARMORFORENDING.

- В Cpu32 добавлены эти инструкции, регистры EBX, EBP, ESI, EDI и флаг ZF. DF всегда сброшен, STD не поддержан.
- На неподдержанной инструкции блок останавливается, в журнал попадают адрес, смещение и до четырёх байтов. Раньше часть команд пропускалась с неверной длиной.
- Отдельный счётчик шагов не нужен: переходов назад нет, а REPE CMPSB заканчивается на различии, по ECX или на границе выделенной памяти. Выход за границу даёт InvalidMemory, нехватка данных для POPAD — InvalidStack.

`archolos_cpu32` проверяет регистры, ZF, стек, запись одного байта и ошибки. `archolos_compare_bytes` исполняет байткод MEM_CompareBytes из установленного GOTHIC.DAT. `./tools/check_native.command` — 12/12.

| Сообщение ASMINT | 20261222-194102-19219.log | stage6/main | stage7 |
|---|---:|---:|---:|
| 96 | 5 | 5 | 0 |
| 13707 | 5 | 5 | 0 |
| 11436956 | 5 | 5 | 0 |

Отдельный профиль Hardcore, сложность 2, `zsh work/logs/stage6/smoke.sh stage7`. Других ошибок ASMINT нет, разговор завершён, отчёт check_session.py совпал с `stage6/main`. В прогоне `stage7-tmp2` временный код вызвал в игре STR_StartsWith и STR_IndexOf, все восемь результатов верны. Пять сравнений при старте корабля дали «не равно». SHA-256 Gothic2Notr — `489effb228244f180e46d175dbd12476c9073ca8cacbd7bf36ce3b41d3869161`.

Следующий шаг — этап 8.

<a id="issue-10"></a>
## AI_SND_PLAY в очереди NPC

24 декабря 2026 года, поверх `02718415` с незакоммиченными правками меню в рабочем каталоге. AI_SND_PLAY добавляет в очередь NPC действие AI_SndPlay. Когда до него доходит очередь, звук воспроизводится без привязки к месту, как SND_PLAY. Для NPC с политикой AiFar2 звук пропускается. Очистка очереди отменяет ещё не начатые звуки. Действие добавлено в конец enum Action, формат сохранений не изменился.

По байткоду KM_ScriptsRU.mod найдены 22 вызова. LOG_SETSTATUS выбирает AI_SND_PLAY при открытом диалоге и SND_PLAY вне его. Тест `archolos_ai_sound` выполняет эту функцию из установленного GOTHIC.DAT, проверяет порядок, повторные звуки, запись и чтение очереди и её очистку. `./tools/check_native.command` — 10/10.

Отдельный профиль Hardcore, сложность 2, запуск `zsh work/logs/stage6/smoke.sh issue10`. Предупреждение AI_SND_PLAY исчезло, в журнале одна строка `[AiSound] npc=86192 sound=LogEntry`, разговор завершён. Отчёт check_session.py совпал с `work/logs/stage6/main/run.log`. В прогоне `issue10-tmp` с временным журналом звуковой источник LOGENTRY (68990 байт) был в состоянии воспроизведения. На слух, на личных сохранениях и с отсутствующим звуковым файлом в игре не проверяли. SHA-256 Gothic2Notr — `f4b5c8f8b74f281198c676ea4bac204619e9aa00b5c1561772060346b2e8b8b5`.

Затем поверх `2132f556` добавлен AI_SND_PLAY3D, 12 вызовов в скриптах. Звук идёт из положения NPC, переданного вторым аргументом, в момент выполнения действия, с дальностью как у SND_PLAY3D. Если этого NPC нет, звук пропускается. Тест выполняет B_USEFAKECHEST из установленного GOTHIC.DAT, `./tools/check_native.command` — 10/10. Запуск `zsh work/logs/stage6/smoke.sh issue10-3d` завершён, отчёт check_session.py не изменился. Стартовый сценарий не вызывает AI_SND_PLAY3D, поэтому в прогоне `issue10-3d-tmp` вызов добавили временным кодом. Источник PICKLOCK_SUCCESS (20926 байт) был в состоянии воспроизведения. Реальные игровые сцены с 3D-звуком и слышимость не проверяли. SHA-256 Gothic2Notr — `99021337a82cc4362571d6255147f945c832d288d638bdc474411e872e9b5322`.

<a id="issue-11"></a>
## Звуки и имена моделей с ошибками

24 декабря 2026 года, поверх `c0c6501f` с незакоммиченными правками меню.

- Четыре источника ARCHOLOS_MAINLAND ночью запрашивают ENV_Night_TonsOfInsects. Записи в SFX.DAT нет, но ENV_NIGHT_TONSOFINSECTS.WAV есть. Теперь для имени без расширения и без записи в SFX.DAT движок ищет одноимённый WAV. Как поступал исходный движок, не проверяли.
- 14 объектов ARCHOLOS_MAINLAND и 2 ARCHOLOS_ULRYK ссылаются на модели как `NAME.3DSM` или `NAME.3DS ` с пробелом. Модели есть, но объекты не создавались. Теперь лишние символы после .3DS отбрасываются.
- Вернули запись в журнал о ненайденном звуке, один раз на имя.

Тест `archolos_assets` проверяет эти объекты по установленным архивам. `./tools/check_native.command` — 11/11. Все 12205 WAV из Sounds.vdf, Sounds_Addon.vdf, KM_Sound.mod и KM_Speech1PL.mod декодируются Tempest. Запуск `zsh work/logs/stage6/smoke.sh issue11` завершён, шесть предупреждений об именах моделей исчезли, отчёт check_session.py не изменился. В прогоне `issue11-tmp` с временным кодом источники насекомых и трёх звуков отмычки воспроизводились, PICKLOCK_UNLOCK — нет. На слух и визуально на месте не проверяли. SHA-256 Gothic2Notr — `3f72030a5b779ad8ecf80ad7226feed28fc879dfdd8a6fec9a9d3daf266760a0`.

<a id="stage-6"></a>
## Этап 6. Пробное слияние с Try/OpenGothic

24 декабря 2026 года. Для обоих сравнений использован один результат `git fetch upstream master` с `https://github.com/Try/OpenGothic.git` — `3a094287c9feedcef5c1f63e9c0621bd5c24051a`. Общая база — `2855fa51957bac9e7ce83f938ec127a0ab3badce`. Оба запуска `git merge-tree --write-tree --name-only <ревизия> 3a094287` вернули 1. Считали записи CONFLICT каждого типа.

| Ревизия | Содержимое | Добавлен с обеих сторон | Расположение | Подмодули |
|---|---:|---:|---:|---:|
| До рефакторинга `7710c7c8528873abc4affe71a52b3faa1c1128f6` | 16 | 1 | 10 | 2 |
| После этапа 5 `83bc5eecd62be12732cbf8bd0dcc5b3b3c455a02` | 18 | 1 | 17 | 2 |

Дополнительные конфликты содержимого возникли в CMakeLists.txt и cpu32.h. Upstream перенёс общие исходники из `game/` в `common/`, поэтому Git запросил расположение новых файлов адаптера и правил мода. В обеих версиях независимо добавлен AGENTS.md. Число конфликтов не показывает, работает ли игра.

В `work/stage6-integration` создали ветку `integration/upstream-20261224` от `83bc5eec` и выполнили `git merge --no-commit --no-ff 3a094287`. Сохранили локальные инструкции и README. Общий код и исходники тестовой библиотеки перенесли в `common/`, сохранили пути include относительно этого каталога. Адаптировали вызовы отрисовки, звука, интерфейса и поиска цели. Все изменения интеграции изолированы от `refactor/compat-core`.

- Tempest перешёл с Lu2cz `fb9fa22d` на Try `0049742c`. Обновились получение кадра через swapchain и цикл событий macOS. Исправление переполнения длины звука уже есть. Локальный патч возвращает измерение GPU и размер окна профиля, устраняет ссылку на удалённый заголовок и заменяет T_LIKELY на атрибут C++20.
- ZenKit перешёл с Lu2cz `6fa71bfb` на GothicKit `ddf27dec`. Оба патча заголовков и тегов применились без изменений. Отдельным патчем перенесли из форка поле INpc::focus_vob и точный поиск реплики с тестом. В upstream также изменилось чтение alpha_test и MultiResolutionMesh.
- Взяли .gitmodules и закреплённые версии upstream, включая dmusic `4e3c9968` и новый rapidjson `f54b0e47`. Bullet и TinySoundFont остались на прежних ревизиях. Использовали `git submodule update --init --recursive` без --remote.

Пробное слияние — `a2d87bebc3e5d0de1704d2cb54997151b87636ed`. В нём изменение upstream `8453b238` оставляло HERO пустым во время INIT_GLOBAL. В `aa94f40fc02b26537e6e1ecbbbc57b3bbd546874` вернули создание героя до инициализации для скриптов с INIT_FEATURES_ALWAYS и NPC_CHANGEFACE.HEADTEX. В тесте archolos_hardcore проверили распознавание игровых скриптов и меню в обоих режимах.

Чистая сборка в каталоге интеграции после `./Archolos.command --prepare` и применения патчей лаунчера:

```fish
cmake -S . -B work/clean -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DTEMPEST_BUILD_METAL=ON -DTEMPEST_BUILD_VULKAN=OFF
cmake --build work/clean --target Gothic2Notr archolos_native_tests --parallel 10
./tools/check_native.command work/clean
```

Первую сборку остановил удалённый заголовок Tempest. После адаптации повторили сборку с нуля, после исправления HERO пересобрали изменённые цели. Итоговый ARM64 SHA-256 — `da4b05b5bc31779bf1b0d06c7d8afbba37808c86e0576ca3c137f6503946fd5f`. Прошли 9/9 тестов, включая семь миров и 558 MSB без диагностики f590.

Журналы находятся в основном каталоге `work/logs/stage6/`. Отдельные профили Hardcore, сложность 2, scaleVideos=-1, OPENGOTHIC_ARCHOLOS_HARDCORE=1, OPENGOTHIC_CAPTAIN_SKIP=1, OPENGOTHIC_PROFILE=1, параметры лаунчера с -nomenu. Команды для новых имён профилей — `zsh work/logs/stage6/smoke.sh before2` и `zsh work/logs/stage6/clean.sh fixed2`. Для сохранённых запусков сравнили `python3 tools/check_session.py` по каждому run.log и `python3 work/logs/stage6/compare.py fixed`.

| Проверка | before · 83bc5eec | after · a2d87beb | fixed · aa94f40f |
|---|---:|---:|---:|
| NPC_CHANGEFACE без NPC | 0 | 1 | 0 |
| HERO при INIT_GLOBAL | PC_HERO | NULL | PC_HERO |
| Версия сохранений | 102 | 102 | 102 |
| Завершён разговор с NPC 86192 | да | да | да |

Совпали все 175 выбранных строк даже в промежуточной сборке. Регрессию выявило сравнение счётчиков check_session.py. После исправления отчёты before и fixed идентичны. На снимке fixed/profile.png видны каюта и герой. За 180 кадров при 1280×720 получили 79,66 и 67,88 FPS соответственно. По одному прогону нельзя оценить устойчивую производительность. [Ограничения](KNOWN_ISSUES.md#stage-6).

<a id="primary-worktree"></a>
## Основной рабочий каталог

24 декабря 2026 года переключили `~/Developer/ArcholosNative` с `7710c7c8` на `refactor/compat-core` (`8a2b8bdb`). Здесь ведём всю разработку. Журналы этапов 1–5 скопированы в `work/logs/` и сверены с оригиналами. Пути в записях ниже относятся к прежнему месту запуска.

В основном каталоге прошли `./Archolos.command --build`, `./tools/check_native.command` (9/9), `python3 -B tools/test_assets.py` (3/3), `python3 -B tools/check_assets.py` и `./Archolos.command --metal` (Apple M4 Pro). SHA-256 Gothic2Notr — `6eea1139376a4a13cf610d3b14ea89bf1f1ed76e2896cf9976399c87ca42e06a`.

В `work/logs/main-8a2b8bdb/` сохранили результаты запуска `difficulty.sh smoke` в отдельном профиле Hardcore (сложность 2, пропуск капитана). Проверка `python3 tools/check_session.py work/logs/main-8a2b8bdb/smoke/run.log` прошла. Все 515 выбранных строк совпали с `work/logs/stage5/after/run.log`. Визуально игру и загрузку личных сохранений не проверяли.

<a id="stage-5"></a>
## Этап 5. Правила Archolos

24 декабря 2026 года, `refactor/compat-core`, `0b3cd227634bf3499037382dd2bd44318dd413d5` → `28c38c7d6fa33cbecd87c66e711d84e28e99ae8a`. Локальные журналы — `~/Developer/ArcholosNative-compat/work/logs/stage5/`. Подмодули совпали с [этапом 4](#stage-4), включая Tempest `fb9fa22d` и ZenKit `6fa71bfb` с двумя прежними патчами. SHA-256 Release arm64 — `c7faafbd9b10bdd06e27e0177e06776592022669912b2437664701ff78856b94`.

В исходном дереве `git grep -n 'Archolos::' -- game` нашёл 19 строк. Списки до и после сохранены в `calls-before.txt` и `calls-after.txt`. Коммит `db8a3dcc` собрал [выбор экранов и сложности](../../game/game/compatibility/archolos/hardcore.h) и [обработку скриптов](../../game/game/compatibility/archolos/scripts.h) в модуле Archolos. Движок загружает текстуры по имени, которое вернул модуль. Коммит `28c38c7d` перенёс туда правила предметов, музыки, субтитров и декодирования текста.

```sh
./Archolos.command --build
./tools/check_native.command
python3 -B tools/test_assets.py
python3 -B tools/check_assets.py
./Archolos.command --metal
```

Прошли 9 тестов CTest, 3 теста Python и проверка Metal на Apple M4 Pro. В активных архивах единственный источник GOTHIC.DAT, MENU.DAT и OU.BIN — KM_ScriptsRU.mod. Проверены «Новая игра» в CP1251 и восемь русских шрифтов. [Тест меню](../../tests/archolos_hardcore.cpp) загружает свежие таблицы для каждого профиля, сверяет имена экранов, значения HARDCORE и SAVE_VERSION, путь обычной игры, четыре варианта сложности и восемь страниц ручных настроек.

### Контрольные запуски этапа 5

Повторены [команды этапа 1](#stage-1) для меню и прямого старта с роликом и без него. Вывод `tools/check_session.py` совпал с этапом 4 для всех шести сценариев. По журналу движок загрузил каждую из четырёх текстур размером 2048×2048.

| Профиль | Меню | Загрузка | Версия сохранений по данным скрипта |
|---|---|---|---|
| Обычный | STARTSCREEN.TGA | LOADING.TGA | 2 |
| Hardcore | STARTSCREEN_HARDCORE.TGA | LOADING_HARDCORE.TGA | 102 |

В обоих профилях с роликом загружено 18 реплик IntroKm.SRT. Без ролика совпали порядок 82 изменений флагов объектов, 30 операций временных моделей и завершение разговора с Йорном. Ошибок адресации осталось 21 без ролика и 20 с роликом в каждом режиме. Сводка — `compare.txt`.

Для проверки сложности до и после изменений использовали отдельные каталоги. В каждом из них запускали следующую команду из корня проекта через zsh.

```sh
root="$PWD"
session=$(mktemp -d "$root/work/stage5.XXXXXX")
cd "$session" || exit 1
printf '[GAME]\nscaleVideos=-1\n[HARDCORE]\nHardcore_Difficulty=2\n' > Gothic.ini
env OPENGOTHIC_ARCHOLOS_HARDCORE=1 OPENGOTHIC_CAPTAIN_SKIP=1 OPENGOTHIC_PROFILE=1 caffeinate -d "$root/work/build/opengothic/Gothic2Notr" -g "$root/work/native-ru" -game:TheChroniclesOfMyrtana.ini -window -rt 0 -gi 0 -bl 0 -nomenu > run.log 2>&1
```

В `before/run.log` и `after/run.log` после начала игры совпали параметры Hardcore. При сложности 2 получены HPPerLevel = 0 и PNPerLevel = 8. При сложности 0 значения составили 10 и 10. [Ограничения](KNOWN_ISSUES.md#stage-5) включают ручной выбор в окне игры. Следующий шаг — пробное сравнение с одной ревизией upstream в отдельных рабочих каталогах.

<a id="stage-4"></a>
## Этап 4. Адаптер движка и переход между мирами

24 декабря 2026 года, `refactor/compat-core`, `cf4b049bd020bbdcfda44e361dc52ecd6470a176` → `988f2da0b94e1cdde2171249bee590af63ec08a5`. Журналы находятся в `~/Developer/ArcholosNative-compat/work/logs/stage4/`. Подмодули совпали с [этапом 1](#stage-1), включая Tempest `fb9fa22d` и ZenKit `6fa71bfb` с прежними двумя патчами. SHA-256 итоговой сборки Release arm64 с Metal — `f4bda4140ddd7c6cdfab5a155c5361ab42e45cc339d1fc1c0d6cbbd6388bda6a`.

### Что изменилось

- На сборке этапа 3 при переходе в канализацию LeGo дважды вызвал один таймер на отметке 258 мс. Первая остановка записана в `old-sewers/crash.log`, стек LLDB — в `old-lldb/lldb.log`, трассировка VM — в `trace/run.log`. В скриптах 2.0 расчёт задержки использует `ZCTIMER.FACTORMOTION`. Раньше в памяти и снимке было нулевое значение. В `93115c5f` нормальная скорость равна 1.0, загрузчик исправляет нулевое значение старого снимка и сохраняет ненулевое. Проверка повторного вызова осталась включённой.
- В `988f2da0` [OpenGothicAdapter](../../game/game/compatibility/adapter/opengothicadapter.cpp) применяет флаги статических объектов, предоставляет WayNet и телепортацию, управляет временными моделями, слотами NPC и доступом к собеседнику. [WorldBindings](../../game/game/compatibility/adapter/worldbindings.cpp) сопоставляет гостевые адреса с текущим миром. Для статики проверяются выравнивание, диапазон, индекс и ID. Для NPC сверяются принадлежность миру и экземпляр скрипта.
- При выгрузке освобождаются таблицы и временные объекты, сбрасываются ссылки диалога и меняется поколение ссылок. Адаптер отсоединяется до разрушения старого мира. Обработчики VM обращаются к текущей привязке без захвата старого мира. Таймеры LeGo принадлежат сессии. При загрузке восстанавливаются связи с NPC, адреса статических объектов и WayNet. В `DirectMemory::save/load` и `Mem32::save/load` структура данных не менялась. Секция `game/compatibility` сохранила версию 4.

### Сборка и контрольные запуски

```sh
./Archolos.command --build
python3 -B tools/test_assets.py
./tools/check_native.command
./Archolos.command --metal
ctest --test-dir work/build -R '^archolos_adapter$' --output-on-failure
```

Прошли 3 теста Python, 9 тестов CTest и проверка Metal на Apple M4 Pro. Все 54 строки результатов восьми прежних тестов совпали с этапом 3. [Тест адаптера](../../tests/archolos_adapter.cpp) прошёл также в пустом каталоге с очищенным окружением и в сборке с AddressSanitizer и UndefinedBehaviorSanitizer. Он проверяет все четыре сочетания видимости и коллизии, замену мира с теми же адресами и ID, отказ по старым ссылкам и очистку временной модели. Отсутствующая модель `missing` — проверка отката неудачной вставки.

В обычном режиме и Hardcore повторены [запуски этапа 1](#stage-1) через лаунчер и с `-nomenu`. После каждого запуска выполнен `python3 tools/check_session.py` с соответствующим журналом. Результаты — в `compare.txt`.

| Наблюдение | Результат в обоих профилях |
|---|---|
| Меню и прямой старт с роликом | Выбран нужный профиль, восстановлен MENU_MAIN, прочитаны 18 реплик IntroKm.SRT |
| Корабль без ролика | Йорн, `partnerSeen=1` при открытии и `heroInvisible=0` при завершении разговора |
| Статические объекты | Все 82 записи совпали с этапом 3 по порядку, имени, ID и флагам. У SPACER с ID 13043 до и после `visible=0 collision=0` |
| Временные объекты | Совпали все 30 записей, включая 10 вставок, 10 передач в слоты и 10 удалений |
| Ошибки адресации | 21 без ролика и 20 с роликом, типы и адреса совпали с этапом 3 |

### Сохранения и смена мира

Прогон выполнен в обычном режиме Archolos 2.0 RU. Встроенный сценарий второй главы создал тестовый инвентарь. Второй запуск частично открыл замок Q101_CHEST_01. Оба исходных файла созданы бинарником этапа 3. Их SHA-256 в `old.sha256` проверены после прогона. Личные сохранения не использовались.

Для повтора из корня worktree в zsh нужен сохранённый бинарник этапа 3 в `work/logs/stage4/Gothic2Notr-before`. Команды создают новые тестовые каталоги. Каждая загрузка читает копию из слота 1 и пишет результат в слот 2.

```sh
set -eu
root="$PWD"
base=$(mktemp -d "$root/work/stage4.XXXXXX")
old="$root/work/logs/stage4/Gothic2Notr-before"
current="$root/work/build/opengothic/Gothic2Notr"
run_archolos_stage4() (
  mkdir "$base/$1"
  cd "$base/$1"
  printf '[GAME]\nscaleVideos=-1\n' > Gothic.ini
  local -a load_args
  load_args=()
  if [ -n "$4" ]; then
    cp "$base/$4/save_slot_2.sav" save_slot_1.sav
    load_args=(-save 1)
  fi
  env OPENGOTHIC_ARCHOLOS_HARDCORE=0 OPENGOTHIC_PROFILE=1 OPENGOTHIC_CAPTAIN_SKIP=1 "$3" caffeinate -d "$2" -g "$root/work/native-ru" -game:TheChroniclesOfMyrtana.ini -window -rt 0 -gi 0 -bl 0 -nomenu "${load_args[@]}" > run.log 2>&1
  test -s save_slot_2.sav
)
run_archolos_stage4 old-city "$old" OPENGOTHIC_CITY_PROBE=create ""
run_archolos_stage4 old-lock "$old" OPENGOTHIC_LOCK_PROBE=partial old-city
run_archolos_stage4 sewers "$current" OPENGOTHIC_WORLD_PROBE=to-sewers old-lock
run_archolos_stage4 return "$current" OPENGOTHIC_WORLD_PROBE=to-mainland sewers
run_archolos_stage4 restart "$current" OPENGOTHIC_WORLD_PROBE=verify-mainland return
```

Встроенный сценарий активировал триггеры перехода. После загрузки канализации и возвращения на материк герой прошёл 122 и 295 игровых единиц соответственно. Камера и диалог не блокировали ввод. Кадры в `sewers/` и `return/` подтверждают отрисовку обоих миров. WayNet сменился с 18 159 точек на 320 и обратно. Одноразовый обработчик сработал один раз на каждом переходе. Старые адреса героя и предметов читались как ноль. Сохранились инвентарь и прогресс замка 1. После перезапуска подтверждены новые привязки и повторяющийся таймер.

Проверены три серии по три архива — с исправлением таймера до подключения адаптера, с адаптером и на итоговой сборке. Все девять ZIP прошли проверку целостности, `game/quests` побайтно совпал с исходным. Локальные результаты — `verification.txt` и `transitions.log`. [Ограничения](KNOWN_ISSUES.md#stage-4) касаются оставшихся ошибок адресации и границ автоматической проверки. Новых наблюдений пользователя по этой сборке нет. Выбор экранов перенесён на [этапе 5](#stage-5).

<a id="stage-3"></a>
## Этап 3. Гостевая память и выполнение Cpu32

24 декабря 2026 года, ветка `refactor/compat-core`, `b2fea58d9d1d4a619f9da4ae388c5aaf7ff11849` → `08e345c89794fea3d82839d73bead9ae3a014463`. Рабочий каталог — `~/Developer/ArcholosNative-compat`. Журналы и диагностические сборки хранятся локально в `work/logs/stage3/`. Подмодули совпали с [этапом 1](#stage-1), включая Tempest `fb9fa22d` и ZenKit `6fa71bfb` с двумя прежними патчами. SHA-256 бинарника Release arm64 с Metal — `acc96e8ad923b1aa3742ce2dff18476cce38d73c39635c17042cedcf44a0ccd9`.

### Поведение до и после разделения

В `d521ba54` Cpu32 получил [интерфейс гостевой памяти](../../game/game/compatibility/guestmemory.h). В игре его реализует Mem32. Чтение [аргумента zString](../../game/game/compatibility/zenginarguments.h) подключает DirectMemory. Формат сохранений и расположение существующих классов не менялись.

До правок синтетическую программу запустили на исходном Mem32 с записью состояния CPU в `before.log`. После правок [автономный тест](../../tests/archolos_cpu32.cpp) выполняет те же команды на массиве байтов и на Mem32 без GameScript.

| Сценарий | До | После |
|---|---|---|
| Два вызова и запись в память | stdcall(11), thiscall(22, 12), EAX/ECX/EDX/ESP = 34/22/33/4, стек пуст, по адресу 0x4004 записано 34 | Совпало на обоих вариантах памяти. RET на 0x2024, смещение 36 |
| PUSH 42, неизвестная инструкция, новый вызов | Следующий обработчик получил 42 | Остановка на 0x3005, смещение 5. В снимке один аргумент. Следующий вызов начинает с пустым стеком |
| Вложенный вызов | Вложенный обработчик забрал 73, внешний получил 0, ECX стал 99 | Внутри пустой стек и своя копия регистров. Снаружи остались 73 и ECX = 22 |
| CALL без операнда | Запустился обработчик | Truncated, обработчик не вызван |

Каждый вызов `exec` владеет стеком до выхода, включая выход по ошибке. Верхний уровень сохраняет регистры между запусками. Результат содержит причину остановки, адрес и смещение инструкции, регистры и глубину стека до очистки. Успешный выход по концу буфера указывает последнюю выполненную инструкцию.

### Проверка границ в игре

Первая сборка выявила четыре дополнительных ошибки адресации на корабле. В `trace/diagnostic.log` стек VM связал их с `MEM_WriteByte` при инициализации инвентаря и `MEM_ReadByte` внутри `STR_ESCAPE` в разговоре с Йорном. Скрипты использовали четырёхбайтовый доступ для одного байта в конце блока. В `b6fc0b2a` оба обработчика обращаются ровно к одному байту. В `08e345c8` адреса в диагностике приведены к шестнадцатеричному формату `check_session.py`. Запись слова через границу по-прежнему отклоняется. Тест проверяет сохранность соседнего блока и обновление одного байта в области с обработчиком.

### Воспроизведение

Из корня worktree с подготовленными ресурсами и без сохранений в тестовых профилях. Для первого запуска автономного теста см. [настройку CMake](README.md).

```sh
./Archolos.command --build
python3 -B tools/test_assets.py
./tools/check_native.command
./Archolos.command --metal
ctest --test-dir work/build -R '^archolos_cpu32$' --output-on-failure
```

Прошли 3 теста Python, 8 тестов CTest и проверка Metal на Apple M4 Pro. Все 47 строк результатов семи проверок с архивами совпали с этапами 1 и 2. Загружены семь миров. MODEL_TAG — 558 скриптов, 194 тега, 16 703 анимации, 0 сообщений f590. Тест Cpu32 также прошёл в пустом каталоге с очищенным окружением и в отдельной сборке с AddressSanitizer и UndefinedBehaviorSanitizer.

```sh
mkdir -p work/logs/stage3
clang++ -std=c++20 -Wall -fsanitize=address,undefined -Igame -isystem lib/Tempest/Engine/include -Ilib/miniz -isystem lib/ZenKit/include -DZKNO_REM=1 -D_ZK_WITH_MMAP=1 tests/archolos_cpu32.cpp game/game/compatibility/cpu32.cpp game/game/compatibility/mem32.cpp lib/Tempest/Engine/utility/log.cpp -Wl,-dead_strip -o work/logs/stage3/cpu-sanitized
env UBSAN_OPTIONS=halt_on_error=1 work/logs/stage3/cpu-sanitized
```

### Контрольные запуски на 08e345c8

Повторены [команды и параметры этапа 1](#stage-1) с обычным профилем и Hardcore. Локальный сценарий `check-launch.py` запускал последовательно `menu`, `ship`, `world` через `caffeinate -d python3 work/logs/stage3/check-launch.py <режим>`. После каждого запуска выполнялся `python3 tools/check_session.py` для журнала соответствующего профиля. Сценарий рассчитан на свежие каталоги и не перезаписывает протоколы.

- В обоих меню подтверждены профиль, GPU и восстановление MENU_MAIN. В двух прямых стартах с роликом загружено 18 реплик IntroKm.SRT. Версии сохранений по данным скрипта — 2 и 102.
- Без ролика в обоих режимах открытие разговора с Йорном дало `partnerSeen=1`, завершение — `heroInvisible=0`. На обоих кадрах `ship-*/profile.png` видны герой и NPC в каюте. Применены 82 изменения флагов VOB. Все четыре прямых запуска завершились с кодом 0 после 180 кадров профилирования.
- Вывод анализатора без имени журнала, порядок неизвестных внешних функций и диагностика инструкций совпали с этапом 2. Сравнение по адресам (`compare-by-address.py`, `compare.txt`) подтвердило замену девяти пар чтения и записи на девять записей байта в каждом прямом запуске. [Адреса остаются недоступны](KNOWN_ISSUES.md#stage-3).

Результаты получены автоматически. Новых наблюдений пользователя по этой сборке нет. Сравнение флагов выполнено на [этапе 4](#stage-4).

<a id="stage-2"></a>
## Этап 2. Проверки через CMake и отдельный тест Cpu32

23 декабря 2026 года, `refactor/compat-core`, `7710c7c8528873abc4affe71a52b3faa1c1128f6` → `ed1037cfff7227bcc9e1d1000a9c21b0b1f2d52b`. [Версии Steam, подмодулей и патчей](#stage-1) сохранены. Журналы находятся в `~/Developer/ArcholosNative-compat/work/logs/stage2/`.

### Вызов Cpu32 на корабле

До изменения кода в отдельном обычном профиле LLDB остановился на входе в `Cpu32::exec` при вызове `DirectMemory::ASMINT_CallMyExternal`. Параметры соответствовали сценарию этапа 1 без ролика. Для arm64 при остановке до пролога `w1` содержал гостевой адрес `0x0028a568`, `x3` — доступную длину 40 байт. Длина участка памяти не определяет границу функции. Изучены первые семь байт. Локальный протокол — `trace/trace.log`.

| Смещение | Наблюдение |
|---|---|
| 0 | Декодер распознаёт PUSHAD и сообщает о неподдержанной инструкции 96. |
| 1 | Для MOV ESI,[disp32] он сообщает 13707 и пропускает только код операции и ModR/M. |
| 3 | Декодер читает адресный операнд как следующую команду. В журнал попадает 11436956, затем исполнение прекращается. |

[Тест](../../tests/archolos_cpu32.cpp) использует вымышленный адрес, проверяет порядок трёх сообщений и отсутствие вызова после ошибки. Отдельный запуск контрольного CALL подтверждает, что обработчик доступен. Для проверки имени неизвестной функции в тест передаётся собственный поиск. В игре `DirectMemory` по-прежнему вызывает `demangleAddress`. Это единственная часть изоляции из этапа 3, потребовавшаяся для создания Cpu32 без GameScript.

### Чистая сборка и сравнение

Запуск из корня тестовой ветки с уже подготовленными подмодулями и ресурсами.

```sh
cmake -S . -B work/build-stage2 -DCMAKE_OSX_ARCHITECTURES=arm64 -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DTEMPEST_BUILD_METAL=ON -DTEMPEST_BUILD_VULKAN=OFF -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
cmake --build work/build-stage2 --target archolos_cpu32 --parallel 6
(cd work/build-stage2 && ctest -V -R '^archolos_cpu32$')
cmake --build work/build-stage2 --target Gothic2Notr --parallel 6
./tools/check_native.command work/build-stage2
```

- Самостоятельный запуск `archolos_cpu32` прошёл в пустом каталоге с очищенным окружением. По `otool -L` загружаются только libSystem и libc++. Результаты в `standalone.log` и `cpu-links.txt`.
- Сверка `compile_commands.json` с фактическими строками компиляции показала по одной сборке для каждого из 155 исходников движка и 8 тестов. Cpu32, Mem32, QuestLog и WayPoint входят в статическую библиотеку `archolos_shared`. В Release для тестов включены проверки `assert`. См. `verification.txt`.
- При повторе первых четырёх команд [контрольного прогона](#stage-1) в штатном каталоге прошли три теста Python, проверка Metal и все восемь проверок CTest. В обоих каталогах 47 строк вывода семи прежних тестов совпали с этапом 1. См. `clean-tests.log` и `tests-final.log`.
- Бинарники `Gothic2Notr` в `work/build` и `work/build-stage2` побайтно совпали. SHA-256 — `5fb29e8a056825038d07e419dc6469015432123a60c05c1dd8987c806cd64334`.

### Контрольные запуски

В обычном режиме и Hardcore повторены команды этапа 1 для меню, прямого старта с роликом и старта с ускоренным диалогом без ролика. Для каждого запуска выполнен анализ `python3 tools/check_session.py` с указанием конкретного файла для прямых запусков. Сводки шести завершённых проверок совпали с этапом 1. В [первой попытке Hardcore без ролика](KNOWN_ISSUES.md#stage-2) истекло время ожидания. Повторный запуск в чистом профиле прошёл. В `work/logs/stage2/` сохранены `attempt-1/`, журналы `menu-*`, `ship-*`, `world-*` и сравнение `compare.txt`.

- В обоих профилях с роликом загружено 18 реплик IntroKm.SRT. Версия сохранений по данным скрипта — 2 в обычном режиме и 102 в Hardcore.
- Без ролика в обоих профилях диалог с Йорном открылся с `partnerSeen=1` и завершился с `heroInvisible=0`. Журналы сохранили имена OCNPC__REMOVEEFFECT, OCNPC__GETMODEL и ZCMODEL_ANIISACTIVE. Повторились по пять сообщений для 96, 13707 и 11436956. Ошибок f590 нет.
- Это автоматические проверки. Новых наблюдений пользователя по управлению и сохранениям нет. Интерфейс гостевой памяти добавлен на [этапе 3](#stage-3).

<a id="stage-1"></a>
## Этап 1. Исходное поведение зафиксировано 23 декабря 2026 года

Переезд в единый репозиторий выполнен отдельным коммитом `ebe5c64e` → `e6bb712b`. До и после контрольного прогона SHA исходников в `refactor/compat-core` совпал — `e6bb712b99ad7515f1d60abc83df2ca49f404882`. Этап 1 меняет только документацию. [План миграции](ARCHITECTURE_MIGRATION.md) и [ограничения проверки](KNOWN_ISSUES.md#stage-1).

### Что проверяли

- Чистый worktree `~/Developer/ArcholosNative-compat`, отдельные `work/build`, `work/native-ru`, изначально пустые `work/session` и `work/session-hardcore`. Профили, данные и контрольные копии основного проекта побайтно совпали с резервной копией.
- Apple M4 Pro, macOS 27.3.1, Xcode 27.3, CMake 4.5.2. Release arm64, Metal включён, Vulkan выключен. SHA-256 `work/build/opengothic/Gothic2Notr` — `080ffb8193dd903ccb253c8ac365c7b69a853d16960789511d50e9a5c3cefbbe`.
- Подмодули инициализированы из локальных копий по закреплённым ревизиям. Tempest `fb9fa22d`, TinySoundFont `92a8f0e9`, ZenKit `6fa71bfb`, doctest `1da23a3e`, libsquish `53167b39`, bullet3 `d1a4256b`, dmusic `b73b270b`. Разница ZenKit совпала с исходным проектом и обоими патчами из `patches/`.
- Archolos 2.0 RU, Steam AppID 1467450, BuildID 27583160, польская озвучка, Ikarus 10203, LeGo 2.7.0. Сверены 26 архивов со Steam. Только в копии `KM_FontsRU.vdf` изменён байт по смещению 280. Контрольные суммы ресурсов, INI и DLC проверены повторно после запусков.

### Команды и результаты

Выполнялись по порядку из отдельного worktree. Каждый запуск меню завершали через шесть секунд после появления в журнале записей о GPU и восстановлении MENU_MAIN.

```sh
./Archolos.command --build
python3 -B tools/test_assets.py
./tools/check_native.command
./Archolos.command --metal
env ARCHOLOS_HARDCORE=0 ./Archolos.command --run
python3 tools/check_session.py
./Archolos.command --run
python3 tools/check_session.py
```

Три теста Python, семь нативных проверок и компиляция шейдера прошли. Вывод нативных проверок совпал с исходной сборкой побайтно. Прочитаны семь миров, 558 скриптов, 194 тега и 16 703 анимации без сообщений f590. Проверены восемь шрифтов, «Новая игра» в CP1251, четыре сложности Hardcore, 70 музыкальных треков и 18/4 реплики вступительного и финального роликов.

Оба запуска через лаунчер подтвердили выбор профиля и инициализацию меню. В этих двух журналах анализатор ожидаемо не нашёл инициализацию игровых скриптов. Для проверки мира отдельно запускали тот же бинарник с `-nomenu`. Воспроизвести его можно из корня в новом пустом каталоге для каждого режима. В примере для обычного режима используется `0`, для Hardcore нужно задать `OPENGOTHIC_ARCHOLOS_HARDCORE=1`.

```sh
root="$PWD"
session=$(mktemp -d "$root/work/stage1.XXXXXX")
cd "$session" || exit 1
env OPENGOTHIC_ARCHOLOS_HARDCORE=0 OPENGOTHIC_PROFILE=1 "$root/work/build/opengothic/Gothic2Notr" -g "$root/work/native-ru" -game:TheChroniclesOfMyrtana.ini -window -rt 0 -gi 0 -bl 0 -nomenu > run.log 2>&1
python3 "$root/tools/check_session.py" run.log
```

Для второго сценария в каждом режиме в новом профиле перед запуском записывали `[GAME]` и `scaleVideos=-1` на отдельных строках в `Gothic.ini` и добавляли `OPENGOTHIC_CAPTAIN_SKIP=1` к `env`. Это отключает ролик и ускоряет реплики. Оба сценария использовали `ARCHOLOS_MAINLAND.ZEN`, `PC_HERO`, 1280×720. Все четыре процесса завершились с кодом 0.

| Наблюдение | Обычный | Hardcore |
|---|---|---|
| Версия сохранений из скрипта | 2 | 102, сложность по умолчанию 0 |
| Ролик включён | 18 реплик IntroKm.SRT, кадр корабля | 18 реплик IntroKm.SRT, кадр корабля |
| Ролик отключён | Йорн, открытие и завершение | Йорн, открытие и завершение |
| Временные объекты, создано / передано / удалено | 10 / 10 / 10 | 10 / 10 / 10 |
| Найдено групп VOB / применено флагов к объектам | 51 / 82 | 51 / 82 |

В обоих запусках без ролика зафиксированы `partnerSeen=1` при открытии и `heroInvisible=0` при завершении разговора. Символ 86192 сверили с `NONE_1_JORN` в русском GOTHIC.DAT. Визуально на снимках движка видна каюта с героем и NPC. Ранее пользователь подтверждал ручное управление и диалоги на другой сборке.

Локальные материалы находятся в `~/Developer/ArcholosNative-compat/work/logs/stage1/`. В `source*.txt`, `deps.txt`, `environment.txt` и `*.sha256` сохранены ревизии и контрольные суммы. В `build.log`, `python.log`, `native.log` и `metal.log` записаны проверки. Префиксы `menu-`, `world-` и `ship-` обозначают меню, прямой старт с роликом и старт без него. Файлы `.txt` рядом с журналами содержат результат `check_session.py`. Сохранены снимки, локальный сценарий `check-launch.py` и предыдущие журналы `prior-game.log` и `prior-menu.log`. Следующий шаг — воспроизвести один вызов `cpu.exec` в отдельном тесте этапа 2.

## Единый репозиторий

Движок, лаунчер и тесты теперь собираются из корня ветки `archolos/native-2-ru`. Исходная ревизия движка — `ebe5c64e`. Записи ниже относятся к более ранним проверкам, в том числе к локальной истории до публикации. Команды для текущего проекта приведены в [руководстве](README.md).

- `./Archolos.command --build` собрал Release arm64 с Metal и без Vulkan. Проверка `--metal` скомпилировала шейдер на Apple M4 Pro.
- `python3 -B tools/test_assets.py` прошёл три теста. Все семь проверок `./tools/check_native.command` завершились успешно. Прочитаны семь миров, декодированы 70 треков, обработаны 558 скриптов анимации без сообщений f590. Отдельно проверены семь сеток через `World.swift`.
- При запуске `./Archolos.command --run` на копии профиля Hardcore журнал подтвердил выбор GPU, восстановление MENU_MAIN и включение Hardcore в MENU.DAT. Тест остановлен после инициализации меню. Отображение окна, новую игру, загрузку сохранений и прохождение в этой сборке не проверяли.

## ZenKit f590

Чтение полей MODEL_TAG ограничено концом секции. Раньше первый байт следующей секции F520 мог быть принят за пробел. После сборки Gothic2Notr и запуска ./tools/check_native.command число сообщений f590 снизилось со 186 до 0. Прочитаны 558 скриптов, 194 тега и 16 703 анимации. Графический запуск после изменения не проверен.

## Проверка 19:41

В 20261222-194102-19219.log обработаны 51 группа и 82 уникальных ID, включая 32 SPACER. Для всех записано visible=0 collision=0. Ошибок VobList нет. Вступительный диалог с Йорном завершился с heroInvisible=0. Физическое прохождение препятствий и восстановление состояния после загрузки не проверены.

## Поиск и сортировка объектов уровня

В журнале 19:32 было по 51 сообщению SEARCHVOBLISTBYNAME_G2 и QSORT_G2. В основном мире найдено 82 объекта с этими именами. Введена выдача zCArray с виртуальными адресами именованных статических моделей, сортировка 32-битных значений со стандартным сравнением G2 через cdecl и удаление соседних дубликатов. Изменения ZCVOB.BITFIELD передаются модели и физике игрока. Для изменённых флагов добавлена отдельная запись мира в сохранении.

`./tools/check_native.command` прошёл. В тесте ZenKit запустил MG101_DISABLECOLLISION с проверочным обработчиком CHANGEVOBCOLLISION, нашёл 50 целей и отдельно проверил 32 SPACER, сортировку и удаление дубликатов. Протоколы — work/logs/named-final-build.log и work/logs/named-final-tests.log. Проверить новую игру через `./Archolos.command --run`, после приветствия Йорна выполнить `python3 tools/check_session.py`.

## Проверка в игре, сеанс 19:32

В 20261222-193214-18122.log на момент проверки WayNet содержит 18 159 точек, первая TOT2. Сообщений ZCWAYPOINT.NAME, 0xBAD40030, 0xAB2684, OCNPC._ZCVOB_HOMEWORLD, WLD_INSERTOBJECT и OCNPC__PUTINSLOT нет. Движок создал 5 моделей пива и 5 лютней, передал все 10 в слоты рук пяти NPC и освободил 10 временных объектов. Йорн и Флора завершили разговоры с heroInvisible=0. Визуальный результат и колчаны требуют отдельной проверки.

## Временные объекты и слоты NPC

В GOTHIC.DAT 2.0 RU поле OCNPC._ZCVOB_HOMEWORLD используется в MEM_INSERTVOB для временной подмены игрока. Сеанс 19:17 содержал по 30 ошибок этого поля и адреса 0xAB2684. Нативный MEM_INSERTVOB получает текущий мир напрямую, создаёт модель в заданной точке и возвращает виртуальный адрес zCVob. MEM_DELETEVOB освобождает узел и временную модель. Переданная в слот модель остаётся у NPC.

Проверки `./tools/check_native.command` пройдены, протоколы work/logs/vob-final-build.log и work/logs/vob-final-tests.log. ZenKit выполнил 36 обновлений REFRESHBOWQUIVERMODEL, REFRESHCBOWQUIVERMODEL и REFRESHGOBBOQUIVERMODEL с тестовым приёмником слота и ресурсами KM_Meshes.mod. Проверены HOMEWORLD, связи дерева, удаление из середины, отклонение повторного удаления и чужого мира. Проверить на Metal через `./Archolos.command --run`, затем `python3 tools/check_session.py`.

## Навигационные точки Ikarus

В сеансе 19:17 зафиксировано по 10 ошибок чтения ZCWAYPOINT.NAME и 0xBAD40030. Новая ARM64-сборка создаёт в Mem32 список точек активного мира с именами, позициями и направлениями. При смене мира освобождает список, при загрузке восстанавливает привязку. Изменённые координаты первой точки учитываются при WLD_INSERTITEM.

Проверка `./tools/check_native.command` прошла. В семи мирах проверена 27 831 точка. В ZenKit выполнены MEM_GETANYWP и MEM_INSERTITEM из русского GOTHIC.DAT с тестовым обработчиком WLD_INSERTITEM. Проверены координаты во время вызова, восстановление позиции и повторное связывание. Протоколы — work/logs/waynet-final-build.log и work/logs/waynet-tests.log. Проверка журнала после запуска через `./Archolos.command --run` выполняется командой `python3 tools/check_session.py`.

## Завершение первого разговора

Пользователь подтвердил работу диалогов. В сеансе 19:17 Йорн, Тимо и Флора прошли открытие с partnerSeen=1 и завершение с heroInvisible=0.

В русской версии 2.0 ZS_TALK выставляет AIVAR[4] герою и NPC. Пока ZS_TALK_LOOP не увидит собеседника в OCINFORMATIONMANAGER.NPC, он возвращает LOOP_CONTINUE без сброса этого флага. ISHEROINVISIBLE при этом блокирует B_ASSESSTALK. Очередь AI имеет приоритет над tickRoutine и может закрыть окно до первого вызова цикла.

Теперь при открытии диалога в состоянии ZS_TALK запускается первый шаг исходного цикла, если в DAT есть ZSTALKBUGFIX2 и скрипт ещё не видел партнёра. Тест в ZenKit использует скрипты из KM_ScriptsRU.mod, моделирует адрес собеседника и окончание диалога, исключает вызовы анимации. Дважды воспроизведено ожидание в течение 60 вызовов и снятие флагов после корректной последовательности.

Проверка в игре — `./Archolos.command --run`, новая игра, дождаться окончания вступительного разговора, подойти к Йорну у SHIP_JORN_02. В work/session-hardcore/log.txt проверить [Talk] opened с partnerSeen=1, finished с heroInvisible=0 и повторный ZS_TALK после клика. Исправление не восстанавливает задним числом уже пропущенное открытие окна в старом сохранении.

## Уведомления LeGo

Строка CALL SI из сеанса 18:50 воспроизводила текст xcdxee... со скриншота. Декодер теперь переводит последовательности \xHH в байты шрифта. На исходной строке получено «Новое задание: Под палубой». Сборка и тесты прошли, протоколы work/logs/ai-text-build.log и work/logs/ai-text-tests.log. Проверить вывод в HUD при следующем запуске.

## Диалоги и субтитры

ARM64-сборка обновлена. Видеоплеер читает INTROKM.SRT и OUTROKM.SRT, подставляет строки активного DAT и выводит жёлтый текст на тёмной панели. Проверены 18 и 4 интервала соответственно через `./tools/check_native.command`. Протоколы в work/logs/subtitles-test.log и work/logs/talk-build.log. Ввод сохраняет короткое нажатие до ближайшего кадра при неизменной цели NPC. Скриптовые ограничения сохранены.

Проверка через `./Archolos.command --run` в терминале macOS. Дождаться 00:11,557 во вступлении, на корабле без оружия выбрать NPC и нажать ЛКМ. В work/session-hardcore/log.txt искать [Video] и [Talk]. В среде агента MTLCreateSystemDefaultDevice снова вернул nil.

**Этап 3 — корабль и управление подтверждены пользователем.** Новая игра запустилась в нативной сборке ARM64 Metal с Hardcore на сложности «Эксперт». Следующие проверки — первый диалог, инвентарь, сохранение в свободный слот и восстановление прогресса. Локальная копия проверенного бинарника и контрольная сумма лежат в `work/checkpoints/ship-131272d0/`. Игровые данные и сохранения в неё не входят.

## Сеанс 18:50 и следующая сборка c92061ec

В 20261222-185047-13629.log есть старт новой игры. Восемь категорий из таблицы KNOWN_ISSUES.md дали ноль сообщений. Проверка обоих журналов — `python3 tools/check_session.py work/logs/*183203-4721.log work/logs/*185047-13629.log`.

В work/build собрана версия c92061ec с поиском музыки в .oga и выводом PRINTS_EXT_QUEST через HUD. Запуск — `./Archolos.command --run`. Тест `./tools/check_native.command` прошёл, включая декодирование Tempest всех 70 треков KM_Music.mod и проверку нулевой длительности NOSOUND.OGA. Протоколы — work/logs/media-default-build.log и work/logs/media-check.log. В игре проверить музыку меню и корабля, уведомление «Новое задание: Под палубой» и отдельно запись в журнале. Цвет и эффект исчезновения LeGo не воспроизводятся.

## Предыдущая сборка

Локальные коммиты OpenGothic 65f4bea9 и 1f1b1945 собраны для ARM64 в work/build-fix и work/build. Запуск через `./Archolos.command --run` использует обновлённый work/build. Ранее подтверждённый запуск корабля относится к 131272d0. Контрольная сумма локальной копии этой версии проверена.

- Нативное исправление флагов предметов сравнили с выполнением UNFUCKITEMFLAGS_HOOK в ZenKit на 30 комбинациях. Все совпали. Тест использует изолированный узел списка и предмет из реального GOTHIC.DAT.
- Проверены порядок тем журнала, выбор и выключение музыкальных зон, очередь параметров и вычисление адреса собеседника по символам DAT. Для смены лица подтверждена сигнатура вызова, визуальная проверка ещё нужна.
- Повторно прошли тесты русских меню, Hardcore и загрузки семи миров. Протокол — work/logs/compat-final-check.log.
- Проверить открытие инвентаря, лица персонажей и журнал, затем сохранение в свободный слот и повторную загрузку.

## Исправления загрузки

В первой пользовательской сессии открыто меню. После «Новой игры» произошёл возврат в меню из-за ошибки чтения zCMaterial. Исправлен разбор заголовка бинарного архива в ZenKit. Число материалов 3338 начинается с байта 0x0A при хранении младшим байтом вперёд. Раньше он терялся вместе с переводами строк. Исправленный zenkit::World::load прочитал все семь миров. В MAINLAND загружено 3338 материалов, 1110680 вершин и 45 корневых объектов. Это тест чтения, без рендера и симуляции.

Установленный DLC теперь активируется через Archolos.command. На уровне VM протестированы HARDCORE=1, SAVE_VERSION=102, меню сложности, переход к подтверждению и восемь страниц пользовательских настроек. Сборка ARM64 выполнена повторно. Вызов тестов — `./tools/check_native.command`. Патч ZenKit хранится в коммите OpenGothic 9251590a и применён к рабочей копии без смены закреплённой ревизии. Код Hardcore — 131272d0.

## Запуск Hardcore в 18:32

В 20261222-183203-4721.log подтверждены Hardcore в обеих VM, выбор 0 («Эксперт»), Hardcore_Difficulty=0 в игровом скрипте и Save version 102. Пройдены MeshAndBsp, VobTree, WayNet, EndMarker. Выполнялись STARTUP_ARCHOLOS_MAINLAND и INIT_GLOBAL, создан PC_HERO, LeGo сообщил об успешной инициализации. В 18:35 пользователь подтвердил корабль и управление. Падения не зафиксировано. Ошибки инвентаря NPC и виртуальной памяти остаются открытыми.

## Предыдущая проверка меню

 Release ARM64 с Metal, Vulkan выключен. Проверены file, lipo и otool. Сборка завершилась на 100% (work/logs/rebuild-181932.log). В пользовательском запуске 18:21 Metal определил Apple M4 Pro, затем ZenKit остановился при создании MENU_MAIN. В исходном MENU.DAT перевода 0.3.6 отсутствует символ по адресу 28224. Исправление восстанавливает прототип в памяти, не меняя архив или ZenKit. На тех же данных контрольная сборка теста без исправления воспроизвела исключение. С исправлением ZenKit создал 11 элементов, подтверждены «Новая игра» в CP1251 и оба пункта переводчиков. Движок пересобран (work/logs/menu-build.log). В 18:24 пользователь подтвердил запуск игры. Журнал 20261222-182432-3325.log подтверждает Apple M4 Pro, восстановление MENU_MAIN и компиляцию шейдеров за 24 с. Отображение кириллицы в диалогах требует отдельного подтверждения. FPS не измерен.

Повторить проверку меню из корня проекта без GPU

```sh
clang++ -std=c++20 -arch arm64 -Wall -Wextra -Werror -DZKNO_REM=1 -D_ZK_WITH_MMAP=1 -Igame -isystem lib/ZenKit/include tests/archolos_ru_menu.cpp work/build/lib/ZenKit/libzenkit.a work/build/lib/ZenKit/vendor/libsquish/libsquish.a -lz -o work/menu-check && work/menu-check work/native-ru/Data/KM_ScriptsRU.mod
```

## Подтверждено локально

- MacBook Pro, Apple M4 Pro, CPU 8P + 4E, GPU 16 ядер, 24 ГБ. macOS 27.3 (26C62), arm64, Xcode 27.3 (27C47), glslangValidator 16.7.0. Доступны Git, Homebrew, make, Swift, Clang, Python 3 и Fish. Установлен CMake 4.5.2. Для стандартного генератора достаточно make.
- World — ARM64. Повторный запуск проверки семи сеток дал исходные количества вершин и треугольников. Это отдельный просмотрщик.
- Все 26 архивов профиля сверены побайтно со Steam до коррекции метки шрифтов. После коррекции у KM_FontsRU.vdf отличается только байт 281 (нумерация с единицы). В Steam ничего не записывалось. В профиле 17 MOD, русские тексты и шесть польских речевых архивов.
- GOTHIC.DAT содержит 239342 символа, 317 объявлений внешних функций, Ikarus 10203 и LeGo 2.7.0. MENU.DAT содержит 2154 символа и 7 внешних объявлений. Число объявлений не показывает количество отсутствующих реализаций. Для GOTHIC.DAT, MENU.DAT и OU.BIN единственный источник в профиле — KM_ScriptsRU.mod.
- Проверены строка «Новая игра» в CP1251, имя Марвин в OU.BIN и ширины знаков этой строки меню в восьми FNT. Визуальная проверка ещё нужна.
- PC_HERO объявлен как экземпляр. Для ARCHOLOS_MAINLAND.ZEN найдены STARTUP и INIT, имя мира встречается в KmLib.dll. Выбор точки старта предварительный. Появление на корабле не проверено.

## Сверка с форком

Изучены доступные через веб файлы [ветки](https://github.com/Lu2cz/OpenGothic/tree/archolos/performance-v092), включая README, AGENTS, архивный ARCHOLOS_DEVELOPMENT, [среду](https://github.com/Lu2cz/OpenGothic/blob/archolos/performance-v092/docs/archolos/environment.md), [восстановление](https://github.com/Lu2cz/OpenGothic/blob/archolos/performance-v092/docs/archolos/recreate-workspace.md), [план](https://github.com/Lu2cz/OpenGothic/issues/1) и часть run_archolos_city.py. База v0.92, ориентир 1.2.11 с Ikarus 10202. Синтетический тест города не доказывает прохождение. Локальная база 67293f4d. Сравнение с v0.92 до локальной правки показывает 92 изменённых файла, +9105/−294. Подмодули Tempest fb9fa22d и ZenKit 6fa71bfb совпадают с документацией. Тесты форка скачаны, полный набор не запускался. Настройки сборки взяты из руководства с явным arm64.

[CommandLine](https://github.com/Lu2cz/OpenGothic/blob/archolos/performance-v092/game/commandline.cpp) проверяет каталог скриптов. [Gothic](https://github.com/Lu2cz/OpenGothic/blob/archolos/performance-v092/game/gothic.cpp) добавляет .DAT к Game. [Resources](https://github.com/Lu2cz/OpenGothic/blob/archolos/performance-v092/game/resources.cpp) использует VDF как фильтр MOD, сортирует MOD перед VDF. [ZenKit в документированной ревизии](https://github.com/Lu2cz/ZenKit/blob/6fa71bfbd8f3c349be59bbc485f3e7bac7fa3961/src/Vfs.cc) при OLDER сохраняет первую запись с равной датой. Поэтому только в локальной копии увеличена метка DOS шрифтов на один шаг. Проверить фактический выбор после сборки.

[Upstream 231](https://github.com/Try/OpenGothic/issues/231) и [689](https://github.com/Try/OpenGothic/issues/689) описывают виртуализацию 32-битных адресов. До изменения VM проверить существующие реализации форка и собрать трассу инициализации.
