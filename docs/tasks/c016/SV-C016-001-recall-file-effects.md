# SV-C016-001 — Полный recall и однократная доставка файловых эффектов

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent
Тип: implementation follow-up к плану C016; связка FI-03.
Основание: решение пользователя 2026-11-09 — C003 core и существующие consumers
сейчас; отсутствующие flow consumers/evidence завершаются в ответственных этапах.
Эта задача самодостаточна; общий индекс связок не нужен для её выполнения.
Это не полный план C016, не новые capability IDs и не перенос ownership.

C016 владеет full recall/important source и просмотром сообщений; файловые
эффекты принадлежат [SV-C003-004](../c003/SV-C003-004-message-sinks.md):
`capability.files.notes-append`, `capability.files.clone-console`,
`capability.files.clone-file`. C029 потребляет исторический источник для export.

## Работа

1. В production packet→session model path создать полноценный bounded baseline
   recall и important source с нужными occurrence/order/content. Существующие
   `session/session.h:SV_MESSAGE_LINES=6` и `SvMessages` — short live feed,
   а `SV_MESSAGE_PENDING` — delivery queue; ни один не является full recall.
   Не подменять историю экспорта шестью видимыми строками или input history.
2. Подключить существующий C003 effect/delivery owner после successful apply
   complete message occurrence в `sv_app_step`/явной app assembly. Сохранить
   одного владельца обязательной доставки; не конкурировать за `sv_app_take_message`
   между renderer и file sinks. Partial packet и повторный observer callback
   не создают effect. Два легитимных одинаковых сообщения остаются двумя events.
3. Recall/search/important view/redraw/UI recreation читают presentation state,
   не воспроизводят notes/clone append. Удаление строки из live feed не удаляет
   обязательную доставку и не изменяет правила full recall retention.
4. Дать C029 явный historical snapshot/source с сохранением baseline order,
   markers и repetition information для `dump_messages_aux` semantics; удерживать
   lifetime при export/exit child. Источник — semantic model, не Term/screen scrape.
   Форматирование/публикация файлов остаются C029/C003, не C016.

## Готовность и минимальные Linux core checks

### Обязательный caller C015: сообщения при overview/locate

Behavior baseline `nclient.c:3397–3402,3433,3562–3564` доставляет message/clear
через `c_msg_print`, временно переключая saved terminal при `screen_icky`.
`z-term.c:4240–4256` меняет сохранённые screen pointers, поэтому этот код сам
по себе не требует always-visible feed поверх overview. В single-window client
terminal switching не переносится; сохраняются source-defined disposition,
retention, живой parent и доступ к истории по действующему message contract.
Current SV `session/session.c:282–303` сохраняет short feed и отдельные delivery
occurrences независимо от карты. `app.c:42–62,500–508` сохраняет map state при
request/pause; общий message consumer остаётся работой C016, не новым map decoder.

При подключении actual feed/recall consumer принять сообщения и clear sentinel,
пока overview получает burst, selector активен либо locate сдвинут. Проверить
baseline disposition на текущей surface и после возвращения к gameplay/history;
видимость определяется source и согласованным wide/small message contract,
не новым придуманным overlay. Полная history не заменяется шестью строками.
Доставка не закрывает/не переоткрывает карту, не обнуляет selection/offsets и не
вызывает MAP/LOCATE. Server request/pause временно получает ввод поверх живого
parent; после reply/ack parent продолжает работу. Его input не подтверждает
одновременно pause и map action. Message/file effects не повторяются из draw
или при возврате parent; stale generation не получает чужие occurrences.

В existing minimal C016 flow включить адресный interleaved message/clear и
request/pause с текущей картой, переиспользуя lifecycle cases без отдельной
map-message suite. Это поздняя проверка общего consumer, не подтверждённый
самостоятельный дефект map reset. Историческое C015 evidence не принимает полный
C016 outcome. Backlinks: [C015](../c015/README.md),
[native integration](../c015/SV-C015-005-native-integration.md).

### Общий message/history результат

Через реальные protocol/app интерфейсы доставить complete/partial сообщения,
включая повтор одинакового текста и private note continuation; проверить actual
notes bytes в `U/user/notes-<account>.txt`, console/file clone occurrence order
(`U/user/stdout.txt`, switches initially off). После recall/search/redraw/recreation
байты/число effects не меняются. Сообщения старше шести live строк остаются
доступны full source в рамках baseline bounds и доходят до будущего export.
Отказ sink виден без false success; generation/account change не продолжает
старую note chain. Файловые алгоритмы не дублировать. C029 позже подтверждает
формат actual export; готовность источника не закрывает его caller evidence.
Готовность этого follow-up не означает готовность всех outcomes C016.

## Возврат evidence и ограничения

После реализации передать в [SV-C003-006](../c003/SV-C003-006-acceptance.md)
и `docs/sv-c003-evidence.md` конкретные production callers/revision/build,
применимые C003 obligation IDs из [coverage](../c003/coverage.json), команды Linux,
expected/actual paths/bytes/occurrences/lifecycle и remaining pending с причиной.
Закрывать только доказанную часть связки, не все C003 rows по наличию документа;
C003 уже принят пользователем 2026-11-09. Эти результаты нужны своему позднему
этапу; возврат evidence не prerequisite приёмки C003, проблемы исправляются здесь. Canonical JSON allocation/IDs/prerequisites/obligations/statuses
не менять этой задачей.

Добавлять лишь минимально необходимые core checks через production path;
расширение проверок согласовать заранее по [AGENTS](../../../AGENTS.md).
[Linux обязателен](../../agents/platform-validation.md), Windows/MinGW/Wine deferred.
Изменения SV-local, legacy/shared refactor не требуется. Main-thread ownership,
явные связи и generation-scoped continuation соответствуют ADR-0002/0003/0005/0006.
Сейчас изменены только планы: implementation/runtime evidence и PASS не заявлены.

## Уточнение после C003 core — 2026-11-09

Обычный native startup пока заканчивается LIVE_HANDOFF без создания SvApp и
adoption live connection. Завершить настоящий ordinary caller binding к уже
реализованным `sv_message_files_begin/options/sink` и `sv_app_set_message_sink`,
передав actual U/account/clone flags и separate semantic notice presentation.
Owner живёт дольше app binding; reset по account/generation. Не считать app peer
core PASS доказательством этой native связки; reporting PKT_VERSION после END
также должен достаться live owner. [C003 evidence](../../sv-c003-evidence.md).

## Приёмка C003 — уточнение 2026-11-09

Пользователь явно принял C003 и задачи 001–006 без ожидания поздних проверок.
Требования этого документа остаются обязательствами своего этапа; его реализация
и приёмка не заявлены. Непроверенные flows остаются непроверенными. Проблемы
функционала C003, найденные здесь, исправляются в рамках этого этапа; они не
блокируют и не переоткрывают C003 автоматически. Evidence можно добавить в
сводку C003 для трассировки, но это не prerequisite уже состоявшейся приёмки.
Canonical runtime registration C003 остаётся отдельным workflow.

## Comments

### Подготовка полного C016 — 2026-11-27

Историческое уточнение о startup LIVE_HANDOFF выше не описывает текущую основу:
C014 уже создаёт app и связывает `sv_message_files_begin/options/sink` в
`src/client/sv/login/preparation.c`. Продолжить этот owner, не подключать второй
sink. Проверить actual native acknowledgement/drain `sv_app_take_message`: текущий
pending delivery buffer на 64 записи не является историей и не должен
переполняться при обычной продолжающейся доставке. Одна запись применяется к
истории и обязательным получателям один раз, освобождение delivery происходит
после требуемой обработки, отдельно от draw.

Retention уже согласован в [Q2](../../../.scratch/single-window-sdl3-client/issues/26-define-bounded-working-retention-and-optional-capture.md):
четыре независимых baseline rings (all/chat/non-chat/important), каждый 8192
pointer slots (до 8191 записей) и 262143 text bytes; baseline pointer/byte eviction.
Process-level recall сохраняется через relog; delivery generation и note chain
сбрасываются, исторические сообщения повторно не исполняются. Не смешивать
эти lifetime и не очищать историю вместе со `SvSession`. Прикладные read views
должны безопасно переживать eviction, resize/recreation и export/exit child.
Дублирование текста при display bundling не уничтожает occurrence identity.
Normal recall допускает baseline bundling повторного текста, important ring
повторы не bundles. Export C029 `dump_messages_aux(mode1)` выбирает marked254
из MAIN ring; не подменять его отдельным important ring, куда также входят chat.
Подтверждённый retention Q7: anchor сохраняется, пока запись retained; при её
eviction перейти к oldest retained с notice, без неограниченного удержания history.

Разделение работ: эта задача владеет history/retention, mandatory delivery/drain
и C003/C029 source seams; [004](SV-C016-004-live-message-routing.md) — классификацией
и live disposition; [005](SV-C016-005-recall-interactions.md) — просмотром и
навигацией. Их ссылки не заменяют production caller evidence этой задачи.
Минимальные проверки выше дополнить одним continuing burst за границей pending64
и relog→history read без replay; не создавать новую suite.

### Production ingress/core — 2026-11-30

В production `SvApp` добавлен borrowed process-history recipient; preparation
подключает его до первых входных сообщений. Native runner владеет этой историей
через relog/retry, moved preparation сохраняет её lifetime. При каждом complete
apply история и единственный file sink получают occurrence, затем delivery
очередь подтверждается. Отрисовка и чтение истории ничего не подтверждают.
Без history binding сохраняется прежний bounded diagnostic `take_message` API;
late binding при непустой очереди возвращает BUSY, исключая повтор file effects.

Source-aware file sink получает отдельно raw packet и formatted c_msg_print
payload: notes проверяют original bytes до chat-name highlighting, clone —
отформатированный текст. Local prints не продолжают и не обрывают packet note
chain. Ошибки optional sink видимы через notice/executor_failed; ошибка обязательного
history apply не скрывается и завершает session с явной причиной.

[Адресный production core](../../../.scratch/sv-c016/ingress-core/README.md)
проверил непрерывные131 входящих повтора (>pending64), notes/clone bytes, отсутствие
replay при read/redraw/relog и независимый lifetime истории/note chain. ASan/UBSan
PASS с описанным ограничением LSan sandbox. Это не принимающая проверка C029
export, C032 final-review или полная native приёмка этапа.

### Interleaved map/request caller case — 2026-11-30

Один добавленный case `messages_with_live_map_parent` в existing
`tests/sv/messages.c` связывает настоящий history-bound app с C015 overview:
message/clear во время незавершённого row burst; затем moved selector с
server KEY request, PAUSE и interleaved message/clear. Подтверждение PAUSE не
отвечает на KEY, следующий `r` отвечает только KEY и не выполняет одновременно
recenter. Сохраняются parent generation/epoch, selection и offsets. История
старше шести live строк доступна; delivery queue пуста после обязательного
consumer, новые MAP/LOCATE от сообщений не отправляются, чтение/redraw не
повторяют sink effects. Тот же case завершает shifted locate message/clear
с сохранением parent и отсутствием дополнительного LOCATE. Общий production
ASan/UBSan runner PASS; отдельный map-message suite не создавался.

## Итоговая интеграционная проверка — 2026-11-30

[Общий evidence C016](../../sv-c016-evidence.md): final actual local server
r9 small/OpenGL и r10 wide/software —16 steps, exit0, sourceChangedDuringRun=[];
production core с ASan/UBSan/LeakSanitizer PASS. Application/character #:
ровно по одному occurrence, clone flags off/on/off дают только среднюю запись;
непотреблённый executable action сохранён. Проверены history/query, filters,
resize и возврат к живому overview/gameplay parent. Поздние callers и границы
registry/пользовательской приёмки остаются явными в отчёте.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — production ingress/core проверен; итоговая native приёмка отдельно, 2026-11-30.
