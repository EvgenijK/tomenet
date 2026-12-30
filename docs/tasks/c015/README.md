# C015 — обзорные карты и locate

Статус: **accepted — Linux overview/selector/locate и native UI**, 2026-11-23.
[Решение пользователя](../../sv-stage-c015-acceptance.md) принимает C015 и
реализованные задачи001–011, включая keyboard/hover follow-ups.012 сохраняет
диагностическую неопределённость, а не объявляется исправленной.

История подготовки, 2026-11-21. [Сравнение с текущим SDL3](parity-audit.md) выявило пропуски
информации карты, effective colours marker/semantic text и native input. Исправления —
новые задачи007–010. Они реализованы и адресно проверены;
[новое evidence](../../sv-c015-followup-evidence.md) сохраняет точные границы.
2026-11-22 в [009](SV-C015-009-native-map-input.md#comments) исправлены найденные
при ручном просмотре command/text ownership карты и NumLock digit delivery;
[адресные RED/GREEN проверки](../../../.scratch/sv-c015-native-input-2026-11-22/report.md)
прошли. 2026-11-23 пользователь подтвердил работу стрелок, удержания клавиш
и отсутствие системной панели символов; отдельно выявлена ошибка координат сектора.
Исправление hover coordinates подготовлено в [005](SV-C015-005-native-integration.md#comments):
адресные screenshot RED/GREEN PASS, координаты подтверждены пользователем 2026-11-23.
В [005](SV-C015-005-native-integration.md#comments) также исправлено hover-выделение
полей/рамки за границами карты: scoped screenshot/input checks PASS; итог этапа принят пользователем 2026-11-23.
Технические решения подготовлены агентами и прошли
[review оркестратора](technical-review-2026-11-21.md); реализация прошла source,
runtime и обязательный личный/независимый image review с макетом.
Три агента реализовали core/interactions/native UI 2026-11-20; независимые
reviews и обязательная сверка с макетом входят в [evidence](../../sv-c015-evidence.md).
Пользовательская приёмка выполнена 2026-11-23. Canonical registration не менялась;
поздние child/macro consumers остаются своим этапам с точными границами.

Ручная проверка выявила012: остановку до игрового экрана после PLAY ACK.
Причина прежнего EU сбоя не установлена; scoped PASS не подтверждает вход в
этом сценарии.011 ограничивает только ожидание самого ACK.
[Локальный план выполнен и проверен](../../../.scratch/sv-c015-local-plan-2026-11-21/report.md):
настоящий4.9.4 current/baseline входят до карты, World работает; намеренная
потеря пакетов воспроизводит ожидание и допускает recovery/cancel. Причина
публичного сбоя Europe не установлена; это сохранённая граница принятого этапа,
а не блокировка уже состоявшейся приёмки.

C015 даёт обзор текущего этажа или мира, принудительный world overview,
навигацию обзорной карты, выбор сектора и просмотр соседних игровых panels
без перемещения персонажа. Это два разных взаимодействия: overview — отдельная
primary surface, locate — режим основной карты с серверным viewport.

Нормативно **7 outcomes / 21 obligations**; точные prerequisites, conditions,
result/lifecycle/allocation-checks сохранены без изменений в [coverage](coverage.json).
У всех семи prerequisite `capability.session.enter-game` (C014).
Принятые C013/C014 — основа, их приёмка не доказывает готовность C015.
Canonical allocation/statuses и denominator не изменяются.

| Outcome (`capability.map.`) | Пользовательский результат | Владелец |
|---|---|---|
| `view-overview` | Mode0: текущий этаж/мир; mode1: принудительно мир; собственный marker | [002](SV-C015-002-overview-interaction.md) |
| `pan-overview` | Восемь направлений, центр `5`/Space/`r`, применимые version/build gates | [002](SV-C015-002-overview-interaction.md) |
| `select-sector` | `s`, ограниченный selector, координаты/смещение/расстояние без движения | [003](SV-C015-003-sector-selection.md) |
| `cancel-sector` | Первый Esc убирает selector, карта остаётся | [003](SV-C015-003-sector-selection.md) |
| `close-overview` | Esc/`M`, восстановление parent/input policy и обработка queued updates | [002](SV-C015-002-overview-interaction.md) |
| `locate` | Серверный просмотр соседних panels: LOCATE5 и направления | [004](SV-C015-004-locate.md) |
| `close-locate` | LOCATE0 и возврат к игроку; Esc/Space/normal `L`/roguelike `W` | [004](SV-C015-004-locate.md) |

## Задачи и порядок

| Задача | Результат | Зависимости |
|---|---|---|
| [001](SV-C015-001-overview-receive-model.md) | Semantic MINI_MAP/MINI_MAP_POS, bounded model, completion и lifecycle | C013 map grammar, C014 host |
| [002](SV-C015-002-overview-interaction.md) | Overview open/pan/recenter/close, exact MAP commands | 001 |
| [003](SV-C015-003-sector-selection.md) | Selector, данные сектора и двухступенчатая отмена | 001/002 |
| [004](SV-C015-004-locate.md) | Locate input/commands, authoritative viewport и exit | C013/C014; общий context seam 002 |
| [005](SV-C015-005-native-integration.md) | Достижимые native команды, primary overview и locate presentation | 001–004; Q1 согласован |
| [006](SV-C015-006-evidence.md) | Сводка 7/21 с точными checked/pending границами | 001–005 |
| [007](SV-C015-007-world-map-information.md) | Текущий сектор игрока и полный цветной ключ глобальной карты | 001/005; parity audit 2026-11-21 |
| [008](SV-C015-008-marker-effective-colours.md) | Действующая палитра marker и смыслового текста карты | 001/005; existing map effects |
| [009](SV-C015-009-native-map-input.md) | Native command prefixes и повтор навигации при удержании arrows/keypad | 002/004/005; existing C005 input |
| [010](SV-C015-010-graphics-version-compatibility.md) | Startup downgrade и отказ неподдерживаемой live-графики по версии peer | Текущие resource/login consumers SV; принятые этапы не дополняются |
| [011](SV-C015-011-play-reply-timeout.md) | Ограничение ожидания PLAY ACK и понятная ошибка вместо бесконечного Connecting | Найдено при ручной проверке C015; причина молчания игрового peer пока не установлена |
| [012](SV-C015-012-post-ack-entry-stall.md) | Устранить остановку перехода к игре после успешного PLAY ACK | Реальный SV вход; диагностика и сравнение сборки до доработок |

001/002 задают receive и input interfaces; 003 и 004 развивают свои flows;
005 подключается к этим production owners, 006 собирает их результаты.
Отдельный owner ID у infrastructure/visual/evidence задач не создаётся.

007–010 — обязательные исправления найденных пропусков существующих outcomes,
не новые allocation rows. 005/006 принимают их результат перед заявлением полной
готовности C015. Исторический scoped PASS001–006 не закрывает эти findings.
Принимающие C016/C028/C044/C053/C055/C061 задачи и точные границы перечислены в
[parity audit](parity-audit.md); отсутствие позднего consumer остаётся pending.

## Правило найденных доработок

Решение пользователя2026-11-21: принятые этапы не дополняются новой работой.
Если текущий аудит выявляет пропуск прежней реализации, задачу добавлять в текущий
C015. Поэтому compatibility fix010 выполняется здесь, а C011 остаётся принятым
без новых задач. Будущий этап получает только свою ещё отсутствующую функцию
или проверку подключения исправленного поведения, без дублирования текущего fix.
Canonical ownership/IDs и историческая приёмка не меняются.

## Обязательная сверка с макетом

По прямому поручению пользователя 2026-11-20
[visual acceptance C015](visual-acceptance.md) — обязательное условие завершения
005, native частей002–004 и итоговой evidence006. 001 проверяет видимый результат
на том же consumer. Критерии явно включены во все задачи001–006, без отдельных
дублирующих suites. Нужны actual browser/native pairs, личный и независимый
просмотр финальных изображений и closure findings. Без этого — visual pending,
с возможным отдельным core milestone, без заявления общей готовности C015.
Утверждённый Local / World проверяется как согласованное дополнение к макету;
отсутствующий counterpart не считается совпадением по предположению.

## Вопросы и решения

[Source contract](source-contract.md) содержит findings и решения Q1/Q2/Q3;
[visual criteria](visual-acceptance.md) — границы макета.

**Q1 — решён пользователем 2026-11-20:** внутри Mini-map добавить явный
выбор **Local / World**. Local отправляет mode0 (обычный обзор текущей области:
этаж в town/dungeon, мир на wilderness); World отправляет mode1 и принудительно
открывает мир независимо от текущего этажа. Подписи Local / World согласованы;
Local не обещает отдельную floor карту на wilderness. Решение снимает ожидание
с005 и не требует полного Knowledge menu.

Q2a закрыт source/history анализом: ready по полному набору строк (floor24,
world24/46), marker/trailer не являются обязательным gate; один отправленный
MAP и один pending action, close/reopen после drain. Контракт внесён в001/002.
Q2b закрыт пользователем: координаты и version branches — как в текущем SDL3.
Offset-aware исправление offscreen случая не входит в C015; известное
ограничение сохраняется и записано отдельно в SV-IMP-012. Q3 закрыт сохранением
активного baseline северных диагоналей; его исправление остаётся вне C015.
Открытых вопросов перед разработкой нет.

## Границы

Основная live-карта остаётся C013; lifecycle — C014; gameplay movement/actions —
C020; полный message consumer — C016. Child chat — C028, screenshot artifact —
C061, полные macro runtime/management — C052–C054; settings/options editors —
своим этапам C044–C049. C015 сохраняет parent state и continuation hooks для
этих children, но не выдаёт их незавершённость за PASS и не реализует весь child.
Непроверенные ветки остаются pending, без переоткрытия принятого core C013/C014.

Правки преимущественно в SV, без переноса больших legacy зависимостей.
Только необходимый минимум production-core проверок; расширение suite заранее
согласуется. Текущая обязательная платформа Linux, Windows/MinGW/Wine deferred.
SDL автоматически запускается невидимо по [инструкции](../../../tests/README.sv.md).

## Review плана — 2026-11-20

Три агента повторно проверили canonical scope/ownership, production contract и UX.
Snapshot точно сохраняет 7 canonical rows / 21 obligations и hashes.
Уточнения включены: Current area вместо обещания local floor, marker reset
непосредственно в003, разделение surface cleanup и drain ответа в001.
Проверены локальные ссылки документов. Это review плана, не runtime evidence.

2026-11-20 — после review пользователь выбрал Local / World внутри Mini-map.
Q1 закрыт, задача005 больше не ожидает продуктового решения. Canonical mode0/1
и scope этапа сохраняются; реализация и runtime приёмка этим не выполнены.

## Повторный анализ задач и review критериев — 2026-11-20

По новому поручению пользователя три агента повторно проанализировали canonical
scope, production/baseline и UX. Шесть задач сохранены: новых outcomes или
отдельных implementation tickets не требуется. Во все001–006 добавлено явное
условие обязательной сверки с макетом, в005/006 и индексе — gate без closure
при visual pending. [Visual contract](visual-acceptance.md) переработан.

По findings уточнены Local↔World при pending burst/быстром вводе, semantic exit
при смене primary, LOCATE0 before MAP с retry без обязательного ACK, suspend/resume
server requests/pause, actual selection после incoming marker и различие sender
client-version gate/decoder server_version. Mouse/keyboard entry, pointer close,
selector hit testing и focus закреплены у production owners. Small layout
не приравнивается узкому HTML viewport, Q1 учтён как согласованное дополнение.

Два независимых от автора visual contract агента проверили обновлённые критерии;
найденные замечания внесены, closure последних двух уточнений подтверждён.
Оставшихся замечаний в проверенном scope критериев и новых вопросов пользователю
не выявлено. Q2 остаётся техническим исследованием001/003, Q3 сохраняет baseline;
изменение игровой семантики при доказанном конфликте потребует решения отдельно.
Review не доказывает отсутствия будущих runtime дефектов и не является actual
visual acceptance: реализации/captures/проверок клиента сейчас не выполнялось.

## Comments

2026-11-20 — по просьбе закрыть вопросы до разработки Q2a исследован по current
source и истории50b08e05b/c528820f8/ab4b35108. Зафиксированы row counts,
optional marker/trailer, ordered drain и bounded request policy001/002/006.
Q3 закрыт сохранением baseline. Q2b source анализ завершён: получен конкретный
арифметический reproducer ошибки54/61; выбор semantic policy запрошен у
пользователя. Это новая конкретизация ранее технического вопроса, а не runtime
evidence. Source/build клиента не менялись, tests/captures не запускались.

2026-11-20 — пользователь уточнил решение Q2b: «так же как в текущем SDL3
клиенте с учётом особенностей для разных версий серверов». Принято сохранение
активной SDL3 formula и всех применимых decoder/build branches, включая
известное offscreen ограничение. Предложенное offset-aware исправление не
включено в C015. Обновлены003, source/visual contract и SV-IMP-012; Q2b закрыт,
блокирующих вопросов до разработки нет. Runtime evidence этим не создаётся.

2026-11-20 — реализованы001–005,006 собирает scoped evidence. Core overview и
interaction checks, existing C013 map-ingress regression и actual application
host sequence прошли невидимо на Linux: software wide/small и OpenGL wide.
В native sequence10 MAP/3 LOCATE, pan/center, keyboard/pointer Local/World,
selector/two Esc, request resume, close/drain/reopen, rapid modes, resize/focus,
disconnect-inflight→session reason. Найденные core/visual defects исправлены;
финальные изображения переданы личному и независимому повторному review.
[Evidence](../../sv-c015-evidence.md) хранит hashes, команды, artifacts и точный
remaining scope; полная canonical приёмка7/21 этим не объявляется.

2026-11-20 — финальные личный и независимый actual-image reviews завершены,
все scoped findings закрыты; повторные software wide/small и OpenGL wide
прогоны прошли на final source/build без изменения sources во время run.
Дополнительно unchanged настоящий локальный TomeNET4.9.3.0.2.0 подтвердил
Local24/World46/selector/locate/возврат к игроку: ровно MAP0/1, LOCATE5/6/0,
QUIT на wire. Evidence содержит final r2 hashes и очищенный server lifecycle.
Обязательный visual gate выполнен в описанном Linux scope; late-owner,
canonical registration и пользовательская приёмка остаются отдельными.

### Приёмка — 2026-11-23

Пользователь: «этап принимаю». [Решение о приёмке](../../sv-stage-c015-acceptance.md)
принимает текущий Linux результат, включая стрелки/удержание, координаты и границы
hover. Задачи001–011 приняты в проверенных границах;012 сохраняет диагностическую
неопределённость. Late-owner scope и canonical registration не получают автоматического
PASS. Новые дефекты принятого C015 оформляются в текущем этапе.

## C016 message consumer — 2026-11-30

[C016 evidence](../../sv-c016-evidence.md): history открывается поверх живого
overview и возвращает тот же parent в actual local-server r9/r10. Минимальный
production core interleaves messages/clear с overview burst, selector,
request/pause и shifted locate: parent/offsets сохранены, лишних MAP/LOCATE и
sink replay нет. Это проверка consumer C016, не переоткрытие принятого C015.
