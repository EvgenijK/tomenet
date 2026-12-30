# SV-C018-003 — Friendly target как one-shot action

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Primary ownership: `capability.target.select-friendly` (2 obligations).
Зависимость:001, общая typed output граница002; lifecycle/UI с005/006.
[Контракт](source-contract.md), [snapshot](coverage.json).

## Работа

1. Подключить самостоятельный friendly action: `Send_target_friendly(0)`
   (type+s16 direction) и немедленный baseline return. Не копировать hostile
   modal loop, manual selection, confirm или ложную cancel obligation.
2. Normal/roguelike physical bindings вызывают один SV production action;
   server остаётся authority для availability/выбора friendly entity. Не
   выбирать сущность локально по player/map projection.
3. Enqueue — один раз, с явным output-pressure result/retry и generation fence.
   Resize/focus/redraw не повторяет action; disconnect прекращает старый output.
   Target-info updates после action проходят001 без выдуманного success ACK.

## Минимальная проверка и готовность

В общем production core случае проверить exact friendly0 bytes, immediate
completion и отсутствие modal/cancel output; использовать общий pressure/reset
case005. UI доступен через006. Healing/spell/combat callers принимают свои
end-to-end flows позднее; synthetic encoder или screenshot не принимает их.
Linux; отдельная suite и расширение проверок не назначаются.

## Реализация и проверенный результат — 2026-12-01

Friendly command `(` направлен в `SV_TARGET_FRIENDLY`: один type117+s16(0)
через production serializer, без modal loop, confirm и искусственной отмены.
Output pressure удерживает принятую action; завершение не ждёт server ACK.
Последующий TARGET_INFO поступает в общий typed ingress001 и виден как
immediate caption при default options, без обязательной записи в историю.

Default Linux build, production core cases `sv-map-ingress-check` и
ASan/UBSan/LeakSanitizer run прошли: exact friendly bytes, отсутствие active
modal owner и default no-history description regression. Actual friendly
server-result/native проверка r3/r4 прошла с реальным Ally и видимым caption.
[Итоговое evidence](../../sv-c018-evidence.md) фиксирует окончательные
наблюдения и границы. Healing/spell/combat combined flows остаются своим
этапам; пользовательская приёмка и canonical registration отдельно.
