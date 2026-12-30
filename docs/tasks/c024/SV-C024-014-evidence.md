# SV-C024-014 — Необходимые Linux-проверки и реестр результата C024

Статус: принят пользователем в составе C024 на Linux,2026-12-10; [решение](../../sv-stage-c024-acceptance.md).
Labels: enhancement

Зависимости — 001–013; решения questions.md.
Возможности — Результаты34 outcomes /137 obligations, без изменения canonical allocation/статусов.
[Контракт](source-contract.md#evidence) · [Решения](questions.md) · [Снимок](coverage.json).

1. Собрать минимальный необходимый core охват через production SV decoder/model/bridge/interaction/sender в существующих entry points. Приоритеты: fragmented metadata/startup handoff, exact bytes и sentinels, case/name/limit, school callback send exceptions, bit identity, rune backstep, lifecycle и исправленные unsafe ветки.

2. 137 obligations — требования к outcome, а не требование137 тестов. Не добавлять suite/harness, зеркальные test-only rules, Windows/MinGW/Wine или широкую матрицу. Расширение набора проверок заранее согласовывается с пользователем.

3. После реализации провести адресную проверку фактических новых Linux surfaces и server roundtrips по применимым требованиям; автоматические SDL запуски только невидимо штатным entry point или tests/sv_test_display.py после чтения tests/README.sv.md. Фиксировать authoritative result отдельно от send acceptance.

4. Для каждого obligation записать конкретное evidence/disposition и ограничения. Отдельно учитывать обе keysets, safe_macros у cast-school, load-form-macros у mimic-form, новую press/hold/release/no-wrap навигацию и child cancellation. Unsupported historical peer/build branches не получают фиктивный PASS.

5. Зафиксировать source/build freshness и обнаруженные замечания; обновить source-contract и ссылки. Canonical statuses не менять автоматически. Runtime/core PASS и пользовательская приёмка — отдельные утверждения; поздние C025/C027/C053 callers остаются явно pending.

## Результат реализации,2026-12-09

Собраны production core/Lua/map checks, sanitizers и два невидимых actual-server journeys. Реестр сохраняет34 capabilities и все137 obligation IDs с адресным evidence и ограничениями; canonical acceptance statuses не менялись.

[Общий отчёт](../../sv-c024-evidence.md) · [Реестр34/137](implementation-evidence.json) · [Native UI](visual-review.md).
