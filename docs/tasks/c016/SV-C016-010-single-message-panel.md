# SV-C016-010 — Одна постоянная панель с четырьмя режимами

Статус: accepted — пользователь принял текущий проверенный Linux scope, 2026-12-01.
Labels: enhancement, ready-for-agent

Основание: решение пользователя [Q1](questions.md), аудит плана2026-11-30.
Выделенная часть прежней008, без новых canonical IDs: native caller `read-live`.
Зависимости:001 retained sources/delivery,004 classification/options;
008 связывает эту панель с history entry. Общая готовность —009.

## Работа

1. В существующем single-window shell показать ровно одну постоянную панель
   сообщений с кнопками **All / Chat / No chat / Chat + important**. Состав каждого режима следует
   legacy `c-xtra1.c:fix_message` и `c-util.c:c_msg_print`, включая routing252.
   Не заменять эти источники классификацией demo текста и не создавать несколько
   панелей по образцу legacy терминалов. Четвёртая кнопка читает тот же IMPORTANT source, что и история Ctrl+O.
2. Все режимы читают retained semantic sources001; шесть live строк и pending64
   не являются полной историей панели. Выбор режима меняет только представление:
   не уничтожает occurrences, не подтверждает mandatory delivery и не повторяет
   notes/clone/lamp или local message effects. Постоянная панель и истории
   Ctrl+P/Ctrl+O имеют разные view state и независимые источники выбора.
3. Перенести текущий смысл prototype pinned feed: append у нижнего края
   продолжает показ новых сообщений; при чтении выше сохраняется позиция;
   переключение фильтра показывает конец выбранного источника. Не переносить
   независимые historyScroll/unread caches макета на четыре фильтра панели и не
   вводить новый формат persistence. Сохранение настроек — общий owner C044;
   отдельные настройки/редактор здесь не создаются.
4. Размещение, кнопки, scroll/hit testing и formatted rendering выполняются в
   визуальном языке макета; No chat — явно согласованное дополнение. Wide/small
   используют существующие роли layout и один message owner. Скрытие/перестройка
   панели не отменяет обработку сообщений и не запускает replay; small не
   создаёт вторую постоянную панель. Fonts/scales/geometry/effective message
   colours инвалидируют только производный render cache.
5. Оставить явный seam для entry историй008: переключение режима панели не
   меняет их sources (Ctrl+P — все, Ctrl+O — чат и важные). Native input панели
   не становится движением персонажа и не перехватывает активный request.
   Совместную проверку реальных histories/query выполнить в008/009, когда эти
   consumers появятся; они не являются обратной зависимостью готовности010.

## Готовность и минимальная Linux проверка

В production flow004 с native панелью показать различимые normal/chat/both/
important occurrences и последовательно выбрать три кнопки. Проверить состав,
tail/scroll, один resize/recreation и отсутствие повторных sink writes.
Использовать уже необходимые core cases и тот же native consumer; отдельной
suite, полной screenshot matrix или повторного C003 file suite нет.

Сравнить видимую панель с актуальным HTML и записать согласованный delta No chat;
истории и встроенный поиск принимает008 вместе с итоговой проверкой независимости
их источников от режима панели;010 не ждёт реализации005/006/008.
Linux обязателен, Windows deferred; SDL automation невидимо по tests/README.sv.md.
Расширение проверок согласуется по AGENTS. Результаты реализации и технических проверок — в Comments; пользовательская приёмка не выполнена.

## Comments

### Реализация постоянной панели — 2026-11-30

`ui/messages.[ch]` рисует единственную панель из retained ALL/CHAT/NO_CHAT
sources. Mode switch возвращает к концу выбранного source; scroll выше
сохраняет occurrence anchor при новых arrivals, eviction переводит к retained
записи. Режим панели независим от Ctrl+P/Ctrl+O и history/query state. Панель
не читает/ack delivery queue, не исполняет effects и не закрывает Character при
переключении режима. Wide использует свободную область справа над Character
widget; small — краткий band над картой с исключением его из map-fit area.
Скрытие/resize не меняют семантическую историю. Settings editor и новый формат
persistence не добавлялись.

Actual local-server software/wide [r2 log](../../../.scratch/sv-c016-implementation/real-server/r2/client-stdout.log)
показывает16 SDL steps/result0, включая три кнопки и независимые histories;
[панель](../../../.scratch/sv-c016-implementation/real-server/r2/captures/live-panel.png)
и resized history просмотрены. Финальный source после narrow colour mapping
fix проверен syntax-only с `-Wall -Wextra -Werror`; итоговые Linux build/runtime
результаты добавляет общий evidence. Это реализация native caller `read-live`,
не новый canonical outcome и не пользовательская приёмка.

## Итоговая интеграционная проверка — 2026-11-30

[Общий evidence C016](../../sv-c016-evidence.md): final actual local server
r9 small/OpenGL и r10 wide/software —16 steps, exit0, sourceChangedDuringRun=[];
production core с ASan/UBSan/LeakSanitizer PASS. Application/character #:
ровно по одному occurrence, clone flags off/on/off дают только среднюю запись;
непотреблённый executable action сохранён. Проверены history/query, filters,
resize и возврат к живому overview/gameplay parent. Поздние callers и границы
registry/пользовательской приёмки остаются явными в отчёте.

## Четыре режима и стиль Character — 2026-11-30

По последующему прямому решению пользователя добавлена кнопка Chat + important.
Все четыре режима переключаются ЛКМ. Новый `sv_hud_widget_surface` используется
и Character, и Messages: общие inset material и border; шапка30, компактные
mode controls и body padding/font соответствуют widget ролям опубликованного
макета. Короткий список начинается сверху, длинный сохраняет tail/scroll.
Glyph cache учитывает raster dimensions: panel12 и history14 используют
выбранный Text font и исходные encoded glyphs/colour roles.

[Личная визуальная сверка, screenshots и metadata](visual-review.md) фиксируют
макет/до/после. Layout ширин/высот правой колонки сохранён: SV пока содержит
два виджета, prototype также содержит Inventory/Bags. Их перенос не включён.

## Приёмка пользователя — 2026-12-01

Задача принята в составе C016: [решение](../../sv-stage-c016-acceptance.md).
Поздние consumers и canonical registration сохраняют отдельные границы.
Предыдущий статус перед приёмкой: implemented — native panel, Linux verification PASS; пользовательская приёмка отдельно, 2026-11-30.
