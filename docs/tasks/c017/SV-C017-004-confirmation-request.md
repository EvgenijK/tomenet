# SV-C017-004 — Подтверждение CFR

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement

Owned outcomes: `capability.request.answer-cfr`, `capability.request.cancel-cfr`,
result/lifecycle/wire. Зависимость:001; abort005, native controls006.

## Работа

1. Перенести точную `get_check3` semantics в production SV interaction:
   default0 принимает только Y/y/N/n, остальные keys оставляют pending;
   default1 любой key кроме N/n означает YES; default2 любой key кроме Y/y
   означает NO. В том числе Escape/Enter проходят эти правила.
2. Старые серверы и точная версия4.5.6.0.0.1 не присылают default byte:
   использовать0; на более новой версии читать byte. Не применять временное
   Escape→NO / default-only-on-Enter как окончательный контракт.
3. Pointer Yes/No — explicit semantic choices того же owner; generic close/X
   не может отправлять универсальный NO. UI отражает strict/default режим и
   не скрывает фактический результат Escape. Abort следует005.
4. Reply CFR с исходным ID и signed32 boolean result однократно через001.
   Наличие outcome `cancel-cfr` не означает, что strict0 обязан закрываться
   по Escape. Новое безопасное подтверждение поверх defaultYES не добавлять
   без изменения пользовательского контракта.

## Минимальная проверка и готовность

Production interaction: по различающему примеру default0/1/2, включая Escape,
явные Y/N и typed wire bytes. Version decoding покрывается001, lifecycle005.
Готовность — keyboard и pointer используют один default-aware owner. Linux;
проверки core объединяются с остальными request flows.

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
