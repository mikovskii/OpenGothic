"""Summarize script diagnostics from one or more OpenGothic launches."""
from pathlib import Path
import re
import sys

checks = {
    "Инвентарь NPC": r"unbound member OCNPC\.INVENTORY2_OCITEMCONTAINER_CONTENTS",
    "Недействительный список": r"List_ForFS: No valid pointer",
    "Собеседник": r"translation failure: 0x0*aac478\b",
    "Музыка Карин": r"SEARCHVOBBYNAME_G2\(FISHERS[234]?_KAR\)",
    "Смена лица": r"illegal access .*NPC_CHANGEFACE\.HEADTEX",
    "Поля NPC": r"unbound member OCNPC\.BITFIELD",
    "Журнал заданий": r"not implemented call \[LOG_MOVETOTOP\]",
    "Настройки Ikarus": r"TODO: mem_(?:setgothopt|gothoptexists|gothoptaectionexists)",
    "Имя точки навигации": r"memory_instance::get_string ZCWAYPOINT\.NAME",
    "Чтение заглушки WayNet": r"translation failure: 0x0*bad40030\b",
    "Неподдерживаемая структура WayNet": r"\[WayNet\] unsupported",
    "Указатель игрока при вставке": r"translation failure: 0x0*ab2684\b",
    "Вставка объекта не реализована": r"not implemented call \[WLD_INSERTOBJECT\]",
    "Создано временных объектов": r"\[ScriptVob\] inserted ",
    "Модель передана NPC": r"\[ScriptVob\] attached ",
    "Удалено временных объектов": r"\[ScriptVob\] deleted ",
    "Ошибки временных объектов": r"\[ScriptVob\] (?:missing|unsupported|invalid|failed)",
    "Мир временного объекта": r"unbound member OCNPC\._ZCVOB_HOMEWORLD",
    "Поиск списков объектов": r"SEARCHVOBLISTBYNAME_G2\(",
    "Сортировка": r"TODO: QSORT_G2",
    "Загрузка музыки": r"Unable to load music |Missing music track:",
    "Пропуск PRINTS_EXT_QUEST (32778)": r"skip ai-call: CALL SI [^\n]* 32778\b",
    "Переполнение секции f590": r"overflowed in section f590\b",
    "Найдено групп VOB": r"\[VobList\] found name=",
    "Изменения видимости или столкновений": r"\[VobList\] applied name=",
    "Сортировка нескольких адресов": r"\[VobList\] sorted count=",
    "Нет статической модели": r"\[VobList\] no static mesh",
    "Ошибки списка VOB": r"\[VobList\] (?:invalid|unsupported|missing)",
    "Ошибка загрузки или падение": r"loading error:|---crashlog",
    "Ошибки новых обработчиков": r"missing native NPC|EnableMusicZone: unknown zone|MEM_SetGothOpt: invalid option",
}


def summarize(path):
    data = path.read_bytes().decode("utf-8", "replace")
    print(path.name)
    if "Game version:" not in data or "LeGo 2.7.0 wurde erfolgreich initialisiert" not in data:
        print("Инициализация скриптов не подтверждена. Сравнение преждевременно.")
    for label, pattern in checks.items():
        print(f"{len(re.findall(pattern, data, re.I)):6}  {label}")


if __name__ == "__main__":
    paths = [Path(arg) for arg in sys.argv[1:]]
    if not paths:
        paths = sorted(Path("work/logs").glob("20*.log"), reverse=True)
        paths = [p for p in paths if b"OpenGothic v" in p.read_bytes()[:16384]][:1]
    if not paths:
        sys.exit("Не найден журнал запуска OpenGothic")
    for path in paths:
        summarize(path)
