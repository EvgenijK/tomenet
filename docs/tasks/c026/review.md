# C026 — независимая проверка исходников

Дата повторного ревью: 2026-12-14. Две независимые оси skill code-review.
Проверен текущий WIP относительно исходного HEAD задачи
`867dc05e8f169e2bc5aad2f881a7631a29400c5a`; коммитов после базы нет.
Команда: `git diff 867dc05e8f169e2bc5aad2f881a7631a29400c5a -- src/client/sv tests/sv/map-ingress.c lib/xtra/sv/ui/widget-settings.json`.
Пользовательские изменения AGENTS.md и исходные planning docs не входят в code diff.

## Standards

Найден и исправлен **P2**: смена локации удаляла retained combat intent,
сохраняя принадлежащий ему PRF-хвост. При полном output макрос `f6p` после
отмены Fire мог отправить Telekinesis уже в новой локации. Теперь continuation
очищается до удаления combat owner; чужие continuations не затрагиваются.
Основание — владение взаимодействием и безопасное потребление хвоста в
SV-C026-005. [Отчёт агента](../../../.scratch/sv-c026-rereview/standards.md).

Других actionable нарушений стандартов или smell findings не обнаружено.
Изменения изолированы в SV; регрессии вызывают production app/native/HUD/protocol.

## Spec

Независимо найден и исправлен тот же **P2** с PRF-хвостом.
Других actionable пропусков или scope creep агент не нашёл: сверены wire,
legacy direction semantics, Throw policy и серверная авторитетность.
[Отчёт агента](../../../.scratch/sv-c026-rereview/spec.md).

Дополнительная адресная проверка воспроизвела второй **P2**: клик по HUD
level badge открывал Skills поверх retained Fire, затем Fire отправлялся
при открытом Skills. Исправлены semantic admission `sv_app_skills_open()`
и HUD gate: pending combat сохраняет ввод до enqueue.
[Production repro обоих дефектов](../../../.scratch/sv-c026-rereview/lifecycle.md).

При первоначальной реализации 2026-12-11 исправлены два lifecycle finding:
independent ITEM opener откладывается при pending combat; stale Throw
очищает scoped macro tail. Тогда независимые reviews дали 0 findings;
они сохранены как исторические
[Standards](../../../.scratch/sv-c026-implementation/review-standards.md) и
[Spec](../../../.scratch/sv-c026-implementation/review-spec.md).

После правок повторного ревью прошли Linux build,
[map-ingress](../../../.scratch/sv-c026-rereview/map-ingress-final.log) и
[spells](../../../.scratch/sv-c026-rereview/spells-final.log).
Два коротких regression case добавлены в существующий core: location отменяет
Fire вместе с хвостом; semantic/HUD Skills блокируется до отправки Fire,
после enqueue открывается штатно. Новая suite не создавалась.

[Независимая проверка исправлений](../../../.scratch/sv-c026-rereview/runtime.md)
подтвердила оба исправления через production probe и не выявила новых замечаний.
Повтор существующего local-server сценария r6 normal/software/wide — PASS:
80 native шагов, 21 проверка, актуальные 154 production objects, drift отсутствует,
процессы остановлены. Roguelike/OpenGL/small r5 остаётся историческим прогоном
до этих правок и заново не заявляется.

Эта проверка исходников не подтверждает runtime, геометрию UI или фактический
Fire sound consumer. Они фиксируются отдельно в [evidence](../../sv-c026-evidence.md).

Итого: Standards — 1 P2 исправлен; Spec — 1 P2 исправлен (тот же дефект).
Дополнительный lifecycle review — ещё 1 P2 исправлен. Всего 2 уникальных P2;
незакрытых source замечаний нет.
