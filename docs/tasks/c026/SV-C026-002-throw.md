# SV-C026-002 — Бросок предмета и его отмена

Статус: принят пользователем в составе C026 на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Возможности: `capability.combat.throw`, `capability.combat.cancel-throw`.
Зависимости: C021 selector/items, C018/C019; 005/006.
[Контракт](source-contract.md#throw) · [Snapshot](coverage.json).

1. Подключить `v`, сохранив baseline caller и возврат к реальному родителю.
   В cmd_inven legacy контекстного Throw нет; новый native context action
   не является обязательством baseline. Выбор: inventory-first, inventory/equipment,
   extra/name, UNPREFER_SUBINVEN; без tester-фильтра известных типов.
   Сохранить name/tag/uppercase/newest и допустимые bag paths selector C021.
   Не открывать floor selector самостоятельно, если caller его не разрешает.
   Bag menu `v` в legacy отключён: новый Throw action в Bag context menu
   не обязателен; это не запрещает общий selector path к bag ID.
2. После выбора всегда начать свежий direction/target C019/C018, независимо
   от предварительного `command_dir`. Хранить исходный wire slot и identity,
   generation/revision и bag generation; проверить актуальность перед send.
   Смена предметов во время выбора не должна направить команду новому item.
3. Сериализовать ровно `PKT_THROW=87`, dir byte, signed i16be item.
   Общий item sender с порядком slot→dir не подходит. Поддержка signed wire
   не означает разрешить отрицательный slot в пользовательском selector.
   Bag ID не переписывать: текущий сервер может отвергнуть item>=INVEN_TOTAL;
   успешное метание из bag не обещать и сервер не расширять.
4. Отмена item/verification/direction/target до завершения не отправляет
   THROW, восстанавливает parent и безопасно завершает scoped macro tail.
   Уже отправленные TARGET допустимы; отмена отдельного server direction
   после `THROW(11)` не отменяет исходный пакет. Соблюсти no-duplicate,
   backpressure и server authority по 005.

Core минимум: точный порядок/знаковость bytes, исходный slot, обе стадии
отмены, stale item и single enqueue через production-путь. Проверки shared
selector сами по себе не принимают Throw caller; итог фиксируется в 006.

[Legacy caller](../../../src/client/c-cmd.c#L8934) ·
[Sender](../../../src/client/nclient.c#L7840) ·
[Server receiver](../../../src/server/nserver.c#L13082)

## Результат реализации, 2026-12-11

Production SV путь реализован. Linux build/core и actual local-server
normal/software/wide r4, roguelike/OpenGL/small r5 прошли в описанном объёме.
Границы по Steal, C053/C055 и Windows сохраняются в общем отчёте.
[Evidence](../../sv-c026-evidence.md) · [Реестр 11/45](implementation-evidence.json) ·
[Native UI](visual-review.md) · [Review](review.md).
