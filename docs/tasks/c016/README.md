# C016 — live feed, история и важные сообщения

## Приёмка — 2026-12-01

**C016 и реализованные задачи001–013 приняты пользователем** в проверенных
Linux core/native границах, включая R1/N1 и согласованный интерфейс сообщений.
[Решение о приёмке](../../sv-stage-c016-acceptance.md).
SOUND/actual audio и остальные поздние callers сохраняют своих владельцев;
canonical registration и9/28 автоматически не меняются. Записи ниже сохраняют
хронологию разработки и прежние pending состояния.
Сырые `.scratch` evidence остаются локально; репозиторий содержит исходники,
тесты, постановки и сводные отчёты. Ссылки на локальные артефакты в отчётах
не означают, что эти файлы опубликованы.

## Исправления замечаний review — 2026-12-01

Оба замечания ниже исправлены по постановкам, подготовленным отдельными
агентами; реализацию и независимую перепроверку выполняли другие агенты.

| Замечание | Постановка и результат |
| --- | --- |
| R1/P2 — ложный unread скрытых сообщений | [Техническая постановка](unread-fix-spec.md), исправлено в012 |
| N1/P3 — частные реакции в app step | [013](SV-C016-013-message-status-reactions.md), правила вынесены в SV-local модуль |

Независимых незакрытых findings по этим двум исправлениям нет. Linux build,
existing core с ASan/UBSan/LSan, адресный UI RED→GREEN и actual local-server
small/OpenGL23 шага прошли. [Итоговый отчёт](review-fixes-2026-12-01.md).
Canonical9/28/registration и поздние owners сохраняются; пользовательская
приёмка отдельно. Ниже сохранён исходный review до исправлений.

## Повторная проверка кода — 2026-12-01

Три независимых агента проверили core/spec, native UI/spec и стандарты проекта.
Найден один функциональный P2: скрытые служебные сообщения ошибочно увеличивают
unread в ALL history. Исправление открыто в
[012](SV-C016-012-history-reading-presentation.md#повторный-review--2026-12-01-r1-p2).
Отдельное неблокирующее замечание по организации SV занесено как SV-IMP-017.
Сборка Linux и existing production core checks с ASan/UBSan/LSan прошли;
9/28 и canonical JSON сохранены. [Полный отчёт](review-2026-12-01.md).
Это review без исправления production-кода; прежние PASS ниже исторические,
пользовательская приёмка и поздние callers остаются отдельно.

## Текущее представление сообщений — 2026-11-30

Последующее решение пользователя реализовано: **All / Chat / No chat /
Chat + important** доступны ЛКМ в заголовках одной постоянной панели и окна
истории. Новых хоткеев нет; Ctrl+P/Ctrl+O сохраняются. Режимы панели и окна
независимы. Ctrl+P/Ctrl+O выбирают источник и в уже открытой истории.
Панель оформлена тем же inset material/border, что и Character; при открытом
Character затемнена, находится под ним и не принимает клики/прокрутку.
[Визуальная сверка и макет/до/после](visual-review.md),
[актуальное решение Q1](questions.md),
[metadata проверок](../../../.scratch/sv-c016-modes-panel/verification.json).
Исходные записи ниже сохраняют хронологию прежнего scope и evidence;
ограничение «три режима панели/две истории без переключения» заменено этим
решением. Scoped Linux core/native проверки прошли; user acceptance отдельно.

## Исправления оформления историй — 2026-11-30

[011](SV-C016-011-history-window-appearance.md) и
[012](SV-C016-012-history-reading-presentation.md) реализованы. Actual local
server r3 wide/software и r4 small/OpenGL — по23 шага, PASS; проверены короткая
и длинная истории, scrollbar/drag, новые сообщения, query и resize.
[Результат и снимки](visual-review.md#исправления-и-проверка--2026-11-30).
[Независимый review](review-visual-implementation.md): открытых дефектов нет.
Browser/native reference pair и пользовательская визуальная приёмка pending.


## Реализация — 2026-11-30

Согласованный scope реализован и проверен на Linux: одна панель All/Chat/No chat,
Ctrl+P/Ctrl+O, navigation и встроенный legacy Find/Mark/regex. Итоговый
[отчёт](../../sv-c016-evidence.md), [учёт 9/28](implementation-evidence.json) и
[независимый review](review-implementation.md). Финальные actual local-server
runs r9 (small/OpenGL) и r10 (wide/software) прошли по16 SDL steps; core с
ASan/UBSan/LeakSanitizer прошёл. Тесты SDL — только Xvfb/dummy audio.

Пользовательская приёмка и canonical registration отдельно. SOUND/actual idle
mute C055 и ранее распределённые поздние callers сохраняют точные pending
границы в отчёте. Нижние разделы сохраняют историю подготовки плана.

### Визуальные исправления — 2026-11-30

По следующему поручению пользователя выполнена
[сверка окна историй](visual-review.md). Native кадры просмотрены; расхождения
с актуальным HTML/CSS подтверждены, свежая browser/native пара остаётся pending
из-за browser policy для локального file URL. Функциональный PASS выше не
означает соответствия оформления макету. При исходной сверке были запланированы следующие исправления; теперь они
реализованы и проверены в указанном выше scope:

| Задача | Результат | Порядок |
|---|---|---|
| [011](SV-C016-011-history-window-appearance.md) | Геометрия, материалы, шапка и close окна историй | После008 |
| [012](SV-C016-012-history-reading-presentation.md) | Область чтения, scrollbar, unread и оформление existing поиска; visual closure | После011 |

Обе задачи остаются в C016 и сохраняют9/28; исходящий чат — C028. Приёмка
внешнего вида pending до исправлений и адресной сверки. Согласованные источники
Ctrl+P/Ctrl+O и одна панель All/Chat/No chat не пересматриваются.

Статус: **planned — полный состав подготовлен, реализация и приёмка не выполнены**, 2026-11-27.

C016 даёт игроку чтение поступающих сообщений, полную ограниченную историю,
отдельный просмотр важных сообщений, навигацию и поиск. Нормативны behavior
baseline и подтверждённые решения UX prototype. [CONTEXT](../../../CONTEXT.md)
различает короткий live message feed и Messages primary для полной истории.

Canonical scope: **9 outcomes / 28 obligations**. Восемь history outcomes имеют
по три обязательства; `read-live` — четыре. Ownership, prerequisites, conditions
и canonical statuses сохраняются в [локальном snapshot](coverage.json).
`capability.messages.read-occurrences` относится к раннему срезу A и не становится
десятым outcome C016. Подготовка этих документов не означает runtime PASS.

| Outcome (`capability.messages.`) | Результат | Задачи |
|---|---|---|
| `read-live` | Настоящие сообщения с цветами, routing/control markers, clear-topline и порядком отдельных поступлений | 001, 002, 004, 008, 010 |
| `recall-read` | История всех сообщений с baseline repetition rules | 001, 005, 008 |
| `recall-navigate` | Строки, страницы, начало/конец, горизонтальное смещение и переход к строке | 005, 008 |
| `recall-search` | Поиск и подсветка; применимые case/direction/REGEX_SEARCH rules | 006, 008 |
| `recall-close` | Возврат к gameplay либо живому final-review caller с правильным вводом | 005, 008 |
| `important-read` | Отдельная история важных сообщений, сохранение оригинального содержания | 001, 005, 008 |
| `important-navigate` | Навигация по важной истории | 005, 008 |
| `important-search` | Поиск и подсветка в важной истории | 006, 008 |
| `important-close` | Закрытие важной истории и восстановление caller | 005, 008 |

## Задачи и порядок

| Задача | Результат | Зависимости |
|---|---|---|
| [001](SV-C016-001-recall-file-effects.md) | Bounded history, отдельные occurrences и однократная обязательная доставка C003 notes/clone | Существующие session/app и C003 sink |
| [002](SV-C016-002-preference-messages.md) | Реальные normal/chat сообщения из preference `#:` без replay и потери соседних effects | 001/004, C004/C014 preference owners |
| [003](SV-C016-003-map-effect-triggers.md) | Message→lamp-fainting; согласованная граница SOUND→lightning | 004, C013 effects; sound recipient позднее |
| [004](SV-C016-004-live-message-routing.md) | Production live ingress, классификация и краткий feed | 001, существующий decoder/native host |
| [005](SV-C016-005-recall-interactions.md) | Recall/important: чтение, навигация, закрытие и восстановление parent | 001/004 |
| [006](SV-C016-006-recall-search.md) | Поиск, mark/highlight и applicable regex в обеих историях | 005 |
| [007](SV-C016-007-status-message-consumer.md) | Уведомления C012 Martyr/idle в общем message consumer | 004, C012-DA-09 |
| [008](SV-C016-008-native-messages-ui.md) | Native окна двух историй и встроенного поиска, commands/input contexts; сборка с панелью010 | 004–007,010; Q1/Q2 решены |
| [009](SV-C016-009-evidence.md) | Сводка 9/28 и точные checked/pending границы всех интеграций | 001–008,010 |
| [010](SV-C016-010-single-message-panel.md) | Одна постоянная панель All/Chat/No chat: native mode switch, scroll и rendering | 001/004, existing layout/font host |

001–003 сохраняют ранее выданные
IDs и историю; 004–009 дополняют прежний неполный follow-up план.
Начало реализации: 001 вместе с ingress contract 004; затем 002/003/007 и
005→006 и параллельно010; 008 собирает пользовательский результат,009 — его evidence.
Общие проверяемые flows используются совместно без отдельной suite на каждую задачу.

## Review после решений по просмотру и поиску — 2026-11-30

[Результат трёх агентов и распределение по этапам](stage-distribution.md):
непосредственный просмотр/поиск целиком C016. Добавлена010 на постоянную панель,
выделенная из008;005/006 не дублируются новыми задачами. Уточнены message policies
004, context-specific paging005 и точные search/cancel semantics006.

Поздние actual callers закреплены в C028 (чат), C029 (export), C032 (final review),
C042 (copy), C053 (macro), C055 (audio), C061 (capture). Для отсутствовавших
узких owners добавлены C042001 и C055002; прочие существующие задачи дополнены.
Settings product UI остаётся C044, option forms — C045/C047/C049; C016 реализует
их настоящий message consumer и не ждёт полного редактора. Denominator9/28,
canonical IDs/statuses и приёмка прошлых этапов не меняются. Продуктовых блокеров
Q1/Q2 нет; runtime evidence этим review не заявлено.

## Подтверждённые правила и текущее состояние

- [Решение о retention, Q2/Q7](../../../.scratch/single-window-sdl3-client/issues/26-define-bounded-working-retention-and-optional-capture.md):
  четыре независимые истории all/chat/non-chat/important, по 8192 pointer slots
  (до 8191 retained occurrences) и 262143 text bytes; baseline eviction при
  давлении по числу/байтам. История переживает relog без повторного delivery.
  При вытеснении читаемого сообщения anchor переходит к старейшему оставшемуся,
  с понятной отметкой об удалённых записях. UI не удерживает историю безгранично.
- Одинаковые поступления остаются разными occurrences; baseline bundling может
  менять проекцию чтения, но не число notes/clone/trigger effects.
- Current SV имеет шесть live строк и отдельную очередь delivery, а не full
  recall. C014 уже подключил message-files sink; нужен consumer/ack очереди,
  semantic history и native presentation. Повторно писать C003 file algorithms
  или заменять production путь test-only consumer не требуется.
- Сообщения продолжают обрабатываться при overview/locate, request/pause,
  скрытии и пересоздании UI. Восстановление view не повторяет эффекты;
  generation/account boundaries инвалидируют pending work и note chain,
  а сохранение истории следует отдельной согласованной retention policy.

## Согласованное представление сообщений — 2026-11-30

Решение пользователя: одна постоянная панель с кнопками **All / Chat / No chat**.
Режимы показывают соответственно все сообщения, только чат и сообщения без чата,
по правилам постоянных панелей старого клиента. Несколько постоянных панелей
в текущей версии не создаются.

**Ctrl+P** открывает историю всех сообщений; **Ctrl+O** — историю чата и важных
сообщений по legacy semantics. Истории используют оформление новых логических
окон из макета в единственном системном окне. Режим постоянной панели не меняет
состав открываемой по клавише истории. Отдельные chat-only/no-chat history views
и Important-вкладка этим решением не назначаются.

[Q1 закрыт](questions.md#q1--доступ-к-important-в-messages-primary).
[Q2 закрыт](questions.md#q2--представление-поиска) решением2026-11-30:
сохранить логику поиска старого клиента и встроить Find/Mark и applicable regex
в окно обеих историй нового интерфейса. Открытых продуктовых вопросов Q1/Q2 нет.
[Source contract](source-contract.md) сохраняет baseline и production seams.

## Границы этапа и проверок

Исходящий чат и его history/editor — C028; форматирование и публикация exports —
C029; полный final-review/death caller — C032; clipboard child — C042,
screenshot child — C061; полный звук — C055. C016 готовит
доступный исторический source и continuation seams, сохраняя явные pending
для отсутствующих поздних callers. Согласование SOUND→lightning в 003 не
подменяет audio playback и не объявляется успешным no-op без decoder/recipient.

001 включает interleaved message/clear при активных
[C015 overview/locate](../c015/README.md): consumer сохраняет baseline
retention/disposition, живой map parent и request/pause continuation.
Always-visible feed поверх overview без подтверждённого source не требуется.
Поздние calls не переоткрывают принятые C003/C004/C012–C015 автоматически;
найденные при переносе дефекты исправляются в текущем этапе.

Планируются только необходимые Linux core checks через production путь по
[AGENTS](../../../AGENTS.md). Расширение набора проверок согласуется отдельно;
Windows/MinGW/Wine deferred по [правилу платформ](../../agents/platform-validation.md).
Автоматические SDL запуски — невидимо по [tests README](../../../tests/README.sv.md).
В этой подготовке код и тесты не изменялись, runtime проверки не запускались.

## История обязательных интеграций

Ранее (2026-11-09) здесь был только компактный FI-03 follow-up к принятому C003;
002 и 003 добавлены позднее. Ниже сохранены прежние решения и backlinks.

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

## Исправления после ручного просмотра — 2026-11-30

Исправлены Backspace при первом query и Escape в обеих историях:
[008](SV-C016-008-native-messages-ui.md). По выбору пользователя добавлены
постоянный результат после Enter и отметка применённого режима:
[012](SV-C016-012-history-reading-presentation.md). Адресный native clock replay
и повтор полного actual-server сценария прошли;
[metadata](../../../.scratch/sv-c016-input-fixes/verification.json).
Пользовательская приёмка отдельно.
