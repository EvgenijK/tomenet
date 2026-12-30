# C016 — review и распределение функций после решений пользователя

Дата:2026-11-30. Три агента независимо проверили scope/allocation, production
baseline и полноту задач; основной агент свёл findings и обновил документы.
Код/тесты не менялись, runtime checks не запускались. Q1/Q2 решены, новых
продуктовых вопросов по просмотру и поиску не выявлено.

## Текущее решение

Всё непосредственное чтение сообщений выполняется в C016: одна постоянная
панель All/Chat/No chat; Ctrl+P — история всех, Ctrl+O — чат и важные; navigation,
Find/Mark/regex встроены в окно истории по макету. Четыре bounded sources
сохраняются независимо от UI. Отдельные chat-only/no-chat истории и несколько
постоянных панелей не добавляются. Canonical denominator остаётся **9/28**.

## Распределение и конкретные задачи

| Функция | Сейчас в C016 | Ответственный поздний этап/caller |
|---|---|---|
| Retention/relog, notes/clone delivery | [001](SV-C016-001-recall-file-effects.md), существующий C003 sink | Файловые алгоритмы C003 уже основа; clone options C049 |
| Local preference `#:` | [002](SV-C016-002-preference-messages.md), общий ingress | Explicit load UI C044-001, macro loads C054, late form reload C052 |
| Message→lamp; SOUND→lightning seam | [003](SV-C016-003-map-effect-triggers.md), current lamp path | Actual SOUND/audio C055; отсутствие decoder/recipient явно pending |
| Message classification и applied policy | [004](SV-C016-004-live-message-routing.md) | Option forms/apply evidence C045/C047/C049; playback C055 |
| Одна панель All/Chat/No chat | **Новая [010](SV-C016-010-single-message-panel.md)**, выделена из008 | Settings editor/Save/Cancel C044; runtime панель не ждёт полного редактора |
| Ctrl+P/Ctrl+O, navigation/goto/close | [005](SV-C016-005-recall-interactions.md), native [008](SV-C016-008-native-messages-ui.md) | Полный macro runtime C053; final-review caller C032 |
| Find/Mark/regex, input/cancel | [006](SV-C016-006-recall-search.md), native008 | Полностью C016; не input-history search C028 и не общий Settings UI |
| Martyr/idle notice | [007](SV-C016-007-status-message-consumer.md) | Actual mute-dependent idle disposition C055/C012-DA-10 |
| Native history windows/focus/render | 008; effective settings от существующего owner | Новые product settings controls/draft/persistence C044 |
| Evidence всех owned outcomes | [009](SV-C016-009-evidence.md), включая010 | Поздние branches отдельно pending; canonical PASS не поднимается планированием |
| `:` chat editor/send/input history | History child seam005/008 | [C028-001](../c028/SV-C028-001-accepted-input-history.md), добавлен recall caller |
| `f/F` dump и exit-log | Устойчивый MAIN source001 и child seam005 | [C029-001](../c029/SV-C029-001-real-export-publication.md), уточнён mode1 MAIN254 |
| История после смерти/final review | Retained read-only source/parent continuation | [C032-001](../c032/SV-C032-001-final-export-parent.md), добавлен history child |
| Ctrl+K copy | Bounded текущая view projection, child seam005/008 | **Новая [C042-001](../c042/SV-C042-001-recall-copy.md)**: actual clipboard copy/failure; не полный C042 |
| Ctrl+T screenshot | Capture request и живой history parent | [C061-001](../c061/SV-C061-001-capture-publication.md), добавлен recall caller |
| Message/query macro policy | Явные contexts005/008 и queue continuation | [C053-001](../c053/SV-C053-001-preference-runtime.md), добавлен recall caller |
| Bell поиска, message attention/idle audio | Source-defined semantic intent/disposition | **Новая [C055-002](../c055/SV-C055-002-message-audio-callers.md)**, фактический audio recipient |

## Настройки: consumer и редактор имеют разные сроки

Точный runtime contract дописан в004, отдельная C016 option task не дублирует
уже назначенный ingress consumer. C045 владеет message/topline/attention keys,
C047 — use_color и animation scopes, C049 — clone и pacing keys. C016 обязан
применять доступные effective values в настоящих message/render paths. Поздние
forms проверяют своё изменение option→тот же consumer; это не перенос IDs.

Topline suppression не очищает recall и не прячет все surfaces. Периодический
time_stamp_chat не превращается в timestamp каждой строки; network-specific
reactions не выполняются механически для local #:/status. Pacing не блокирует
packet apply. Макетные visibility/rows/font/opacity controls не создают здесь
новый Settings editor; их product approval/layout/Save owner — C044.

## Исправленные пробелы плана

- 010 выделяет панель из перегруженной008. 008 остаётся native assembly двух
  историй/поиска/input и связывает010,009 принимает оба результата.
- 005 уточняет local bindings: Ctrl+P внутри истории — older page; Ctrl+O —
  older page внутри important. В query глобальные history openers не действуют.
- 006 уточняет raw matching, regex flags/zero-length/mode transitions, empty
  query и отличия Esc Mark от Esc Find. Search editor не подменяется циклическим
  wildcard поиском по input history. Новые search tickets не нужны.
- Поздние chat/export/copy/capture/final-review/macro/audio callers получили
  конкретные задачи или Comments у своих owners. Обратных prerequisites на
  C016 и новых работ в принятых этапах не вводится.

Регистрационные JSON не менялись; coverage.json остаётся точным planning
snapshot. Необходимы только минимальные Linux production-core проверки из
задач; без новых harness/suites, Windows deferred, SDL automation невидимо.
