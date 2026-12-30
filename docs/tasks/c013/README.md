# C013 — основная live-карта

Статус: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение пользователя о приёмке](../../sv-stage-c013-acceptance.md).
[Реализация и evidence](../../sv-c013-evidence.md): production map ingress,
нативная карта, actual loopback activation/control path и адресная HTML-сверка.
C013 и задачи001–005 приняты в этих границах. Canonical runtime registration
остаётся отдельным workflow; непроверенные branches и late flows сохраняются.

Этап принимает ровно `capability.world.read-map`: получение и отображение
авторитетных клеток и строк основной карты, overlays и позиции игрока с
сохранением glyph identity и границ protocol frames. Normal/big-map resize
не создаёт игрового перемещения. Это 1 outcome / 3 canonical obligations;
точный planning snapshot — [coverage.json](coverage.json).

[Спецификация](../../sv-stage-c013-spec.md) задаёт границы и готовность;
[source contract](source-contract.md) — исходники, текущие пробелы и вопросы.
[Обязательная сверка с HTML-макетом](visual-acceptance.md) — отдельное условие
завершения native/visual частей 004/005: реальные browser/SV пары wide normal/big,
small normal, один UI150% сценарий, production geometry/input и closure findings.
Недостающие в HTML small/UI-scale counterparts явно сопоставляются с approved
policy; отсутствие HTML режима не объявляется visual PASS по предположению.
[Self-highlight опция отложена пользователем](deferred-acceptance.md)17.11 до
отдельного UX-решения; обычный player glyph/position сохраняется в scope.

| Задача | Результат |
|---|---|
| [SV-C013-001](SV-C013-001-network-control-live-map.md) | Actual map ingress → presentation → network controls, ordering и минимальное Linux evidence |
| [SV-C013-002](SV-C013-002-map-decode-model.md) | Version-aware CHAR/LINE_INFO → атомарные semantic updates карты |
| [SV-C013-003](SV-C013-003-ingress-ordering.md) | Единый app/model owner, preparation FIFO и порядок packet effects |
| [SV-C013-004](SV-C013-004-native-map.md) | Native карта с existing renderer/resources, normal/big geometry и existing HUD |
| [SV-C013-005](SV-C013-005-evidence.md) | Минимальная Linux проверка и точный disposition 1/3 + inherited integrations |

Порядок: 002 → 003 → 004; 001 выполняется на том же consumer после подключения
map path, 005 сводит результаты. Единственный canonical outcome закреплён за
004 как конечным пользовательским результатом; остальные задачи обеспечивают
его production-путь, новых IDs не создают. Декомпозиция не разрешает отдельно
принять полный outcome по успеху decoder или F6 projection.

Actual activation имеет отдельного исполнителя:
[C014-005](../c014/SV-C014-005-live-map-activation.md). Порядок без цикла:
C013 core 002–004 → совместная actual activation + 001 → live evidence 005.
Полный enter-game/reconnect/quit C014 не prerequisite core C013. Техническая
готовность C013, actual live integration и полная приёмка outcome учитываются
отдельно. Late message/SOUND triggers —
[C016-003](../c016/SV-C016-003-map-effect-triggers.md), не новые задачи core C013.

## Повторный аудит плана — 2026-11-13

Три агента повторно сверили canonical scope, production code и исполнимость
задач. 001–005 сохранены, требования 002–005 уточнены: negotiated PLAY viewport,
wire/sign/self/direct semantics, единый map/effects dispatch, два generation
tokens, borrowed resources/control sink, local/server lighting и bounded audio
intent drain. Capacity вопрос закрыт расчётом 963≤1024, без расширения buffer.
Добавлены только именованные joint/late integration tasks C014-005/C016-003.
Блокирующих продуктовых вопросов не найдено; оставшиеся инженерные решения
перечислены в source contract и принадлежат задачам реализации. Код и runtime
не менялись/не проверялись; canonical snapshot 1/3 сохраняется.

[C008 принят пользователем](../../sv-stage-c008-acceptance.md) в текущих границах
core. Оставшиеся live map integrations и проверки обязательны C013; они не
блокируют и не переоткрывают C008 автоматически. Core/synthetic evidence не
принимает actual live flow. Canonical IDs/obligations/statuses не меняются.
Полный scope `capability.world.read-map` сохраняется за C013. Linux обязателен,
Windows/MinGW/Wine deferred. Только необходимый минимум core проверок через
production-путь; расширение набора согласуется по AGENTS.md.

## Граница с соседними этапами

C007 предоставляет rendering core, C008 — controls, C011 — preparation и
retained state, C012 — existing status/HUD. C013 соединяет их для карты.
C014 владеет actual socket adoption/close/relog и полным session lifecycle:
использовать один owner, без второго live runtime. Непроверенные combined flows
остаются pending C013/C014 до фактического consumer evidence.

Overview/locate — C015, targeting interaction — C018, movement/actions — C020,
полный information/Character — C030, editors/settings — C044/C046/C047/C056,
macro runtime — C053, audio playback — C055. Реестр отложенной приёмки C012
не назначает C013 владельцем HUD follow-up: DA-01/06 остаются C014.
