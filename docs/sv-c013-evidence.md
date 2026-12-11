# C013 — implementation и scoped Linux evidence

Пользовательская приёмка: **accepted — scoped Linux core/native**, 2026-11-17.
[Решение](sv-stage-c013-acceptance.md) фиксирует «ок, принимаю» и сохранённые
границы. Формулировки об отдельной приёмке ниже описывают технический отчёт
до решения; они не отменяют его. Canonical registration автоматически не меняется.

2026-11-17. Финальная проверка и независимый review выполнены в рамках задач
[001–005](tasks/c013/README.md). Это evidence production-путей, не пользовательская
приёмка и не автоматическая регистрация canonical PASS. Точный denominator
остаётся 1 outcome / 3 obligations из [planning snapshot](tasks/c013/coverage.json).

## Production implementation

- `protocol/map-update.[ch]`: version-aware CHAR/CHAR_DIRECT/LINE_INFO, отдельные
  attr/glyph layouts, signed coordinates, negotiated widths/two-mask, RLE,
  complete-frame validation. Максимальная поддержанная строка963bytes помещается
  в1024; partial packet ничего не публикует.
- `session/session.[ch]`, `session/map-update.h`: один session owner карты и
  effects, atomic row apply, per-cell terrain retention/fallback, self position.
  DIRECT внутри map — отдельная bounded projection без TTL; normal update
  заменяет её, persistent terrain не переписывается. Вне карты — bounded typed
  aux для позднего consumer, отсутствие которого даёт явный failure.
- `protocol/protocol.[ch]`, `app.[ch]`: configured dispatch карты и existing
  rendering adapters; PAUSE/FLUSH ordering. Принятый complete input при effects
  backpressure удерживается с точным byte count и повторяется до next input.
  Known-unimplemented baseline packet отличается от настоящего unknown recovery.
- `protocol/login.[ch]`, `login/preparation.[ch]`: map config из успешно отправленного PLAY,
  сохранённые viewport/graphics/glyph width, retained app/protocol/socket,
  ordered deferred FIFO/raw tail/output и отдельные outer/app generation tokens.
- `ui/native-map.[ch]`: существующие C007 renderer/resources + C012 HUD через
  узкий background seam; shared map geometry/hit test, final-size rendering,
  focus/hover/resize, direct/weather composition. Draw не исполняет protocol/tick.
- `login/native-run.[ch]`: первая actual активация того же retained owner.
  Existing preparation-only callers сохраняют opt-in границу; обычный native
  CLI активирует read-only карту. Movement/targeting/late gameplay actions здесь
  не реализуются. `build.txt` сообщает `gameplay=map-read-only;late-commands=absent`.

Общий код/legacy не менялись. Новые focused checks вызывают production APIs;
тестовой копии map behavior нет. Existing unrelated пользовательские изменения
не включались в реализацию C013.

## Команды и артефакты

Обязательна Linux. Все автоматические SDL-запуски выполняются через
`tests/sv_test_display.py`: dummy/headless или Xvfb virtual, audio dummy, без
рабочего экрана, фокуса и звука. Sandbox не разрешал X11/local sockets;
разрешённый повтор сохранил невидимый режим. Windows/MinGW/Wine не запускались.

Минимальная production сборка/checks:

```sh
make -C src -f makefile.sv -j4 tomenet-sv sv-map-ingress-check sv-status-check sv-first-session-check
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/bafdc534e11c1a7cb47f/checks/map-ingress
python3 tests/sv_test_display.py --mode headless -- src/.sv-build/linux/bafdc534e11c1a7cb47f/checks/status
python3 tests/sv_test_display.py --mode virtual -- python3 .scratch/sv-c013/run-live.py
```

Build key и exact argv не являются обещанием portable path: актуальные binary
paths, source/object/artifact SHA и результаты сохраняются в
`.scratch/sv-c013/backend/`, `.scratch/sv-c013/live/command.json` и final manifest.
`sv-status-check` — единственная узкая regression существующего общего app/session
status пути; broad suites не запускались.

`tests/sv/map-ingress.c` проверяет width1–4/dual, partial+adjacent, legacy
attrs/RLE, maximal963 row, per-cell terrain retention и solid fallback,
DIRECT/normal restore/no TTL, signed non-map payloads, map→palette→FLUSH→PAUSE,
END/KEYPRESS, exact NULL/unknown recovery и discard, effects queue retry,
reset/stale/known-unimplemented. Проверка не сертифицирует все исторические
compile/version/resource сочетания.

`tests/sv/first-session.c c013-live` — один bounded actual loopback socket peer,
не полный TomeNET server. Настоящий login/PLAY/preparation передаёт тот же app,
socket и resources native host. Wire sequence содержит pre-bind palette,
identity, server key request314, split row, A→PAUSE→B→FLUSH→PAUSE→C→FLUSH.
Наблюдатель SDL submissions фиксирует A/B/C, свежие ack приходят через обычный
native input, stale/text tails не становятся дополнительным reply. Ожидается
ровно один явный ответ314/`r` после двух ack. Точные bytes/transcript и captures
находятся в `.scratch/sv-c013/live/`.

Первый runtime attempt обнаружил неверное reopening map-font basename как path;
production теперь заимствует уже открытый effective font. Два следующих failed
attempts относились к fixture input scheduling между повторными PAUSE epochs:
driver исправлен без изменения production PAUSE semantics. Они сохранены в
`live/attempt-01-bind-failure`, `attempt-02-input-driver`, `attempt-03-input-epoch`;
failed результаты не переименовываются в PASS.

## Обязательная сверка с макетом

[Visual contract](tasks/c013/visual-acceptance.md) выполняется по настоящим
headless Chromium и Linux native/Xvfb кадрам. Полный отчёт независимого reviewer,
команды, loaded HTML/assets hashes, packet lineage и source/build hashes:
[verification/review.md](../.scratch/sv-c013/verification/review.md).

Обязательные пары: wide1932×1208 normal22 и big44, small1024×768 normal22,
wide normal UI150%. Основной HTML не содержит отдельного small/native UI-scale
mode: соответствующие границы сверяются с approved policy, common appearance —
с браузером. Browser zoom и копия demo scene не используются как oracle.
Различия source content, map font, integer final-cell raster и отсутствующих
поздних surfaces документированы, не замаскированы fake data.

Native final fixtures используют production font/graphics bootstrap,
effective options, graphics1/16x24sv и numeric glyphs из реальных F definitions;
raw bytes идут через decoder/app, кадр — через тот же native consumer actual host.
Есть X11 pointer/focus/resize, крайние клетки/letterbox, cell update под активным
effect→stop→latest terrain, DIRECT→normal restore и WEATHER→tick→stop.
Кадры сами не доказывают temporal order: дополнительно сохраняются
input.bin/hash, processed order, semantic revisions, clock и submission traces.

Self-highlight опция [явно отложена пользователем](tasks/c013/deferred-acceptance.md)
17.11; обычный server-derived player glyph/position не отменён. C012 HUD deferred
acceptance, полный Character/target/movement/settings сюда не переносятся.

## Disposition canonical obligations

| Obligation | Scoped evidence | Оставшиеся границы |
|---|---|---|
| `obligation.world.read-map.result` | Production wire→map/effects→native cells и actual peer submission, complete/split/adjacent, layering/direct, normal/big | Не весь server/version/resource corpus; C016 message/SOUND triggers и C055 playback pending |
| `obligation.world.read-map.lifecycle` | Generation/reset/stale core, native Xvfb focus/resize/repaint и retained actual activation | Full C014 close/relog/reconnect/Lua/FILE/preferences lifecycle и реальные desktop/GPU/DPI providers не приняты |
| `obligation.world.read-map.allocation-checks` | Read-only authoritative map, negotiated viewport, shared hit transform, отсутствие action/replay от resize/draw | Общий intent/keyset/macro/target wording не создаёт actions C018/C020/C053; их собственные flows pending; canonical registration отдельно |

Это не blanket PASS трёх canonical записей. Полная пользовательская приёмка
остаётся отдельным решением; непроверенные branches не получают PASS от общей
сборки, core primitive или наличия screenshot.

## Явные runtime ограничения

Late baseline packets без semantic consumer и non-map/direct destinations
поздних surfaces завершают текущий narrow host понятной ошибкой, сохраняя
различие с unknown recovery. Такой host не заявляется полноценной gameplay
сессией с произвольным реальным серверным потоком. Первая actual активация
проверяет [C014-005](tasks/c014/SV-C014-005-live-map-activation.md), не весь C014.

Weather sound intents имеют именованный optional-unavailable disposition и
ack, чтобы queue16 не останавливала visuals; playback C055 не принят.
[C016-003](tasks/c016/SV-C016-003-map-effect-triggers.md) сохраняет late lamp/lightning
triggers. Linux software/Xvfb checked paths не доказывают accelerated/Wayland/
реальный DPI; graphics2 native visual matrix и Windows deferred/unverified.

## Финальное закрытие проверок — 2026-11-17

Linux production build и оба focused binaries (`map-ingress`, existing `status`)
прошли, exit0. Финальный actual socket/native case также exit0: сохранена
pre-bind palette12/34/56, наблюдались submissions A/B/C, два fresh pause ack,
единственный wire reply `b8 00 00 01 3a 72` (request314/`r`), без лишнего ответа
от stale/gesture tails. Точные логи — `final-build.log`, `final-map-check.log`,
`final-status-check.log`, `live/stdout.log` и `live/file-transcript.log`.

Независимый backend review native интеграции выявил и повторно проверил закрытие
palette overwrite и пропущенного input dispatch/backpressure retention. Native
constructor теперь не конфигурирует effects второй раз; retained event владеет
копией text payload и привязан к request/pause/generation/input epoch.
Actual normal reply branch проверен socket case; полный fault/overload union
данного retry не заявляется. Независимый review backend также закрыл ошибочный
synthetic pending byte count; новые blocking findings в финальных passes нет.

Visual reviewer повторно просмотрел финальные четыре пары и перечисленные
в его отчёте focus/hover/resize/DIRECT/effect/weather кадры после всех fixes.
Root независимо лично просмотрел те же четыре native rest и реальные HTML
counterparts, `review-details.png`, полные weather/weather-stopped и
resize/restored. В применимой C013 части новых blocking appearance findings
не осталось. Контент demo, deferred surfaces и self-highlight исключения не
выдаются за визуальное совпадение. Архив до final fixes сохранён в
`verification/pre-review-fixes/`.

Финальный production binary SHA256:
`4c4a8a80bed9836e90c5ce3c2b8a78a5f31fc58b31e93b7985cccbbebe9fde9e`.
Visual scratch driver (те же production components, иной main) SHA256:
`1884edda598784cdc1045d5603ec2f7efebfb4de1b5f50d9d2854b7e76400cf5`.
Обе финальные source-hash сверки после actual/visual runs дают changed`[]`.
Полный [manifest](../.scratch/sv-c013/final-manifest.json) хранит source/binary/log
SHA и exitcodes. Runtime после этого freeze не менялся; subsequent doc/graph
updates не становятся новым runtime evidence.

Existing code graph обновлён обязательной командой
`.graphify-venv/bin/graphify update .`, exit0:30514nodes/75367edges.
Лог `.scratch/sv-c013/graph-update.log` сохраняет ограничения AST extraction
legacy/scratch файлов; это не compiler errors финальной Linux сборки.
CLI обновляет code graph без LLM; semantic docs/image re-extraction не заявляется.
