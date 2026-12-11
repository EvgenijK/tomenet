# SV-C018-002 — Hostile target, ручная позиция и отмена

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Primary ownership: `capability.target.select-hostile`,
`capability.target.select-position`, `capability.target.cancel` (9 obligations).
Зависимости:001 и существующий C005 keymap; lifecycle с005, UI с006.
[Контракт](source-contract.md), [snapshot](coverage.json).

## Работа

1. Реализовать неблокирующую SV target interaction с явным состоянием и
   смысловыми действиями. Start отправляет `Send_target(0)`; mapped direction
   отправляет d в candidate mode,128+d в manual mode. Server владеет target
   candidates/availability: клиент не строит выдуманный список из raster карты.
2. `p` переключает local manual mode; в ОБОИХ направлениях переключения wire128.
   `t`/`5` завершает выбор и отправляет5 либо133 в manual mode. Hostile/friendly
   serializer — type+s16 direction. Output admission/pressure не повторяет
   accepted action, не завершает interaction до сохранения обязательной команды.
3. Escape/q/unmapped non-command key завершает false и очищает target prompt
   без target-confirm и без выдуманного cancel packet. В отличие от look004,
   invalid direction не оставляет hostile loop открытым. Target UI не отправляет
   enclosing movement/fire/spell packet за caller.
4. Normal/roguelike keysets и C005 keymap вызывают один production owner.
   Сохранить применимые `taciturn_messages` и option consumers; серверные
   `auto_target`/`use_old_target` не подменять клиентским выбором. Полный macro
   runtime принадлежит C053; option editors — C045 (`taciturn_messages`)
   и C047 (`auto_target`/`use_old_target`).
5. Local accepted selection означает baseline completion, не ACK сервера.
   Server `target_set` может не прислать description на explicit hostile init;
   не ждать несуществующего ACK, не исправлять сервер ради UI и не показывать
   старую target-info позицию как новый подтверждённый результат.

## Минимальная проверка и готовность

В существующем production core пути пройти init/directions/p в обе стороны/
confirm5/133/cancel и exact bytes, включая один output-pressure retry. Проверить
различие unmapped hostile cancel и look retry; не дублировать keymap suite.
Native reachability и restoration принимаются с005/006; полные поздние callers
direction/movement/item/spell/combat остаются C019/C020/C022/C024/C026.
Linux; расширение проверок отдельно.

## Реализация и проверенный результат — 2026-12-01

`sv_app_target_action` и physical input вызывают один production owner для
hostile/manual target. Typed output сохраняет init0, directions,128 при каждом
`p` и confirm5/133; completion отделён от серверного игрового результата.
Новые ACK, local entity inference и server changes не добавлены.

Принятая под backpressure команда удерживается до enqueue. Отмена после
admitted init/navigation откладывается до их отправки, затем возвращает
cancelled без cancel packet. После admitted hostile confirm последующий
Cancel возвращает `SV_STALE`: wire-confirm и cancelled parent result не
смешиваются. Stale input другой generation не отправляет команду.

Default Linux build и production core cases в `sv-map-ingress-check` прошли,
включая exact bytes, toggle/cancel, pressure retry и pending confirm/cancel;
ASan/UBSan/LeakSanitizer core run также прошёл. Actual-server/native r3/r4
и review прошли. [Итоговое evidence](../../sv-c018-evidence.md) отделяет эти
результаты от поздних C019/C020/C022/C024/C026 callers, пользовательской
приёмки и canonical registration.
