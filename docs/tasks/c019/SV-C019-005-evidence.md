# SV-C019-005 — Проверки и evidence C019

Статус: [принято в составе C019](../../sv-stage-c019-acceptance.md), 2026-12-02.
Labels: enhancement, ready-for-agent

Зависимости — 001–004. [Planning snapshot всех обязательств](coverage.json)

## Работа

1. Дать необходимый минимум Linux core проверок через production-путь
   в существующем `sv-map-ingress-check` или подходящем существующем entry
   point. Переиспользовать ingress/session/input helpers. Связать
   `result`, `lifecycle` и `allocation-checks` с выполненными сценариями.
2. Зафиксировать, какие native Linux software/accelerated, resize/focus,
   disconnect и actual-server наблюдения получены. Незавершённое evidence
   отмечать pending. Если на локальном сервере нет штатного игрового
   действия, которое уже доступно в SV и вызывает `PKT_DIRECTION`,
   зафиксировать зависимость от реального caller. Core сценарий с входным
   packet доказывает клиентский путь, серверное выполнение требует
   самостоятельного подтверждения.
3. Проверки отдельных walk/run/tunnel/open/close/bash/disarm и их отмены
   отметить зависимостью от C020. Предметные, магические и боевые callers,
   а также expanded macros доказываются на своих этапах. Отразить это по
   применимым obligations без преждевременной регистрации готовности.

Текущая платформа — [Linux](../../agents/platform-validation.md).
Необходимый минимум проверок определяет [AGENTS.md](../../../AGENTS.md).
Расширение набора проверок согласовывается заранее. Автоматический SDL
запуск выполняется невидимо по [инструкции](../../../tests/README.sv.md).

[Итоговые прогоны и границы проверок](../../sv-c019-evidence.md).
