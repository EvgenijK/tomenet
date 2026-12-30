# SV-C026-006 — Минимальные Linux-проверки и реестр результата

Статус: принят пользователем в составе C026 на Linux 2026-12-25. [Решение о приёмке](../../sv-stage-c026-acceptance.md).
Labels: enhancement

Зависимости: 001–005. Supporting evidence для 11 capabilities / 45 obligations.
[Snapshot](coverage.json) · [Контракт](source-contract.md#evidence).

1. Добавить только необходимый минимум в существующие core checks, вызывающий
   production SV paths. Приоритеты: wire FIRE/THROW/STEAL/SPIKE и три immediate
   bytes, Throw slot identity и dir→signed item, готовое направление только для
   Spike, cancel/target child, stale generation/item, backpressure и exact-once.
   45 obligations не означают 45 новых тестов; отдельная копия rules недопустима.
2. Адресно проверить реальные native входы на Linux с normal/roguelike,
   raw/scoped PRF, Throw name/tag/uppercase/newest где применимо, отменой на
   стадиях item/direction/target и press/hold/release/no-wrap в списках.
   Подключённый server direction после `intent(11)` учитывать отдельно от
   initial cancel. Сохранить sender/version branches и авторитетный rejection.
3. Для достижимых действий сверить exact bytes и авторитетный результат
   настоящего локального сервера: send acceptance, успешный эффект и отказ —
   разные результаты. Throw bag rejection не объявлять успешным метанием.
   Telekinesis сверять с текущей активной mind-веткой. Не заменять этот аудит
   синтетическим generic key request или самостоятельным вызовом sender.
4. Отдельно закрывать `obligation.combat.fire.option-regression-no-defense-sfx`:
   оба значения option slot 95 через OPT→server→реальный защитный consumer
   Fire. Различать отсутствие события, заглушённое устройство вывода и отсутствие
   подходящего боевого случая; последнее оставлять явным ограничением.
5. Linux обязателен; Windows/MinGW/Wine deferred по platform-validation.md.
   Перед SDL читать tests/README.sv.md. Штатный невидимый entry point либо
   tests/sv_test_display.py для прямого запуска, без рабочего display, focus
   и звука. Ошибка невидимого режима не разрешает desktop fallback.
6. Расширение набора проверок, новый harness/suite и broad matrix требуют
   предварительного согласования и этой задачей не разрешаются. Фиксировать
   применимость общих incoming obligations: новые combat intents — исходящие;
   fragmentation/sentinel относятся к фактически используемым incoming owners,
   не требуют изобретать ответ сервера нового типа.
7. Создать implementation evidence по каждому из 45 IDs с источником,
   результатом и ограничениями. Pending/partial/unavailable сохранять честно.
   Зафиксировать revision/build/resource freshness и адресные regressions.
   После изменения кода обновить существующий graphify graph. Canonical
   allocation/statuses автоматически не менять; пользовательская приёмка
   остаётся отдельным решением, C027/C049/C053 не получают PASS от этого этапа.

## Результат реализации, 2026-12-11

Production SV путь реализован. Linux build/core и actual local-server
normal/software/wide r4, roguelike/OpenGL/small r5 прошли в описанном объёме.
Границы по Steal, C053/C055 и Windows сохраняются в общем отчёте.
[Evidence](../../sv-c026-evidence.md) · [Реестр 11/45](implementation-evidence.json) ·
[Native UI](visual-review.md) · [Review](review.md).
