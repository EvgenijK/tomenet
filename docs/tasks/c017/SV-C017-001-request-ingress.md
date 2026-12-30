# SV-C017-001 — Приём запросов и typed reply lifecycle

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Общая result/lifecycle/wire основа всех9 outcomes; primary ownership в002–005.
Зависимость: существующий protocol/session/app. [Контракт](source-contract.md).

## Работа

1. Продолжить `protocol/server-request.c`, `protocol/protocol.c`,
   `session/session.c` и `app.c`, сохранив separation decoded changes → session
   state → interaction → typed reply. Не читать wire/legacy globals из UI.
2. Принимать AMT/NUM/STR/CFR и ID-less ABORT complete-only; сохранять signed32
   ID/value, prompt/control bytes, initial/min/max/default. CFR gate строго
   >4.5.6.0.0.1; absent default0. Partial input ничего не публикует, chained
   packet остаётся выровнен и применяется один раз.
3. Сохранять generation+sequence+kind identity. При busy request выбрать bounded
   deferral/backpressure в существующем owner без молчаливой потери/перезаписи;
   duplicate numeric ID не делает stale gesture актуальным. Queue exhaustion
   даёт явный result по ADR-0006, не fake completion.
   Ожидание второго request не должно блокировать следующий REQUEST_ABORT и
   обслуживание сети за pending change. Новая request queue не обязательна:
   допустима явная bounded exhaustion disposition по ADR-0006.
4. Output enqueue атомарный; pending result живёт через backpressure, commit
   завершает только свой request после успешного enqueue. Не пересчитывать
   повторно accepted input и не повторять reply при redraw/retry. Серверное
   отклонение/consumption остаётся authority сервера.

## Минимальная проверка и готовность

В существующем production core пути: fragmented request с последующим sentinel,
CFR обе стороны version boundary, exact typed reply и один output-pressure
retry/once-only case. Общий lifecycle с005; не создавать отдельную suite.
Готовность — проверяемый настоящий ingress/reply путь для002–006, с явными
busy/exhaustion/reset dispositions. Linux; расширение проверок отдельно.

## Результат реализации — 2026-12-01

Production-путь реализован в SV. Минимальные core cases добавлены в существующий
`sv-map-ingress-check`; Linux core ASan/UBSan/LeakSanitizer прошёл. Native input,
кнопки, resize, Ctrl aliases и Ctrl+L paste проверены адресным production probe.
Серверные результаты, review и точные late/pending границы — в
[общем evidence](../../sv-c017-evidence.md). Пользовательская приёмка и canonical
registration этим статусом не заявлены.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C017: [решение](../../sv-stage-c017-acceptance.md).
Поздние callers и canonical registration сохраняют отдельные границы.
