# SV-C014-011 — сверка четырёх outcomes и evidence C014

Статус: accepted — scoped evidence4/12; canonical registration отдельно, 2026-11-20.
Labels: enhancement
Owned IDs: 0; проверка результата 006–009 и интеграций 001–005/010.
Зависимости: готовые соответствующие production consumers, без новых обратных gates.

## Работа и готовность

1. Сверить [snapshot 4 outcomes / 12 obligations](coverage.json) с actual
   production callers и подготовить `docs/sv-c014-evidence.md`: revision/build,
   commands, expected/actual, проверенные reason/version/build branches,
   ownership/generations, lifecycle results, реальные connection round trips,
   remaining pending с точным поздним владельцем. Scoped implemented C014-005
   не превращать в полный enter-game или C014 PASS.
2. Использовать необходимый минимум существующих core/lifecycle cases через
   production-путь. Actual native flow учитывает применимые resize/focus,
   disconnect и stale input; не назначать заново полную login/map/visual matrix.
   Повторно использовать применимое C013 evidence, а не дублировать suite.
   Если для неизвестного failure/version branch нужен расширенный набор проверок,
   сначала согласовать его по AGENTS; неподтверждённый branch остаётся pending.
3. Раздельно отчитаться о собственных 12 obligations, FI-06/history/export,
   preferences, C008 controls, C009 Lua, C012-DA-01/06 и joint C013 activation.
   Поздние C016/C029/C052/C053 combined flows сохраняют pending/continuations,
   не становятся фиктивными PASS и не переоткрывают принятые core этапы.
4. Нормативные requirements и полный результат не сужать до поддержанных сейчас
   packets. Объяснить actual game-server limitations и отличие managed peer от
   настоящего server round trip. Отдельно указать scoped technical acceptance,
   полную canonical готовность и пользовательскую приёмку.
5. Проверить prerequisites без переноса allocation. В частности reconnect и
   portal зависят canonical от session.disconnect (C032), а enter-game — от
   read-map (C013); общий close core реализуется здесь без принятия всего C032.
   Canonical JSON/statuses не менять автоматически. Пользовательская приёмка
   оформляется отдельным фактом после решения пользователя.


## Обязательная сверка с макетом

Перед общей готовностью проверить исполнение [visual acceptance C014](visual-acceptance.md)
для 006–010 и видимых интеграций 001–004: финальные browser/native пары,
reference/state/build provenance, личный и независимый просмотр, closure findings
и повторные affected captures после исправлений. Существующие C013 кадры
покрывают только неизменённые роли. Пропуск сверки означает `visual pending`,
а не полный PASS; новые suite/provider matrices этим не назначаются.

## Ограничения и evidence

Изменения преимущественно в SV, без необязательного legacy/shared refactor.
Следовать [source contract](source-contract.md), ADR-0001–0006 и
[AGENTS](../../../AGENTS.md). Только необходимый минимум core-проверок через
production-путь на Linux; расширение набора заранее согласовать. Автоматические
SDL запуски — по [tests/README.sv.md](../../../tests/README.sv.md), через штатные
entry points либо `tests/sv_test_display.py`, без рабочего дисплея и звука.
Windows/MinGW/Wine deferred. Не создавать отдельную тестовую реализацию поведения.
Записать callers, revision/build, commands, expected/actual и pending limits
в evidence C014; план задачи не означает implementation/PASS или приёмку.


## Comments

2026-11-20 — по поручению пользователя запущены агенты реализации и независимой
проверки. Работа выполняется; implementation/runtime/visual PASS пока не заявлен.

2026-11-20 — результат реализации и независимой проверки: Подготовлена сводка outcomes/obligations, integrations, final commands/hashes, visual findings closure и точные remaining owners. Полный canonical PASS не заявлен.
[Итоговое evidence C014](../../sv-c014-evidence.md) содержит команды,
final source/build/captures и проверенные/непроверенные границы.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
