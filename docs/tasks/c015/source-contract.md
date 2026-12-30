# C015 — baseline, production seams и вопросы

**Уточнение 2026-11-21:** [повторное сравнение с SDL3](parity-audit.md)
выявило пропуски client-authored world information/legend, effective marker
colours и native input routing/repeat. Они назначены007–010; source contract
2026-11-20 и scoped evidence не подтверждают полноту этих ветвей.
Pending chat/capture/macro/audio имеют конкретные принимающие задачи в аудите.
Исправления007–010 реализованы и проверены2026-11-21:
[follow-up evidence](../../sv-c015-followup-evidence.md); исходные границы поздних
consumers и принятые Q1/Q2/Q3 сохраняются.

Статус: **implementation contract**, 2026-11-20. Первоначальный анализ трёх
агентов уточнён по source/history и решениям пользователя; runtime результаты
реализованного C015 находятся в [evidence](../../sv-c015-evidence.md).
Graphify использован перед source search; выводы уточнены по оригиналам.
Строки относятся к текущему незакоммиченному рабочему дереву и могут сдвинуться.

Нормативны [CONTEXT](../../../CONTEXT.md), [SV architecture](../../sv-architecture.md),
ADR [0001](../../adr/0001-separate-session-interactions-and-ui.md),
[0002](../../adr/0002-main-thread-state-ownership.md),
[0003](../../adr/0003-explicit-module-connections.md),
[0004](../../adr/0004-revision-based-ui-views.md),
[0005](../../adr/0005-session-scoped-work.md),
[0006](../../adr/0006-errors-and-overload.md),
[session reconciliation](../../capabilities/session-reconciliation.md).
Exact canonical rows и hashes — [coverage](coverage.json).

## Production и baseline

| Источник | Контракт / работа C015 |
|---|---|
| `src/client/c-cmd.c:555–785` | cmd_mini_map: mode0 default/mode1 forced world, direction bitmasks, selector, center, close и queued input |
| `src/client/c-cmd.c:7847` | Forced world через Knowledge case0; entry можно предоставить без полного Knowledge C030 |
| `src/client/nclient.c:7892`, `src/common/pack.h:130` | Send_map: MAP99 + mode byte |
| `src/server/cave.c:5410–5605` | Floor overview формируется сервером, rows и marker; y=-1 не посылается |
| `src/server/cave.c:5616–5900` | World overview; pan9/clamp; marker может стать border indicator; end y=-1 только >=4.7.1.2 |
| `src/server/cave.c:5912–5927` | Выбор floor/world по mode и authoritative world position |
| `src/client/nclient.c:4064–4405` | MINI_MAP/LINE_INFO grammar; MINI_MAP не обновляет main panel_map; late rows потребляются без drawing |
| `src/client/nclient.c:4462–4502` | Versioned MINI_MAP_POS; после close игнорируется, новый marker сбрасывает selection |
| `src/server/nserver.c:9206–9591`, `:9620–9631` | Sender row и marker wire variants; byte marker отправляется только клиентам >4.5.5 (gate по p_ptr->version, не server_version) |
| `src/client/c-cmd.c:788–838`, `src/server/cmd3.c:5003–5230` | Locate: LOCATE98 +5/direction/0, серверная смена panel, message status и verify_panel при выходе |
| `src/client/sv/protocol/temporary-collections.c:110–138` | Сейчас MINI_MAP/MINI_MAP_POS только фреймируются, данные теряются, notice unavailable; 001 заменяет этот путь |
| `src/client/sv/protocol/protocol.c:375–392` | Temporary decoder перехватывает эти пакеты до map decoder: новый handler ниже останется недостижим |
| `src/client/sv/protocol/map-update.c:15–16` | Existing map decoder поддерживает CHAR/CHAR_DIRECT/LINE_INFO, не overview |
| `src/client/sv/session/status-state.h:28` | SvHudDepth x/y/z/town — имеющиеся координаты session |
| `src/client/sv/app.c:315`, `:594–630` | local commands M/L попадают в command_pending; sv_app_take_command есть, live host его не исполняет |
| `src/client/sv/login/native-run.c:391–404` | Native live input gate пропускает лишь pause/request/temporary/redraw; C015 actions нужно подключить явно |
| `src/client/sv/input/input.h:5` | GAME/KEY_REQUEST/QUANTITY; нужны semantic contexts для map interactions |
| `src/client/sv/ui/native-map.c:124–148` | Actual C013 native map consumer/geometry; использовать в locate, не смешивать с overview model |

## Semantic ограничения

- Mode0 не означает всегда local: на wilderness это world overview; mode1
  принудительно world даже в town/dungeon. Данные сжатой floor карты присылает
  сервер, не клиентский downsampling текущего viewport.
- Overview и locate не разделяют exit rules: Space recenter в overview,
  но exit в locate; Esc сначала снимает selector. Normal L и roguelike Ctrl-W
  открывают locate; внутри него W — roguelike exit. Отображение arrow bindings
  не должно переписать active keyset/macro policy.
- Selector не выполняет travel/recall/teleport и не подтверждает серверный выбор
  сектора. Новый MINI_MAP_POS снимает прежнее selection; тестировать это явно.
- Rows сохраняют attrs/glyphs/terrain roles; UI не достраивает biome names и
  полной карты мира из prototype fixture. Locate status можно показывать как
  настоящий server message, но нельзя выводить structured panel coordinates
  из числа нажатий: server clamp/исходная panel неизвестны.
- Pause/server request/quit/relog сохраняют precedence. Все interactions
  неблокирующие, generation-scoped; commands/retries once-only. Closing primary
  не восстанавливает прежнюю уже закрытую primary surface автоматически.

## Переходы между режимами и ownership

| Переход | Обязательный production результат |
|---|---|
| Local ↔ World, refresh и быстрый повторный ввод | Semantic action002 принимает mode0/1; pending commands/ответы упорядочены bounded policy001 без выдуманного request ID. Старый selector снимается, readiness и показанный mode не приписывают старые rows новому запросу. Output pressure не теряет и не повторяет принятую команду; неподдерживаемый сейчас переход явно отклоняется без частичной mutation |
| Повторный open уже активного режима | Определить toggle/reject/recenter по конкретному baseline binding; не создавать второй interaction и не посылать MAP/LOCATE5 из каждого redraw |
| Locate → overview либо другая разрешённая primary | Пройти semantic exit004. На живом transport LOCATE0 once-only в том же упорядоченном output перед следующим MAP/entry; при backpressure продолжение сохраняет ownership. Если parent/input policy запрещает open — явный reject без скрытия locate или смены context |
| Overview → locate либо другая разрешённая primary | Semantic close002 снимает selector/surface и восстанавливает queue/input policy;001 продолжает drain текущего burst. Новый context не принимает старые overview rows и не оживляет закрытую primary |
| Server request/pause | Временно передать input existing request/pause owner, сохранив map interaction и incoming updates. Reply/abort возобновляет только существующий parent той же generation; не посылать LOCATE0 и не сбрасывать local map из-за suspend |
| Focus/resize, quit/disconnect/relog | Не подавать прежний gesture в новый context; renderer hide не равен semantic close. Session teardown отменяет ownership и не шлёт exit в новую connection |

Suspend/resume следует baseline: `nclient.c:7177–7244` Receive_request_*
вызывает вложенные prompt owners из Net_input внутри текущего inkey
(`c-util.c:1114–1117`); внешний map/locate flow сохраняется, request не вызывает
LOCATE0 и не меняет local_map_active. Возврат восстанавливает outer flow после
очистки prompt/Flush_queue (`c-util.c:3516–3540`). Использовать existing SV request
owner без переноса полного C017 UX и без replay прежнего submit gesture.

LOCATE не имеет wire ACK. `server/cmd3.c:5089–5118` посылает map/redraw только
если panel изменилась: LOCATE0 может законно не дать нового map packet, LOCATE5 —
дать только status. Exit должен однократно принять LOCATE0 в ordered output и
восстановить input ownership без ожидания обязательного redraw. Уже актуальная
карта остаётся valid, следующие server updates применяются обычным C013 путём;
нельзя объявлять guessed local recenter авторитетным ответом или зависнуть
в ожидании несуществующего ACK. Это относится и к surface transition выше.

## Вопросы и disposition

**Q1 — решён пользователем 2026-11-20.** В Mini-map добавляется явный выбор
**Local / World**: Local → mode0 (текущий floor либо world на wilderness),
World → mode1 (принудительный world). Вопрос и ожидание005 закрыты. Подпись Local
не меняет mode0 и не означает отдельную floor карту на wilderness. Полный
Knowledge menu для этого решения не требуется.

**Q2a — completion, marker presence и порядок ответов: решён по source,
2026-11-20.** Реализация001 следует следующему контракту.

| Kind | Полный ответ (80 wire columns в каждой строке) | Marker и trailer |
|---|---|---|
| Floor, normal или big | `MAP_HGT + 2 = MAX_HGT/RATIO + 2 = 24` строки, y=0..23 | Marker присылается до строк при наличии поддерживаемого packet; y=-1 нет |
| World normal | `min(screen_hgt + SCREEN_PAD_Y, MAX_WILD_Y + 2) = 24` строки, y=0..23 | Marker до строк; y=-1 возможен после строк |
| World big | Та же формула, 46 строк, y=0..45 | Marker до строк; y=-1 возможен после строк |

Источник: `defines.h:351–401,408–420,724–725`, `cave.c:5228–5229`,
`:5512,5550–5595,5643–5655,5839–5900`. Floor высота не растёт вместе с big map.
Это negotiated map geometry, а не высота native surface или small layout.
Kind mode0 определяется authoritative depth/town на начале ответа; mode1 всегда
world. Wire geometry не меняется посреди burst: reconfiguration откладывается
до его завершения; resize самой UI surface не является reconfiguration.

Готовность — все ожидаемые строки текущего ответа, в sender order, без
пропусков. Одна последняя строка или y=-1 не заменяют этот набор. Marker
хранится отдельно и не служит completion gate: отсутствие marker не вызывает
вечный loading. Если он ещё не получен, нельзя использовать прошлый marker,
выдумывать его или включать требующий его selector. Если marker получен, его
новое значение сбрасывает selection независимо от readiness строк.

`MINI_MAP(-1)` — самостоятельный трёхбайтовый trailer без row payload;
потребляется, но не разрешает публикацию incomplete карты. Текущий sender
добавляет его для world по **client version >=4.7.1.2**, не по server_version.
История `c528820f8` вводит trailer в server4.7.1.2; старые серверы его не посылали.
Поэтому завершение не ждёт trailer ни в одном branch; поздний trailer не
закрывает следующий ответ и не меняет его revision/readiness.

История `50b08e05b` вводит MINI_MAP_POS в server4.5.5.1
(`defines.h` этой ревизии:4.5.5.1.0.0); исходный sender посылает byte marker
перед строками. У server peers до введения packet marker может отсутствовать:
это совместимая ветка отображения карты без отдельного marker/selector,
а не новый запрет подключения. Decoder по фактически пришедшему packet
сохраняет layouts: <4.8.1 byte glyph; 4.8.1..4.8.1.1 u32;
>=4.8.1.2 y_offset/u32. Текущий `nserver.c:9620–9631` дополнительно gate-ит
отправку по client version; этот gate не подменяет историю server capability.

Receive owner допускает **один отправленный MAP и один pending action**.
Следующий MAP отправляется после полного набора строк предыдущего, включая
drain после close; все packets идут по ordered transport. Текущий
`nserver.c:13740–13758` исполняет один Receive_map синхронно, а sender формирует
marker→rows→optional trailer до обработки следующего MAP. После последней
строки можно выпустить pending action, не дожидаясь optional trailer:
старый trailer придёт перед новым marker/row0 и игнорируется как граница.
Дополнительный input при занятом pending slot явно отклоняется как busy,
без частичной смены mode и без молчаливой потери уже принятого действия.
Close отменяет неотправленный action; reopen ставится после drain. Ни close,
ни redraw не создают новый MAP. Session reset очищает оба слота и drain.
Локальный ordinal помогает связать модель с owner, но не является wire ID.
Повторная row0/неполный набор/неожиданная геометрия не склеиваются с новым
ответом и не дают ready; применяются explicit protocol-error/lifecycle rules.

**Q2b — координаты после pan: закрыт решением пользователя 2026-11-20.**
Нормативно поведение текущего SDL3-клиента с его version/build branches.
В текущей сборке `WILDMAP_ALLOW_SELECTOR_SCROLLING` выключен; для всех
поддерживаемых server versions активны формулы:
`worldX = playerX + selectorX - markerX`,
`worldY = playerY - selectorY + markerY` (`c-cmd.c:603–605`).
Versioned MINI_MAP_POS декодируется полностью по Q2a, включая y_offset с4.8.1.2,
но наличие этого поля само по себе не включает альтернативную формулу или
selector scrolling. Offset выбранного сектора и distance/colour thresholds
вычисляются от тех же baseline coordinates. Не вводить новую UI-политику
предупреждений или скрытия данных только из-за описанного ниже расхождения.

Известное ограничение baseline сохраняется в C015; это не незакрытый вопрос
к003 и не основание объявить select-sector unavailable. Самостоятельное
исправление SV или legacy не входит в этап. Source-derived анализ ниже
сохранён для отдельного [SV-IMP-012](../../sv-improvements.md).

Активная formula `c-cmd.c:603–605` использует marker как точную позицию игрока.
В source доказан конфликт при border indicator. Пример по sender (не runtime):
normal world, playerY=32, начальный centerY=32, два north pan по9 дают centerY=50.
Игрок ниже viewport; markerY=23. При selectorY=1 legacy показывает
`32 - 1 + 23 = 54`, хотя sender рисует сектор `50 + 24/2 - 1 = 61`.
Marker содержит y_offset=`32-50=-18`, поэтому >=4.8.1.2 может вычислить61 точно:
`worldY = playerY - y_offset + max_wy/2 - selectorY`.
Это исправление активного legacy поведения, а не включение выключенного
`WILDMAP_ALLOW_SELECTOR_SCROLLING`. Старые peers без offset позволяют точно
повторить legacy formula, но не доказать offscreen origin произвольного старого
сервера по одному border marker. Не угадывать origin по локальному числу pan.
Offset-aware transform выше — возможное будущее исправление, не требование C015.
Если к нему вернутся отдельно, `max_wy` берётся из sender geometry выше, не из44.

**Q3 — северные диагонали: закрыт сохранением baseline.** Вне selector `9/u` даёт 0x08|0x10, `7/y` —
0x08|0x04 (`c-cmd.c:710,720`), тогда как server bits означают north+west и
north+east. Внутри selector направления привычные. План сохраняет активный
wire baseline; автоматическое исправление legacy/SV не включено. Возможность
улучшения записана отдельно в [SV improvements](../../sv-improvements.md).
Если потребуется исправление, нужен отдельный согласованный semantic контракт.

### Уточнение active selector guard при реализации

`cmd_mini_map` допускает selector по `mode == 1 || !map_town`, где
`map_town` берётся из `PKT_DEPTH.town` (`Receive_depth`). Этот флаг не равен
kind ответа: server выбирает floor также при `depth.z != 0`. Поэтому при
`z != 0, town == 0, mode0` C015 принимает **24 floor rows**, сохраняя
допустимость selector по текущему SDL3 guard. Нельзя определять число строк
по selector eligibility или молча исправлять этот guard вместе с переносом.
Этот нюанс следует решению пользователя сохранить active baseline; формулы
Q2b, декодирование y_offset и выключенный scrolling не меняются.
Границы keyboard selector также следуют SDL3: `y=1..CL_WINDOW_HGT-2`, то есть
negotiated22/44, независимо от24 floor rows. Toggle/recenter сохраняют actual
marker, в том числе border position вне этих обычных bounds; последующее
движение условно по каждому axis, без принудительного clamp marker при entry.
Отсутствующие received cells не достраиваются, координаты/status остаются
семантическим результатом активной baseline formula.

Известную ошибочную сводку minimap/locate в input inventory не использовать
вместо source: она уже учтена как SV-IMP-007. Не требовать повторной приёмки
C013/C014 ради новых consumers. Pending chat/capture/macro children сохраняют
поздних owners и точные непроверенные obligations C015.

## UX reference

Актуальный HTML: `/home/svechnik/Projects/github_site/tomenet_interface`.
README:358–366 — locate на основной карте; :435–452 — Mini-map;
`js/features/mini-map.js`, `js/features/locate.js`, `css/mini-map.css`;
`MENUS.md:529` — незавершённый Knowledge world entry.
Scratch HUD-копия C014 не считается новым нормативным source.
Первичность surfaces закреплена в
`.scratch/single-window-sdl3-client/issues/03-define-single-window-interaction-model.md:57–73`.
HTML задаёт оболочку/компоновку; данные и игровая семантика следуют baseline.

[Задачи](README.md) и [visual acceptance](visual-acceptance.md).
