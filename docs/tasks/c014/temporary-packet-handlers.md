# C014 — временная обработка 41 дополнительного типа пакетов

Решение пользователя от 2026-11-20: агенты выбирают способ временной реализации
каждого известного оставшегося пакета, оркестратор проверяет и корректирует
предложения, затем агенты реализуют выбранный набор. Это последующее расширение
[первого startup-согласования](startup-receive-exceptions.md), а не blanket-пропуск
любых байтов или разрешение автоматически совершать игровые действия.

Статус этого дополнения: **реализовано; scoped Linux build/core и локальный вход проверены**, 2026-11-20.
Состояние реализации и проверенный scope фиксируются в [evidence C014](../../sv-c014-evidence.md).
Canonical capability allocation, статусы этапов и их полная приёмка не изменяются.

Основа: [аудит](../../../.scratch/sv-eu-login-consumer-2026-11-20/remaining-packets-audit.md),
[проверенные решения](../../../.scratch/sv-eu-login-consumer-2026-11-20/implementation/review-decisions.md)
и три per-packet плана в том же scratch-каталоге. На EU непосредственно наблюдался
отказ на пакете175 у Vortex/Mindblast. Иные условия в аудите установлены по коду локального
сервера/legacy; успешный runtime всех этих ветвей этим документом не заявлен.

С 2026-12-26 для обычных магазинов действует [C027](../../sv-c027-evidence.md).
Временные правила шести строк ниже сохранены как история C014. Специальные
экраны 189–191 и 217 остаются за C034/C035.

## Общий контракт

- Декодер принимает только известные типы и точные version-aware frames; partial
  ждёт продолжения, malformed/overflow дают явную ошибку. Поиск следующего пакета
  по совпадению байтов запрещён.
- Отложенные inventory/skills/audio/store/document данные временно теряются там,
  где ниже явно указан приём без применения. Полные будущие consumers получают
  новый server snapshot; заглушки не являются скрытым хранилищем этих данных.
- Служебные ACK, включая уже реализованный INVENTORY_REV178, остаются настоящими.
  У большинства новых пассивных типов отдельного ACK нет.
- Игровой ответ формируется только из явного ввода пользователя. На ожидании,
  Escape, переключении surfaces или переполнении output queue нельзя подставлять
  выдуманные YES, число0, предмет или заклинание.
- Request/surface identity включает generation и occurrence sequence. Reset,
  server abort/kick и новое соединение устраняют прежнее состояние. Output
  backpressure не завершает interaction до атомарной постановки нужного ответа.
- Точные исходящие ответы строит SV protocol owner; UI получает semantic state
  без wire-format и legacy globals. Реализация остаётся внутри SV.

## Все 41 типа

В колонке «Ответ» слово «нет» означает отсутствие автоматического wire-ответа,
а не отсутствие проверки границ. Этапы обозначают ответственность capability
families; новая packet allocation этим сопоставлением не вводится.

| ID / packet | Выбранная временная реализация | Ответ и важные ограничения | Полный consumer |
|---|---|---|---|
|48 SPELL_INFO|Точный приём существующим фреймером, без применения metadata|Нет; spell/mimic actions и command-confirmation остаются недоступны|C024|
|49 FLOOR|Прочитать значение и не применять, как текущий legacy|Нет; это не разрешение pickup|C021; interactions C020/C022|
|50 SPECIAL_OTHER|Открыть временную document surface с сообщением о недоступности|Только пользовательское закрытие: version-aware SPECIAL_LINE64 с SPECIAL_FILE_NONE0|C031|
|51 STORE (заменено в C027)|Прочитать bounded stock frame без модели товаров|Нет; покупка/продажа/выбор товара недоступны|C027|
|52 STORE_INFO (заменено в C027)|Сохранить минимальное состояние магазина и показать название/владельца во временной surface|Выход только пользователем: один STORE_LEAVE108 для актуального occurrence|C027|
|53 TARGET_INFO|Передать полученный текст в поток сообщений|Нет; полноценный targeting state/actions не реализованы|C018|
|54 SOUND|Точный version-aware приём без воспроизведения|Нет; sound/spatial effects остаются за audio owner|C055|
|55 MINI_MAP|Прочитать отдельные 80-column rows по negotiated glyph width/graphics/RLE; сообщить о недоступном overview|Нет; y=-1 завершает burst; обычная world map не меняется|C015|
|56 PICKUP_CHECK|Прочитать строку и пропустить пакет|Игровой ввод сохраняется, исходящего ответа нет|[Исключено из SV](../c022/questions.md#подтверждение-подбора-на-сервере)|
|60 DIRECTION|Показать временное cancel-only взаимодействие|Пользовательская отмена без выдуманного direction reply|C019|
|61 ITEM|Показать временное cancel-only взаимодействие|Отмена без wire по baseline; не отправлять отрицательный/случайный slot|C021|
|62 SELL (заменено в C027)|Показать предложение как временно недоступную торговую операцию с отменой|Отказ не посылает STORE_CONFIRM; отдельный выход из магазина только пользователем через108|C027|
|64 SPECIAL_LINE|Прочитать version-aware bounded строку документа и не применять содержимое|Нет; навигация не отправляется автоматически, close задаётся document surface|C031|
|79 SPELL|Показать временное cancel-only взаимодействие с сохранением данных запроса|Отмена без wire по baseline; spell/book model и выполнение недоступны|C024/C025|
|108 STORE_LEAVE (заменено в C027)|Закрыть локальное состояние магазина и pending offer по серверному событию|Нет echo; не путать с исходящим пользовательским108|C027|
|134 MINI_MAP_POS|Прочитать version-aware cursor/offset/glyph и временно не применять|Нет; не отправлять выбор сектора или движение|C015|
|145 ITEM_NEWEST|Прочитать version-aware slot/index без inventory model|Нет; значение-1 не становится ACK и не даёт полноценный newest fallback|C021|
|157 CHARDUMP|Показать честное сообщение, что запрошенный экспорт пока недоступен и файл не сохранён|Нет; не создавать фиктивный dump/screenshot и не сообщать успех|C029|
|158 BACT (заменено в C027)|Прочитать version-aware список доступных store actions без их активации|Нет; service/purchase actions недоступны|C027; services C036|
|161 BEEP|Принимается как paging event с учётом allow_paging. Лента и история сообщений не обновляются|Нет; звуковой сигнал ожидает live audio consumer|C050; options C045/C049|
|165 PARTY_STATS|Прочитать fixed fields и bounded имя без хранения party statistics|Нет; текущий локальный sender не найден, формат подтверждён legacy|C043|
|175 INVEN_WIDE|Подключить существующий точный фреймер; временно не применять предмет|Нет; inventory actions и автоматические INS rules не включаются|C021|
|179 ACCOUNT_INFO|Сохранить полученные flags как session-derived данные|Нет; управление аккаунтом/полная surface не реализованы|C038|
|181 STORE_WIDE (заменено в C027)|Прочитать extended stock frame без модели товаров|Нет; расширенные поля не включают торговлю|C027|
|185 REQUEST_AMT|Показать bounded числовой ввод; проверить допустимый диапазон|Явная отправка AMT с исходным ID и выбранным числом; Escape оставляет запрос pending, число0 не подставляется|C017|
|186 REQUEST_STR|Показать bounded текстовый ввод и предусмотренную отмену|STR с исходным ID; строка до 79 wire bytes; пользовательская отмена посылает baseline ESC-string|C017|
|187 REQUEST_CFR|Показать явные варианты подтверждения/отказа|CFR с исходным ID и выбраннымY/N; Escape не подтверждает defaultYES|C017|
|189 STORE_SPECIAL_STR|Прочитать bounded store text без terminal/raster UI|Нет; временная store surface сохраняет возможность явного выхода|C034/C035|
|190 STORE_SPECIAL_CHAR|Прочитать store visual cell без применения|Нет; не менять обычную карту|C034/C035|
|191 STORE_SPECIAL_CLR|Прочитать store clear fields без применения|Нет; force-clear не превращается в очистку world map|C034/C035|
|192 WARNING_BEEP|Смысловой видимый warning event|Нет; полная attention/audio политика остаётся позднему owner|C050; options C045/C049|
|196 GUIDE|Показать честное уведомление о недоступной requested guide surface|Нет; локальная guide invocation не требует server reply|C031|
|198 PLAYERLIST|Потоковый точный разбор mode/header и bounded name/info pairs с постоянной памятью, без хранения списка|Нет; подписка не включается; continuation payload никогда не трактуется как FILE/QUIT/packet ID|C030; option C046|
|200 MUSIC_VOL|Точный version-aware приём без музыки/изменения громкости|Нет; значения управления audio сохраняют wire framing, полноценный playback остаётся позднему owner|C055|
|201 WHATS_UNDER_YOUR_FEET|Передать описание полученного предмета в поток сообщений|Нет; без autopickup и item actions|C021; interactions C020/C022|
|206 SPECIAL_LINE_POS|Прочитать документную позицию без навигации|Нет; текущий документ закрывается отдельным пользовательским действием|C031|
|209 EQUIP_WIDE|Подключить существующий точный фреймер; временно не применять equipment|Нет; не создавать полноценную equipment model|C021|
|212 ITEM_NEWEST_2ND|Прочитать slot/index без newest/inventory model|Нет; second-newest fallback пока отсутствует|C021|
|217 STORE_SPECIAL_ANIM|Прочитать параметры store/casino animation без воспроизведения|Нет; никакого автоматического wager/action/leave|C034/C035|
|218 REQUEST_NUM|Показать bounded числовой ввод с initial/min/max|NUM с исходным ID и явно выбранным числом; Escape оставляет pending, safe cancel number не выдумывается|C017|
|219 MACRO_FAILURE|Зафиксировать semantic macro-failure; отменять только действительно принадлежащую macro runtime continuation|Нет; текущий multi-byte macro runtime отсутствует, чужие server requests/quantity/physical input не очищаются|C053|

## Существенные детали реализации

PLAYERLIST mode1 может превышать 1024 bytes live buffer и 128 KiB prefix budget.
Потребляются законченный header и полные пары с bounded strings; partial pair
ожидает продолжения без изменения presentation state. До empty-name terminator
protocol/app сообщают `at_packet_boundary=false`. Preparation сохраняет
packet-active и не перехватывает payload как FILE/QUIT/RELOGIN; handoff/reset
соблюдают ту же границу. Неограниченный список в памяти не накапливается.

При позднем STORE_LEAVE сервер может переместить персонажа или удержать
ставку. В C014 исходящий 108 допускался только по явной команде. С C027
[по решению пользователя](../c027/questions.md#leave) при завершении активного
посещения обычного магазина отправляется один 108, в том числе при принудительном
выходе. Повторный 108 без посещения игнорируется. Отказ от цены остаётся
локальным. Принятие или `no_verify_sell` отправляют один STORE_CONFIRM (109).

Числовые AMT/NUM не имеют универсального безопасного значения отмены. Их Escape
не должен скрывать незавершённый server request или отвечать 0. Server ABORT может
завершить pending request; новый request/abort не должен навсегда застрять за
apply-backpressure. CFR требует явногоY/N; STR имеет отдельную baseline отмену.
ITEM/SPELL/DIRECTION/PICKUP временно допускают только пользовательскую отмену,
без изменения состояния игры выдуманными ответами.

Код обработки разделён между SV-local
[passive decoder](../../../src/client/sv/protocol/temporary-passive.c),
[collections decoder](../../../src/client/sv/protocol/temporary-collections.c),
[request decoder/replies](../../../src/client/sv/protocol/server-request.c),
session/app owners и существующими native input/UI consumers. Точное framing
остаётся в protocol; shared semantic temporary state — в
[temporary.h](../../../src/client/sv/session/temporary.h).

## Проверка и границы результата

Текущая Linux сборка `tomenet-sv`, `sv-map-ingress-check` и
`sv-first-session-check` завершилась с exit0. Unified map-ingress core прошёл
невидимо: все 41 типа, partial/full/following-packet границы, реальные явные
replies, cancel/backpressure/stale generation/sequence/abort, stream больше 1024,
и focus при вложенных document/SELL/quantity interactions. Повтор исходного175
теперь даёт supported1/WAITING на неполном пакете вместо SV_UNSUPPORTED;
production predicate comparison показывает ноль prefix/live gaps.

Существующий focused `c011-controls` также прошёл с exit0:
[лог](../../../.scratch/sv-eu-login-consumer-2026-11-20/implementation/first-session.log),
[metadata](../../../.scratch/sv-eu-iddc-2026-11-20/fix/all41-core.json).
[Настоящий isolated local run a05](../../../.scratch/sv-eu-iddc-2026-11-20/a05/command.json)
на сервере 4.9.3 прошёл wholeowner create Draconian → world около 2с/129frames →
quit → select saved Draconian → world около 2с/127frames → quit. Client exit0,
sourceChangedDuringRun=[], внешняя сеть недоступна, диагностическая подмена
SV_PROBE_NEUTRAL_RACE выключена. Все автоматические SDL запуски выполнены
невидимо по [инструкции](../../../tests/README.sv.md).

Подробные команды/результаты и ограничения — в
[отчёте реализации](../../../.scratch/sv-eu-login-consumer-2026-11-20/implementation/report.md)
и [evidence C014](../../sv-c014-evidence.md). Core-проверка всех 41 типов не означает,
что на настоящем сервере были вызваны все соответствующие игровые сценарии. Локальный a05
проверяет обычный wholeowner Draconian flow на текущем коде; EU4.9.4 после этой
реализации не перепроверен, его повторный вход остаётся пользовательским.
Полная работа inventory, skills, stores, requests, maps, documents, alerts,
exports и macros принимается в своих этапах.
