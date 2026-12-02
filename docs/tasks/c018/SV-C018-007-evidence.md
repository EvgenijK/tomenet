# SV-C018-007 — Покрытие и результаты C018

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).
Labels: enhancement, ready-for-agent

Сводит **8 outcomes / 20 obligations** из [snapshot](coverage.json).
Зависимости:001–006; подготовка документов не является runtime evidence.

## Работа и готовность

1. Для каждого exact canonical ID записать фактический production caller,
   result/lifecycle и применимые allocation-checks, version branches, artifact
   либо точный pending/deferred owner. Один общий сценарий может покрывать
   несколько obligations; не создавать отдельную suite на каждый ID.
2. Минимальный production core scope001–005: fragmented/chained target info,
   обе границы versions, target/look/friendly exact bytes, hostile cancel vs
   look retry, manual toggle и confirmation, message options, один общий
   pressure/interruption/reset flow. Encoder-only проверка не заменяет action.
3. Отдельно записать actual native input/rendering observations006; отсутствие
   выполненной visual/server проверки оставить pending. Не выдавать enqueue,
   local completion или прошлую TARGET_INFO позицию за server confirmation.
   Explicit hostile target может не получать нового description по baseline;
   новый ACK, server fix или optimistic target identity не вводятся.
4. C019 direction, C020 movement, C022 items, C024 spells, C026 combat, C028 chat,
   C045/C047 option editors, C053 macros и C061 capture принимают свои собственные
   combined flows; C018 предоставляет actual seams и точные pending boundaries.
   Принятые этапы не переоткрывать. Canonical statuses/allocation не менять
   автоматически из-за готовности локальных implementation tasks.
5. После реализации оформить `docs/sv-c018-evidence.md` с final source/build
   identity, выполненными результатами и ограничениями. Пользовательская
   приёмка и canonical registration остаются отдельными действиями.

Текущий scope — Linux; historical Windows conditions сохранены в snapshot,
Windows/MinGW/Wine deferred. AGENTS разрешает только необходимый минимум core
production checks; новая harness, native suite, broad matrix или расширение
проверок требуют предварительного согласования. Автоматические SDL запуски
только невидимо. При подготовке документов тесты/runtime не запускаются.

## Результат реализации — 2026-12-01

[Итоговый отчёт](../../sv-c018-evidence.md): default Linux build/core и
ASan/UBSan/LeakSanitizer PASS; actual local-server r3 OpenGL/small/rogue и
r4 software/wide/normal PASS. Два настоящих клиента и lawful hostile fixture,
exact output/server consumption, stationary/friendly/hostile identity,
Look без player movement, C017 child/resume и resize. Sources/objects/binaries
сверены, drift отсутствует. Runtime — Xvfb/dummy audio, core — headless.

Независимые Spec/Standards findings исправлены; финальный review по обеим
осям без открытых замечаний. Личный и независимый просмотр actual/native
кадров не выявил actionable visual findings. Первые failed core fixture
assertions и actual fixture r1/r2 сохранены, не переписаны как PASS.

Все8 standalone flows проверены в текущем scope.20 obligations сохраняют
точные result/lifecycle/allocation границы: поздние direction/item/spell/
combat/chat/macro/capture callers принимаются своими этапами. Canonical
registration и пользовательская приёмка остаются отдельными действиями;
snapshot statuses/allocation не изменены.

## Review подготовки — 2026-12-01

Три агента сверили canonical scope, baseline/protocol и production SV/UX;
последующий независимый review готовых документов по baseline и SV/UX не
обнаружил actionable замечаний. Блокирующих продуктовых вопросов для текущего
scope8 outcomes не выявлено. Optional direct-cell/cache demo не объявлены
обязательными функциями; server browsing observation вынесен в SV-IMP-019.

Snapshot программно совпал с canonical8/20: полные rows, prerequisites,
conditions/statuses, SHA256 и primary ownership. Проверены локальные Markdown
file targets и whitespace. Это проверка документов; production code и тесты
не изменялись, build/runtime не запускались, приёмка не заявлена.

## Повторная проверка после ручных замечаний

Follow-up2026-12-01: default core и ASan/UBSan/LeakSanitizer PASS; actual-server
r7 software/wide/normal и r8 OpenGL/small/rogue PASS. Проверены stable map
geometry, visible topline, no direction hints, hover/click и early queued
click. Source review findings по BP deadline и toggle fence исправлены и
повторно проверены. [Актуальные artifacts и identity](../../sv-c018-evidence.md#исправления-после-ручной-проверки--2026-12-01)
заменяют прежние layout/build сведения; старое evidence сохранено исторически.
