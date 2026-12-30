# C018 — выбор цели и осмотр

Статус: **accepted — Linux core/native/local-server**, 2026-12-02.
[Решение пользователя о приёмке](../../sv-stage-c018-acceptance.md).

Итоговое уточнение2026-12-01: **auto игнорирует движение мыши, ЛКМ по клетке
включает manual** с прежним click-to-inspect/confirm. Manual preview мгновенный.
Пользователь отказался от server changes и automatic hover по доступным целям;
вопросов по серверному scope нет. Точные final проверки — в
[актуальном evidence](../../sv-c018-evidence.md#итоговая-mouse-policy--решение-пользователя2026-12-01).

C018 переносит выбор цели и осмотр объектов/клеток в native single-window
client. Canonical scope — **8 outcomes / 20 obligations**. Реализация выполнена
агентами; [итоговое evidence](../../sv-c018-evidence.md) фиксирует default и
sanitized production core, actual local-server OpenGL/small/rogue и
software/wide/normal, независимые code/image reviews. Этап и задачи001–007 приняты пользователем2026-12-02;
canonical registration остаётся отдельным действием.
После ручных замечаний2026-12-01 исправлены geometry, верхняя строка,
наведение/подтверждение мышью и лишние directions; final core/native/server
results r7/r8 находятся в [follow-up evidence](../../sv-c018-evidence.md#исправления-после-ручной-проверки--2026-12-01).
[Snapshot](coverage.json) сохраняет исходные allocation, prerequisites,
conditions и statuses; зависимости реализации ниже не меняют canonical граф.

| Outcome (`capability.target.`) | Пользовательский результат | Основная задача |
|---|---|---|
| `select-hostile` | Выбор враждебной цели среди серверных кандидатов | 002 |
| `select-position` | Ручной выбор позиции на карте | 002 |
| `cancel` | Отмена выбора с возвратом вызывающему взаимодействию | 002 |
| `select-friendly` | Однократная команда выбора дружественной цели | 003 |
| `read-description` | Координаты и исходное описание, полученные от сервера | 001 |
| `look` | Осмотр сущностей без перемещения игрока | 004 |
| `look-position` | Осмотр выбранной клетки земли | 004 |
| `close-look` | Выход из осмотра с восстановлением контекста ввода | 004 |

## Задачи и порядок

| Задача | Результат | Зависимости реализации |
|---|---|---|
| [001](SV-C018-001-target-info.md) | Приём TARGET_INFO и session presentation state | Существующие protocol/session/map |
| [002](SV-C018-002-hostile-target.md) | Hostile/manual targeting и baseline отмена | 001, существующий keymap |
| [003](SV-C018-003-friendly-target.md) | Friendly targeting без искусственного modal loop | Общий output seam001/002 |
| [004](SV-C018-004-look.md) | Look, ручная позиция и закрытие осмотра | 001, keymap |
| [005](SV-C018-005-parent-lifecycle.md) | Router, parent continuation, interruption и session lifecycle | 002–004, C017 seams |
| [006](SV-C018-006-native-targeting-ui.md) | Native map interaction, описание и доступные controls | 001–005 |
| [007](SV-C018-007-evidence.md) | Карта фактически проверенного результата8/20 | 001–006 |

Начало —001 и согласование общего typed command/result интерфейса. После
этого002/003/004 можно выполнять независимо;005 собирает lifecycle,006 —
native представление и ввод,007 фиксирует выполненные и pending части.

## Источники и текущий разрыв

[Baseline contract](source-contract.md) описывает клавиши, packet bytes,
version branches и различия target/friendly/look. [Production seams](implementation-seams.md)
показывают исходный путь SV на момент подготовки. В реализации временный
TARGET_INFO handler заменён typed state с координатами, source bytes и
freshness. Добавлены target/friendly/look serializers/interactions, native
entry points и controls, C017 suspension/return, output/input fences.

Важные различия: friendly — одна команда без hostile modal loop; неизвестная
клавиша завершает hostile targeting, но оставляет look открытым. Target/look
не отправляют выдуманный cancel packet. Серверное описание не является ACK
каждой команды: отсутствие TARGET_INFO не даёт клиенту права выдумать новую
выбранную сущность или бесконечно ждать не предусмотренный baseline ответ.

[Вопросы и решения](questions.md) отделяют заданную источниками семантику от
возможных продуктовых решений. Реализация должна использовать существующий
Look reference и принятую [map targeting policy](../../capabilities/item-policy.md#primary-surfaces-и-content-rules):
временно скрыть перекрывающий primary, сохранить HUD/live feed, затем вернуть
реального parent. Макет задаёт внешний вид, baseline — игровое поведение.

## Границы этапа

- C019 принимает direction selection и target child из конкретного direction
  caller; C018 предоставляет работающий target primitive и continuation seam.
- C020/C022/C024/C026 принимают движение, предметные, магические и боевые
  actions. Выбор цели сам по себе не подтверждает выстрел, бросок или spell.
- C045/C047 принимают option editors и их собственные outcomes;
  применимые уже загруженные настройки обязаны работать в consumer C018.
- C028/C053/C061 принимают actual nested chat, macro runtime и capture.
  C018 сохраняет baseline availability и явные continuation/input seams,
  не подменяя отсутствующий caller фиктивным успехом.

Изменения локализовать в SV; accepted C013–C017 не переоткрывать. Найденные
возможности улучшить legacy/server/shared code оформлять отдельно в
[списке улучшений](../../sv-improvements.md).

## Проверки

Текущий обязательный scope — Linux; Windows/MinGW/Wine deferred по
[правилу платформ](../../agents/platform-validation.md). Использован необходимый
минимум core cases через production path в существующих checks.
Новые suites, harness и расширение проверок требуют предварительного
согласования по [AGENTS](../../../AGENTS.md). Автоматические SDL запуски —
только невидимо по [инструкции](../../../tests/README.sv.md).

По прямому запросу пользователя выполнен адресный actual local-server сценарий
с двумя настоящими SV clients, SDL gestures и наблюдением server consumption.
Новых постоянных suites/harness в product/test entry points не добавлено;
scratch адаптация переиспользует C017. Все найденные actionable review findings
закрыты и перепроверены. Точные checked/pending границы — в итоговом evidence.
