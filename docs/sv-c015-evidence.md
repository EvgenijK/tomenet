# C015 — реализация и Linux evidence

**Приёмка, 2026-11-23:** [C015 принят пользователем](sv-stage-c015-acceptance.md),
включая последующие keyboard/hover fixes. Ниже сохранено историческое evidence
на указанные в разделах даты; прежние user-acceptance pending записи этим
решением закрыты. Late consumers, непроверенные ветви и canonical registration
не получают автоматического runtime PASS.


**Текущий статус, 2026-11-21:** после пользовательского просмотра три агента
выполнили [source parity audit](tasks/c015/parity-audit.md) и нашли пропуски
глобальной карты. Исправления007–010 реализованы и адресно проверены на Linux:
[новое evidence](sv-c015-followup-evidence.md). Полная canonical готовность и
пользовательская приёмка C015 этим не объявляются.
Следующие разделы сохраняют историческое evidence2026-11-20 только для тогда
проверенных сценариев. Новые findings закрываются отдельным follow-up evidence;
поздние map consumers
C016/C028/C053/C055/C061 закреплены конкретными задачами в аудите.

Дата: 2026-11-20. Реализованы production overview/selector/locate и их native
consumers. Это scoped evidence реализации, не пользовательская приёмка и не
заявление полного PASS всех21 canonical obligations. Канонические реестры и
[planning snapshot](tasks/c015/coverage.json) сохранены без изменения статусов.

Нормативны [задачи001–006](tasks/c015/README.md),
[source contract](tasks/c015/source-contract.md),
[обязательная сверка с макетом](tasks/c015/visual-acceptance.md).
Linux обязателен; Windows/MinGW/Wine отложены по решению пользователя.

## Реализация

- `protocol/overview.[ch]` декодирует MINI_MAP/POS production grammar с точным
  consumption, negotiated glyph width/RLE/two-mask и тремя marker layouts.
  `protocol/protocol.c` доставляет semantic change вместо temporary discard и
  сериализует MAP/LOCATE в существующую bounded output queue.
- `session/overview.[ch]` хранит отдельную bounded модель: floor24 при normal/big,
  world24/46, atomic partial receive, optional marker/trailer, strict row order,
  readiness, close/drain и session generation. Two-mask bg0 использует solid
  glyph с wire attribute; fg0 пропускает всю cell, как baseline.
- `input/map-interaction.[ch]`, app/session и native host предоставляют M,
  Local/World, pan/recenter, selector/two Esc, locate и semantic exit. Один
  отправленный MAP и один pending action; close отменяет unsent action.
  LOCATE0 ordered before MAP, обязательного wire ACK/redraw нет. Existing
  request/pause owners suspend map input без потери актуального parent.
- `ui/overview.[ch]` и existing native-map/HUD рисуют настоящие session cells,
  controls, selection, status и locate на C013 main map. UI не читает Term/wire
  и не отправляет команды из draw. Pointer и keyboard используют общий owner.

Legacy/shared gameplay файлы не изменялись. Изменения C015 расположены в SV,
build и адресных production checks. Существующее dirty дерево C013/C014
сохранено; полный diff относительно HEAD не является diff только C015.

Пользовательские решения сохранены: Local/World внутри Mini-map; активная SDL3
формула координат и version branches, включая известное offscreen ограничение;
исторические северные диагонали. Selector eligibility `mode1 || !depth.town`
отдельна от actual floor/world kind; negotiated bounds22/44 и border entry
сохранены. Offset-aware исправление и включение scrolling macro не входят в C015.

## Проверки production core

Сборка с repository `-Wall -Wextra -Werror`:

```bash
make -C src -f makefile.sv -j4 tomenet-sv sv-first-session-check \
  sv-overview-check sv-map-interaction-check sv-map-ingress-check
```

Прямые запуски checks выполнялись через `tests/sv_test_display.py --mode headless`.
Видеодрайвер dummy, renderer software, audio dummy, DISPLAY отсутствует.

| Проверка | Результат и границы |
|---|---|
| `tests/sv/overview.c` | PASS: настоящий protocol→session/model; glyph widths1–4, old/new RLE, single/two-mask, bg0/fg0, splits/maximal963-byte row, adjacent packet/trailer, marker layouts, no-marker24/46 completion, main-map isolation, malformed/closed/stale, output pressure |
| `tests/sv/map-interaction.c` | PASS: настоящий app/input/serializer/model; mode0/1, dungeon floor24,8 exact direction masks, center, active selector coordinates/thresholds во всех3 marker layouts, border/bounds/two Esc, marker reset, pending/busy/BP/cancel/drain/reopen, request/pause, LOCATE5/dir/0 без ACK, LOCATE0→MAP, rogue direction/exit, stale generation |
| Existing `tests/sv/map-ingress.c` | PASS: регрессия C013 production map receive/isolation/order/pressure/reset |

Логи: [overview](../.scratch/sv-c015/core-overview.log),
[interaction](../.scratch/sv-c015/core-interaction.log),
[C013 regression](../.scratch/sv-c015/core-map-ingress.log),
[build](../.scratch/sv-c015/final-build.log).
Новых больших suites или Windows matrix не создавалось.

## Actual native host и протокол

`tests/sv/first-session.c` с компактным `tests/sv/c015-native.inc` использует
настоящий endpoint→login/preparation→application host. Observer только читает
production views, подаёт SDL gestures и сохраняет framebuffer. Bounded socket
peer задаёт явные wire fixtures; отдельной тестовой модели/renderer нет.

Одна последовательность переиспользуется в wide1932×1208 и small1024×768:
Local loading/ready; keyboard Local/World; request suspend/resume; world pan и
recenter; selector/pointer selection, first/second Esc; locate entry/direction/
Space exit без обязательного ACK; close in-flight, drain/reopen; быстрый
World→Local; реальное изменение размера окна и focus events; disconnect при
незавершённом ответе и возврат в session reason без старой карты/selector.

Peer проверяет ровно10 MAP и3 LOCATE в ожидаемом порядке; WALK/RUN и повторы из
redraw запрещены. Отдельный core сценарий проверяет LOCATE0 before MAP и BP.
Данные peer не являются результатом настоящего game server и не заменяют его
roundtrip. Широкий и малый режим используют соответственно44/22 main-map rows
и46/24 world overview rows. Font-based captures: text Cascadia Mono, map16×24 PCF,
graphics0, UI scale100%, output density1; новая карта не берёт demo metadata.

Команды повторения невидимого flow:

```bash
python3 tests/sv_test_display.py --mode virtual --screen 2100x1400x24 --timeout 60 \
  -- python3 .scratch/sv-c015/run-native.py wide
python3 tests/sv_test_display.py --mode virtual --screen 2100x1400x24 --timeout 60 \
  -- python3 .scratch/sv-c015/run-native.py small
SV_C015_RENDERER=opengl python3 tests/sv_test_display.py --mode virtual \
  --screen 2100x1400x24 --timeout 60 -- python3 .scratch/sv-c015/run-native.py wide
```

`command.json` каждого прогона содержит exact binary/source hashes, environment,
window/layout, generation provenance и проверку отсутствия изменения source во
время прогона. `file-transcript.log` — полный fixture trace с синтетической
идентичностью; `native-frames.log` связывает captures с состояниями production.
Software/Xvfb и OpenGL/Xvfb — разные renderer ветки; аппаратная GPU, физический
DPI/Wayland и рабочий оконный менеджер этими виртуальными runs не подтверждаются.

## Настоящий локальный game-server roundtrip

Дополнительно выполнен тот же короткий игровой flow с unchanged
`src/tomenet.server`4.9.3.0.2.0 и свежим созданным fixture персонажем.
Финальный r2 compiled против текущих121 production objects:
client exit0, sourceChangedDuringRun=[], object/client/server hashes совпали.
Сервер получил Local и вернул floor24/24, затем World46/46 с настоящими glyphs
и marker. Selector, его сдвиг клавишей6 и два Esc не посылали движение игрока.
Locate сменил server sector[3,0]→[4,0], East; Esc вернул authoritative player map.

Весь C015 socket output разобран полностью: ровно11bytes — MAP99/0,
MAP99/1, LOCATE98/5, LOCATE98/6, LOCATE98/0, QUIT4. Unknown/leftover packets нет.
Это фактические ответы игрового сервера, а не fixtures controlled peer.

[Финальный отчёт r2](../.scratch/sv-c015/real-server/report-r2.md),
[санитизированный результат](../.scratch/sv-c015/real-server/sanitized-result-r2.json),
[semantic trace](../.scratch/sv-c015/real-server/sanitized-trace-r2.log),
[build/object hashes](../.scratch/sv-c015/real-server/build-r2.json).
Captures: [Local](../.scratch/sv-c015/real-server/r2/captures/local-ready.png),
[World](../.scratch/sv-c015/real-server/r2/captures/world-ready.png),
[selector](../.scratch/sv-c015/real-server/r2/captures/world-selected.png),
[locate](../.scratch/sv-c015/real-server/r2/captures/locate-panel.png),
[возврат карты игрока](../.scratch/sv-c015/real-server/r2/captures/locate-closed.png).

Прогон использовал отдельные resources/save/data/profile, loopback-only
`unshare -Urn`, отключённые metaserver/worldserver, Xvfb/software и dummy audio.
Оригинальные сохранения и пользовательский профиль не копировались. Сервер
после успешной проверки остановлен SIGTERM и reap-нут; оставшихся PIDs нет.
Auth bytes не публикуются в санитизированном trace. Проверена одна настоящая
версия и moved-preparation/live-runner production API; full application owner,
wide/small, OpenGL и stress transitions проверялись отдельно controlled peer.

## Обязательная сверка с HTML

Reference — актуальный `/home/svechnik/Projects/github_site/tomenet_interface`,
headless browser1932×1208 и1024×768. [Browser commands/states](../.scratch/sv-c015/visual/browser-captures.json)
и [hashes загруженных sources/assets](../.scratch/sv-c015/visual/reference-source-hashes.json)
сохранены. Scratch HTML C014 не использовался как нормативный reference.

| Состояние | Browser wide | Native wide | Native small |
|---|---|---|---|
| Local/floor | [reference](../.scratch/sv-c015/visual/reference-wide-local.png) | [actual](../.scratch/sv-c015/visual/native-wide/local-ready.png) | [actual](../.scratch/sv-c015/visual/native-small/local-ready.png) |
| World + selector | [reference](../.scratch/sv-c015/visual/reference-wide-world-selector.png) | [actual](../.scratch/sv-c015/visual/native-wide/world-selected.png) | [actual](../.scratch/sv-c015/visual/native-small/world-selected.png) |
| Locate | [reference](../.scratch/sv-c015/visual/reference-wide-locate.png) | [actual](../.scratch/sv-c015/visual/native-wide/locate-panel.png) | [actual](../.scratch/sv-c015/visual/native-small/locate-panel.png) |
| Loading | [reference](../.scratch/sv-c015/visual/reference-wide-loading.png) | [actual](../.scratch/sv-c015/visual/native-wide/local-loading.png) | [actual](../.scratch/sv-c015/visual/native-small/local-loading.png) |
| Server request поверх overview | Existing request policy | [actual](../.scratch/sv-c015/visual/native-wide/overview-request.png) | [actual](../.scratch/sv-c015/visual/native-small/overview-request.png) |
| Resize / reset | Existing SV lifecycle policy | [resize](../.scratch/sv-c015/visual/native-wide/focus-resize.png), [reset](../.scratch/sv-c015/visual/native-wide/session-reset.png) | [resize](../.scratch/sv-c015/visual/native-small/focus-resize.png), [reset](../.scratch/sv-c015/visual/native-small/session-reset.png) |

Q1 Local/World — явно согласованное дополнение, его отсутствие в HTML не выдано
за совпадение. Native wire80 columns, floor24/world24/46 rows, выбранный PCF
и реальные server glyphs не подгоняются под demo world64×64/fixture biome names.
Small — настоящий SV layout; narrow browser references сохранены как ограниченный
counterpart, не как идентичная компоновка. Pixel-perfect равенство не заявляется.

Личный review UI исполнителя и независимый image review содержат exact opened
files и closure: [personal](../.scratch/sv-c015/personal-visual-review.md),
[independent](../.scratch/sv-c015/independent-visual-review.md).
Core отдельно просмотрен другим автором: [independent core review](../.scratch/sv-c015/independent-core-review.md).

Исправлены найденные defects: request z-order, legend поверх последних rows,
outer rim/focus, close-before-pump, two-mask fallback, центрирование locate help,
Mini-map help/legend и loading, окраска только числа расстояния. После адресных
UI правок required пары пересняты на final source/build; личный и независимый
повторный review фиксируют closure в указанных отчётах. Прежние captures не
являются доказательством новой версии. Ранние capture attempts с некорректным
test scancode и таймером MOTD не принимались как evidence; final driver
использует правильные SDL events и readiness наблюдаемого MOTD owner.

## Coverage и незакрытые границы

У всех exact IDs ниже сохранены три canonical obligations: result, lifecycle,
allocation-checks; denominator остаётся7/21. Result реализован и проверяется
production core + native host. Lifecycle подтверждён в перечисленном Linux
scope; полная late macro интеграция не выдаётся за выполненную. Allocation-checks
остаются частичными до actual C028 chat / C061 capture и C052–C054 consumers;
пока предусмотрены явные unavailable/continuation hooks без ложного success.

| Capability (`capability.map.`) | Владелец | Result evidence |
|---|---|---|
| `view-overview` |002/001/005 | Mode0/1; complete floor/world + own marker, Local/World screenshots |
| `pan-overview` |002/001/005 |8 masks+center core; actual host north pan/recenter exact MAP trace |
| `select-sector` |003/005 |3 marker layouts/baseline formula/bounds core; pointer selected screenshots |
| `cancel-sector` |003/005 | First Esc clears selection, map remains; second Esc closes, same native sequence |
| `close-overview` |002/005 | M/Esc, pending cancel/BP/drain/reopen/stale core; closed/reset native frames |
| `locate` |004/005 | LOCATE5 + direction, actual C013 main map/status; no WALK/RUN |
| `close-locate` |004/005 | Exact LOCATE0, normal/rogue exit core, Space exit native без обязательного reply |

Windows отложен и не является текущим блокером. Реальные старые server peers,
включённый нестандартный selector-scrolling build и поздние child/macro consumers
не получили фиктивного PASS из проверки wire fixtures. Canonical registration
и пользовательская приёмка выполняются отдельно от этого evidence.

Финальный [artifact/coverage index](../.scratch/sv-c015/evidence-index.json)
связывает exact21 obligations с checked scope и pending owners; хранит hashes
final sources/binaries/logs/images и ссылки на все три renderer/layout прогона.
Graphify code graph обновлён штатной `graphify update .`: 57013 nodes,
123659 edges. Его parser warnings о85 исторических/macro source snapshots и
no-symbol files сохранены в [логе](../.scratch/sv-c015/graph-update.log);
semantic doc/image extraction этим code update не заявляется.
