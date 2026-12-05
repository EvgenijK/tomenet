# SV-C013-005 — минимальное evidence и disposition C013

Статус: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение о приёмке](../../sv-stage-c013-acceptance.md).
Labels: enhancement, ready-for-agent

Cross-cutting evidence для 1 outcome / 3 obligations, новых IDs нет.
Зависимости: 001–004; actual combined lifecycle — совместно с C014.
Именованный owner первого actual connection→map evidence:
[C014-005](../c014/SV-C014-005-live-map-activation.md). Core-часть этой задачи
выполняется до него; full enter-game/reconnect/quit C014 не являются её gate.

## Работа и готовность

1. Дополнить существующие focused core entrypoints только необходимыми cases
   production decode→app/model→native consumer/control sink. Общие C007/C008/
   C011/C012 алгоритмы не ретестировать отдельной suite; новый harness и broad
   matrix не назначать. Необходимость расширения сначала согласовать с пользователем.
2. Свести exact input bytes, consumed bytes и branch limits: complete/split,
   adjacent sentinel, legal row bounds, clear/redraw/frame end, normal/big,
   glyph/terrain/palette/weather, pause/flush ordering, resize/focus/reset/stale.
   Необходимые cases 001–004 делят один набор; test-only behavior запрещено.
3. Для каждого `obligation.world.read-map.{result,lifecycle,allocation-checks}`
   записать проверенные ветви и оставшиеся pending. Canonical platform/build/
   keyset/macro descriptions сохраняются; current scope — Linux. Общий success
   не даёт PASS normal/roguelike/macro, accelerated или actual disconnect/relog,
   если соответствующий production flow не выполнен.
   Для read-only outcome явно описать применимость intent/prompt/keyset clauses:
   не изобретать movement или target action ради общей allocation формулировки.
   Canonical wording сохраняется; полные target/movement/macro interactions
   остаются C018/C020/C053 и не реализуются здесь ради формального покрытия.
4. Actual ingress→state→surface/control evidence с backlink в C007/C008/C011;
   для bounded native consumer явно указать отсутствие actual live connection.
   C014 adoption/close/relog и поздние target/macro/audio consumers не подменять
   synthetic evidence; coordinated combined checks не дублировать между этапами.
5. Записать источники/commands/results и ограничения в `docs/sv-c013-evidence.md`
   при реализации, обновить статусы задач по фактам. Planning coverage — exact
   snapshot, не canonical registration; центральные pending статусы не менять
   автоматически. Пользовательская приёмка остаётся отдельным решением.
6. Отдельно от map/weather packets учесть late message/SOUND trigger branches
   [C016-003](../c016/SV-C016-003-map-effect-triggers.md) и audio delivery C055.
   Visual tick/drain без проигрывания не подтверждает audio playback; lamp и
   lightning primitive core не подтверждает actual message/sound trigger.
   Для late known packets записать реальную bounded routing/retention/failure
   стратегию и границы evidence, а не PASS от исключения их из input corpus.
7. Выполнить [обязательное visual evidence](visual-acceptance.md): зафиксировать
   эталон/настройки/state mapping, personally viewed browser/native пары и
   findings/disposition; независимый reviewer смотрит финальные кадры. Core
   output/CSS inspection не заменяют визуальную сверку. Отдельно показать
   bounded visual result и actual C014 consumer evidence, без подмены статусов.
   Незакрытые C013 visual findings или непросмотренные обязательные пары
   сохраняют native/visual часть 004/005 pending.

Готовность технической части и полная приёмка различаются: непроверенный live
flow сохраняет pending obligation. Полная приёмка outcome требует собственного
native production результата и применимого combined C014 evidence.

[Scope](../../sv-stage-c013-spec.md), [snapshot](coverage.json),
[правило платформ](../../agents/platform-validation.md). Windows/MinGW/Wine deferred.


## Comments

2026-11-17 — production реализация и необходимый минимум Linux checks выполнены.
[Сводка evidence](../../sv-c013-evidence.md) фиксирует production owners, команды,
actual loopback socket/native путь, visual сравнение и точные checked/pending
границы. Непроверенные canonical branches не получают blanket PASS.
[Self-highlight отложен пользователем](deferred-acceptance.md); другие late
consumers сохраняют своих owners. Это не пользовательская приёмка/registration.

2026-11-17 — пользователь подтвердил «ок, принимаю». Задача принята в
[границах C013](../../sv-stage-c013-acceptance.md); предыдущие pending формулировки
выше относятся к состоянию до этого решения. Self-highlight и late flows
сохраняют отсрочки, canonical runtime PASS автоматически не меняется.
