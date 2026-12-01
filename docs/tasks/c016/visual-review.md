# C016 — сверка оформления историй с макетом

Статус: исправления реализованы; опубликованный browser reference и final native screenshots лично сопоставлены для четырёх режимов/правой панели, Linux checks PASS; пользовательская приёмка отдельно, 2026-11-30.

По поручению пользователя агент сравнил текущую native историю с актуальными
исходниками UX prototype и лично просмотрел финальные native кадры. Основная
проблема: история получила оформление общей фактурной HUD-панели, тогда как
макет задаёт отдельное полупрозрачное окно с шапкой, областью чтения и нижней
полосой. Функциональные проверки C016 этого соответствия не доказывают.
Исправления запланированы в [011](SV-C016-011-history-window-appearance.md) и
[012](SV-C016-012-history-reading-presentation.md), на момент исходной сверки реализация не была начата; итог исправлений ниже.

## Источники и пределы сравнения

Актуальный prototype: `/home/svechnik/Projects/github_site/tomenet_interface/`:
`index.html:630–650`, `css/messages.css:69–238`, применимые foundation/theme и
`js/features/messages.js`. Git HEAD: `1bb2d5d45b9001bf2a6f2084f78184c29a73fca7`;
каталог содержит untracked/working-tree файлы, поэтому HEAD не заменяет hashes.
SHA256 `css/messages.css`:
`07d79eaba9770678f874de64a23baa0707a51c003a120b1523f5949c1077342f`.
Полный [snapshot использованных источников](../../../.scratch/sv-c016-history-visual/source.json).

Native: production `src/client/sv/ui/messages.c`, прежде всего `draw_history`,
`button`, `glyph_line` и `sv_messages_ui_event`; фактура — `sv_hud_surface` в
`src/client/sv/ui/hud.c`. Лично просмотрены:

| Кадр | Наблюдаемое состояние |
|---|---|
| [r10 all history](../../../.scratch/sv-c016-history-visual/native/r10-all-history.png) | Ctrl+P, короткая история, 1024×768 |
| [r10 chat+important](../../../.scratch/sv-c016-implementation/real-server/r10/captures/chat-important-history.png) | Ctrl+O, независимый source, 1024×768 |
| [r9 Find result](../../../.scratch/sv-c016-implementation/real-server/r9/captures/find-result.png) | подсвеченный результат поиска, 1024×768 |
| [r9 encoded query](../../../.scratch/sv-c016-implementation/real-server/r9/captures/encoded-query.png) | поле Find, 1024×768 |
| [r9 regex query](../../../.scratch/sv-c016-history-visual/native/r9-regex-query.png) | поле Regex, 1024×768 |
| [r9 invalid regex](../../../.scratch/sv-c016-history-visual/native/r9-invalid-regex.png) | сообщение/статус ошибки без смены окна |
| [r10 resize](../../../.scratch/sv-c016-implementation/real-server/r10/captures/history-resized.png) | то же окно после resize1100×800 |
| [r10 overview parent](../../../.scratch/sv-c016-history-visual/native/r10-history-over-map.png) | история поверх живого overview parent, 1100×800 |

PNG в `.scratch/sv-c016-history-visual/native/` — только lossless конверсия
исходных BMP из final r9/r10, без изменения размеров/содержания. Lineage,
binary/object/source hashes и Xvfb/actual local-server provenance — в
[основном evidence](../../sv-c016-evidence.md) и command.json этих runs.
Это сохранённые кадры, не новый запуск текущего desktop клиента. Проверки не
перезапускались; автоматический стенд и экран пользователя не затрагивались.

**Ограничение:** свежий browser frame истории получить не удалось: browser
security policy отклонила локальный `file://` URL и запретила обход. Обходов
через HTTP/иной browser не предпринималось. Существующие C014
[wide](../../../.scratch/sv-c014-hud-prototype/wide.png)/
[small](../../../.scratch/sv-c014-hud-prototype/small.png) просмотрены, но история
на них закрыта. Сохранённые 12 sibling `.playwright-cli/*.png` показывают
creation, не историю. Поэтому ниже **native-viewed + source-confirmed**, а не
заявление о лично просмотренной актуальной browser/native паре. Точный
композитный цвет, font metrics и итоговый browser fitting остаются pending.

## Несоответствия

Все P2 — обычные визуальные исправления. В колонке evidence указана граница:
N — наблюдено в native кадре; S — ожидаемое установлено по HTML/CSS/JS,
актуального browser кадра нет.

| ID | Ожидаемое по макету | Фактически в native | Evidence / план |
|---|---|---|---|
| V01 | `.message-history-window`: max1180×760, обычный viewport inset48; узкие/низкие исключения в media queries | `draw_history`: max980×680, minimum inset10. На1024×768 окно980×680 в(22,44), на1100×800 —980×680 в(60,60) | N+S. При UI100%/DPR1 source-derived counterpart:928×672 в(48,48) и1004×704 в(48,48). Это расчёт CSS, не DOM measurement. 011 |
| V02 | Overlay `rgba(0,2,1,.24)`, отдельные полупрозрачные материалы окна/head/body/footer, тонкая золотая рамка/inset и наружная тень | Полноэкранный black alpha135/255; окно полностью непрозрачное (`forged_texture` alpha255), полосы металла и световые пятна HUD; общий material на всю высоту | N+S, самые заметные полосы/фактура видны на всех кадрах. Blur/saturation браузера отдельно pending; не требовать новый GPU renderer ради этой детали. 011 |
| V03 | `.message-history-head` высотой38: title слева, отдельная центральная source-зона с active underline, встроенная справа×38×37 и нижний разделитель | Title `MESSAGE HISTORY - ...` просто поверх общей фактуры; source-зоны/разделителя нет; небольшая отдельная прямоугольная `X`30×27 с отступами | N+S. Оформление header/close —011; labels и поведение двух sources адаптировать к решениям пользователя, см. ниже |
| V04 | `.message-history-feed`: padding12/16/18, обычный поток сверху; короткий список начинается под шапкой, длинный открывается на хвосте через scroll | Короткая история всегда прижата к нижней границе: `area.y+area.h-(i+1)*lineHeight`. Большая пустая область сверху видна на All и Ctrl+O | N+S. 012: изменить только размещение строк, сохранив chronological order, anchors, retention и baseline navigation |
| V05 | `overflow-y:auto`, тонкий видимый scrollbar с цветами `#6d582e/#050705`; позиция чтения видна рядом с текстом | Колесо/клавиши работают, scrollbar/track/thumb не рисуется; есть только `position/count offset` внизу | N+S. На коротком списке scrollbar в браузере может не понадобиться; отсутствие native реализации подтверждено source, вид длинной истории отдельно pending. 012 |
| V06 | `.message-history-new`: условная кнопка с числом новых сообщений, по центру снизу внутри body; JS скрывает её при count0 | Постоянная `LATEST` справа над footer; меняет текст на `N NEW MESSAGES`, но placement остаётся тем же и не скрывается при following | N+S. Кадры подтверждают только count0/LATEST; arriving-while-scrolled frame пока не просмотрен. 012 |
| V07 | Выделенная нижняя полоса с верхним разделителем и компактным inline input | Две неотделённые полосы: Find/Mark/Regex/Latest, ниже либо техническая справка, либо широкая рамка query. Весь фон фактурный, footer визуально не отделён | N+S. Сам поиск — согласованное дополнение, не дефект; согласованной картинки именно search footer нет. 012 компонуется в стиле окна без изменения Find/Mark/regex semantics; материал/разделитель011 |

`V01` не означает растянуть native screenshot или механически умножить CSS
pixels на output pixels. Реализация должна использовать logical UI units и
effective UI scale; численный пример выше применим к UI100%/DPR1. Полный
desktop/DPI matrix этим планом не назначается.

## Что не считать дефектом или готовым решением

- Пользователь заменил prototype chat-only на **Ctrl+O: чат и важные**; Ctrl+P —
  все. Одной постоянной панели нужны **All / Chat / No chat**. Не добавлять
  Important-вкладку, chat-only/no-chat истории или несколько панелей.
- Header selector `ALL / CHAT + IMPORTANT` — предлагаемая адаптация внешнего
  вида двух source-кнопок макета. Клик по другой кнопке предлагается выполнять
  через существующее semantic open с обычным reset query/mark, без изменения
  режима панели. Это предложение плана, не ранее утверждённая user семантика;
  в011 выделена точка уточнения перед реализацией этой части. Ctrl+P/Ctrl+O
  внутри истории сохраняют baseline paging и не становятся переключателями.
- Native использует выбранный Text font CascadiaMono, CSS feed — `var(--book)`
  (Georgia/Times/serif), controls — `var(--terminal)`. Само различие шрифтовых
  профилей не является доказанным дефектом: CONTEXT требует выбранный Text font
  и независимость Map font. Не зашивать Georgia и не заменять encoded glyphs
  UTF-8/ASCII ради внешнего сходства. Сверить интервалы/иерархию при сопоставимых
  effective font/scale; недостающий glyph в выбранном font — отдельная граница.
- CSS переносит строки (`overflow-wrap:anywhere`), native recall сохраняет
  горизонтальный baseline offset. Без отдельного решения не переводить recall
  на произвольный reflow: это меняет line navigation/search projection.
  Цветовые роли, high bytes, bundling и целая подсвеченная строка определены
  behavior baseline, не демонстрационными HTML message classes.
- Поле отправки `Message:` в prototype отсутствует в текущем C016 по scope:
  actual editor/send/history — **C028**. Не рисовать ложное рабочее поле и не
  добавлять чат в011/012. Финальная визуальная интеграция composer остаётся C028.
- Settings для font size/opacity — C044; формы опций — C045/C047/C049. 011
  исправляет текущий material/default и использует existing effective inputs,
  не вводит отдельный config storage/Settings UI. Export/copy/capture остаются
  C029/C042/C061.

## Порядок и готовность

1. **011** — geometry/material/header/close, без изменения history core.
2. **012** — reading placement, scrollbar, unread presentation и интеграция
   существующего query в footer; после011 повторить адресную сверку.
3. Дополнить009/основной evidence лично просмотренной browser/native парой на
   final build, когда reference будет доступен разрешённым browser путём либо
   будет предоставлен актуальный rendered reference. Предварительный минимум:
   один wide и один small history frame, короткая/прокрученная история,
   existing query и unread state; совместить с существующим local-server
   сценарием, без новой suite и декартовой матрицы.

Работа по исправлениям готова в части подтверждённых материалов/геометрии и
чтения. Уточнение click source selector относится только к этой части011;
отсутствие browser frame ограничивает итоговую visual acceptance, но не мешает
подготовить и выполнять доказанные правки. Canonical9/28/statuses, прошлый core
PASS и пользовательская приёмка этим документом не меняются.

## Исправления и проверка — 2026-11-30

011/012 реализованы в `ui/messages.[ch]`; ниже проверка исправлений, исходная
таблица сохраняет наблюдения до них. Одна production сборка: actual-server
[r3 wide/software](../../../.scratch/sv-c016-visual-fixes/real-server/r3/command.json) и
[r4 small/OpenGL](../../../.scratch/sv-c016-visual-fixes/real-server/r4/command.json),
оба23 шага/exit0, `sourceChangedDuringRun=[]`, Xvfb/dummy audio, UI100%.
[Metadata и hashes](../../../.scratch/sv-c016-visual-fixes/verification.json).

| Finding | Исправлено и лично просмотрено в native |
|---|---|
| V01 | Отступ48, размеры928×672 на1024×768; responsive resize1004×704 на1100×800. [ALL small](../../../.scratch/sv-c016-visual-fixes/real-server/r4/captures/all-history.png), [resize wide](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/history-resized.png) |
| V02 | Убрана HUD фактура; отдельные полупрозрачные overlay/window/head/body/footer и рамки. Те же кадры; browser compositing/blur parity pending |
| V03 | Head38, title/текущий source с underline, встроенная close×. Source информационный, нового клика переключения нет |
| V04 | Короткий список начинается сверху под head, chronological order сохранён. [ALL small](../../../.scratch/sv-c016-visual-fixes/real-server/r4/captures/all-history.png) |
| V05 | Видимые track/thumb длинной истории; реальный drag меняет semantic position до42/count73. [thumb drag](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/long-history-thumb-drag.png) |
| V06 | Центрированный counted control при unread1; anchor41 сохранён при server arrival, click возвращает хвост/скрывает control. [unread](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/long-history-unread.png), [latest](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/long-history-latest.png) |
| V07 | Компактный footer38 с Find/Mark/Regex и inline query/status. [encoded query](../../../.scratch/sv-c016-visual-fixes/real-server/r4/captures/encoded-query.png), invalid regex/retained mark также прошли сценарий |

Длинная история получена60 реальными серверными8ball broadcasts и ещё одним
при прокрутке: штатный Lua chat_handler вызывается через console изолированного
fixture сервера; client ingress проверил `local=false`. Server source/scripts
не менялись, C028 send UI этим не проверяется. Сохранены61
[console command](../../../.scratch/sv-c016-visual-fixes/real-server/r3/captures/console-commands.txt)
и полный входящий wire trace. Ранние r1/r2 не PASS: ошибка ожидания формата
console reply в scratch observer и timeout обычных console сообщений в
TOMENET_WORLDS соответственно; исходные failed artifacts сохранены.

Scoped native исправления проверены, новых findings нет. Свежая browser/native
пара, итоговая визуальная пользовательская приёмка и canonical registration
остаются pending; недоступность reference не выдана за visual PASS. Шрифт,
encoded bytes, baseline colours/navigation/search, Ctrl+O source и независимость
одной панели сохранены. Область проверок не расширена отдельной suite.

## Четыре режима и правая панель — 2026-11-30

Последующее решение пользователя: все четыре режима в обоих заголовках, ЛКМ,
без отдельных хоткеев Chat/No chat; панель стилистически аналогична Character.
Ранее static source/ограниченный набор режимов являлись согласованной границей;
этим решением она заменена.

Теперь доступен **опубликованный**
[UX prototype](https://evgenijk.github.io/tomenet_interface/): он открыт через
обычный HTTPS browser URL из Git remote, без доступа/обхода запрета локального
file URL. Лично просмотрены и сохранены
[полный кадр1600×900](../../../.scratch/sv-c016-modes-panel/prototype-wide.jpg),
[окно истории](../../../.scratch/sv-c016-modes-panel/prototype-history.jpg),
[правая колонка](../../../.scratch/sv-c016-modes-panel/prototype-right-panel.jpg).
Browser-derived [geometry/material](../../../.scratch/sv-c016-modes-panel/prototype-geometry.json)
подтверждают одинаковые widget border/background и head30 у Messages/Character.
Локальные `right-panel.css` описывают те же роли. Не заявляется идентичность
каждого байта deployed и local revision; reference — именно сохранённый HTTPS кадр.

### Визуальный результат

[Макет / клиент до / клиент после](../../../.scratch/sv-c016-modes-panel/comparison.png)
— снимки при1600×900, показаны crops правой колонки, без масштабирования.
В исходном клиенте Messages имел яркую общую forged surface, крупный заголовок
без разделителя и три большие кнопки, текст прижимался вниз. Character уже
использовал inset widget с тёмной шапкой30. В final Messages переиспользует
тот же production material/border, имеет шапку30 и компактные active controls,
тёмный feed body, padding10/9 и выбранный Text font размера12; короткий список
начинается сверху. Полнота кодировок/цветов сохраняется через glyph raster path.

Высота Messages/набор остальных виджетов и ширина колонки остаются текущим
layout SV; в макете дополнительно видны Inventory/Bags, в SV здесь пока два
виджета. Это сравнение стиля, не перенос поздних виджетов или demo данных.
Разные шрифты/игровые данные не трактуются как pixel oracle.

В [final окне1024×768](../../../.scratch/sv-c016-modes-panel/server/r2/captures/history-minimum-size.png)
все четыре кнопки видны, активная подчёркнута. ЛКМ переключает источники
ALL/CHAT/NO_CHAT/IMPORTANT; обычный source switch сбрасывает query/mark/draft
и показывает tail, повторный клик по выбранной кнопке сохраняет view.
Режим панели независим; её title открывает выбранный источник, горячие клавиши
Ctrl+P/Ctrl+O независимо открывают ALL/IMPORTANT.

### Проверка

- Existing production-core case минимально дополнен CHAT/NO_CHAT open/count/
  search и invalid-kind guard: RED до изменения ограничителя `sv_recall_open`,
  [ASan/UBSan/LeakSanitizer GREEN](../../../.scratch/sv-c016-modes-panel/core-green.log)
  после. Retention/routing/bundling/search семантика старых источников не менялась.
- [Actual server wide/software](../../../.scratch/sv-c016-modes-panel/server/r2/command.json):
  23 шага/exit0; четыре ЛКМ режима панели/окна, поиск/Backspace в CHAT, regex в
  NO_CHAT, query switch/reset, title source, независимость/горячие клавиши и
  resize1600×900→1024×768. Лично просмотрены final panel/window/search кадры.
- [Existing full small/OpenGL scenario](../../../.scratch/sv-c016-modes-panel/full-server/r1/command.json):
  23 шага/exit0; invalid regex, encoded query, overview/game parent, resize,
  длинная история, scrollbar/drag и actual arrival/unread.

Оба final запуска — Xvfb/dummy audio,126 current production objects, без
изменений sources во время run. Сохранены
[before server snapshot](../../../.scratch/sv-c016-modes-panel/server/r1/command.json),
[metadata/hashes](../../../.scratch/sv-c016-modes-panel/verification.json) и
[graph update](../../../.scratch/sv-c016-modes-panel/graph-update.log).
Обычный Linux binary пересобран, desktop процесс не затронут. Новая suite,
Windows/desktop/DPI matrix, изменения legacy/server и canonical регистрации
не включались. Пользовательская приёмка остаётся отдельно.

### Character, клавиши и заголовок — 2026-11-30

Последующее уточнение пользователя реализовано в native UI:

- Постоянный Messages рисуется до затемнения Character; обработчик сообщений
  не получает события, пока Character открыт. Hover/cursor regions отключены.
  Клик по режиму/заголовку панели не меняет источник и не открывает историю.
- Ctrl+P выбирает All, Ctrl+O выбирает Chat + important также внутри истории.
  Смена источника закрывает query/draft и начинает новый просмотр; повторное
  нажатие текущего режима не сбрасывает просмотр. PgUp/PgDn остаются paging.
  Прежняя запись о native paging Ctrl+P/Ctrl+O выше заменена этим решением;
  legacy core клавиши не переписаны.
- Заголовок истории: MESSAGE HISTORY, tracking .09em, вкладки .08em,
  All подписан ALL MESSAGES, восстановлены header/selected-tab gradients,
  завершающий разделитель и ширины вкладок. Сохраняются четыре режима,
  выбранный Text font и существующие search/status controls.
- Агент сверил legacy h/H: c-cmd.c:2343–2347 циклически переключает три
  страницы вперёд. В SV h и Shift+h переключают видимые вкладки
  Profile → Skills → Resists → Profile через character_select с сохранением
  прокрутки. Ctrl/Alt/GUI+h не переключают. Это порядок новых вкладок:
  старые Abilities → Background → Equipment flags не совпадают с их размещением.

Проверки на production-пути, реальный изолированный локальный сервер, Xvfb,
dummy audio: `.scratch/sv-c016-modal-followup/server/r1` — RED клики за Character;
`r2` — RED Ctrl+O; `r3` — RED h. `r4` выполнил modal assertions, но скопированный
observer ошибочно ожидал старые 23 шага на выходе; сохранён exit2, исправлен
только terminal criterion observer. `r5` modal, `r6` hotkeys/query switch,
`r7` h/H cycle — exit0. Исходники не менялись во время запусков.
Существующий 23-step сценарий поиска/подсветки/encoded query/invalid regex/
resize/overview/scroll/unread прошёл в `full-server/r1` на small/OpenGL.
Новые постоянные suite/entry points не добавлены. Linux build PASS.

[Сравнение заголовков](../../../.scratch/sv-c016-modal-followup/headers-comparison.png)
— сверху опубликованный макет, ниже native до/после, 1600×900, без масштабирования
изображений. [Character после исправления](../../../.scratch/sv-c016-modal-followup/character-after.png).
Макет получен через браузер с https://evgenijk.github.io/tomenet_interface/;
не утверждается совпадение deployed/local revision. В макете две вкладки,
в native четыре по решению пользователя. Search footer сохраняет текущий scope,
chat composer из макета остаётся в C028. Шрифт сообщений/игровые цвета
сохраняют production semantics; CSS blur и pixel-perfect совпадение не заявлены.

### Строка карты и заглушка Message — 2026-11-30

Строка над картой привязывалась к fitted map bounds: в воспроизведении 1600×900
`y=54`, тогда как полная область начинается на `y=6`. `native-map.c` теперь
передаёт в Messages исходную область HUD, отдельно от геометрии клеток.
Полоса занимает её верхние 32 logical UI units, текст 12pt центрирован по высоте,
padding 12, фон rgba(4,7,6,.72) и нижняя линия по макету. Позиция и ширина
не зависят от letterboxing/map fit; игровые viewport/cell geometry не меняются.
Пустая полоса сохраняет место последнего сообщения; overview/locate/history и
server-owned prompts её скрывают. Клики, движение и колесо над полосой не
передаются карте. Постоянная лента small layout сохраняется отдельно.

В нижней полосе истории размещены `Message:` (cyan 10pt), неактивное пустое
поле высотой 27 и подпись `Not available yet` 8pt. Размеры/цвет/отступы взяты
из браузерного макета; подсказка отправки заменена, поскольку это заглушка.
Find/Mark/Regex, query и постоянный статус находятся в отдельной полосе 38
выше; body уменьшен на эти 38. Клик по заглушке не включает редактирование.
Отправка и полноценное редактирование чата остаются C028.

Снимки опубликованного макета сделаны в браузере при 1600×900; совпадение
локального/deployed revision не заявлено. В `.scratch/sv-c016-composer-placement/`:
[нижняя полоса: макет/клиент](../../../.scratch/sv-c016-composer-placement/composer-comparison.png),
[строка карты: макет/до/после](../../../.scratch/sv-c016-composer-placement/map-comparison.png),
[полное окно истории](../../../.scratch/sv-c016-composer-placement/history-placeholder.png).

Linux build PASS. Невидимый actual-server/Xvfb production run `server/r2`:
RED `observed_map_area.y<=8`, фактическое `54`; `server/r3`: GREEN 7 шагов,
геометрия полосы, заглушка без focus, рабочий Find, resize 1024×768 и возврат.
`server/r1` — ошибка подготовки scratch observer (неиспользуемое поле), до
запуска клиента; сохранена как неуспешная попытка. Существующий 23-step сценарий
`full-server/r1` small/OpenGL PASS: query/invalid regex/encoded bytes, scrolling,
unread, resize, overview parent. Во время проверок исходники не менялись;
126 production objects соответствуют итоговым файлам сборки. Новых постоянных
тестовых suite не добавлено; metadata — `verification.json` рядом со снимками.
