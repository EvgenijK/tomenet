# C021 — сверка с behavior baseline

[Распределение 23 возможностей](coverage.json) ·
[Сверка предметного домена](../../capabilities/item-reconciliation.md) ·
[Состояние сессии и взаимодействия](../../adr/0001-separate-session-interactions-and-ui.md)

Модель сессии принимает полные version-aware изменения в сетевом порядке.
Взаимодействие владеет выбором, проверкой актуальности, ответом и отменой.
UI читает данные модели и передаёт смысловой ввод. Применяются правила
[основного потока](../../adr/0002-main-thread-state-ownership.md),
[производных UI-кэшей](../../adr/0004-revision-based-ui-views.md),
[поколения сессии](../../adr/0005-session-scoped-work.md) и
[backpressure](../../adr/0006-errors-and-overload.md).
Реализация C021 размещается в SV с минимумом изменений в legacy и общих
файлах.

## Данные предметов и пол

| Тема | Legacy и сервер | Точка SV |
|---|---|---|
| Инвентарь | Wire `a..x` включая overflow. Обычные и wide форматы различаются отсутствующими полями, шириной и позицией полей. Например, у wide inventory девять xtra перед именем, у equipment они после имени. Сохранить исходное имя, цвет/надпись, семантику неизвестного `sval=255`, пустого `tval=0` и кодирования заряжаемости mage staff в весе. [`Receive_inven`](../../../src/client/nclient.c#L2317) · [`Receive_inven_wide`](../../../src/client/nclient.c#L2499) | Есть точные фреймеры и временный приём. [Startup ingress](../../../src/client/sv/protocol/startup-prefix.c#L83) · [Пассивный ingress](../../../src/client/sv/protocol/temporary-passive.c#L57) |
| Экипировка | Wire `a..n` → `INVEN_WIELD` 24–37. Обычные версии используют пороги `>4.5.2.0.0.0`, `>4.4.5.10.0.0`, `>4.4.4.2.0.0`. У отсутствующих флагов старых форм явные defaults. Пустая позиция может отображаться как nothing или unavailable. [`Receive_equip`](../../../src/client/nclient.c#L2649) · [`Receive_equip_wide`](../../../src/client/nclient.c#L2730) · [Слоты](../../../src/common/defines-player.h#L11) | Тот же version-aware ingress, затем модель предметов и список 005. |
| Сумка | Входящий opcode `SI_MOVE` несёт `SUBINVEN`. Ёмкость `bpval`, wire ID `(container+1)*SUBINVEN_INVEN_MUL+slot`, множитель 100. Серверный gate от 4.7.4.5.0.0 и build `ENABLE_SUBINVEN`. Перестановка может прислать содержимое раньше обновления внешнего слота. [`Receive_subinven`](../../../src/client/nclient.c#L2411) · [`Send_subinven`](../../../src/server/nserver.c#L6976) · [Отправка содержимого](../../../src/server/object1.c#L7309) · [Перестановка](../../../src/server/object2.c#L12239) | [Фреймер](../../../src/client/sv/protocol/startup-prefix.c#L132), затем модель с проверкой полного жизненного цикла контейнера. |
| Ревизия | `INVENTORY_REV` передаёт и подтверждает ту же i32 ревизию. ACK удаляет старую серверную историю перестановок. `replay_inven_changes` не переигрывает ссылки на слоты сумок. [Клиент](../../../src/client/nclient.c#L6619) · [Сервер](../../../src/server/nserver.c#L15979) · [История](../../../src/server/object2.c#L13615) | [Атомарный ACK](../../../src/client/sv/protocol/protocol.c#L650) и [проверка backpressure](../../../tests/sv/map-ingress.c#L404) уже есть. |
| Пол | `FLOOR` содержит byte tval, который игнорирует legacy. `WHATS_UNDER_YOUR_FEET` несёт три флага и имя, `%s` для старых версий, `%I` от 4.7.4.1.0.0. Сообщение сохраняет смысл see/feel, pile и crossmode. Последнее описание и raw tval имеют разные жизненные циклы. [`Receive_floor`](../../../src/client/nclient.c#L5943) · [`Receive_whats_under_you_feet`](../../../src/client/nclient.c#L7477) · [Формат текста](../../../src/client/c-xtra1.c#L1590) · [Порядок после подбора](../../../src/server/cmd1.c#L1776) | [Временное сообщение](../../../src/client/sv/protocol/temporary-passive.c#L66). Применение данных и сохранение фактических признаков относятся к 001. |

## Автонадписи

Legacy применяет правила ранее выбранного INS через
`apply_auto_inscriptions_aux(slot, -1, FALSE)` из `Receive_apply_auto_insc`.
Сервер шлёт обновления предметов, затем REV при применимости, затем
отдельный запрос для нужных слотов. Вызов внутри `Receive_inventory_revision`
выключен. При срабатывании правила исходящий запрос — `INSCRIBE` или
`UNINSCRIBE`. Одноимённый исходящий `AUTOINSCRIBE` принадлежит ручному
действию. Старому клиенту сервер не посылает кодированное ID сумки в
однобайтовой форме.
[`Receive_apply_auto_insc`](../../../src/client/nclient.c#L2302) ·
[Сопоставление правил](../../../src/client/nclient.c#L6818) ·
[Последовательность сервера](../../../src/server/object1.c#L7238) ·
[Версии запроса](../../../src/server/nserver.c#L11360)

SV загружает выбранный файл из shared U/user через C011. Иерархия первого
пригодного файла — персонаж, класс, черта, раса, global. Использовать
загруженные правила в той же сессии, включая старые форматы и порядок правил.
[`SvStartupIns`](../../../src/client/sv/settings/startup-ins.h#L1) ·
[Загрузка после identity](../../../src/client/sv/login/preparation.c#L431) ·
[Граница C011](../c011/source-contract.md#L52)

## Селектор и newest

- `c_get_item` учитывает tval/tester, вес и число единиц, наличие заряда,
  маску источников и предпочтения владельца. Теги и имена имеют собственные
  обход и приоритеты, в том числе глобальный поиск мимо активной сумки.
  `*`, `?`, Space показывают/скрывают список, `/` переключает допустимые
  inventory/equipment, `!` входит в разрешённую сумку. Сохранить поведение
  действующих modes и восстановление источника при выходе из её списка.
  [Tester](../../../src/client/c-inven.c#L48) ·
  [Теги](../../../src/client/c-inven.c#L404) ·
  [Поиск имени](../../../src/client/c-inven.c#L503) ·
  [Показ списка и источники](../../../src/client/c-inven.c#L1644)
- Enter — единственный допустимый предмет в текущем источнике. `+`
  применяет проверку newest и правила пересчёта для открытой сумки.
  `USE_FLOOR` выключен, `-` выдаёт отдельный `SPECIAL_REQ`-результат,
  верхний регистр означает отдельное подтверждение или код `CAPS_ALT`.
  Отказ, специальный результат и подтверждённый слот передаются
  владельцу раздельно. Safe macro очищает ввод с учётом tag/name и хвоста,
  по правилам `abort_prompt` и `command_gap`.
  [Отключённый Floor](../../../src/client/c-inven.c#L1138) ·
  [Enter и специальные ветки](../../../src/client/c-inven.c#L1856) ·
  [CAPS_ALT](../../../src/client/c-inven.c#L1953) ·
  [Очередь макросов](../../../src/client/c-util.c#L1152)
- У `ITEM_NEWEST` signed byte до 4.8.1.1.0.0 и i32 начиная с границы.
  Вторичный marker приходит отдельным i32, может стать эффективным newest
  при очистке первичного или при наличии одинакового tval. Сброс
  вторичного сам по себе не сбрасывает эффективный первичный. Проверять
  существование и идентичность слота после обновлений. `/new` локально
  назначает занятый слот рюкзака или экипировки. Сумки доступны при выборе,
  но назначить предмет из сумки нельзя.
  [Newest](../../../src/client/nclient.c#L7269) ·
  [`/new`](../../../src/client/c-cmd.c#L8325) ·
  [Текущий фреймер SV](../../../src/client/sv/protocol/temporary-passive.c#L67)

## Запрос сервера

`Receive_item` отложит полный пакет при занятом экране/верхней строке,
кроме активированного предмета в сумке. На старых версиях действует
`ITH_NONE`. Hint кодирует фильтр, ограничения источника и число единиц
веса, которое восстанавливается из одного байта (порог `ITH_MAX_WEIGHT`,
коррекция signed char, минимум 0,4 фунта). `Send_item` передаёт
`[PKT_ITEM, i16 slot]`. Отмена потребляет запрос локально. Escape
возвращает актуальному владельцу, generic `REQUEST_ABORT` применяется
к своему generic-взаимодействию. Для `ITH_RUNE_ENCHANT` в SV согласовано
ограничение надетой экипировкой для всех способов выбора. Попытка выбрать
другой источник оставляет запрос открытым без сетевого ответа.
[`Receive_item`](../../../src/client/nclient.c#L3831) ·
[`Send_item`](../../../src/client/nclient.c#L7847) ·
[Активация химии](../../../src/client/c-cmd.c#L2018) ·
[Текущий cancel-only SV](../../../src/client/sv/protocol/server-request.c#L40) ·
[Владелец generic abort](../../../src/client/sv/session/session.c#L567) ·
[Решение для rune enchant](questions.md#допустимые-источники-в-rune-enchant)

## Списки и прямая отправка в чат

Списки открываются через `cmd_inven`, `cmd_equip` и ветку контейнеров
`cmd_browse`/`cmd_subinven`. В живом списке литера слота и режим списка
имеют собственный смысл. Inventory/Equipment выходят на Escape и default
exit, включая корректную заглавную букву пустого слота. Bag остаётся
открытым после paste или неизвестной клавиши и закрывается по Escape.
У каждой ветки свой порядок восстановления input/list flags и очереди.
Поддерживаются возврат в игру, точка подключения магазина и read-only
финальный просмотр.
[Inventory](../../../src/client/c-cmd.c#L965) ·
[Bag](../../../src/client/c-cmd.c#L1119) ·
[Equipment](../../../src/client/c-cmd.c#L1297) ·
[Browse](../../../src/client/c-cmd.c#L8969) ·
[Магазин](../../../src/client/c-store.c#L981) ·
[Финальный просмотр](../../../src/client/c-util.c#L17927)

Paste отправляет `PKT_MESSAGE` (`%S`) по текущему global/party/level/guild
mode. Сохраняет отсечение по `MSG_LEN`, экранирование первого двоеточия
для общего чата, защиту лидирующего двоеточия в остальных режимах и
цветовой префикс предмета. При `SERVER_ITEM_PASTE_DIZ` и `SFLG1_SIPD`
добавляются `0xFA` и `tval,sval`. Альтернативная ветка
`CLIENT_ITEM_PASTE_DIZ` в текущем baseline выключена.
[`Send_paste_msg`](../../../src/client/c-util.c#L19862) ·
[Флаги сборки](../../../src/common/defines-features.h#L473) ·
[Прямая отправка из списка](../../../src/client/c-cmd.c#L1018)

## Серверные подробности предмета

Inspect/Examine запрашивают серверное описание. Сервер посылает байт
`PKT_SPECIAL_OTHER`; peruse открывается с типом `SPECIAL_FILE_OTHER`
и запрашивает страницу 0. Тип `SPECIAL_FILE_OBJECT` относится к отдельной
категории знаний. Некоторые серверные действия открывают `OTHER`
без клиентского Observe, например полная идентификация.
[`Receive_special_other`](../../../src/client/nclient.c#L4495) ·
[Серверный opcode](../../../src/server/nserver.c#L10869) ·
[Данные предмета](../../../src/server/object1.c#L6882) ·
[Полная идентификация](../../../src/server/spells2.c#L4495) ·
[Категория Object](../../../src/server/nserver.c#L14814)

- `SPECIAL_LINE` сохраняет title row `-1`, относительные строки с
  атрибутами, максимальное число строк и маркеры размера страницы.
  `SPECIAL_LINE_POS` обновляет i32 позицию. При успешном поиске сервер
  присылает позицию перед строками. Версия SV должна учитывать
  `>4.4.7.0.0.0` (i32 вместо i16 у legacy receiver) и дополнительную
  отправку строки поиска при `>4.7.4.5.0.0`. На стороне текущего сервера
  исходящая ветка для client `<=4.4.6.1.0.0` использует i32 и короткий
  `%s`. Эту границу проверять отдельно от ветки i16/`%I`.
  [Входящие строки](../../../src/client/nclient.c#L5801) ·
  [Позиция](../../../src/client/nclient.c#L5934) ·
  [Исходящий запрос страницы](../../../src/client/nclient.c#L7979) ·
  [Серверный фреймер](../../../src/server/nserver.c#L10633)
- Поиск `s`/`r`, повтор `d`/`D`, обратный поиск с байтом 251,
  regexp от 4.9.0.0.0.0 с добавлением 1 000 000 000 к позиции.
  Для редактора поиска сохранить исходные байты, лимит 60 и разные
  режимы после отмены. Escape/Ctrl+Q в документе шлёт
  `SPECIAL_FILE_NONE` и возвращает точному родителю. Guide остаётся
  на своём маршруте, ветка `?` для item details выключена в legacy.
  [Ввод peruse](../../../src/client/c-files.c#L1971) ·
  [Поиск](../../../src/client/c-files.c#L2080) ·
  [Закрытие и Guide](../../../src/client/c-files.c#L2225)
- В SV уже есть временное открытие и framing строк и позиции, а также
  версионная отправка `SPECIAL_FILE_NONE`. Использовать нейтральный
  reader для wire `OTHER`, сохраняя известного владельца по контексту.
  Тип события, подтверждённый контекст и поколение управляют lifecycle.
  [Текущий ingress](../../../src/client/sv/protocol/temporary-collections.c#L86) ·
  [Close encoder](../../../src/client/sv/protocol/server-request.c#L77)
