# SV-C016-013 — Частные реакции сообщений и статусов в SV-модуле

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-human
Приоритет: P3.

Источник: N1 в [повторном review](review-2026-12-01.md#n1--p3-частные-правила-сообщений-находятся-в-центральном-app-step),
[SV-IMP-017](../../sv-improvements.md#sv-imp-017--локализовать-частные-правила-сообщений-и-статусов-в-sv).
Пользователь2026-12-01 явно поручил подготовить постановку и затем исправить
оба замечания review. До этого организационный долг не входил в реализацию.
Новых owned capability/obligation IDs нет; denominator C016 остаётся9/28.

Зависимости: существующие001/003/004/007, production history/delivery consumer,
`SvSession`/map effects, effective message options и optional C055 recipients.
С исправлением unread в012 общих изменяемых исходников не требуется.

## Проблема и результат

Сейчас `src/client/sv/app.c:1126–1164` содержит matching двух конкретных wire
текстов, lamp duration, формирование `martyr N`, выбор idle notices и их
disposition. Каждое изменение такого правила затрагивает общий
`sv_app_step`, хотя [ADR-0003](../../adr/0003-explicit-module-connections.md)
относит частные правила к ответственному модулю. Runtime ошибка этим замечанием
не доказана: цель — локализовать правила с сохранением существующего поведения.

После исправления `sv_app_step` связывает обработку одного complete input с
модулем message/status reactions одним вызовом. Имена конкретных сообщений,
ветки `SV_HUD_MARTYR`/`SV_HUD_IDLE` и соответствующее форматирование находятся
в `src/client/sv/messages/reactions.h`. Модуль выполняет правила через
ограниченные, явно переданные production dependencies; общей шины, нового
роутера, generic effect queue и новых потоков нет.

## Выбранный interface и файлы

Новый модуль — **SV-local header-only** `messages/reactions.h` с include guard,
не зависящий от `app.h`, SDL, UI, legacy globals или `Term`. Нужны только
session/result/settings types и стандартные C headers. Реализация через
`static inline` сохраняет existing link closures: `app.c` включён во множество
ручных core source lists, поэтому отдельный `.c` ради этой небольшой правки
не вводится. Это рабочий production-модуль с interface, не test-only реализация
и не перенос старого кода в ещё один helper внутри `app.c`.

1. Перенести объявление существующего `SvMessageReactions` из `app.h` в новый
   header **без изменения** полей, callback signatures и публичного контракта.
   `app.h` включает этот header; `sv_app_set_message_reactions` остаётся прежним.
2. Определить `SvMessageReactionState` с пятью существующими состояниями:
   `message_audio_pending`, `idle_audio_pending`, `message_page_sequence`,
   `idle_audio_sequence`, `insanity_death`. Это session-scoped состояние,
   встроенное в `SvApp`; heap allocation, retained payloads и очередь не нужны.
3. Определить короткоживущий borrowed context с `SvSession *`, поколением,
   `const SvSettingsOptions *`, признаком подключённой history, текущими
   `SvMessageReactions`, указателем на state и одним local-message recipient:
   `SvResult (*emit_local)(void *, const unsigned char *, size_t)` плюс context.
   Точные имена полей свободны; перечисленные ответственности обязательны.
4. Один entry point `sv_message_reactions_apply` принимает context,
   применённый `SvChange`, исходный wire `SvMessage` (NULL вне packet message),
   `SvSessionChange` и уже вычисленный `page` result name policy. Он возвращает
   `SvResult`, применяет private reactions и не занимается decode/history append.
5. `app.c` предоставляет небольшой adapter к **внутреннему** `local_message`.
   Публичный `sv_app_local_message` из busy step не вызывать: он проверяет
   re-entry и владеет своим busy lifecycle. Adapter не обходит production
   local ingress: он использует текущие session apply/history/sink/publish.

`SvAppView` сохраняет все прежние плоские поля и внешний source contract.
Они становятся снимком reaction state: `sv_app_view` копирует пять значений из
встроенного state. Не вводить второй независимо изменяемый owner этих полей.
`release_session` обнуляет state при close/failure/open; settings и borrowed
recipient configuration сохраняют прежний lifetime. Изменить только
`src/client/sv/app.[ch]`, новый header и минимально нужные existing core cases.
Build scripts/source lists от нового header менять не требуется.

## Правила, которые модуль обязан сохранить

### Complete packet и порядок

Сохранить текущий порядок в `sv_app_step`:

1. Decode complete input; захватить original wire до name highlighting.
2. Вычислить name policy как сейчас, применить `sv_session_apply`.
3. При BACKPRESSURE сохранить pending input и выйти без reactions.
4. После успешного apply выполнить existing history/sink/mandatory ack.
5. Вызвать message/status reaction module; при ошибке передать результат
   существующему `fail_session`, затем выйти из цикла.
6. Продолжить existing request/map/view/alerts/publish и лишь затем следующий
   input. Recovered/partial packet semantics не менять.

Module context и pointers действительны только во время синхронного вызова на
owner thread. Модуль не вызывает public app APIs, не инициирует recursive decode
и не хранит данные для следующей сессии. Callback recipients не re-enter app.

### Lamp, vegetable и page

- Для complete **non-local** message читать **original wire bytes**, а не
  formatted/history text. При `length>=2`, exact suffix от `bytes+2`
  `Your light is growing faint.` и effective `no_light_fainting=false`
  вызвать `sv_map_effects_lamp(...,30)` при наличии effects owner.
- При `length>=4` и exact suffix от `bytes+4`
  `You turn into an unthinking vegetable.` поставить `insanity_death=true`.
  Поле sticky до session reset; local prints его не устанавливают.
- Для `page=true` сохранить существующий sequence: original wire sequence,
  если он ненулевой, иначе текущая session messages revision. Absence/false
  page recipient устанавливает pending, success снимает pending. Callback
  receives прежние generation/sequence. Остальные messages не сбрасывают
  предыдущий pending произвольно.
- Ни local `#:`/status message, ни read/draw, ни незавершённый packet не запускают
  packet-only effects. Отсутствие map effects остаётся существующим no-action,
  а отсутствие C055 recipient остаётся pending, не поддельным успехом.

### Martyr и idle

- Как сейчас, status notices создаются только при подключённом history consumer.
  Неприменимые HUD inputs ничего не создают. Это не обработка latest HUD snapshot.
- Каждый complete `SV_HUD_MARTYR`, включая повтор того же значения, синхронно
  формирует bounded `martyr %d` и передаёт один local occurrence. Следующий input
  не может поглотить этот print; read/draw не повторяют его.
- `SV_HUD_IDLE` передаётся существующему optional recipient с исходным
  `change.status_occurrence`, generation и decoded idle value. Записать sequence
  и pending в state в прежнем порядке; false/absence не создаёт Auto-muted text
  и не подтверждает FIFO occurrence.
- Только true disposition разрешает существующий текст: при `muted_music=true`
  `Auto-muted music and ambience due to being idle ('mute_when_idle').`, иначе
  `Auto-muted ambience due to being idle ('mute_when_idle').`.
- После **успешного** local-message emit подтвердить ровно исходный
  `status_occurrence` через `sv_session_ack_status_effect`. Ошибка emit не
  подтверждает occurrence. Body/form и соседние idle entries не удалять.
- State обновляется **до** `emit_local` там, где так было раньше. Последний
  вызывает publish; observer, читающий `sv_app_view` из этого callback, обязан
  увидеть актуальные idle/page flags/sequence. Поэтому нельзя присвоить весь
  reaction state в `app->view` только после возврата helper.

## Что остаётся на прежних местах

- `message_name_policy`, ASCII lookup/roman suffix и само highlighting остаются
  pre-apply в app: original wire захватывается до них. Их перенос не нужен для N1.
- `message_topline`, timestamp scheduling, mandatory queue/notes/clone delivery,
  session history binding и decoder/backpressure orchestration не перерабатывать.
- Local notifications продолжают использовать существующий production путь и
  policy; module не пишет в history/files/UI напрямую.
- Не менять gameplay/wire semantics, common/legacy sources, bounded FIFO,
  UI layout, четыре message modes, Ctrl bindings или canonical JSON.
- SOUND/lightning и actual idle/page audio — pending C055, vegetable final-review
  caller — C032. Их реализации здесь не появляется.

## Приёмка и минимальная Linux проверка

1. В `sv_app_step` нет lamp/vegetable literal matching, формата `martyr %d`,
   idle texts и веток по двум частным HUD fields. Есть один явный вызов
   ответственного модуля; private rules сосредоточены в нём.
2. Существующий `python3 tests/sv_message_checks.py` проходит production
   app/protocol/history/files paths с ASan/UBSan/LeakSanitizer. Сохранены
   `continuous_history_delivery` и `packet_lamp_trigger`: notes raw vs clone
   formatted, same-value Martyr, page/idle pending и selective ack.
3. В existing `tests/sv/messages.c` добавить только недостающие assertions
   для **переносимых правил**: packet vegetable/local exclusion + close/open
   reset; idle false disposition и обе существующие text branches; актуальное
   idle state при local-message publish, если existing observer fixture это
   позволяет без отдельного harness. Никакой второй реализации правил в тестах.
   Существующие cases переиспользовать; отдельную suite не создавать.
4. Сравнить before/after результаты по lamp local/disabled/partial/complete,
   Martyr two same-value occurrences, absent/success idle и FIFO neighbour
   preservation. Это behaviour-preserving refactor: baseline tests должны
   проходить до и после; искусственный функциональный RED ему не требуется.
5. `make -C src -f makefile.sv -j4 tomenet-sv`, strict warnings и
   `git diff --check` проходят. Проверка manual core link closure обязательна
   через существующий message command; header-only не добавляет unresolved symbols.
6. Root/независимый reviewer проверяет state lifetime, pointer/byte bounds,
   re-entry, ошибки и order по source diff, а не только расположение строк.

Проверять только минимальный Linux scope по [AGENTS](../../../AGENTS.md).
SDL automation, если используется существующий native scenario, невидимо через
[tests README](../../../tests/README.sv.md), без desktop focus/audio.
Windows/MinGW/Wine deferred; расширение проверок согласуется отдельно.

## Основания

- [CONTEXT](../../../CONTEXT.md), [SV architecture](../../sv-architecture.md),
  ADR [0001](../../adr/0001-separate-session-interactions-and-ui.md),
  [0002](../../adr/0002-main-thread-state-ownership.md),
  [0003](../../adr/0003-explicit-module-connections.md),
  [0004](../../adr/0004-revision-based-ui-views.md),
  [0005](../../adr/0005-session-scoped-work.md),
  [0006](../../adr/0006-errors-and-overload.md).
- [003](SV-C016-003-map-effect-triggers.md),
  [007](SV-C016-007-status-message-consumer.md),
  [source contract](source-contract.md).
- Current `app.c` post-apply block; baseline `nclient.c:Receive_message`,
  `Receive_martyr`, `Receive_idle`; existing `tests/sv/messages.c`.

## Comments

2026-12-01: постановка подготовлена отдельным агентом до реализации. Код и тесты
при подготовке не менялись; исходный review и его PASS/remaining boundaries
сохраняются. Применён навык codebase-design: частные правила скрыты за одним
interface; borrowed dependencies/ownership и порядок входят в его контракт.

### Реализация и независимая перепроверка — 2026-12-01

Отдельный исполнитель вынес правила в `messages/reactions.h`; `sv_app_step`
связывает post-apply processor одним вызовом. Пять reaction fields принадлежат
одному session-scoped state, а `sv_app_view` возвращает совместимый snapshot.
Existing message checks, дополненные только assertions переносимых правил,
прошли до и после рефакторинга. Финальная общая сборка и ASan/UBSan/LSan core
прошли; независимый reviewer подтвердил lifetime/order/observer snapshot/ack
и не нашёл замечаний. Existing actual-server small/OpenGL сценарий прошёл23
шага невидимо. [Итог, ограничения и evidence](review-fixes-2026-12-01.md).

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — scoped Linux checks и независимый review PASS; пользовательская приёмка отдельно, 2026-12-01.
