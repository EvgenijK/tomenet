# SV-C026-004 — Sip, Telekinesis и Cloak

Статус: принят пользователем в составе C026 на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Возможности: `capability.combat.sip`, `telekinesis`, `cloak`.
Зависимости: admission/router/session send, 005/006.
[Контракт](source-contract.md#immediate) · [Snapshot](coverage.json).

1. Подключить `_`→Sip, `p`→Telekinesis и `V`→Cloak в обоих keysets,
   raw/scoped macro и явных native actions. Каждая команда без локальных
   item/direction/confirm prompts отправляет один byte: 167, 168 или 171.
2. Sip не использует селектор бутылки/зелья: это питьё из фонтана текущей
   клетки. Вода, наличие фонтана, эффект и затраты остаются серверными.
3. Telekinesis сохраняет существующий protocol intent. Текущий
   `Receive_telekinesis` делегирует `Receive_mind` и `change_mind`; это открытие/
   закрытие mind или изменение существующей связи. Не реализовывать старую
   неактивную ветку, новый выбор предмета/цели или новый серверный контракт.
   Если сервер присылает самостоятельный запрос, отвечать штатным owner C017–C021.
4. Cloak запрашивает переключение, но не меняет локально статус до ответа
   сервера. Скрытность, ограничения и сообщения приходят через существующие
   presentation updates. Не создавать дополнительные cancel capability IDs
   у однобайтовых действий без стадии ввода.
5. Соблюсти input admission, generation, busy states и exact-once enqueue.
   Held/repeated input обрабатывается по baseline и текущему router; redraw
   и восстановление focus не считаются новым вызовом. Проверить явный отказ
   очереди, disconnect и отсутствие client-side optimistic success.

Минимальные production core проверки проверяют три bytes и admission;
реальные серверные результаты и ограничения фиксируются в 006.

[Legacy callers](../../../src/client/c-cmd.c#L10590) ·
[Server Telekinesis](../../../src/server/nserver.c#L15758) ·
[Mind effect](../../../src/server/nserver.c#L15924)

## Результат реализации, 2026-12-11

Production SV путь реализован. Linux build/core и actual local-server
normal/software/wide r4, roguelike/OpenGL/small r5 прошли в описанном объёме.
Границы по Steal, C053/C055 и Windows сохраняются в общем отчёте.
[Evidence](../../sv-c026-evidence.md) · [Реестр 11/45](implementation-evidence.json) ·
[Native UI](visual-review.md) · [Review](review.md).
