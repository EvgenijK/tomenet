# C015 — обязательная сверка native surfaces с макетом

Приёмка этапа: [accepted пользователем 2026-11-23](../../sv-stage-c015-acceptance.md),
включая keyboard/hover follow-ups. Ниже сохранён контракт и evidence сверки;
исторические pending user-acceptance формулировки относятся к датам проверок.


Статус: **mandatory acceptance contract; follow-up007–010 scoped Linux visual verified**, 2026-11-21.
Основание — прямое поручение пользователя сделать сверку с макетом обязательной
частью задач C015. Scoped captures/reviews2026-11-20 сохранены в конце документа.
[Новые findings007–010](parity-audit.md) закрыты адресной повторной проверкой
в [новом evidence](../../sv-c015-followup-evidence.md), включая actual native
software/OpenGL, current graphics compatibility map и независимый просмотр.
Это scoped visual PASS исправлений, не полная canonical/user acceptance C015.

## Владельцы и условие завершения

Сверка обязательна для [005 — native integration](SV-C015-005-native-integration.md).
[001](SV-C015-001-overview-receive-model.md),
[002](SV-C015-002-overview-interaction.md),
[003](SV-C015-003-sector-selection.md) и
[004](SV-C015-004-locate.md) дают actual production state/input/lifecycle;
их видимый результат проверяется на том же consumer 005, без отдельных suites.
[006](SV-C015-006-evidence.md) проверяет комплектность evidence и closure findings.
После аудита2026-11-21 это включает исправления
[007 — world information](SV-C015-007-world-map-information.md),
[008 — marker colours](SV-C015-008-marker-effective-colours.md) и
[009 — native input](SV-C015-009-native-map-input.md) и
[010 — graphics compatibility](SV-C015-010-graphics-version-compatibility.md).

005 и visual части 001–004 не закрываются без этой сверки; 006 не объявляет
общую готовность C015 при пропущенной паре, непросмотренных изображениях или
незакрытом дефекте C015. Допустим отдельно отмеченный core milestone с
`visual pending`. Перенос собственного дефекта C015 в improvements или поздний
этап сам по себе не закрывает finding. Новое отклонение от утверждённого UX
согласуется с пользователем. Canonical runtime registration и пользовательская
приёмка остаются отдельными действиями.

Это адресная Linux сверка новых C015 surfaces и transitions. Принятые C013/C014
не переоткрываются автоматически; их evidence переиспользуется только для
неизменённых ролей. Новая полная login/map/status/provider/scale matrix,
standalone test suite и проверки Windows/MinGW/Wine не назначаются.

## Эталоны и согласованные отличия

1. Актуальный HTML source —
   `/home/svechnik/Projects/github_site/tomenet_interface/`:
   `README.md:358–366,435–452`, `index.html`, `js/features/mini-map.js`,
   `js/features/locate.js`, `css/mini-map.css`, `css/locate.css`, применимые
   theme/window-manager/input-router и реально используемые fonts/assets.
   Scratch HUD-копия C014 новым нормативным source не является.
2. Q1 согласован пользователем 2026-11-20: **Local / World внутри Mini-map**.
   Local вызывает mode0 — текущий floor либо world по authoritative context;
   на wilderness Local также показывает world. World вызывает forced mode1.
   Это обязательный production entry, а не prototype controls. В текущем HTML
   world выбирается demo controls: согласованный delta явно записать в evidence.
   Существующие части сравниваются с HTML; новые Local / World controls —
   с решением Q1 и визуальным языком той же surface. Не объявлять совпадение
   нового entry с отсутствующим browser control. Если подготовлен reference
   с этим delta, сохранить его source/hash и перечислить изменения; новый
   reference сам по себе не разрешает дополнительные UX решения.
3. **Small layout — нормативный режим SV, а не просто узкий viewport**.
   Если у актуального HTML нет его точного counterpart, сохранить browser
   reference и отдельно отметить это ограничение. Native small проверяется
   по действующей small policy SV с сохранением C015 surfaces/controls;
   browser resize не выдаётся за идентичный native layout.
4. До captures зафиксировать revision/commit, если есть, и SHA256 фактически
   использованных HTML/JS/CSS/fonts/assets, включая reference overlays.
   Указать browser viewport/DPR, theme/font/settings и выбранное состояние.
   Для native записать final source revision/dirty changes и hashes, binary hash,
   build/launch/capture commands, renderer, размер окна, layout/UI/map scales,
   session generation и provenance данных. Одного HEAD при dirty tree недостаточно.
5. HTML нормативен для подтверждённой оболочки/компоновки. Server rows/glyphs,
   bindings, version/build gates, cancel и lifecycle следуют behavior baseline
   и [source contract](source-contract.md). Demo Bree3×3/world64×64, pan9,
   fixture biome names, camera/panel arithmetic и prototype screenshot message
   не становятся production data. Pixel-perfect равенство backend не требуется.

## Проверяемый результат

| Область | Обязательная сверка |
|---|---|
| Whole frame и primary | Mini-map открывается настоящим entry и заменяет текущую primary в единственном SDL_Window; закрытие не воскрешает уже закрытый раздел. Сохранены иерархия header/body/status/help, рамки, фон, цвета, типографика и visible focus. Нет prototype controls, demo надписей или нового системного окна. |
| Overview и geometry | Local/floor и world используют согласованную оболочку; canvas занимает рабочую область без произвольных внутренних полей. Сохранены пропорции клеток, font/tile/glyph fallback и цветовые роли; имеющиеся player marker и selector различимы. В подтверждённом protocol branch без marker не выдумывать его или вечное ожидание: presence/readiness следуют source contract; sender gate по client version не выдаётся за gate по server_version. Legend у нижнего края не закрывает обязательные данные; status/help доступны. Viewport frame и semantic labels допустимы только при подтверждённом источнике данных. |
| Local / World | Оба выбора доступны мышью и клавиатурой, выбранный entry и фактически полученный kind карты понятны. Local→World→Local обновляет title/help и очищает прежние rows/selector. Local на wilderness не обещает floor. During pending burst/rapid toggles видны только согласованные loading/transition states: никакой прежней карты под новым title, смеси bursts и прежнего selector. Итог соответствует принятому semantic action, redraw не повторяет MAP. |
| World information007 | В actual world presentation с доступным marker и известными player coordinates текущий сектор виден отдельно от выбранного сектора, offset/distance и screen-cell hover; pan не подменяет его координатами центра. Отсутствие marker не требует guessed данных и не блокирует карту. Полный цветной baseline Legend доступен при negotiated big-map, включая все terrain/staircase entries оригинала; normal/big не выводится из wide/small. Legend и current-sector block не закрывают сетку или controls при selector/loading/resize. Статические baseline meanings не выдаются за metadata выбранного неизвестного сектора. |
| Semantic colours008 | Обе фазы player marker используют current effective palette/options/effects, включая custom TERM_WHITE, исходный attribute и runtime palette change. В фазе восстановления marker того же attribute имеет цветовую семантику соответствующего underlying glyph; фаза @ сохраняет отдельную TERM_WHITE роль. Selector coordinates и numeric distance сохраняют white/yellow/orange roles через тот же актуальный colour owner; server-authored locate status использует применимые message-scope colours. Theme chrome/hover/outline не переписываются. Проверить font/graphics на затронутом consumer, без pixel-perfect требования. |
| Native input009 | Actual native entry принимает применимые command prefixes и завершает их через C005 core. Удержание arrows/keypad повторяет pan/selector/locate по действующему контексту; keydown/textinput не удваивают действие. Entry/close/child gestures не повторяются в новом context после смены owner. |
| Graphics compatibility010 | Effective startup mode соответствует peer capability; неподдерживаемый текущий live candidate отклоняется до отправки/публикации. Actual resources, glyphs, decoder и readout согласованы; fallback/reject feedback понятен, прежняя карта/selector/focus не теряются из-за отказа. Отсутствующее browser compatibility состояние отмечается как baseline-дополнение; полный повтор renderer/version matrix не требуется. |
| Pan и recenter | Направления и 5/Space/r имеют baseline результат для режима; world pan не двигает персонажа. Recenter/pan обновляют соответствующие marker/status. Resize/redraw/focus не повторяют MAP. Северные диагонали и selector scrolling следуют active baseline/Q3, не demo semantics. |
| Selector | s/toggle, bounded directions, recenter, координаты/offset/distance и цветовые роли следуют активному SDL3 расчёту и применимым version/build branches по решению Q2b. Известное offscreen ограничение baseline сохраняется; новый offset-aware расчёт или предупреждение не требуются. Данные берутся из session/marker, не из demo fixture. Selector — отдельный overlay: update/removal открывают актуальную клетку. Первый Esc снимает selector, второй закрывает карту; M закрывает сразу. Новый marker/reset не оставляет старое выделение. Предусмотренные макетом hover/click выбора сектора проходят тот же semantic owner, не выполняют travel и не выдумывают metadata. |
| Locate | Режим использует основную actual C013 карту; frame/title/status/help размещены по HTML и читаемы. Panel updates/status приходят с production server path; fixture panel numbers не показываются как authoritative. Направления отправляют LOCATE, обычное движение и свободный prototype drag блокируются. Exit убирает overlay и восстанавливает authoritative player viewport, а не только локальную камеру. LOCATE0 не имеет обязательного ACK: без смены panel новая карта может не прийти; exit не зависает и не показывает выдуманный waiting/status в ожидании такого reply. |
| Переход из locate | Locate→overview/другая primary проходит semantic LOCATE0 once-only перед MAP либо явно отклоняется без скрытия действующего режима. При output pressure before/during/after состояния согласованы: surface не показывает успех раньше принятого перехода, повторный redraw/input не дублирует exit или MAP, late updates не возвращают locate frame. |
| Ввод и focus | Native reachability M/normal L/roguelike Ctrl-W, close/recenter по текущему context, visible focus и доступность controls проверены на production router. Pointer close, Tab/focus и entry gestures не просачиваются в gameplay; hit targets соответствуют рисунку после resize. Focus возвращается действующему parent/opener. Pause/server request сохраняют map owner через suspend/resume: после child возобновляется тот же ещё живой interaction с актуальными model/selection/focus, без скрытого LOCATE0, нового MAP и фиктивного reopen; прежний selector не восстанавливается, если incoming marker/mode/lifecycle успел его отменить; quit/relog следуют close lifecycle. |
| Неизвестные данные и lifecycle | До complete ответа, при refresh и после reset видимые ready/loading/no-data/unavailable/error отражают реальный результат. Нет invented default или старой карты под новой подписью. Close/reopen, disconnect/relog и поздние rows/input не возвращают старую surface/selector/hover/locate frame. Ожидание ввода не останавливает сеть/UI. |
| Child continuations | Chat/capture hooks сохраняют действующий map context/focus/cancel по baseline. Полные C028/C061 и macro consumers остаются поздним owners; dummy success или prototype screenshot message не подтверждают child. До actual consumer непроверенное явно pending, без полного PASS этих flows. |

Tooltip/hover labels допускаются лишь из известного model source; отсутствие
metadata не разрешает перенос названий или проходимости из fixture. Неясность
coordinates/готовности или неподтверждённый UX оформляется конкретным finding,
а не молчаливым упрощением или blanket unavailable вместо обязательного outcome.

## Минимальный комплект сверки

- Реальные **browser/native wide и native small** изображения local/floor
  overview, world overview с selector и locate. Для small приложить релевантный
  browser reference с явно указанной границей соответствия из раздела выше.
  Показать whole frame и affected detail crops; выбранный сектор, Local / World,
  close/status/help остаются доступны. Новые controls Q1 — согласованный delta.
- В тех же sequences показать initial/loading→complete/ready, pan/center,
  selector on/off/two-step Esc, Local/World switch при pending burst/rapid input
  и locate entry/panel/exit/переход в другую primary. Краткая запись inputs,
  commands и model states связывает before/during/after изображения с owner.
  Static кадр не доказывает transition, отсутствие повторных sends или возврат
  viewport; эти результаты подтверждаются production trace того же flow.
- Один адресный resize/focus и close/reset/disconnect либо relog sequence
  подтверждает affected fitting и отсутствие stale state. Применимые
  no-data/unavailable/error фиксируются в том же наборе; недостижимый branch
  остаётся pending с причиной, без выдуманного PASS. Общие sequences
  переиспользуются между задачами, не вводится декартово произведение
  reasons/versions/layouts/backends/scale. Дополнительный набор согласуется
  заранее по AGENTS.

Native captures проходят actual C014 host→production decoder/input→session
model/views→native renderer. Controlled peer проходит этот же путь; данные,
ответы и ограничения отдельно обозначаются, он не равен настоящему game-server
round trip. Draw probe, core PASS, DOM/source review или численные размеры сами
по себе native visual acceptance не заменяют.

## Image review, findings и final evidence

Исполнитель **лично просматривает реальные изображения** каждой обязательной
browser/native пары, whole frame и affected crops. Затем **независимый агент**
также открывает финальные изображения и проверяет visual результат, transitions
и dispositions. Чтение отчёта/CSS вместо просмотра не считается image review.

В `docs/sv-c015-evidence.md` сохранить:

- таблицу пар/flow states: reference source/hash, browser/native artifact paths,
  settings, generation/model state, expected/actual, production caller и связь
  с задачами001–005/семью outcomes;
- final source/build/binary hashes и commands из раздела эталонов, provenance
  captures, Q1 delta и small-reference limits, ограничения actual/controlled peer;
- personal и independent image review с перечнем реально просмотренных файлов,
  результатом и ссылкой на findings;
- для каждого finding: reference file/selector либо решение пользователя,
  native owner, expected/actual, исправление и подтверждающий final artifact.
  Existing late-owner limitation отделяется от собственного дефекта C015;
  unresolved C015 finding оставляет affected задачу/visual acceptance pending.

После исправления переснять и повторно просмотреть затронутые пары на **final
source/build**; independent review охватывает final affected images. Старое
evidence не принимает новый revision автоматически. Изменение reference,
font/scale/geometry либо renderer path требует повторной затронутой сверки,
не всей matrix. 006 сверяет комплектность и closure всех C015 findings до
заявления готовности; approval Q1 не заменяет этот gate.

Автоматические SDL runs/captures только невидимо и без звука: после чтения
[tests/README.sv.md](../../../tests/README.sv.md) через штатные entry points
либо `tests/sv_test_display.py`. Ошибка dummy/Xvfb/sandbox не разрешает desktop
fallback; применяется предусмотренный разрешённый невидимый запуск.
Обязателен Linux; Windows/MinGW/Wine deferred. Критерии не добавляют отдельную
тестовую реализацию поведения или broad suite.

## Review критериев — 2026-11-20

После подготовки этого контракта два независимых агента сверили его с задачами,
canonical 7/21 и production/baseline. Findings закрыты: обязательный final-image
review и closure, Q1/small-reference границы, ordered mode/surface transitions,
locate без обязательной reply, resume актуального selection и точное различие
client-version sender gate/server-version decoder. Оставшихся замечаний в
проверенном scope не выявлено. Это review документов; реальные изображения
и runtime будут проверяться при реализации, visual PASS не заявлен.

## Выполнение visual gate — 2026-11-20

Required browser/native wide/small pairs сняты и лично просмотрены исполнителем
и независимым агентом; все найденные scoped C015 findings исправлены и повторно
проверены на final sources/build. Software wide/small и OpenGL wide выполнялись
на отдельном Xvfb с dummy audio; sourceChangedDuringRun=[] во всех трёх runs.
Проверены Q1 delta, small-reference limits, request foreground, полная grid без
перекрытия legend, selection/colour/help, loading, close/resize/rapid/reset.
Отдельно просмотрены actual game-server r2 world/locate/return изображения.
Команды, hashes, opened-file lists и точные ограничения — в
[evidence C015](../../sv-c015-evidence.md). Это выполнение данного gate в
описанном scope, не полный PASS поздних child/macro consumers, canonical
registration или пользовательская приёмка.
