# SV-C015-005 — native ввод и presentation

Уточнение 2026-11-21: source audit SDL3 выявил пропуски, несмотря на scoped
Linux evidence 2026-11-20. Полная готовность native карты требует исправлений
[007](SV-C015-007-world-map-information.md),
[008](SV-C015-008-marker-effective-colours.md),
[009](SV-C015-009-native-map-input.md) и
[010](SV-C015-010-graphics-version-compatibility.md), включая их visual/input criteria.
См. [сравнение и распределение поздних consumers](parity-audit.md).

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: bug

Обеспечивает все C015 outcomes, отдельных owned IDs нет.
Зависимости: 001–004. Q1 решён пользователем 2026-11-20: Local / World
внутри Mini-map.

## Работа и готовность

1. Подключить C015 к existing C014 live owner. Сейчас native-run пропускает
   лишь pause/request/temporary/redraw, ordinary M/L не исполняются. Доставить
   map actions через production router/executor, включая local command_pending;
   не активировать весь будущий gameplay scope и не создать второй host.
2. Добавить explicit overview/selector/locate input contexts либо эквивалентный
   устойчивый semantic интерфейс. SDL adapter лишь переводит gestures, renderer
   читает read-only model/views. Повторные SDL события и output pressure
   сохраняют existing once-only input ownership. Local / World доступны мышью
   и клавиатурой; предусмотренные HTML hover/click selector, pointer close и
   Tab/focus используют те же semantic owners002/003/004. Hover не придумывает
   metadata, hit testing совпадает с logical geometry после resize, gestures
   закрытой surface не просачиваются в gameplay.
3. Overview primary surface следует HTML оболочке: карта в рабочей области,
   legend/status/help, readable player/selection marker, wide/small layout.
   Добавить согласованный выбор Local / World: Local → mode0 (обычная текущая
   область; на wilderness это world), World → mode1 (forced world).
   Переключение вызывает semantic action002; redraw не повторяет запрос.
   Реальные rows/glyphs остаются authoritative; demo64×64, шаг9, Bree3×3 и biome names не источник данных.
4. Locate остаётся на основной карте с frame/title/status/help по макету,
   но сервер управляет viewport. Не рисовать fixture-derived border/coordinates
   при отсутствии подтверждённых данных. Реальные loading/no-data/error состояния
   не подменять успешной картой; stale rows после close не открывают surface.
5. Сохранять resource/font/map scale и logical geometry текущего SV. Resize,
   focus и lifecycle проверять на том же production consumer без legacy Term.
6. Все переключения surface/context использовать через
   [semantic transition policy](source-contract.md): Local ↔ World, повторный
   entry и overview ↔ locate не создают второго flow. Locate exit отправляет
   LOCATE0 before MAP без ожидания обязательной map reply. Pause/server requests
   сохраняют existing priority; UI hide не является semantic cancellation.
   Отображаемые mode/loading/selection принадлежат принятому запросу, не старому
   burst; при output pressure UI остаётся связан с удержанным interaction.

[Visual criteria](visual-acceptance.md) задают адресную сверку, не новую полную
matrix. Runtime проверки автоматически только невидимо по tests/README.sv.md;
расширение набора проверок предварительно согласуется.

## Обязательная сверка с макетом

[Visual acceptance C015](visual-acceptance.md) — обязательное условие завершения
этой задачи и native частей002–004, а также видимых результатов001. Сохранить
реальные browser/native pairs, reference/settings/state mapping и final
source/build hashes. Исполнитель лично просматривает изображения; независимый
агент повторно просматривает финальные пары. Findings C015 исправляются здесь
или у semantic owner с повторной затронутой сверкой. Только пользователь может
согласовать отклонение от утверждённого UX; неподтверждённый перенос дефекта
не закрывает gate. Без этого005 остаётся visual pending,006 не заявляет готовность.

## Результат реализации — 2026-11-20

Production путь реализован. Core и actual native host проверки, обязательные
browser/native wide/small pairs, hashes и независимые reviews собраны в
[evidence C015](../../sv-c015-evidence.md). Software и OpenGL проверены невидимо
на Linux/Xvfb; canonical registration и пользовательская приёмка не выполнены.
Поздние C028/C061/C052–C054 consumers имеют явный pending scope в evidence;
их отсутствие не выдаётся за полный PASS всех21 obligations.

2026-11-21 —007–010 реализованы, проверены и прошли независимый image review.
[Follow-up evidence](../../sv-c015-followup-evidence.md) закрывает новые findings
в точном Linux scope; late consumers/canonical registration/user acceptance остаются отдельно.

## Comments

### Координаты hover, 2026-11-23

Пользователь заметил в Бри `Map cell 40, 32` при реальном секторе32,32.
Причина: hover status показывал wire cell indices с полями сетки, хотя
`Your Sector` и selector уже использовали world coordinates. World hover теперь
показывает `Sector` с тем же marker-relative transform, что selector003;
local floor сохраняет свои cell indices. При отсутствии coherent world
position/marker raw indices не подставляются вместо world coordinates.

На actual application host существующий sequence дополнен наведением на игрока,
соседа и после pan. Production screenshots до исправления дают неверные raw
indices, после —32,32 /33,33 /33,33; адресные RED/GREEN и прежние keyboard checks
PASS. Финальные кадры лично просмотрены; layout не менялся. Исправление не
меняет согласованный Q2b или deferred offscreen limitation SV-IMP-012.
[Команды, кадры и границы проверки](../../../.scratch/sv-c015-hover-sector-2026-11-23/report.md).
2026-11-23 пользователь подтвердил правильность координат hover. Исправление
координат принято; отдельно обнаружено выделение за границами карты. Общая
приёмка C015 остаётся pending.

### Границы pointer hover, 2026-11-23

Пользователь обнаружил outline/координаты за границами карты во всех направлениях,
включая положительные координаты. Hit testing ошибочно принимал весь wire reply
вместе с боковыми полями и рамкой. World pointer guard теперь ограничен областью
секторов bounded selector: x8..71, y1..receivedRows-2; применяется к hover и click.
Неизвестные/пустые сектора внутри карты сохраняют hover: glyph/colour не служат
признаком границы. Local floor и согласованный coordinate transform не менялись.

Существующий actual native sequence дополнен9 точками: оба боковых поля, все
четыре стороны рамки, первый/последний сектор и пустой внутренний сектор.
Screenshot RED→GREEN: в6 запрещённых точках исчезли и outline, и координаты;
3 допустимые точки сохраняют оба результата. Прежние coordinates/input cases
также PASS; финальные representative кадры лично просмотрены.
[Команды, кадры, hashes и границы проверки](../../../.scratch/sv-c015-hover-bounds-2026-11-23/report.md).
Сборка обновлена; пользовательский просмотр новой правки pending, это не приёмка
всего C015. Исправление пока отдельно от принятого coordinate commit `e42a07965`.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
