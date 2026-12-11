# SV-C016-004 — Классификация и live disposition сообщений

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent

Owned outcome: `capability.messages.read-live` и его result/lifecycle/wire/allocation-checks.
Основа: C014 ordinary live app, production `protocol/message-update.c`,
`session/session.c`, [001](SV-C016-001-recall-file-effects.md).

## Работа

1. Перенести source-defined `Receive_message` → `c_msg_print` → четыре ring
   classification в SV. Сохранить original unsigned bytes, порядок, colour/control
   markers и последовательные одинаковые occurrences. Markers 253 (chat),
   252 (chat+non-chat), 254 (important) не заменять эвристикой по тексту или
   именами демонстрационных HTML channels. В all history сохраняется нужный
   important marker; strip/display выполняется в своей projection.
   Important — отдельный ring, включающий 252/253/254; normal recall bundles
   одинаковый текст, important не bundles. Packet-specific reactions не применяются
   автоматически к local messages 002/007.
2. Различать empty field, lone255 clear-topline и текст. Clear меняет live
   disposition по baseline, не стирает recall и не создаёт повторов в sinks.
   Сохранить применимую политику multiline/topline и display options; организацию
   legacy Term не переносить. Отдельная classified проекция live feed и состояния
   history используют общий occurrence ingress 001, включая local messages 002/007.
3. Один complete input полностью применяет model и reactions до следующего
   input. Partial packet ничего не публикует; malformed/overflow имеют явный
   результат. Не распараллеливать конкурирующие consumers `take_message` и
   не запускать их из renderer. Для lamp trigger использовать 003.
4. По решению пользователя 2026-11-30 давать единственной постоянной панели
   три проекции **All / Chat / No chat** по правилам legacy постоянных панелей.
   Переключение проекции не удаляет историю и не повторяет delivery/effects;
   несколько постоянных панелей в текущей версии не создаются. Native панель
   реализуется в [010](SV-C016-010-single-message-panel.md), а не вторично в008.
5. Обеспечить фактический native route до semantic live model. Размещение и
   hit testing панели относятся к010, окон историй и общего native entry —008.
   Overview/locate и request/pause
   obey actual parent contract 001 без придуманного always-visible overlay.

## Реальные message policies и владельцы настроек

Это конкретизация уже назначенного display/ingress consumer, не новый option UI.
Сверить Receive_message/c_msg_print и
[settings policy](../../capabilities/settings-policy.md#opt-registry-and-semantic-preservation):

- **C045**: current `keep_topline/topline_no_msg/topline_first` управляют только
  соответствующим immediate presentation, не удаляют recall/delivery и не
  подавляют всю панель. Сохранить применимые `censor_swearing`, `highlight_chat`,
  `no_afk_msg`, periodic `time_stamp_chat` и source-defined private/AFK/attention
  gates. Timestamp — периодический baseline маркер, не дата каждой строки.
- **C047**: `use_color/no_flicker/subterm_flicker/misc_no_flicker` используют
  semantic content scopes. Message content не становится misc из-за нового
  расположения и не требует legacy терминалов.
- **C049**: clone flags действуют на следующие occurrences через C003 sink;
  `thin_down_flush/disable_flush` сохраняют pacing/counter meaning в неблокирующем
  scheduler, не меняют network batching или retention.
- **C044**: product Settings controls, draft/Save/Cancel/persistence. Этот этап
  читает effective values и обеспечивает actual consumers, не создаёт новый
  редактор. Demo controls Data state/Append из HTML не становятся product UI.
- **C055**: actual bell/highbeep/paging и idle mute. C016 формирует только
  source-defined intent/disposition; отсутствующий playback явно pending,
  не successful no-op. Полные warning rules остаются C050.

Не применять packet-specific censor/attention/notes/lamp цепочку автоматически
к local #:/status ingress. Для каждой применимой option явно указать current
value→следующее сообщение либо immediate intent/no-immediate-effect; сохранить
порядок preference batch и чужие recipients. Новые defaults, Save/autosave и
универсальный reinitialize этим consumer не вводятся. В том же минимальном
message flow наблюдать один применимый policy transition без повторов effects;
полную option matrix не добавлять. Поздние option forms завершают свой actual
caller evidence в C045/C047/C049, не переносят ownership в C016.

## Готовность и минимальная Linux проверка

В существующем production message/app core flow добавить адресные случаи
normal/chat/both/important, clear/empty и formatted identical messages; fragmented
message + sentinel применяется один раз в нужном порядке. Burst продолжается
после 64 доставок благодаря actual drain 001, без silent drop. История старше
шести live строк доступна, redraw и parent resume не повторяют effects.
Native caller показывает actual server-derived bytes, не synthetic A snapshot.
Записать конкретные проверенные options/branches и точные pending границы.

Источники: `src/client/nclient.c:Receive_message`,
`src/client/c-util.c:c_msg_print/c_message_add[_chat/_msgnochat/_impscroll]`,
[история baseline](../../capabilities/inventories/history-retention-and-recorder-necessity.md).
Не менять legacy/shared ради унификации. Только необходимый минимум production
core checks; расширение отдельно согласуется. Linux обязателен, Windows deferred;
SDL automation только невидимо по `tests/README.sv.md`. Реализация/PASS не заявлены.

## Comments

## Production integration — 2026-11-30

`SvApp` принимает каждый complete message до следующего decode; process history
в `messages/history` классифицирует MAIN/chat/no-chat/important, а single recipient
подтверждает pending delivery после обязательного apply. Raw note source отделён
от display payload без удвоения clone/file writes. Шесть session live строк не
используются вместо полной истории или истории экспорта.

Реализован source-defined ASCII chat-name match, original boundary tests,
CHARNAME_ROMAN suffix validation и восстановление прежнего цвета после
highlight. Accepted login name доступно до server identity; own-sender exclusion
сравнивает исходное полное имя. Highbeep выдаёт один явный optional recipient
вызов с actual occurrence sequence; без C055 recipient выставляется
`message_audio_pending`, playback не заявлен.

`time_stamp_chat` выполняется на frame tick как baseline do_flicker: первая
проверка только запоминает час, смена часа/переход minute30 создаёт local
252+254+colour timestamp один раз. Timestamp не добавляется к каждой строке.
`keep_topline/topline_no_msg/topline_first` управляют отдельной краткой caption
projection, не rings/panel. Macro prompt preservation имеет явный input seam;
полное восстановление macro prompt остаётся C053. Server-used
`censor_swearing/no_afk_msg` не превращены в придуманный локальный фильтр.

[Production core](../../../.scratch/sv-c016/ingress-core/README.md) проверил
partial/complete bytes, повторные occurrences, policy/name/raw-notes edge,
caption choices, timestamp и no replay. C047 full option editors/colour animation
acceptance, C049 full option callers и C055 audio остаются у своих owners.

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
Предыдущий статус перед приёмкой: implemented — production history-bound ingress/core; native evidence отдельно, 2026-11-30.
