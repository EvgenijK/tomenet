# SV-C014-010 — отложенная приёмка live HUD C012

Статус: accepted — scoped live HUD и C012-DA-01/06, 2026-11-20.
Labels: enhancement
Owned IDs: 0 новых IDs; C012-DA-01 и C012-DA-06, без переноса allocation C012.
Зависимости: actual live consumer 006 и existing HUD C012.

## Работа

1. При настоящем handoff проверить C012-DA-01: stat colours, выбранная иконка
   нагрузки, Sanity/XP, применимая временная реакция/снятие critical tile и
   базовая доступность HUD в small. Применять точные серверные значения и gates.
   Не повторять всю status/Character suite или новую provider matrix.
2. Реализовать согласованный пользователем 2026-11-20 вариант A
   [прототипа](../../../.scratch/sv-c014-hud-prototype/index.html):
   - AFK — оранжевая метка справа в заголовке STATUS EFFECTS, только при активном
     серверном AFK.
   - Probability Travel — `PbTrav` в существующем значении Blows / Round;
     сохранить baseline BpR/Wraith/Probability Travel semantics и compile gates.
   - Extra status — серверный текст с исходными цветами под неизменённой сеткой
     3×8 внутри STATUS EFFECTS, без дополнительного заголовка/внешней карточки.
   Новых блоков Character/StatusDetails и похожих иконок не добавлять. Extra
   остаётся opaque: не разбирать и не удалять слова по другим indicators.
   Реализовать высоту footer в production fitting и проверить small без
   перекрытия shortcuts. Согласование placements не принимает demo scaling,
   expanded bars или ещё не проверенное поведение произвольно длинного extra.
3. Зафиксировать actual consumer, state/viewport/scale, snapshots и замечания,
   выполнить только необходимые этому consumer исправления и вернуть backlink
   в [реестр C012](../c012/deferred-acceptance.md).

## Готовность

DA-01 имеет проверяемое scoped evidence; DA-06 — реализацию согласованного
placement и проверенный actual live результат. UX-вопрос о местах закрыт, но
принятый прототип не означает production/runtime PASS. Пользовательская приёмка
живого consumer отдельна от core PASS и согласования макета.
Self-highlight от C013/C047 сюда не переносится: он отдельно отложен пользователем.


## Обязательная сверка с макетом

Выполнить [visual acceptance C014](visual-acceptance.md): реальные browser/native
пары wide/small и адресный UI150%, approved вариант A для трёх индикаторов,
DA-01/06, active→cleared/new-generation и fitting длинного extra/expanded bars.
Сохранить reference/settings/state/final build, лично просмотреть пары и получить
независимый visual review. Исправить свои расхождения и повторить affected пары;
без этого 010 не завершена. Согласование placements не заменяет live evidence.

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

2026-11-20 — пользователь принял все три placements показанного варианта A:
«индикатор PbTrav - ок / Extra - ок / AFK - ок». Reference snapshots:
[wide](../../../.scratch/sv-c014-hud-prototype/wide.png),
[small](../../../.scratch/sv-c014-hud-prototype/small.png).
Вопрос размещения закрыт; реализация/проверка live HUD и DA-01/06 остаются pending.


2026-11-20 — по поручению пользователя запущены агенты реализации и независимой
проверки. Работа выполняется; implementation/runtime/visual PASS пока не заявлен.

2026-11-20 — результат реализации и независимой проверки: Approved A реализован и просмотрен исполнителем/независимым агентом: пять layouts/fitting cases, пять states, new-generation reset и финальная сверка с макетом. User acceptance отдельно.
[Итоговое evidence C014](../../sv-c014-evidence.md) содержит команды,
final source/build/captures и проверенные/непроверенные границы.


## Приёмка пользователя — 2026-11-20

Принято в составе [C014](../../sv-stage-c014-acceptance.md) по прямому решению
пользователя. Исторические evidence и пределы проверок сохраняются; поздние
consumers и canonical runtime registration не объявляются выполненными.
