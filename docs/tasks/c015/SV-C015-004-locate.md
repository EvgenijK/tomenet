# SV-C015-004 — соседние panels и возврат к игроку

Статус: **accepted — Linux core/native в проверенных границах**, 2026-11-23.
Labels: enhancement

Владеет `capability.map.locate`, `capability.map.close-locate`
и result/lifecycle/allocation-checks обоих outcomes.
Зависимости: принятые C013/C014; общий input context seam с 002; native — 005.

## Работа и готовность

1. Entry: normal `L`, roguelike Ctrl-W, semantic locate action → LOCATE5.
   Directions проходят baseline keymap_dirs и отправляют LOCATE direction.
   Сервер меняет panel и присылает main-map updates: не заменять flow локальной
   панорамой HTML fixture и не отправлять WALK/RUN/обычное movement.
2. Locate отображает настоящие C013 map updates; panel status приходит через
   PKT_MESSAGE, структурированного locate reply нет. Определить явный bounded
   seam отображения доступного status без присвоения C015 всего message scope
   C016 и без парсинга свободного текста в выдуманную авторитетную геометрию.
3. Esc/Space/normal `L`/roguelike `W`: однократно LOCATE0, восстановить прежний
   input policy и показать серверный player-centred viewport. На disconnected
   transport не пытаться отправить exit в новую session. Не ждать обязательного
   ACK/новой карты: при unchanged panel LOCATE0
   законно не даёт redraw. Уже valid map сохраняется, дальнейшие server updates
   применяются C013; local recenter не подменяет сервер. Redraw не повторяет send.
4. Блокировать случайные игровые команды во время locate; обслуживать сеть/UI
   неблокирующим образом. Nested chat/capture возвращают тот же context;
   resize/focus не завершает/не перезапускает flow; close/relog отменяет ownership.
   Server request/pause временно владеет input поверх сохранённого locate;
   reply/abort возобновляет только актуальный parent без LOCATE0 или replay ввода.
5. При разрешённом переходе в overview/другую primary сначала выполнить
   единый semantic exit: once-only LOCATE0 на живом transport перед следующим
   MAP/entry в ordered output, с сохранением continuation при backpressure.
   Запрещённый policy open явно отклоняется без hide/смены owner. Повторный
   entry не создаёт второй flow; renderer hide и request/pause suspend сами
   по себе не являются exit. См. [transition policy](source-contract.md).

Минимальная проверка production input→LOCATE bytes→C013 model: 5/directions/0,
both keysets, без движения персонажа, cancel/retry/resize и disconnect/stale;
no-panel-change без обязательной map reply и переход в overview входят в тот же
сценарий order/once-only, без отдельной suite.
Не создавать второй map decoder или renderer ради теста.

[Source contract](source-contract.md), [coverage](coverage.json).

## Обязательная сверка с макетом

[Visual acceptance C015](visual-acceptance.md) обязательна для locate и close-locate:
actual main-map viewport, frame/title/server status/help, input/focus и видимое
возвращение к игроку после LOCATE0. Использовать тот же consumer005; сравнивать
browser/native wide/small, проверять resize и снятие режима в общей lifecycle
sequence. Fixture camera/номера panels не подменяют server evidence. Без сверки
и closure findings оба native outcomes остаются visual pending.

## Результат реализации — 2026-11-20

Production путь реализован. Core и actual native host проверки, обязательные
browser/native wide/small pairs, hashes и независимые reviews собраны в
[evidence C015](../../sv-c015-evidence.md). Software и OpenGL проверены невидимо
на Linux/Xvfb; canonical registration и пользовательская приёмка не выполнены.
Поздние C028/C061/C052–C054 consumers имеют явный pending scope в evidence;
их отсутствие не выдаётся за полный PASS всех21 obligations.

2026-11-23 — [принято пользователем в составе C015](../../sv-stage-c015-acceptance.md).
Исторические pending формулировки выше относятся к моменту соответствующих проверок;
точные поздние consumers и ограничения сохраняются согласно решению о приёмке.
