# SV-C025-005 — Минимальные Linux-проверки и реестр результата

Статус: принят пользователем в составе C025 на Linux, 2026-12-11; [решение](../../sv-stage-c025-acceptance.md).
Labels: enhancement

Зависимости —001–004.
Возможности — supporting evidence для6 capabilities /24 obligations.
[Снимок](coverage.json) · [Контракт](source-contract.md#evidence) · [Q1](questions.md#q1).

1. Дополнить только необходимый минимум существующих core checks, вызывающий
   production SV paths. Приоритеты: activation uses_dir/slots/chemical child;
   Use dispatch equipped/carried/bag и supplied book/kit; choose-only request,
   exact reply/cancel, fragmented input, owner resume, stale identity,
   backpressure и отсутствие повторов.24 obligations не означают24 новых теста;
   не писать отдельную реализацию rules только для тестов.

2. Проверить штатные новые Linux входы с normal/roguelike keys, применимыми
   scoped PRF, name/tag/uppercase, отменой, press/hold/release и no-wrap.
   Сверить exact packets и авторитетный результат настоящего сервера для
   достижимых gameplay activation/Use веток. Send acceptance отдельно от
   успешного эффекта. У PKT_SPELL на штатном сервере недостаёт caller и
   business continuation; это явное ограничение, не PASS от fixture.

3. До автоматических SDL запусков прочитать tests/README.sv.md. Использовать
   штатный невидимый entry point или tests/sv_test_display.py для прямого
   запуска; не выходить на рабочий display при ошибке. Linux — обязательная
   платформа, Windows/MinGW/Wine deferred по platform-validation.md.
   Расширение набора проверок, новый harness/suite и broad matrix требуют
   предварительного согласования и этой задачей не разрешаются.

4. Для каждого из24 obligation IDs указать конкретный результат, источник
   evidence и ограничения: pending/partial/unavailable сохраняются честно.
   Проверка shared selector или C024 cast сама по себе не доказывает C025
   caller. На server-spell отдельно отметить version/level wire ограничения и
   отсутствие штатного игрового roundtrip. По принятому решению Q1 проверять
   соответствие старому клиенту; незавершённый server continuation не является
   blocker этой клиентской приёмки и не входит в реализацию C025.

5. Зафиксировать revision/build freshness, affected Linux regressions и итог
   новых surfaces; при изменении кода обновить существующий graphify graph.
   Не менять canonical allocation/статусы автоматически по core PASS.
   Пользовательская приёмка остаётся отдельным решением, C026/C027/C053 не
   получают покрытия от этого этапа.

## Результат реализации, 2026-12-10

Production SV путь реализован. Финальная Linux сборка, существующие core
map-ingress/spells checks и локальные server journeys normal/software r9 и
roguelike/OpenGL r8 прошли. Соблюдена граница PKT_SPELL по Q1; server feature
не дорабатывался.

[Общий отчёт](../../sv-c025-evidence.md) ·
[Реестр6/24](implementation-evidence.json) · [Native UI](visual-review.md).
