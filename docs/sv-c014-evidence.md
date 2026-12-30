# C014 — реализация и проверка live lifecycle

Статус: **accepted — Linux core/native и проверенный реальный вход**, 2026-11-20.
[Пользователь принял C014](sv-stage-c014-acceptance.md) после ручного входа на EU
и проверки журнала. Исторические scoped результаты и непроверенные ветви ниже
сохранены; canonical allocation/runtime registration остаётся отдельным workflow.

Основание: [задачи C014](tasks/c014/README.md),
[source contract](tasks/c014/source-contract.md),
[обязательная визуальная сверка](tasks/c014/visual-acceptance.md),
[snapshot 4 outcomes / 12 obligations](tasks/c014/coverage.json).

## Реализация

- `login/native-run.c` сохраняет application window/fonts/audio/graphics/Lua через
  production login → preparation → live → closing → новый login. Новый runtime
  рядом с существующим live loop не создаётся. Selected и created entry проходят
  действующий PLAY/preparation/readiness; отменённый/incomplete handoff не
  запускает live. Смысловой результат различает limit, exit, retry, portal,
  failure и continuation полной final review C032.
- `protocol/lifecycle.[ch]` атомарно разбирает QUIT и guarded private RELOGIN.
  Partial control не меняет identity; target credentials не попадают в UI,
  history или settings, временные control/input/tail buffers очищаются.
  Portal delay неблокирующий, обслуживает window close, Escape/Ctrl-Q, mouse
  Cancel и renderer reset. Normal build сохраняет baseline guard:
  SERVER_PORTALS доступен в TEST_SERVER; normal packet даёт unsupported.
- Retry policy сохраняет literal `client quit`, RETRY_LOGIN и отдельную
  death/final-review continuation; произвольный transport failure не превращён
  в automatic retry. Ctrl-Q живой сессии и window close имеют разные результаты.
  Локальный выход best-effort отправляет PKT_QUIT, не вставляя его в частично
  отправленный output. Старые request/input/control owners отзываются.
- App generations уникальны между объектами. Application effect acknowledgement
  ledger сохраняется между sessions; character preferences строятся заново,
  abandoned work отменяется. Lua/window остаются у application caller, borrowed
  bindings освобождаются после закрытия app. Секреты portal остаются приватными.
- Preparation подключает production message-files sink и отдельный semantic
  notice для file errors. Account history begin/finish остаётся once-only у
  attempt, до смены account; ошибка сохранения видима, внешний файл не затирается.
  CFG/OPT autosave не добавлен. `login/close.[ch]` хранит account/generation,
  invocation `-v/-V/-x`/quit_no_prompt и parent continuation для C016/C029 child.
  Отсутствующий child обозначается deferred, не export success.
- `ui/hud.c` реализует approved A: orange server AFK справа в STATUS EFFECTS,
  colored opaque extra под неизменной сеткой 3×8, PbTrav в existing BpR value.
  Полный допустимый extra переносится по измеренной ширине без разбора слов и
  потери цветов; footer участвует в existing small/expanded height fitting.
  `ui/native-map.c` выводит local file notice отдельно от server message feed.

Изменения SV-local; необязательного legacy/shared refactor нет. Существующие
изменения C013 и scoped acceptance C014-005 сохранены.

## Воспроизводимость и команды

Рабочая копия была изменена до C014. HEAD и исходный tracked diff сохранены в
`.scratch/sv-c014/orchestration/`; один commit не идентифицирует проверенный код.
Итоговые source/binary hashes, actual argv/environment и exit codes находятся в
`command.json` соответствующих запусков и
`.scratch/sv-c014/orchestration/final-verification.json`.

Основные команды:

```sh
make -C src -f makefile.sv -j4 tomenet-sv sv-first-session-check
make -C src -f makefile.sv -j4 CPPFLAGS=-DTEST_SERVER sv-first-session-check
make -C src -f makefile.sv -j4 sv-status-check
python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c014/orchestration/run-reason.py
python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c014/hud/capture-live.py
```

`c014-core`/status binaries запускаются через ту же обвязку с `--mode headless`;
полные argv из build/command metadata, а не предположение о build cache key.
Финальные восемь lifecycle cases воспроизводит
`python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c014/lifecycle/run-final-set.py`.
Флаги, argv и build logs сохранены рядом в `.scratch/sv-c014/lifecycle/`;
дополнительный mouse-cancel имеет собственный command.json. Browser command:
`node .scratch/sv-c014/hud/capture-browser.cjs`.

Обязательная платформа Linux, software renderer, dummy audio. Window checks
используют отдельный Xvfb; sandbox запретил локальные сокеты, поэтому те же
невидимые команды повторены разрешённым запуском вне sandbox. Рабочий дисплей,
фокус пользователя и звук не использовались. Windows/MinGW/Wine отложены.
Новая полная suite/provider matrix не назначалась.

## Результаты production проверок

Все указанные final случаи завершились ожидаемым успешным check exit code;
ожидаемая ошибка history проверяет application failure result внутри check.

| Проверка | Наблюдаемый результат и артефакты `.scratch/sv-c014/` |
|---|---|
| Normal и TEST_SERVER core | Split QUIT/portal, exact target/delay, malformed delay, guard unsupported, close-parent success/cancel/error/stale, cross-object generation; `lifecycle/core-default.log`, `core-portal.log` |
| Independent selected reconnect | Fresh socket/auth/character PLAY → live → split `client quit` → новый login/live → window close; same Lua/window, acknowledgement non-replay, actual QUIT; `independent-review/review-command.json` |
| Created entry | Native birth Born → PLAY → actual native live/map → close; `lifecycle/birth-final-source/command.json` |
| Guarded portal | Другой port, account Portal, character Hero2; exact target contact/verify/PLAY/profile, delay, fresh generation; `lifecycle/portal-final-source/command.json` |
| Portal cancel | Window close и отдельно настоящий scaled mouse Cancel во время delay; target listener не получает connection; `lifecycle/portal-portal-cancel-final-source/`, `portal-mouse-cancel-final/` |
| Cancel before readiness | PLAY/END без complete identity, window close: нет preparation adoption/native activation; разрешены только предусмотренные reports/keepalive; `lifecycle/before-ready-final-source/` |
| Retained backpressure | Production ping queue заполнена до BP, real request input возвращает BP, Ctrl-Q доступен, stale `x` не отправляется в новую session; `lifecycle/pressure-final-source/` |
| History/file integration | Внешний history conflict сохраняет исходные bytes и показывает reason; note из PKT_MESSAGE записан ровно раз в `U/user/notes-Test.txt`, новая session/account не наследует note chain; `lifecycle/history-failure-final-source/` и assertions всех live cycles |
| Reason input | Mouse Cancel завершает parent, mouse Retry приводит к credentials; `lifecycle/cycle-mouse-cancel-final-source/`, `cycle-mouse-retry-final-source/` |
| History и exit-unsaved | Seeded public history bytes сохранены; CFG/global.opt/Hero.opt точно равны ожидаемым fixture bytes после close, source не менялся во время run; `reason/command.json` |
| HUD | Production status core 27 outcomes; live wide/small/UI150/expanded/compact-expanded, strict peer EOF, пять state captures; `hud/status-check.log`, `final-run-manifest.json`, `review.md` |

Это bounded loopback socket peers через настоящий decoder/model/native owner.
Отдельной реализации lifecycle/rendering только для теста нет. Observational
wrappers сохраняют реальные кадры и owner identity; отдельный driver вызывает
публичную acknowledgement boundary для проверки её lifetime, не исполняет
отсутствующие C016/C053 effects. Бounded peer не равен полному game server.

## Обязательная визуальная сверка

Реальный browser отрендерил текущий основной HTML reference и approved A:
`.scratch/sv-c014/hud/reference-wide.png`, `reference-small-counterpart.png`,
`approved-wide.png`, `approved-small.png`, соответствующие HUD crops.
Loaded reference/prototype CSS/JS/assets/fonts и overlays имеют hashes в
`hud/reference-source-hashes.json`/`hud-manifest.json`.

Native full frames и crops: `hud/{wide,small,small-ui150,wide-expanded,compact-expanded}/captures/`.
Wide — 1932×1208/UI100, small — 1024×768/UI100 и UI150;
compact-expanded — 1024×768 wide, expanded HP/MP/Sanity. OS/DPR1.
Actual production wide использует 66×44, small 66×22; browser demo state/viewport
не выдаётся за тот же game-world. Сопоставляются HUD roles и documented state.

На том же retained production host сохранены initial unknown, одновременные
AFK/PbTrav/colored extra, более поздняя critical pulse, допустимый long70W и
explicit clear. Есть packet/submit generation/state trace. Long70W полностью
виден в двух строках; small fit и expanded fitting учитывают footer, numeric
badges остаются читаемыми внутри полос, нижний Character shortcut доступен.
Новый generation initial не содержит прежних AFK/PT/extra, что подтверждено
supervisor/portal кадрами и trace. Некоторые начальные captures могут относиться
к preparation native submission до activation: они подтверждают no-data/reset,
а readiness устанавливается отдельным production handoff trace/check.

Изменённые переходы проверены на existing accepted endpoint surface: reason с
читаемой причиной и активными Retry/Cancel; portal Connecting с рабочим Cancel;
после reset нет старого HUD. Это reuse существующего native UI, не заявление
о наличии новых portal/death экранов в основном игровом HTML.

Исполнители лично просмотрели кадры; независимый агент отдельно сверил main
reference/approved A с финальными native wide/small/UI150/expanded, active→clear,
new-generation, reason/history failure и portal wait. Блокирующих findings нет
после исправлений и повторной затронутой проверки.

Нормативные ограничения comparison сохранены: main HTML не имеет доказанного
small/UI150 counterpart; эти роли проверены по принятой small policy и placement A,
без CSS .925 и browser zoom equivalence. Полный C016 feed и пять остальных
shortcut actions отсутствуют у existing native consumer; это явные прежние
поздние consumers, не новая визуальная parity и не C014 regression.

## Findings и их закрытие

| Находка | Исправление/проверка |
|---|---|
| Повтор application occurrences после нового clone | Application acknowledgement ledger у application flow; второй live owner не видит уже acked occurrence |
| Ctrl-Q задерживался retained input | Отдельная priority обработка lifecycle quit; actual BP negative passed |
| Window close мог превратиться в handoff | Automatic adoption требует !quit, !finished и complete readiness; before-ready negative passed |
| Secret в consumed/partial tail | Volatile wipe control, input и wire tail при consumption/cleanup; source review и atomic portal checks |
| File errors только в stderr | Отдельный local semantic notice и existing reason surface; actual history failure reviewed |
| Missing graceful quit | Best-effort one-byte PKT_QUIT без partial-frame interleave; peer assertion на local close |
| Extra/expanded bars перекрывали shortcut; clamp-only сжимал numeric badge | Existing measured-footer height fit применяется также к expanded wide; final compact1024/long70W лично и независимо просмотрен |
| Reason Retry/Cancel и portal wait Cancel были видимы без mouse route | Existing scaled form hit geometry и mouse handlers; actual Retry/Cancel/portal-mouse-cancel checks |

Промежуточные invalid-extra/fixture timing/seeded-history recorder ошибки не
скрыты: они не выдаются за production failures или final PASS. Wire limit не
ослаблялся; HUD cap увеличен со120 до240, strict peer.closed сохранён.
Неудачный clamp-only кадр сохранён в `hud/failed-fitting-clamp-only/`.
Первый reason recorder failure — `reason/attempt-01-missing-history-seed/`.

## Трассировка 4 outcomes / 12 obligations

В таблице suffix относится к `obligation.session.<outcome>.<suffix>`.
Checked core не подменяет полный normative результат.

| Outcome / obligation | Scoped checked | Что ещё не заявлено |
|---|---|---|
| enter-game.result | Selected/created PLAY → coherent identity/map/profile → retained live owner | Полные macro layers/execution C052/C053 |
| enter-game.lifecycle | Once-only adoption, before-ready cancel, resize/focus events, close/new generation, native captures | Полный server/version/renderer corpus |
| enter-game.allocation-checks | Точные boundaries, fresh input owners, actual managed transport | Полный actual game-server round trip и macro readiness |
| reconnect.result | Literal client quit и local Ctrl-Q → новый login/character/live | Полная death/final review C032; alternate build guards не проверены |
| reconnect.lifecycle | Same application Lua/window, fresh transport/world/request, ack ledger, BP/stale input | Полная macro/provider matrix |
| reconnect.allocation-checks | Политика не повторяет arbitrary failures автоматически; actual peer cycles | Canonical prerequisite session.disconnect C032 и полный server corpus |
| portal-relogin.result | Guarded atomic private target, другой port/account/character, production target login | Default build feature не включается; alternate server corpus |
| portal-relogin.lifecycle | Split packet, nonblocking wait, keyboard/window/mouse cancel, reset | Дополнительные version/provider branches |
| portal-relogin.allocation-checks | Target verify/PLAY и отсутствие target connection при cancel | Полный game-server portal и canonical C032 prerequisite |
| quit.result | Ctrl-Q/window close, history/notes, no CFG/OPT autosave, graceful QUIT, export parent | Реальные C016 full source и C029 export child |
| quit.lifecycle | BP, pre-readiness cancel, repeated close/stale core, file failure reason, owner release | Полная macro override policy и C032 final review |
| quit.allocation-checks | Core parent success/cancel/error/stale и actual native close | Late CLI→full message source→export child→publication→return |

## Оставшиеся границы

Полный actual TomeNET server stream/allocation corpus не проверен: известные
пакеты будущих consumers не объявляются реализованными и не пропускаются молча.
C052/C053 владеют полными macro flows; C016/C029 — full messages/export child;
C032 — полным disconnect/death/final review. Их canonical prerequisites остаются.
DA-01/06 имеют scoped production peer/visual evidence и приняты пользователем
вместе с C01420.11.2026. Непроверенные отдельные server/compile ветви и другие
отложенные приёмки C012 этим не закрываются.
Альтернативная PbTrav compile ветка и неисполненные renderer/version branches
не получают PASS от default checks. Windows отложен отдельным решением.

Canonical JSON и local planning snapshot не повышаются автоматически.
C003/C004/C008/C009 и принятая C013 не переоткрываются. Команда
`.graphify-venv/bin/graphify update .` обновляет существующий code graph;
её log в `orchestration/graph-update.log`, parser warnings графа не являются
ошибками C014 build/runtime.

## Настоящий сервер: согласованный weather fix — 2026-11-20

На изолированном локальном `src/tomenet.server` 4.9.3.0.2.0 подтвержден
первый отказ: корректный WEATHER с wind=6 отвергался SV-моделью. По согласованию
пользователя SV принимает wind 0..6, сохраняя исходную скорость; rain assets
выбираются безопасно по действующему legacy поведению (0 → still, положительный
чётный → E2, нечётный → W2), без индексации массива исходным wind.

Linux build и один добавленный сценарий существующего map-effects core
(production decode → apply → tick → overlay для 5/6, ASan/UBSan) прошли.
Точный ранее отказавший 353-byte WEATHER также повторно применён успешно.
[Отчёт исправления](../.scratch/sv-c014/real-login-2026-11-20/weather-fix/report.md)
содержит команды и результаты; существующий граф обновлён.

Повтор настоящего входа прошёл прежний weather отказ и native MOTD, но
остановился до readiness/карты: mandatory auxiliary queue из 32 non-map updates
переполняется во время preparation. Этот новый барьер не исправлялся и требует
отдельного согласования способа решения. Полный реальный вход не подтверждён.
[Серверные попытки и replay](../.scratch/sv-c014/real-login-2026-11-20/run/report.md)
выполнены с временным аккаунтом, изолированными save/data, без внешней сети,
на невидимом дисплее. Canonical статусы и прежняя scoped приёмка не повышены.

## Согласованная нормализация legacy status-row clear — 2026-11-20

Повторная сверка с legacy уточнила: y45 — raster-строка статусов терминала,
а не часть карты. `Receive_char` применяет пробелы к terminal cells; затем
typed status packets перерисовывают показатели. Эти пробелы не сбрасывают
логические значения статусов. В SV такой raster-строки нет.

По согласованию пользователя decoder явно отмечает только подтверждённую
очистку ordinary CHAR: graphics1, rows44, y45, x13..65, TERM_DARK/space,
без direct/row/self/two-mask. Reducer сохраняет sequence, не записывая эту
операцию в auxiliary FIFO и не изменяя карту/HUD. Это native presentation
нормализация, не общий пропуск non-map output и не terminal fallback.
Linux build, один адресный сценарий production map-ingress core и root review
прошли: серия53, неизменность карты/HUD, сохранение маршрута соседних иных данных.
[Отчёт исправления](../.scratch/sv-c014/real-login-2026-11-20/nonmap-fix/report.md)
содержит узкий patch, hashes и команды; reconstructed-before явно обозначен.

Настоящий изолированный `a06` прошёл auth/create, native MOTD и preparation
complete/startup/identity/runtime=1. Первый следующий отказ при live handoff:
`Deferred packet 63 has no live consumer` (PARTY). Карта ещё не показана;
полный вход и устойчивый live не подтверждены. PARTY не исправлялся и требует
отдельного согласования. Команды/логи — в
[отчёте настоящих прогонов](../.scratch/sv-c014/real-login-2026-11-20/run/report.md).


## Явно согласованный временный приём PARTY — 2026-11-20

Пользователь поручил заглушку приёма `PKT_PARTY`, оставив поведение группы
этапу C043. Production protocol теперь использует существующий bounded framing
трёх строк, атомарно потребляет полный пакет и применяет его как NOOP. Данные
группы намеренно не сохраняются; social parity/acceptance не заявлены. GUILD
и прочие late packets не охвачены этим исключением.

Один минимальный сценарий существующего map-ingress core вызывает SvApp:
все разбиения PARTY, соседний GOLD без потери границы, отсутствие действий,
неподдержанный GUILD и ошибку слишком длинной строки. Linux build и headless
core прошли. [Отчёт и точные before/after артефакты](../.scratch/sv-c014/real-login-2026-11-20/party-stub/report.md).
[Будущий semantic владелец C043](tasks/c043/README.md) должен заменить stub;
canonical JSON, статусы и полная приёмка C014/C043 не изменены.


## Явно согласованный временный приём GUILD — 2026-11-20

Пользователь отдельно согласовал GUILD-заглушку по образцу PARTY. Общий
production case полностью фреймирует три bounded строки и применяет полный
пакет как NOOP; данные гильдии намеренно теряются до C043. Неполный пакет
не потребляется, malformed строка даёт ошибку. GUILD_CFG/party stats и другие
пакеты остаются за пределами разрешения. Canonical статусы не повышены.

Существующий минимальный core сценарий PARTY параметризован для PARTY/GUILD:
все разбиения и соседний GOLD, отсутствие действий/output, malformed bound;
GUILD_CFG остаётся unsupported. Linux build и headless core прошли, root review
не обнаружил замечаний. [Точные before/after, команды и hashes](../.scratch/sv-c014/real-login-2026-11-20/guild-stub/report.md).

Настоящий изолированный `a08` прошёл GUILD, сохранил
complete/startup/identity/runtime=1 и deferred466, затем остановился на
`Deferred packet 132 has no live consumer` (GUILD_CFG). Карта не показана;
следующий пакет не исправлялся. [Команды и актуальные hashes](../.scratch/sv-c014/real-login-2026-11-20/run/report.md).


## Явно согласованный временный приём GUILD_CFG — 2026-11-20

Пользователь отдельно согласовал receive-only заглушку `PKT_GUILD_CFG` (132).
Общий protocol case PARTY/GUILD/CFG вызывает существующий bounded atomic
startup-prefix decoder: для CFG семь int32 и counted strings. Корректный
полный пакет потребляется как NOOP, данные конфигурации намеренно теряются
до C043; partial ждёт, malformed/overflow завершаются ошибкой. Остальные late
packets не разрешены. Canonical JSON/acceptance не изменены.

Один существующий core scenario дополнен CFG: все разбиения counted frame,
следующий GOLD без потери границы, отсутствие действий/output и чрезмерное
число строк. Linux build и headless production map-ingress core прошли.
[Before/after, команды и hashes](../.scratch/sv-c014/real-login-2026-11-20/guildcfg-stub/report.md).

При review учтена меньшая ёмкость live protocol buffer относительно startup-prefix:
полный live buffer при WAITING явно даёт INPUT_OVERFLOW вместо остановки без
прогресса. Это проверено тем же core сценарием с корректными ограниченными
строками и незавершённым остатком. Настоящий a09 прошёл CFG и остановился на
SKILL_MOD (65); runtime snapshot предшествовал этому edge guard, поэтому
финальный guard подтверждён core и отдельным replay, а не полным a09 на final build.

## Согласованный startup batch19 и настоящие два входа — 2026-11-20

Пользователь принял единый пакет решений из инвентаризации входящего потока.
[Контракт исключений и поздние владельцы](tasks/c014/startup-receive-exceptions.md):
16 точных receive-only типов без применения данных, настоящий INVENTORY_REV178
с сохранением ревизии и атомарной постановкой ACK, semantic TITLE32/STATE40.
SvAppView получает новые copy views и очищает их при close/reopen. Минимальная
коррекция SV SKILL_MOD framing для старых server versions сверена с действующим
legacy decoder; legacy/shared код не менялся. Canonical статусы не повышены.

Linux build и адресный existing production map-ingress core прошли: partial
frames/следующий packet, отсутствие действий заглушек, title flags/state,
точный ACK и output backpressure без consume, reset. Независимый scoped review
не оставил замечаний. Replay точных523frames19types из настоящего a09 — PASS,
включая один exact ACK. Ошибка первого scratch TSV reader сохранена отдельно;
production из-за неё не менялся. [Отчёт batch и артефакты](../.scratch/sv-c014/real-login-2026-11-20/batch-startup-fix/report.md).

Настоящий изолированный сервер4.9.3.0.2.0 на127.0.0.1:23648, fresh synthetic
account и персонаж Born: **a11 create → native map → 10001ms/646frames → local
quit → selected Born из списка того же работающего сервера → native map →
10000ms/622frames → local quit — PASS**. В обоих проходах реальные map updates
применены к66×44 карте, foreground2904/nonblank2168; TITLE/STATE доступны.
В created получен revision11 и реально отправлен ACK178 с тем же значением.
В начале selected revision отсутствует — старое значение не перенесено.
Кадры получены невидимо на отдельном Xvfb с dummy audio. Root просмотрел
[selected stable frame](../.scratch/sv-c014/real-login-2026-11-20/run/a11/captures/selected/live-stable.png).

a10 показал первый actual native frame, но полный прогон остановило собственное
handoff SDL_QUIT scratch observer; сохранён как неуспешная попытка. Исправлен
только диагностический сценарий. a11 вызывает существующие production
preparation/live APIs; это реальный server integration flow, но не самостоятельный
PASS всего native-run supervisor, reconnect/portal/death/macros и полного C014.
Inventory/skills/social/audio outcomes остаются своими поздними этапами.
Новых production blockers в этих двух10s наблюдениях не обнаружено; это
ограниченное evidence конкретного local server/version, не полного gameplay.
[Команды, provenance и runtime логи](../.scratch/sv-c014/real-login-2026-11-20/run/report.md).


## Исправление повторного входа Draconian, 2026-11-20

Согласованное исправление SV existing-character caller отправляет нейтральные
mode/race/class/trait в PLAY, как behavior baseline. Overview не содержит lineage;
настоящую identity сервер загружает из сохранения. Создание персонажа сохраняет
выбранные значения. Минимальный существующий core-сценарий `c011-controls` проверяет
IDDC mode68 / Draconian race13 / class1 overview и все четыре нейтральных PLAY поля:
true-before RED, исправленный production flow GREEN. Linux build прошёл.

[Actual run a04](../.scratch/sv-eu-iddc-2026-11-20/a04/command.json) на изолированном
настоящем локальном сервере4.9.3.0.2.0 прошёл wholeowner
create Draconian → world → quit → select saved Draconian → world → quit,
без подмены входа probe: client0, сохранены race13/trait1, карта стабильна около2с
в обеих сессиях. [Отчёт и границы проверки](../.scratch/sv-eu-iddc-2026-11-20/report.md).
EU4.9.4.0.0.0 требует повторного пользовательского входа; успешный вход туда этим
локальным результатом не заявлен. Автоматические проверки выполнены невидимо.


## Временная обработка41 дополнительных типов — 2026-11-20

По прямому поручению пользователя три агента выбрали обработку каждого типа,
оркестратор проверил/скорректировал планы и запустил реализацию. Все41изостаточного
аудита теперь имеют bounded version-aware consumer. [Полная per-ID таблица](tasks/c014/temporary-packet-handlers.md)
фиксирует receive-only, semantic data/notices, user-controlled replies/cancel и
будущих владельцев. ACK178 сохранён; автоматические YES/число0/покупки отсутствуют.
PLAYERLIST потоковый с явной границей через protocol/app/preparation; temporary
store/doc surfaces и input привязаны к generation/occurrence. Полные поздние
возможности и canonical статусы этим не принимаются.

Linux build PASS; existing production map-ingress core PASS с41типами, partial/
following boundaries, точными ответами/BP/stale/abort/reset и focus regressions.
Существующий focused c011-controls PASS. Исходный175singlebyte repro теперь
WAITING вместо unsupported; prefix/live gap probe0. Actual isolated localserver4.9.3
wholeowner: createDraconian → world2s129frames → quit → selectSaved → world2s127frames
→ quit PASS, client0, identity13/trait1 сохранена, sourceChangedDuringRun[].
Все автоматические SDL выполнены невидимо. Это не runtime41различныхserverflows
и не повторная проверка EU4.9.4: Vortex/Mindblast/Thistle требуют пользовательского
входа на финальномbinary. [Команды, hashes, diff и ограничения](../.scratch/sv-eu-login-consumer-2026-11-20/implementation/report.md).


## Пользовательская приёмка и EU — 2026-11-20

Пользователь подтвердил: «тогда тут всё ок, этап принимаю».
[Решение о приёмке C014](sv-stage-c014-acceptance.md) распространяется на задачи001–011
и checked Linux scope, включая DA-01/06. В последнем [реальном EU-журнале](../.scratch/sv-eu-login-consumer-2026-11-20/implementation/eu-user-retest.log)
Thistle и Vortex достигли native live,44строк карты и успешных submissions;
протокольной остановки не наблюдалось. Mindblast не зафиксирован в этом запуске.
Отдельный отказ — штатный серверный7s cooldown; приложение завершилось exit0.
Ранее указанные pending пользовательской приёмки относятся к состоянию до этого
решения. Полные поздние capabilities, все41actual serverflows и canonical runtime
registration не получают автоматического PASS.
