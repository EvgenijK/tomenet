# C016 — обязательная интеграция файловой основы

Статус: planned, 2026-11-09.

Это компактный план follow-up по решению пользователя 2026-11-09, не полный
исчерпывающий план outcomes C016. Canonical allocation и порядок этапов
сохраняются; реализация и пользовательская приёмка не выполнены.

| Задача | Результат | Связка |
|---|---|---|
| [SV-C016-001](SV-C016-001-recall-file-effects.md) | Полный recall и однократная доставка файловых эффектов | FI-03 |

Задача 001 включает interleaved message/clear caller при активных
[C015 overview/locate](../c015/README.md): общий consumer сохраняет baseline
disposition/retention, map parent, request/pause continuation и once-only delivery.
Always-visible feed поверх overview без подтверждённого source не требуется;
это поздняя проверка C016, не копия message runtime в карте.

Начинать с указанной задачи при реализации соответствующего consumer; внутри
записаны зависимости, production путь, критерии готовности, минимальные Linux
проверки и возврат evidence C003. Не возвращаться к общему списку ради уточнения
обязательств и не повторять файловые алгоритмы C003. Проверенный production core
C003 является инфраструктурой; его незавершённые flow rows не получают PASS
автоматически. C003 принят пользователем 2026-11-09; эти связки остаются задачами поздних
этапов и не блокируют/не переоткрывают C003 автоматически.

## Приёмка C003 — уточнение 2026-11-09

Пользователь явно принял C003 и задачи 001–006 без ожидания поздних проверок.
Требования этого документа остаются обязательствами своего этапа; его реализация
и приёмка не заявлены. Непроверенные flows остаются непроверенными. Проблемы
функционала C003, найденные здесь, исправляются в рамках этого этапа; они не
блокируют и не переоткрывают C003 автоматически. Evidence можно добавить в
сводку C003 для трассировки, но это не prerequisite уже состоявшейся приёмки.
Canonical runtime registration C003 остаётся отдельным workflow.

## Обязательная интеграция C004 — 2026-11-09

Статус связки: planned. Существующие задачи и обязательства C003 выше сохраняются.

| Задача | Результат | Основа |
|---|---|---|
| [SV-C016-002](SV-C016-002-preference-messages.md) | Реальная доставка load-time messages | C004 preference core |

C004 принят и завершён решением пользователя 2026-11-09; поздние delivery/flow
checks и необходимые исправления обязательны этому этапу, не переоткрывают C004
автоматически. Подробные source seams, минимальные Linux checks и условия
завершения находятся непосредственно в задаче. Возврат evidence в C004 optional
для трассировки; canonical allocation/conditions/obligations не меняются.


## Отложенная приёмка C012 — 2026-11-13

Статус: deferred acceptance, не выполнена. Связки **C012-DA-09** из [реестра C012](../c012/deferred-acceptance.md).

При настоящем message consumer проверить baseline уведомления Martyr/idle и корректную доставку/порядок без повторов от redraw. Наличие state или очереди в C012 не является выполнением сообщения; новые Character badges не требуются.

Это отложенная приёмка результата C012 при consumer этого этапа, не изменение canonical ownership/allocation/prerequisites и не полный план этапа. Evidence и необходимые исправления фиксировать здесь с обратной ссылкой в реестр. Техническая часть C012 не ждёт этой проверки; её собственные core/semantic обязательства сохраняются. Реализация/PASS этой связки не заявлены. Только scoped Linux проверки; расширение suite отдельно согласуется, Windows/MinGW/Wine deferred.


### Уточнение границы событий C012 — 2026-11-13

[Финальный аудит C012](../c012/final-disposition.md) подтверждает immediate HP occurrences и отдельный retained FIFO только body/form/idle. Sanity damage и martyr хранятся как latest payload; C012 не сохраняет их полную историю для последующего replay. При actual alert/message consumer обрабатывать каждый применимый complete input до следующего decode либо добавить bounded retention у владельца реакции; проверить same-value occurrences, порядок/reset и отсутствие replay из draw. Это уточнение существующей отложенной связки DA-08/09, не новые canonical outcomes или обратный prerequisite закрытия технической части C012.


## Визуальные triggers карты — 2026-11-13

| Задача | Результат |
|---|---|
| [SV-C016-003](SV-C016-003-map-effect-triggers.md) | Actual message→lamp-fainting и согласование SOUND→lightning с поздним sound owner |

Это late integration C007/C013, не полный message/audio scope и не prerequisite
core C013. Primitive effects evidence не принимает эти triggers. Sound branch
остаётся pending до реального decoder/consumer; полный audio playback — C055.
