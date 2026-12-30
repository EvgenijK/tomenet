# SV-C026-001 — Стрельба и её отмена

Статус: принят пользователем в составе C026 на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Возможности: `capability.combat.fire`, `capability.combat.cancel-fire`.
Зависимости: C018/C019, input/profile options C005/B; интеграция 005 и evidence 006.
[Контракт](source-contract.md#direction) · [Snapshot](coverage.json).

1. Подключить gameplay Fire: normal `f`, roguelike `t`, raw command `f`,
   соответствующее явное действие native UI. Fire всегда начинает свежий
   direction flow, без использования `command_dir` и без выбора ammo.
   Использовать production C019 и вложенный hostile target C018.
2. Передавать `1..9`, acquired `10` и acquired/manual `11` в исходном виде:
   `PKT_FIRE=75` + dir byte. Не вычислять доступность цели локально и не
   заменять `10/11` на `5`. `*` завершает target child результатом `5`.
3. До готового направления отмена/недопустимая клавиша не отправляет FIRE;
   TARGET packets вложенного выбора допустимы. После `FIRE(11)` запрос
   `PKT_DIRECTION` — отдельное вхождение C019: его отмена не откатывает FIRE.
4. Сохранить generation/owner, busy deferral, backpressure и exact-once
   отправку. Серверное отклонение и отсутствие боеприпасов не превращать
   в локальный успех. Resize/redraw/focus не повторяют действие.
5. Учесть `obligation.combat.fire.option-regression-no-defense-sfx`:
   оба значения option slot 95 должны пройти через настоящий Fire caller,
   OPT→server `sfx_defense`→защитный звуковой event/его отсутствие.
   Проверка parser или проигрывание sample эту регрессию не заменяют.
   В автоматике звук не выводить на рабочие устройства. Условия достижимости
   и фактическое evidence фиксируются в 006; editor опции остаётся C049.

Минимальные core проверки добавлять в существующий production entry point,
без отдельной реализации Fire для тестов. Приёмка — в проверенных Linux
границах по 006, с отдельным учётом отмены и серверного результата.

[Legacy caller](../../../src/client/c-cmd.c#L8925) ·
[Sender](../../../src/client/nclient.c#L7833)

## Результат реализации, 2026-12-11

Production SV путь реализован. Linux build/core и actual local-server
normal/software/wide r4, roguelike/OpenGL/small r5 прошли в описанном объёме.
Границы по Steal, C053/C055 и Windows сохраняются в общем отчёте.
[Evidence](../../sv-c026-evidence.md) · [Реестр 11/45](implementation-evidence.json) ·
[Native UI](visual-review.md) · [Review](review.md).
