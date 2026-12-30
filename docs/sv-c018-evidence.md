# C018 — реализация и scoped Linux evidence

[Этап и задачи001–007 приняты пользователем2026-12-02](sv-stage-c018-acceptance.md).
Ручная проверка исправления создания персонажа подтверждена: «теперь успешно
зашёл новым персонажем сразу на сервер». Затем пользователь сообщил: «этап принимаю».

## Закрытие после создания персонажа — lifecycle fix 2026-12-02

После ручного повторения получен `manual-2026-12-02.log` в
`.scratch/sv-entry-bugs/`: сервер уже подтвердил персонажа Laonnor, но native
live loop ещё не запускался; приложение завершилось с кодом 1.

Причина: `run_contact()` выходил сразу при готовности session preparation.
Она может завершиться раньше, чем игрок подтвердит MOTD. При этом результат
login interaction ещё равен начальному failure (1), поэтому preparation не
передавалась игровому циклу и соединение закрывалось. Ранние runtime probes
подтверждали MOTD непосредственно при первом draw, скрывая эту последовательность.
Сообщение SDL про texture не было доказательством ошибки renderer: после
нормальных операций с необязательными texture в SDL мог оставаться старый error.

Минимальная production-правка в `src/client/sv/login/native-run.c`: выход из
contact loop при готовой preparation дополнительно требует успешного результата
login interaction. MOTD сохраняет своего владельца ввода до подтверждения.
Протокол, сервер и legacy не менялись; прежнее исправление первого Ctrl+Q сохранено.

Добавлен один focused core-сценарий через production endpoint/flow/native loop:

```bash
python3 tests/sv_first_session_checks.py --case c011-birth-motd
```

Он отправляет подтверждение MOTD после дополнительного identity-ready кадра.
Никакая отдельная реализация login behavior в тест не добавлена.

- RED на настоящем локальном сервере: `r21/helper-stderr.log`, задержка
  подтверждения MOTD 300 мс, `result=1 phase=7 live_frames=0`.
- Core RED с сохранённым production object до исправления:
  `core-motd-red/stderr.log`, `Birth MOTD handoff result=1 phase=7`.
- Core GREEN: `.scratch/sv-c011/c011-birth-motd/`,
  `Birth MOTD handoff result=0 phase=8`; исходная library не изменилась.
- Runtime GREEN `r22`: тот же серверный сценарий с задержкой MOTD, software/Xvfb,
  первый администратор и обычный аккаунт успешно входят в live loop.
- Runtime GREEN `r23`: установленный неизменённый серверный binary, отдельные
  save/profile и network namespace, собственный headless KWin/Wayland,
  OpenGL/fullscreen, задержка MOTD, затем 2,5 секунды в live loop. Оба клиента
  завершились штатно по Ctrl+Q, wrapper завершился 0. Поле `displayMode` в
  унаследованной metadata обвязки содержит внешний Xvfb; внутренние SDL drivers
  явно `wayland`, desktop Wayland socket не использовался.

Артефакты и commands: `.scratch/sv-entry-bugs/`. Проверено 126 актуальных
production objects, drift 0; `git diff --check` прошёл, graphify обновлён.
Полные исторические matrices не запускались. Опубликованный и внутренний
executable совпадают, SHA256:
`ff58c22a2e7f350dced278e75ea14048a496b3fe9a975a59e421943796031481`.

## Нижняя граница manual Look/Target: ложный timeout — 2026-12-01

Уточнение предыдущего исправления границ. Полная сетка 66×22/44 может включать
полученную от сервера пустую внешнюю строку: на южном краю города это невидимая
граница уровня, а не доступная для manual шага клетка. Production
`do_cmd_look` (`src/server/cmd3.c`) и `target_set` (`src/server/xtra2.c`)
молча возвращаются при `!in_bounds(y,x)` до отправки `TARGET_INFO`. Проверка
только прямоугольника viewport пропускала такой шаг; введённое ожидание ответа
затем сбрасывало manual readiness. При mouse navigation сообщение pointer
owner перекрывало более длинное уведомление шагового timeout. На экране
оставалось `Target response timed out.`, дальнейшие направления не уходили.

SV-local `target_cell_selectable` в `src/client/sv/app.c` исключает из native
выбора полностью полученные и визуально пустые внешние строки/столбцы. Keyboard
manual шаг, mouse hover/click и отложенный mouse goal используют одну проверку.
Если вся строка ещё неизвестна, её не отвергают; внутренние пустые клетки
также остаются доступны. Наличие любого foreground/terrain/solid/background
visual сохраняет доступность внешней полосы. Это политика визуального выбора,
не универсальная проверка игровых границ и не вывод о проходимости.
Размеры viewport остаются 66×22/44. Genuine timeout handling не изменялось;
исправление предотвращает отправку показанного недопустимого шага.
Server/legacy/shared sources не менялись.

Минимальная регрессия добавлена в существующий `tests/sv/target.inc` через
production SvApp/ingress: Look и Target, 22/44 строки, mouse goal до получения
пустой строки, hover/click после её получения, keyboard down, ожидание более
2 секунд без исходящего шага/notice, возврат вверх. Затем реальный тайл в
соседнем столбце последней строки доказывает, что строка не отрезана глобально.
Остальные существующие map-ingress/C018 сценарии также проходят.

Артефакты: `.scratch/sv-c018-lower-edge-stall/`:

- `core-red.log`: первоначальный production repro без ответа на down,
  `outgoing=0 notice=Target response timed out.` при следующем up, FAIL.
- `regression-red.log`: окончательный regression test, связанный с сохранённым
  `app-before.c`, FAIL на игнорировании пустой строки; исходник production не
  откатывался. Команды compile/link — `regression-red-command.json`.
- `core-green.log`, `build-green.log`: текущий production core PASS и Linux build.
- `r1`, `r2`: exploratory fixtures с обычным персонажем упирались в LOS,
  давали `Cannot select that cell.` и разрешали возврат; это другой случай,
  воспроизведением пользовательского timeout не считаются. Настройки имён DM
  в r2 сами по себе не назначают account admin.
- `r3`: точный красный actual-server repro. Helper не запускался, чтобы
  первый настоящий аккаунт получил штатные права admin. Production teleport
  в существующий наружный участок, ручной Look до y42, попытка y43: сервер
  оставил world y64 без ответа на недопустимый шаг; через timeout cursor
  не двигался вверх, исходный пользовательский текст воспроизведён. Observer
  до корректировки fixture сохранён в `actual-client-r3.c`, `build-r3.json`.
- `r4`: проверка остановлена устаревшим assertion самой scratch-обвязки,
  требовавшим preview для каждого mouse motion, включая теперь игнорируемую
  пустую строку. Не считается продуктовым PASS или продуктовой регрессией.
- `r5` mouse, `r6` keyboard: актуальные production objects, настоящий admin
  через штатный first-account flow, реальное достижение y42, попытка y43,
  ожидание 3 секунд, `notice` пустой, up переводит в y41. Client exit 0,
  126 production objects, source/object drift 0. `verification.json` — PASS.
  SDL input, Xvfb, dummy audio, отдельные network namespaces/loopback,
  production server sources неизменны. Standalone-сценарии завершают свой
  owner с номером stage27; это два edge-сценария, не повтор полного старого
  27-stage C018 сценария.
- `r3/captures/edge-*.png`, `r5/captures/edge-*.png`,
  `r6/captures/edge-*.png`: BMP→PNG без изменений содержимого; green keyboard
  кадр после возврата просмотрен вручную, верхняя строка без ошибки.

Текущий executable SHA256: `7e0d0cb106621a053b04956829a5f9654247238fc594af37b31de2363d9c4bd0`. Обновлённый binary опубликован атомарно,
чтобы не закрывать уже открытый клиент; для просмотра исправления нужен
перезапуск. Graphify обновлён, лог `graph-update.log`.

Команды:

```sh
make -C src -f makefile.sv -j4 sv-map-ingress-check
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/bafdc534e11c1a7cb47f/checks/map-ingress
python3 .scratch/sv-c018-lower-edge-stall/build.py
SV_EDGE_STALL=1 SV_C018_LAYOUT=wide SV_C018_REAL_RUN=r5 python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c018-lower-edge-stall/launch.py
SV_EDGE_STALL=1 SV_EDGE_KEYBOARD=1 SV_C018_LAYOUT=wide SV_C018_REAL_RUN=r6 python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c018-lower-edge-stall/launch.py
```

Run destinations уже существуют; для повтора выбирать новое `rN`.


## Ограничение ручного курсора видимой картой — 2026-12-01

Пользователь подтвердил выход курсора Look/Target клавишами за верхнюю,
левую и правую границы. В legacy `cmd_target`/`cmd_look` отправляют направления
без ограничения viewport; сервер ограничивает manual координаты уровнем
(`target_set`/`do_cmd_look`), а `Receive_target_info` вызывает `Term_gotoxy`,
который проверяет только весь терминал. SV теперь ограничивает следующий
manual шаг сеткой 66×22/44. Диагональ за границу также игнорируется.
Automatic navigation и протокол не менялись; сервер и legacy не правились.

Для ограничения при удержании клавиши клиент ждёт координаты предыдущего
manual шага, не отправляя повторные направления по устаревшей позиции.
До свежего manual reset движения также не отправляются. При отсутствии
ответа в течение 2 секунд действует видимое уведомление; новая навигация
ждёт свежих координат либо повторного переключения manual. Это ограничение
скорости keyboard navigation ответами сервера, без очереди повторных шагов.

Минимальная регрессия в существующем `tests/sv/target.inc` вызывает production
SvApp: Look/Target, 22/44 строки, четыре края и все направления, повторные
клавиши перед ответом, возврат от края. Первое выполнение красное:
`edge=0 direction=1 outgoing=3`, assertion `!n`; после исправления существующий
map-ingress check проходит. В прежние lifecycle fixtures добавлены реальные
manual reset replies перед проверяемыми направлениями.

Артефакты: `.scratch/sv-c018-cursor-bounds/`. `core-red.log` — воспроизведение,
`core-green.log` — PASS, `build.log` — сборка Linux. Существующий actual-server
сценарий (`r1/`) проходит все 27 стадий Look/Target с native SDL вводом,
мышью, подтверждением, отменой, child request и resize; это regression run,
а точные границы проверяет core-тест. Сервер взят из предыдущего isolated
стенда bottom-row с production обработчиками; production server sources не
менялись. Запуск Xvfb/loopback изолирован, audio dummy. Первый запуск в sandbox
не смог создать X11 sockets; повтор вне sandbox сохранил невидимый режим.
`verification.json`: 126 актуальных production objects, source/object drift 0,
client exit 0. Текущий executable SHA256: `b8099b1a160218c5a48e6194af300026af335ceb714ba371c7c4a196f08c3e36`.

Команды:

```sh
make -C src -f makefile.sv -j4 sv-map-ingress-check
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/bafdc534e11c1a7cb47f/checks/map-ingress
python3 .scratch/sv-c018-cursor-bounds/build.py
SV_C018_LAYOUT=wide SV_C018_REAL_RUN=r1 python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c018-cursor-bounds/launch.py
```

Существующий graphify обновлён; лог `graph-update.log`. Клиенты, запущенные до
этой сборки, продолжают выполнять прежний executable до перезапуска.


2026-12-01. Задачи [001–007](tasks/c018/README.md) реализованы и проверены
в текущем Linux scope. Canonical **8 outcomes / 20 obligations** сохранены;
[planning snapshot](tasks/c018/coverage.json) не превращён в runtime ledger.
Пользовательская приёмка и canonical registration остаются отдельными действиями.

## Пустая строка под картой — исправление hover 2026-12-01

После пользовательского кадра воспроизведено обычным mouse hover у южного края
города: сервер включает невидимую границу уровня в viewport как строку пробелов,
а клиент показывал на ней уголки. Это не ошибка `44 → 43`: в другом положении
последняя строка содержит настоящие тайлы и должна оставаться доступной.

`sv_app_map_hover` теперь скрывает обычный hover на пустом presentation cell:
без background и без непустого terrain/foreground. Число строк, map fit,
серверные координаты, Look/Target mouse policy и клавиатурное поведение сохранены.
Это не вывод targetability по символам карты: условие касается только обычной
локальной подсветки при наведении.

Минимальный case в существующем `tests/sv/map-ingress.c` вызывает production
ingress и `sv_app_map_hover` для 22/44 строк: тайл перед границей выделяется,
пустая нижняя клетка не выделяется, после прихода настоящего тайла последняя
строка снова выделяется. До исправления получен [red](../.scratch/sv-c018-bottom-row/core-red.log),
после — [PASS](../.scratch/sv-c018-bottom-row/core-green.log).

Невидимый actual-server replay сохранён в `.scratch/sv-c018-bottom-row/`:
[r2 red](../.scratch/sv-c018-bottom-row/r2/client-stderr.log),
[r3 green](../.scratch/sv-c018-bottom-row/r3/client-stderr.log),
[кадр без выделения пустой строки](../.scratch/sv-c018-bottom-row/r3/bottom-row-repro.png).
Во временный console fixture добавлен только вызов production teleport для
позиции у края; production server/legacy/shared исходники не менялись.
Первый exploratory r1 и неудачная контрольная fixture r4 не заявлены как PASS.

Контроль [r5 PASS](../.scratch/sv-c018-bottom-row/r5/client-stderr.log):
настоящий тайл последней строки по-прежнему выделяется (`selected=9,43`).
В [verification.json](../.scratch/sv-c018-bottom-row/verification.json) сверены
126 production objects и отсутствие source drift у r3/r5. Оба итоговых кадра
просмотрены лично; эта адресная проверка не заменяет исторический full C018 run.

Проверяемый observer r3 связан с актуальными production objects; опубликованный
`src/tomenet-sv` на момент его metadata ещё был предыдущим экземпляром из-за
`cp: Text file busy`. Исполняемый файл опубликован атомарной заменой без остановки
открытого клиента; повторная штатная сборка [PASS](../.scratch/sv-c018-bottom-row/build-publish.log).
Текущий executable SHA256:
`33d5c417ea89df7decab45efa947c70a34ed278dbfbb0606f0fcce76560aef81`.
[Code graph update](../.scratch/sv-c018-bottom-row/graph-update.log) выполнен.
Нижние executable hashes относятся к предыдущим snapshot.

## Выделение клетки уголками Stoneshard — решение пользователя 2026-12-01

Для обычного hover, Look и Target выбран единый вид: четыре коротких белых
уголка с тонкой тёмной подводкой, открытыми сторонами и центром. Полная рамка,
заливка, glow и центральный крест больше не рисуются. Решение относится к
выделению клетки; линия от игрока не включена. Семантика mouse policy ниже,
сервер и legacy/shared код не менялись.

SV-local `sv_map_selection_draw` в существующем `ui/map-renderer.[ch]`
использует текущую клеточную геометрию, ограничивает все strokes клеткой и
переиспользуется renderer Target/Hover и native Look. Маркер рисуется над
игровыми слоями: тёмная подводка может занимать краевые пиксели спрайта в углах,
но центр и середины сторон открыты. Это намеренный overlay, чтобы яркий terrain
не скрывал выделение. Размер линий ограничен размером клетки и display scale.

Проверки текущей Linux software сборки:

- Production build — PASS: [build.log](../.scratch/sv-c018-stoneshard-corners/build.log).
- Существующий `tests/sv/map-renderer.c` — PASS через headless/dummy:
  [renderer-run.log](../.scratch/sv-c018-stoneshard-corners/renderer-run.log).
  Прежняя проверка закрашенного центра заменена минимальными assertions:
  белый угол, неизменные центр и середины сторон, стабильный repaint и
  восстановление карты после удаления маркера. Новая suite не добавлялась.
- Один изолированный actual local server C018 run с двумя настоящими SV
  clients, software, small — PASS. Штатные init/toggle/hover/click/confirm,
  Look/Target, request/resume и resize прошли существующим scratch observer:
  [r1/results.json](../.scratch/sv-c018-stoneshard-corners/r1/results.json),
  [analysis.log](../.scratch/sv-c018-stoneshard-corners/analysis.log).
  Выходящие bytes и потребление сервером совпали с предыдущим контрактом;
  source drift отсутствует, сверены 126 linked production objects.
  Автоматический запуск был невидимым через Xvfb с dummy audio; после отказа
  sandbox создавать X11-сокеты повторён вне sandbox в том же virtual режиме.
- Production captures лично просмотрены агентом реализации и root:
  [Look 1280×900](../.scratch/sv-c018-stoneshard-corners/04-look-manual-immediate.png),
  [Target 1024×768](../.scratch/sv-c018-stoneshard-corners/15-hostile-position-moved.png).
  Уголки видны, центр открыт, старые crosshair/fill отсутствуют, topline и
  геометрия карты сохранены. Это кадры текущего production draw, не макеты.
- Существующий граф обновлён, exit 0:
  [graph-update.log](../.scratch/sv-c018-stoneshard-corners/graph-update.log).
  Это code update; предупреждения AST extractor о частично разобранных старых
  файлах не означают compiler failure и не заявляют semantic docs extraction.

Текущий `src/tomenet-sv` SHA-256:
`48f5c3fea5b735769327b52cb4df84d97e7e4e40b2d7dba87bd3e4c9b8f32678`.
[Сводка проверки](../.scratch/sv-c018-stoneshard-corners/verification.json).
Ниже сохранены исторические evidence/hashes прежнего оформления.

## Итоговая mouse policy — решение пользователя2026-12-01

Пользователь отказался от доработки сервера и снял automatic hover по доступным
целям. Действующий контракт: **auto игнорирует motion; ЛКМ по клетке включает
manual**, сохраняя прежний click-to-inspect/confirm. В manual preview остаётся
мгновенным. Никакого pending server decision больше нет.

`sv_app_target_cell` сохраняет clicked cell и входит в manual штатным128;
если init/toggle ещё retained pending, вход выполняется после него. Mouse
motion в auto не создаёт pointer intent, toggle или packet. Frozen click не
переназначается дальнейшим motion, ждёт manual-reset response и совпадения
server cell перед133. `p`/button продолжают переключать режим явно.
Server/legacy/shared sources не изменялись, automatic candidate list/extension
не разрабатываются — [SV-IMP-022](sv-improvements.md#sv-imp-022--серверный-контракт-для-automatic-hover-по-доступным-целям)
закрыт для текущего scope решением пользователя.

Минимальный production core regression сначала воспроизвёл прежний отказ
клика в auto: [red](../.scratch/sv-c018-click-manual/red-run.log).
Итоговые default core и ASan/UBSan/LeakSanitizer — PASS:
[build](../.scratch/sv-c018-click-manual/build.log),
[core](../.scratch/sv-c018-click-manual/core-run.log),
[sanitized build](../.scratch/sv-c018-click-manual/sanitized-build.log),
[sanitized run](../.scratch/sv-c018-click-manual/sanitized-run.log).
Проверены Look/Target auto motion без packet, click→128, отсутствие133 до
manual-reset reply, frozen cell и delayed automatic description. Существующий
pressure case теперь проверяет auto click с полной output queue.

Actual local-server reuse также PASS:
[software/wide/normal r1](../.scratch/sv-c018-click-manual/r1/results.json),
[OpenGL/small/rogue r2](../.scratch/sv-c018-click-manual/r2/results.json).
Native gestures сначала двигают мышь в auto без смены режима, затем ЛКМ входит
в manual и осматривает клетку без p. Остальной28-state baseline flow, exact
packet/server consumption, manual preview и actual targets сохранены.
Независимый адресный source review — actionable0. Layout не менялся, новый
image review этим небольшим input delta не заявляется.

[Verification](../.scratch/sv-c018-click-manual/verification.json) сверил202
source hashes,126 linked objects и executable identity в каждом run; drift
отсутствует. Current executable SHA256:
`eff7c137074de5fb53fa4d6e6e88f82078e9405ef6d2a977c57a20684c39b767`.
[Code graph update](../.scratch/sv-c018-click-manual/graph-update.log) выполнен,
semantic extraction документов не заявляется. User acceptance и canonical
registration остаются отдельно; открытый старый клиент требует перезапуска.

## Мгновенное наведение в manual — последующее уточнение2026-12-01

Уточнённый запрос: mouse motion не включает manual; в manual выбранная клетка
отображается сразу, без пошагового визуального догоняния. Ранее marker был
привязан к server TARGET_INFO после каждого направления — это не очередь
анимации. Headless production core воспроизвёл оба эффекта:
[red log](../.scratch/sv-c018-hover-latency/repro-red.log),
`automatic_preserved=0 immediate=0 latest_without_reply=0`.

Исправлено: manual включается явно через p/button; pointer view хранит отдельные
preview coordinates. `sv_app_target_cell` обновляет marker в том же событии,
server `cell_x/y` и raw TARGET_INFO не подменяются. Motion coalesces к последней
клетке; late response не оттягивает preview назад. Confirm фиксирует клетку и
допускается по фактическому достижению её сервером; Look LOS/blocked rules,
pressure retention и focus/resize/request lifetime сохранены. Description
другой server cell не показывается под новым preview. Manual reset128 readiness
отдельно защищает от запоздалого automatic description.

Default core, ASan/UBSan/LeakSanitizer — PASS:
[build](../.scratch/sv-c018-hover-latency/final-build.log),
[core](../.scratch/sv-c018-hover-latency/core-run.log),
[sanitized build](../.scratch/sv-c018-hover-latency/sanitized-build.log),
[sanitized run](../.scratch/sv-c018-hover-latency/sanitized-run.log).
Regression теперь даёт `automatic_preserved=1 immediate=1 latest_without_reply=1`,
включая отсутствие отката preview при позднем server update.

Тот же actual-server сценарий адаптирован с explicit p и SDL mouse gestures.
Вызов production native event проверен до следующего network ingress: pointer
view уже находится в нужной клетке, server info revision за событие не менялся.
Look и Target дают `HOVER IMMEDIATE same-event`; empty auto hover сохраняет режим.
Оба Linux runs PASS: [software/wide/normal r1](../.scratch/sv-c018-hover-latency/r1/results.json)
и [OpenGL/small/rogue r2](../.scratch/sv-c018-hover-latency/r2/results.json).
Native screenshot root просмотрен, independent addressed source review —
actionable0. Дополнительный image review не заявляется.
[Identity verification](../.scratch/sv-c018-hover-latency/verification.json):
202 source hashes,126 linked objects в каждом run совпали, drift отсутствует.
Current executable SHA256:
`d5fb9eaf618ceb16c6d5842a6332f27ccaf0db1acb8a19ce31c792a18949c093`.
Code graph обновлён: [лог](../.scratch/sv-c018-hover-latency/graph-update.log),
code-only update, semantic extraction документов не заявляется.

**Историческая ветка обсуждения, впоследствии снята пользователем:** automatic hover
по доступным целям с игнорированием пустых клеток. Это пока НЕ реализовано.
Текущий протокол не передаёт candidate list/targetability с координатами и не
имеет выбора кандидата по координатам. Explicit hostile `target_set` имеет
`flag=autotarget`, поэтому обычная навигация не сообщает выбранную позицию.
Растровые glyphs не доказывают eligibility. Нельзя выдавать выбор stationary
manual cell за automatic выбор существующей цели. На этом snapshot задавался вопрос о существующем публичном или дорабатываемом
локальном сервере. Позднее пользователь отказался от server changes и выбрал
auto motion ignore / click enters manual, как описано в актуальном разделе выше.
[SV-IMP-022](sv-improvements.md#sv-imp-022--серверный-контракт-для-automatic-hover-по-доступным-целям)
фиксирует необходимую отдельную работу и проверки, не объявляя её готовой.
Предыдущий результат ниже исторический: автоматический hover→manual переход
заменён explicit p, текущий manual preview больше не привязан к server steps.

## Исправления после ручной проверки — 2026-12-01

Последний проверенный build включает замечания пользователя: дополнительная
рамка не появляется и геометрия карты не меняется; верхняя строка сообщений
сохраняется; направления и legacy-вставка `[<dir>…]` в native представлении
скрыты. Компактные controls накладываются на существующую область без нового
map fit. Raw server text/history не изменяются; caption cache учитывает text
revision, visibility, notice и generation.

По уточнению пользователя наведение переносит выбор клетки, клик подтверждает.
`sv_app_target_cell` сохраняет последний pointer intent; production owner
переключается штатным128 в manual и отправляет существующие направления,
ожидая серверные координаты между шагами. Клик фиксирует клетку и допускает133
после достижения позиции. Для Look это inspect без выхода, для Target —
stationary selection. Новый координатный packet и server changes не добавлены.
Look сохраняет серверные LOS restrictions; отказ перемещения не подтверждает
предыдущую клетку. Отсутствие ответа прекращает pointer intent с feedback,
а не создаёт фиктивную выбранную позицию. Reset128 отличает manual prompt от
запоздавшего automatic description. Keyboard baseline остаётся прежним.

Addressed lifecycle findings независимого review:

- Reply timer начинается после отправки retained команды, не во время output
  backpressure; frozen click сохраняется после задержки больше2 секунд.
- Hover→manual не обновляет timestamp fence: быстрый queued click до первого
  manual draw сохраняется. Generation/completion/geometry/request-resume
  boundaries остаются защищены. Focus loss и resize снимают pointer intent.

Оба findings воспроизведены и исправлены, повторный source review — actionable0.
Минимальные core cases в существующем `target.inc` проверяют coalescing,
запоздалый auto description, click freeze, blocked cell, focus/geometry intent
cancel и долгий output pressure. Default core и ASan/UBSan/LeakSanitizer — PASS.

Повторно использован тот же изолированный actual-server harness с двумя SV
clients; SDL motion/button events проходят production UI. Финальные runs:

| Проверка | Результат | Evidence |
|---|---|---|
| Default build/core | PASS | [build](../.scratch/sv-c018-ui-fixes/final-build.log), [run](../.scratch/sv-c018-ui-fixes/final-core.log) |
| ASan/UBSan/LeakSanitizer | PASS | [build](../.scratch/sv-c018-ui-fixes/sanitized-build.log), [run](../.scratch/sv-c018-ui-fixes/sanitized-run.log) |
| software/wide/normal, ранний клик | PASS | [r7 results](../.scratch/sv-c018-ui-fixes/r7/results.json), [identity](../.scratch/sv-c018-ui-fixes/r7/command.json) |
| OpenGL/small/roguelike, ранний клик | PASS | [r8 results](../.scratch/sv-c018-ui-fixes/r8/results.json), [identity](../.scratch/sv-c018-ui-fixes/r8/command.json) |
| Source/object/binary integrity | PASS | [verification](../.scratch/sv-c018-ui-fixes/verification.json) |

Оба runs проверяют одинаковые map bounds/cell size до/после Look, наличие
верхней строки, отсутствие direction controls, достижение hover-клетки Look
и Target, подтверждение сервером и no player movement. Ранний Look click
поставлен в SDL queue перед первым draw после автоматического manual toggle.
LOOK wire `[0,128,134,134,133,128,0,128,133]`: hover на клетку после Ally
требует двух шагов от reset player position; остальные TARGET/FRIENDLY/CFR
последовательности совпадают с первичным сценарием ниже. Analyzer сравнивает
bytes и server consumption, реальные selected coordinates/candidates.

Лично просмотрены wide и small final Look captures: верхняя строка показывает
`A patch of grass`, cursor виден, карта не ужата и directions отсутствуют:
[wide](../.scratch/sv-c018-ui-fixes/r7/captures/03-look-manual.png),
[small](../.scratch/sv-c018-ui-fixes/r8/captures/03-look-manual.png).
Независимый follow-up review проверял код, отдельный повторный image review
для этого изменения не заявляется.

Неуспешные попытки сохранены: UI r1 воспроизвёл geometry/topline/directions;
UI r2 использовал pointer coordinates до получения первого description,
исправлен только fixture; r6 воспроизвёл потерю early click.
`core-delay-red.log` воспроизвёл преждевременный переход по auto description,
`pressure-red.log` — потерю click после долгого BP. Ошибка первоначального
pressure filler исправлена до окончательного red/green воспроизведения.
Промежуточные успешные r3–r5 не заменяют финальные r7/r8.

Current executable SHA256:
`547a99e70ab47d45dabced5939299306b0e444d19e5c00ef835129938ce84b60`.
В r7/r8 совпали202 source hashes (200 SV + observer/wrapper),126 linked
production objects и executable hash, `sourceChangedDuringRun=[]`.
Core identity включает ещё три test sources в verification. Code graph
обновлён: [лог](../.scratch/sv-c018-ui-fixes/graph-update.log), exit0,
15347 nodes; semantic extraction документов не заявляется.
Приёмка пользователя остаётся отдельной; открытый старый процесс должен быть
перезапущен для загрузки новой сборки.

## Первичная реализация — исторический snapshot

Дальнейшие результаты относятся к сборке до ручных замечаний пользователя.
Описание panel/layout и executable identity ниже заменены follow-up выше;
исходные captures/logs сохранены как история проверки.

## Результаты

| Проверка | Результат | Evidence |
|---|---|---|
| Default Linux production build и existing map-ingress core | PASS | [core metadata](../.scratch/sv-c018/core/verification.json), [build](../.scratch/sv-c018/core/default-build-r2.log), [run](../.scratch/sv-c018/core/default-run-r2.log) |
| Тот же production core с ASan/UBSan/LeakSanitizer | PASS | [sanitized build](../.scratch/sv-c018/core/sanitized-build-r2.log), [run](../.scratch/sv-c018/core/sanitized-run-approved.log) |
| Actual local server, два SV client, OpenGL/small/roguelike | PASS, exit0 | [r3 results](../.scratch/sv-c018/actual-server/r3/results.json), [environment/source identity](../.scratch/sv-c018/actual-server/r3/command.json) |
| Тот же actual сценарий, software/wide/normal | PASS, exit0 | [r4 results](../.scratch/sv-c018/actual-server/r4/results.json), [environment/source identity](../.scratch/sv-c018/actual-server/r4/command.json) |
| Source/object/binary integrity | PASS | [final audit](../.scratch/sv-c018/evidence-integrity.json) |
| Independent Spec и Standards review | Открытых actionable findings0 по каждой оси | Закрытие замечаний ниже |
| Личный и независимый просмотр actual/native images | Открытых визуальных findings0 | Кадры и границы ниже |

Сводный actual metadata: [verification.json](../.scratch/sv-c018/actual-server/verification.json).

Core использует существующий `sv-map-ingress-check`; исторический banner
`C013 production map ingress` сохранён. Новые cases в `tests/sv/target.inc`
вызывают production `SvApp`/protocol/session/input. Временный TARGET_INFO
framing case заменён typed owner; другие temporary consumers не переносились.
Отдельной постоянной suite и реализации поведения только для тестов нет.

Проверены fragmented/chained modern/old TARGET_INFO, максимальные строковые
поля80/256 с NUL, raw x/y и colour bytes, пустой текст, option routing,
freshness новой попытки, exact target/friendly/look output, строгая LOOK version
граница, различная отмена/retry, C017 child/ABORT и возврат Look, давление на
output, deferred cancel, уже принятый confirm и session reset/stale generation.
Это адресный core scope, а не полнота будущих gameplay callers.

Sanitizer binary запускался через `sv_test_display.py --mode headless`.
Первая попытка LSan упёрлась в sandbox ptrace; та же headless-команда прошла
через разрешённый запуск вне sandbox, без изменения системного ptrace policy,
окон или звука. Default проверка также headless/dummy.

## Actual local-server сценарий

Переиспользован existing C017 harness, адаптация в
[scratch каталоге](../.scratch/sv-c018/actual-server/). Два настоящих клиента
создают Born и Ally через account/login/birth/MOTD/preparation и входят в
production `sv_session_preparation_run_live`. Один клиент служит настоящей
дружественной целью второго. Observer связан с126 актуальными production
objects; команды поступают через native SDL keyboard/pointer events.
В active Target/Look используются KEY_DOWN с scancode/modifiers, не только
искусственные TEXT_INPUT при выключенном системном text input.

Сервер — отдельный scratch binary. Копия `control.c` добавляет isolated console
setup/request/info triggers; real `do_cmd_target`, `do_cmd_target_friendly`,
`do_cmd_look` и CFR handler обёрнуты наблюдением до/после выполнения.
Подготовка использует реальные teleport/placement/update paths и допустимую
открытую область. Stationary Yellow mold создан через production placement,
имеет `mon_vis=1`, `target_able=1`, status0, owner0; каждый hostile init получает
непустой список. Результаты targeting и visibility вручную не подставляются.
Production server/shared sources, objects и `src/tomenet.server` не менялись.

Каждый run создаёт fresh lib/save, lib/data, profiles и network namespace
`unshare -Urn` с loopback; исходные saves/data не копируются. Метасерверная
публикация выключена, внешняя сеть недоступна. SDL работает через
`tests/sv_test_display.py --mode virtual`, отдельный Xvfb и dummy audio.
Sandbox X11 socket restriction устранён разрешённым повтором того же
невидимого запуска. Desktop не использовался.

В каждом финальном run пройдены28 состояний0–27, включая:

- Look init, invalid-key feedback/retry, pointer manual toggle/navigation/inspect;
- CFR−1801 поверх живого manual Look, server TARGET_INFO во время child,
  Enter→CFR1 с настоящим ID/type consumption и возврат прежнего Look;
- resize1280×900→1024×768 без сброса manual mode и повторной команды;
- manual→automatic toggle128, close без wire-close;
- hostile init0/direction6, manual128/direction130/confirm133;
- Escape и неизвестная клавиша завершают hostile без confirm/cancel packet;
- friendly0 немедленно возвращает в gameplay; `Ally targetted.` виден даже при
  выключенных target message/history options;
- hostile confirm5 выбирает реального monster, затем повторный Look и close.

Analyzer сопоставил exact outgoing order с реальными server handler calls:
LOOK `[0,128,134,133,128,0,128,133]`, TARGET
`[0,6,128,130,133,0,0,0,5]`, FRIENDLY `[0]`, CFR−1801→1 ровно один раз.
Normal и rogue получают один и тот же смысловой wire sequence;
в r3 profile включён `rogue_like_commands`, entry/inspect=`x`, right=`l`.
Actual renderer подтверждён startup stdout (`renderer=opengl`/`software`),
а не только environment variable.

| Серверный результат | r3 OpenGL/small/rogue | r4 software/wide/normal |
|---|---|---|
| Player position во всех LOOK calls |120,35 без движения |116,29 без движения |
| Stationary после133 |who32769, row36, col120 |who32769, row30, col116 |
| Hostile после5 |who1, row35, col118 |who1, row29, col114 |
| Friendly после0 |Ally who−1, row35, col121 |Ally who−1, row29, col117 |

Explicit hostile baseline может не отправлять TARGET_INFO; отсутствие нового
description не является ACK failure. Клиент не ждёт выдуманный ACK и не
выбирает entity из raster карты.

## Native и visual observations

Реальный headless browser Look reference:
[automatic](../.scratch/sv-c018-reference/look-auto.png),
[manual](../.scratch/sv-c018-reference/look-manual.png),
[source/viewport metadata](../.scratch/sv-c018-reference/metadata.json).
Загружен исходный prototype, вход через keyboard `l`→`p`, без подмены DOM/state.

Лично просмотрены actual auto/manual, request suspension, invalid feedback,
resize и friendly return. Независимый reviewer просмотрел обе reference scenes,
семь preliminary r1 frames и пять final r3 frames. Замечаний по читаемости,
полноте map grid, caption/controls или layering не осталось. Основные final
кадры: [r3 manual](../.scratch/sv-c018/actual-server/r3/captures/03-look-manual.png),
[r3 request](../.scratch/sv-c018/actual-server/r3/captures/06-look-request-suspended.png),
[r4 automatic](../.scratch/sv-c018/actual-server/r4/captures/24-final-look.png),
[r4 feedback](../.scratch/sv-c018/actual-server/r4/captures/02-look-invalid-retry.png),
[r4 friendly](../.scratch/sv-c018/actual-server/r4/captures/21-friendly-immediate-return.png).

Description и controls занимают полосы вне map grid, yellow automatic и cyan
manual Look cursor различимы; HUD/feed сохраняются. Request child рисуется над
parent. Первые captures после teleport/setup могут предшествовать TARGET_INFO
и честно показывают отсутствие описания; final automatic кадры показывают
полученное описание и marker. Pixel-perfect parity не заявляется.
Статические изображения сами по себе не доказывают stale-event fencing;
это отдельная source/core responsibility. Primary history/query/Character
сохраняются при скрытии; actual late item/direction/chat/capture parent flows
в этом сценарии не выдаются за проверенные.

## Standards

Первичный review нашёл пересчёт target layout каждый кадр вопреки ADR-0004.
Исправлен локальный cache с text revision/visibility, notice, font generation,
scale, geometry и session identity. Semantic cell projection вычисляется один
раз, UI использует `cell_x/cell_y/cell_valid`. Повторный независимый review:
**открытых замечаний0**. Организационное наблюдение о state machine в `app.c`
записано отдельно в [SV-IMP-020](sv-improvements.md#sv-imp-020--локализовать-правила-targetlook-interaction-в-sv-input-owner).

## Spec

Независимый review обнаружил и перепроверил закрытие:

1. Default options0/0 теряли immediate friendly description. Исправлен
   independent caption и его revision cache, без duplicate history/sinks.
2. Cancel терял принятый pending init/navigation. Отмена теперь ждёт сохранения
   исходной команды; accepted hostile confirm фиксирует success, subsequent
   cancel stale, Look inspect сохраняет собственную semantics.
3. Look invalid/unavailable feedback скрывался. Notice отображается в
   зарезервированной полосе вне grid.

Финальный повторный review: **открытых actionable замечаний0**. Адресные core
regressions для caption и pressure/cancel/confirm прошли на final build.

## История неуспешных проверок

- Первые два core attempts падали из-за неверных fixture assertions: Look
  ожидал hostile map marker; ping filler оставлял4 bytes и не создавал pressure
  для target packet3. Assertions/filler исправлены; production поведение ради
  этих тестов не менялось. Исходные логи сохранены в core каталоге.
- Actual r1: spawn на защищённой Inn tile вернул8. Actual r2: placement прошёл,
  но мобильный кандидат не обеспечил lawful hostile target при выборе.
  Runtime client прошёл сценарий, analyzer отклонил оба результата; они не PASS.
  Fixture исправлен через реальные server paths, final r3/r4 имеют lawful
  stationary candidate. Наблюдение server confirm при пустом списке —
  [SV-IMP-021](sv-improvements.md#sv-imp-021--проверить-target-confirm-при-пустом-списке-кандидатов-сервера),
  server fix в C018 не включён.

## Identity и точные границы8/20

Один final observer binary использован в r3/r4. Production executable SHA256:
`abd4dc2d0a9186749aad1708ba176ab11a538d59c1a9b3b145682dede1a71e0a`.
Оба runs имеют `sourceChangedDuringRun=[]`; проверены текущие203 core source
hashes, linked client/server object hashes и executable identity.

| `capability.target.` | Проверенный текущий результат | Оставшиеся отдельные интеграции |
|---|---|---|
| `select-hostile` | Init/navigation/confirm, реальные server candidates и target | C019/C022/C024/C026 enclosing callers |
| `select-position` | Toggle/directions/133, authoritative stationary position | Direction/fire/spell caller semantics у их owners |
| `cancel` | Escape/q/unmapped, no cancel packet, BP retention/confirm boundary | Полные macro/late parent queues — C053 и callers |
| `select-friendly` | One-shot117/0, реальный Ally и visible description | Healing/spell callers принимаются отдельно |
| `read-description` | Atomic/versioned x/y/source bytes, empty/freshness, options, live request | Late chat/capture/audio integrations не приняты автоматически |
| `look` | Init/navigation/invalid retry, native UI, нет движения игрока | Nested actual chat/capture — C028/C061 |
| `look-position` | Normal/rogue manual inspection133 с real server data | Prototype direct-cell/cache не назначены новым gameplay |
| `close-look` | Close no packet, input context restored, no repeat | Full expanded hybrid macros — C053 |

20 canonical obligations имеют описанные scoped result/lifecycle/allocation
checks; этот отчёт не заявляет blanket PASS для ещё не существующих поздних
callers. C017 generic-request integration проверена сейчас, REQUEST_ABORT не
стал target cancel. Принятые C013–C017 не переоткрыты; canonical IDs,
prerequisites, statuses и allocation не менялись. Windows/MinGW/Wine deferred.
Новые direct-cell semantics/server extensions не добавлялись.

Существующий code graph обновлён штатной `.graphify-venv/bin/graphify update .`:
[лог](../.scratch/sv-c018/graph-update.log), exit0,15344 nodes. CLI обновил AST
кода; semantic extraction документов этим code-only действием не заявляется.
Лог сохраняет parser warnings для79 файлов и221 файлов без извлечённых symbols;
они ограничивают полноту графа, не являются результатом компилятора. Production
Linux build и проверки выше прошли независимо от этих ограничений индекса.
