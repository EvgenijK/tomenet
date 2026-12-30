# SV-C026-005 — Native input, родители и scoped macros

Статус: принят пользователем в составе C026 на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Supporting task для 001–004, без новых capability IDs.
Делается вместе с первыми flows, а не после завершения всех callers.
[Контракт](source-contract.md#sv) · [Snapshot](coverage.json).

1. Соединить semantic actions, gameplay bindings и native меню с production
   flows 001–004. Признанный keymap command не должен молча теряться в app.
   Сохранить normal/roguelike, raw bypass и существующие контекстные значения
   букв. Не перехватывать игровой ввод у chat/text/number fields и чужого child.
2. Использовать текущие C018/C019/C021/Use seams без Term-буфера и legacy globals.
   Явно хранить owner, stage, generation, parent и устойчивый selected item.
   Сеть продолжает работать, C017 requests и другие server children получают
   прежний приоритет; busy deferral не теряет и не повторяет intent.
3. Enqueue — граница принятой отправки. Backpressure не закрывает interaction
   с фиктивным успехом и не создаёт auto-retry duplicates. Disconnect,
   stale generation/item, abort и kick очищают принадлежащие flow continuation.
   Отмена target/direction и parent restoration соответствуют конкретному caller.
4. Проверить caller-specific PRF/macro path в существующем scoped runtime:
   command/hybrid/normal ограничения, raw, недостающий item, отмена и безопасное
   потребление хвоста. Полный произвольный playback, WAIT/XWAIT и редактор C053
   сюда не включать; shared selector PASS не заменяет проверку combat caller.
5. Новые surfaces строить из UI-kit, стили/размеры/компоновка — в JSON;
   данные, validation и ввод — C. Не создавать обязательный combat экран,
   если существующих меню, selector и direction UI достаточно. В списках
   стрелки и Num4/8/6/2: press/hold/release, no-wrap на обеих границах;
   горизонтальное перемещение при соответствующей компоновке.
6. Сохранить существующий Use(TV_SPIKE), target и item surfaces. При применении
   ability child использовать текущие `abilityHelp`, верхний поиск, неизменную
   геометрию и основное действие внизу справа. UI не выводит выдуманный cooldown,
   боеприпас, доступность цели или результат команды из demo HTML.

Реализация преимущественно в SV; изменение legacy/общих файлов только при
необходимости текущего среза. Найденные посторонние улучшения — отдельно в
`docs/sv-improvements.md`. Адресные проверки и доказательства собирает 006.

## Результат реализации, 2026-12-11

Production SV путь реализован. Linux build/core и actual local-server
normal/software/wide r4, roguelike/OpenGL/small r5 прошли в описанном объёме.
Границы по Steal, C053/C055 и Windows сохраняются в общем отчёте.
[Evidence](../../sv-c026-evidence.md) · [Реестр 11/45](implementation-evidence.json) ·
[Native UI](visual-review.md) · [Review](review.md).
