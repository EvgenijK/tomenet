# SV-C016-009 — Evidence и готовность этапа

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent


Зависимость: результаты001–008 и010. Учётная задача, без новых owned IDs и без
отдельного набора тестов. Подготовить итог после реализации, сейчас PASS нет.

## Работа и готовность

1. По canonical `docs/capabilities/native-coverage.json` сохранить denominator
   C016: **9 outcomes / 28 obligations**. `read-live` имеет result/lifecycle/wire/
   allocation-checks, остальные восемь — result/lifecycle/allocation-checks.
   Prerequisite всех девяти — `capability.messages.read-occurrences`.
   Planning и source reconciliation не повышают canonical runtime statuses.
2. Собрать в сводку production callers/revision/build, команды уже необходимых
   Linux core checks, expected/actual bytes/routes/retention/effects, native
   достижимость и принятые UX решения. Различать checked/pending/failed для каждой
   obligation и actual enabled branch. Не запускать broad verification matrix.
3. Отдельно зафиксировать late integration: C003 notes/clone + C029 source;
   C004 preference messages; C012 DA-09; C015 interleaved parent;
   C007/C013 lamp/SOUND triggers. Дать backlinks и явный later evidence owner
   для SOUND/idle audio C055, chat C028, export C029, death/final review C032,
   copy C042, capture C061, macro C053 и option callers C044/C045/C047/C049.
   Поздние evidence не переоткрывают автоматически принятые предыдущие этапы;
   pending branches не получают PASS из наличия seam.
4. Итог этапа включает 9 native user outcomes и применимые поздние связи;
   runtime результат, canonical registration и явная пользовательская приёмка
   фиксируются отдельно. Linux — текущая обязательная платформа, Windows
   deferred по действующему правилу, прежние evidence сохраняются.

## Уточнение после review2026-11-30

Включить отдельную панель010 и встроенный search006/008. Проверяемый результат:
три кнопки одной панели, две context-aware entry histories и source-defined
Find/Mark/regex с точным cancel/reset. Сохранить9/28:010 — дополнительный
implementation caller read-live, не десятый canonical outcome. Полный перечень
late seams — [распределение](stage-distribution.md). Отсутствующие поздние
callers не принимаются по seam PASS и не переносятся автоматически в C016.

## Итог — 2026-11-30

Подготовлены [сводка](../../sv-c016-evidence.md),
[28 exact obligation IDs](implementation-evidence.json) и
[независимый review](review-implementation.md). Denominator9/28 и hashes всех
четырёх canonical JSON совпадают с исходным planning snapshot. Final native
r9/r10 используют одну observer binary и актуальные126 production objects;
источники не менялись во время запусков. Обе команды — PASS16/exit0.
Full ASan/UBSan/LSan core PASS; final кадры просмотрены. Graphify обновлён.

Результаты представлены как scoped evidence, не автоматический canonical PASS.
SOUND/actual idle audio и C028/C029/C032/C042/C053/C061 actual callers остаются
своим поздним владельцам. R3 failure не скрыт: normal22 cleanup исправлен,
исходный small/OpenGL сценарий повторно прошёл. Пользовательская приёмка не заявлена.

## Comments

2026-11-30: по поручению пользователя добавлены [visual review](visual-review.md)
и follow-ups [011](SV-C016-011-history-window-appearance.md)/
[012](SV-C016-012-history-reading-presentation.md). После исправлений включить
disposition V01–V07 и actual final пары. Сейчас source/native comparison
подготовлен, browser/native pair и visual closure pending; это не отменяет
scoped functional evidence и не повышает canonical statuses.

### Исправления оформления историй 011/012 — 2026-11-30

011/012 реализованы, scoped actual local-server verification r3 wide/software
и r4 small/OpenGL —23 шага/exit0, неизменные sources. [Disposition V01–V07 и кадры](visual-review.md#исправления-и-проверка--2026-11-30).
Browser/native reference pair и пользовательская визуальная приёмка pending;
canonical statuses, исходный denominator9/28 и поздние owners не меняются.

### Повторный review: исправления R1/N1 — 2026-12-01

[R1 в012](unread-fix-spec.md) и [N1 в013](SV-C016-013-message-status-reactions.md)
реализованы отдельными от авторов постановок агентами, затем независимо
перепроверены. [Итог](review-fixes-2026-12-01.md): Linux build, existing core
с ASan/UBSan/LSan, integrated unread UI и actual-server small/OpenGL23 шага PASS.
Текущие sources/executable/126objects совпадают с final manifests.
`implementation-evidence.json` выше остаётся исторической записью первоначальной
реализации; свежие hashes и результаты двух исправлений указаны в новом отчёте.
Denominator9/28, canonical registry, поздние owners и user acceptance не менялись.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: evidence prepared, scoped Linux checks complete; registry и пользовательская приёмка отдельно, 2026-11-30.
